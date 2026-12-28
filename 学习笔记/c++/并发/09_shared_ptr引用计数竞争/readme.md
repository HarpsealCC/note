# 09 shared_ptr 引用计数竞争

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 前置：`../../modern-C++/c++11_14/02_智能指针/`（控制块、拷贝/析构）。

## 1. 原理

- `shared_ptr` 的控制块中有两个原子计数：强引用计数（`use_count`）与弱引用计数。
- 每次**拷贝** `shared_ptr`：`fetch_add(1, relaxed)`；每次**销毁/重置**：`fetch_sub(1, acq_rel)` 并在归零时删对象/控制块。
- 多个线程频繁拷贝/销毁**同一个** `shared_ptr` 对象（或其副本共享同一控制块）时，所有核都在对**同一个 cache line** 做原子 RMW：
  - cache line 在核间反复迁移（true sharing，不是伪共享）；
  - 每次拷贝比拷贝裸指针慢一到两个数量级，多核扩展性极差。
- `weak_ptr::lock()` 也会原子递增强引用计数，同样争用。
- 注意：如果每个线程持有的是引用同一控制块的各自 `shared_ptr` 副本，那么拷贝/销毁的争用是**控制块上的计数**，与 shared_ptr 对象本身位置无关。

## 2. 典型误用与正确写法

```cpp
// 误用：热路径按值传 shared_ptr / 循环里反复拷贝
void handle(std::shared_ptr<Config> cfg) { ... }   // 每次调用原子增减
for (auto& item : items)
    pool.submit([cfg = g_cfg] { ... });            // 每个任务都拷贝一次

// 正确：只在需要共享所有权/延长生命周期时拷贝一次，之后传引用/裸指针
void handle(const Config& cfg) { ... }
auto cfg = std::atomic_load(&g_cfg);               // 一次原子读拿到快照
for (auto& item : items)
    handle(*cfg);                                  // 不重复拷贝
```

- 跨异步任务保活：任务捕获 `shared_ptr` 一次是必要的；但任务内部多次使用应传引用，不要在循环内重复拷贝。
- 每线程缓存自己的 `shared_ptr` 副本，多个操作复用同一份。
- 读多写少场景：考虑 `shared_ptr` + 原子指针切换（见 [`../08_配置热更新/`](../08_配置热更新/readme.md)），读侧一次拷贝持有整个处理期。
- 函数参数：`const T&` / `T*` 借用语义；只有“可能延长生命周期/跨线程共享所有权”才按值接收 `shared_ptr`（而且优先移动传入以省一次增减）。
- 非共享所有权直接用 `std::unique_ptr`（零额外原子操作）；需要侵入式引用计数时可自定义 `intrusive_ptr`（计数在对象内部，一次分配，语义可控）。

## 3. 更多细节

- `std::make_shared` 把对象和控制块合并分配：构造时多一次间接，但只有一次分配；控制块与对象相邻（对象被并发写时，若无填充可能影响控制块所在 cache line——通常影响较小，控制块计数本身已是热点）。
- 强引用计数归零时会调用自定义 deleter 并按 `acq_rel` 语义同步；弱引用计数归零才释放控制块。
- `enable_shared_from_this::shared_from_this()` 内部也做一次 `weak_ptr::lock()`（原子递增计数），频繁调用同样是开销。
- 传参 `std::move(shared_ptr)` 是转移所有权，不增减计数（只在调用方失去所有权时用）。
- C++11 的原子操作对 `shared_ptr` 自身并发读写是不安全的（同一个 `shared_ptr` 对象被多线程同时赋值 → data race），必须用 `std::atomic_load/store(&sp)` 或每线程持有自己的副本；C++20 有 `std::atomic<std::shared_ptr<T>>`。

## 4. 实验设计（待补 benchmark）

| 操作 | 说明 |
| --- | --- |
| 同上共享 sp：每线程反复 `auto p = sp;` 拷贝+析构 | 最坏：控制块引用计数热竞争 |
| 每线程本地 `shared_ptr p = sp;` 一次，循环内用裸指针 | 几乎零竞争 |
| 每线程独立对象（各自 `make_shared<int>`） | 无竞争基线 |
| `weak_ptr::lock()` 循环 vs 本地 `shared_ptr` 使用 | 量化 lock 开销 |
| 对比 `unique_ptr` 移动/裸指针解引用 | 参照基线 |
| 线程数 1/2/4/8 | 观察扩展性 |

- 指标：ns/op、ops/s、p99；结果数组按 cache line 对齐防伪共享；用 `asm volatile`/累加结果防止编译器消除循环。
- 预期：共享 sp 拷贝随线程数增加明显退化（核间计数迁移）；本地持有几乎线性扩展。

## 5. 常见坑

1. 对同一个 `shared_ptr` 对象多线程同时赋值/重置（即便读不同字段）→ data race，不是“引用计数原子所以安全”。
2. 在循环/回调里无意识按值捕获/传参 `shared_ptr`。
3. 持有 `shared_ptr` 的拷贝跨越长生命周期，导致对象延迟释放（有时候是故意保活，有时候是泄漏）。
4. 用 `weak_ptr` 观察，但热点路径反复 `lock()` 产生同样原子争用。
5. 从同一个裸指针构造两个 `shared_ptr` → double free（与引用计数竞争无关但常一起考）。
6. `shared_ptr<T>` 与 `shared_ptr<void>` 的类型转换可能新增控制块/别名构造细节，注意 aliasing constructor 用法。

## 6. 自测

1. 为什么多线程拷贝同一个 `shared_ptr` 会慢？涉及哪两条 cache line（对象/控制块/计数）？
2. `shared_ptr` 引用计数本身是原子的，为什么并发赋值同一个 `shared_ptr` 仍然有 data race？
3. 给出两种减少引用计数竞争的方法。
4. `weak_ptr::lock()` 的开销来自哪里？缓存 `shared_ptr` 副本合适吗？
5. `unique_ptr` 和 `intrusive_ptr` 在引用计数方面的区别？
6. 为什么 `shared_ptr` 按值传参在性能敏感路径上要谨慎？
