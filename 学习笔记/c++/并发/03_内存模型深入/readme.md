# 03 内存模型深入

> 前置：`../../modern-C++/c++11_14/14_std_atomic/readme.md`（原子操作与内存序入门）。
> 本篇是**并发模块重点**：happens-before / synchronizes-with、各内存序语义、常见同步模式与正确性证明。示例代码后续补到本目录。

## 1. 基本概念

- **内存位置（memory location）**：标量对象或相邻位域组；相邻的非位域变量是不同内存位置。
- **data race**：两个线程并发访问同一内存位置，至少一个是写，且两者没有 happens-before 关系 → **未定义行为**。
- **修改顺序（modification order）**：每个原子对象都有一个所有线程一致认可的总顺序。
- **可见性**：没有同步时，一个线程写入的普通变量，另一个线程不一定（且按标准是“可能永远不”）看到。

## 2. 关系链

```text
sequenced-before（同一线程内按程序顺序）
        +
synchronizes-with（跨线程建立同步）
        ↓
inter-thread happens-before
        +
sequenced-before
        ↓
happens-before（传递闭包）
```

`synchronizes-with` 的主要来源：

1. **mutex**：同一 mutex 的 unlock synchronizes-with 后续 lock。
2. **原子 release/acquire**：线程 A 对原子变量 M 做 `store(release)`（或 acq_rel RMW），线程 B 做 `load(acquire)` 并**读到该写入（或其 release sequence 中的值）** → A 之前的所有写入 happens-before B 之后的所有访问。
3. **线程启动/结束**：`std::thread` 构造 synchronizes-with 新线程开始；线程结束 synchronizes-with `join()` 返回。
4. **其他标准库同步**：`future::get`、`promise::set_value`、`call_once`、`condition_variable::wait` 返回等内部都建立 happens-before。

**release sequence**（C++11/14）：release 写之后同一线程的写 + 任意线程对该变量的 RMW 读-改-写组成释放序列；acquire 读到序列中任意值都能同步到那个 release。C++20 收窄为“仅后续 RMW 操作”（去掉同线程普通写），写可移植代码时不要依赖同线程写部分。

## 3. memory_order 语义

| 序 | 适用 | 语义 |
| --- | --- | --- |
| `relaxed` | load/store/RMW | 只保证原子性与修改顺序一致性；不建立同步，不限制编译器/CPU 对无关访问的重排 |
| `acquire` | load/RMW | 该读之后的操作不会被重排到读之前；读到 release 写则建立同步（读-获取） |
| `release` | store/RMW | 该写之前的操作不会被重排到写之后；与后续 acquire 读配对（写-释放） |
| `acq_rel` | RMW | 同时具有 acquire + release |
| `seq_cst` | 全部 | 在 acq_rel 基础上，所有 seq_cst 操作存在一个全局总顺序；最直观但最贵（x86 上 store 可能需要 `xchg`/`mfence`） |
| `consume` | load | 依赖链语义；实际实现基本等同 acquire，标准不推荐使用 |

- `relaxed` 不是“随便重排”：同一原子变量的 RMW 仍按修改顺序原子执行；只是不提供跨对象的顺序保证。
- 读-改-写操作（`fetch_add`、`exchange`、`compare_exchange`）的默认内存序是 `seq_cst`。

## 4. 典型同步模式

### 4.1 发布数据（message passing）

```cpp
int data;
std::atomic<bool> ready{false};

// 线程 A
data = 42;
ready.store(true, std::memory_order_release);

// 线程 B
while (!ready.load(std::memory_order_acquire)) {}
assert(data == 42);   // 保证看到 42
```

- 写侧：数据写在 release store 之前；读侧：acquire load 之后再读数据。
- 常见错误：写 `ready.store(true, relaxed)` → 无同步，B 可能读到 `ready=true` 却看不到 `data`。

### 4.2 双重检查锁定（DCLP）

```cpp
std::atomic<Singleton*> inst{nullptr};
std::mutex m;

Singleton* get() {
    Singleton* p = inst.load(std::memory_order_acquire);
    if (p) return p;
    std::lock_guard<std::mutex> lk(m);
    p = inst.load(std::memory_order_relaxed);
    if (!p) {
        p = new Singleton();
        inst.store(p, std::memory_order_release);
    }
    return p;
}
```

- 也可以直接用 C++11 的局部静态变量（保证线程安全），见 [`../14_一次性初始化竞争/`](../14_一次性初始化竞争/readme.md)。
- `volatile` 不能替代 acquire/release。

### 4.3 引用计数（shared_ptr 内部同类模式）

```cpp
// 需要保证对象已经存活时才可用 relaxed 增加
refs.fetch_add(1, std::memory_order_relaxed);

// 释放时用 acq_rel：既发布本线程对对象的所有修改，也获取其他线程的修改
if (refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
    delete obj;
}
```

- “先 acquire 确认存活再加引用”需要配合 hazard pointer 或外部保证，否则存在竞争。

### 4.4 自旋锁

```cpp
class SpinLock {
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
public:
    void lock() {
        while (flag_.test_and_set(std::memory_order_acquire))
            ;  // 可选 _mm_pause / std::this_thread::yield() 退让
    }
    void unlock() { flag_.clear(std::memory_order_release); }
};
```

- lock 用 acquire、unlock 用 release，保证临界区内的写入对下一个拿到锁的线程可见。
- 测试-测试-设置（TTAS）优化：先 `load(relaxed)` 检查，再加锁，减少无效写让 cache line 抖动（见 [`../10_临界区与锁粒度/`](../10_临界区与锁粒度/readme.md)）。

### 4.5 SPSC 环形队列索引

- 生产者：写槽位数据 → `tail.store(release)`；消费者：`tail.load(acquire)` → 读数据 → `head.store(release)`；生产者 `head.load(acquire)`。详见 [`../06_SPSC环形队列/`](../06_SPSC环形队列/readme.md)。

## 5. 重排与硬件

- **编译器重排**：在“as-if”规则下，只要单线程可观察行为不变，编译器可移动无关内存访问；`release/acquire` 是编译器屏障。
- **CPU 重排**：不同架构内存模型不同：
  - x86-64：TSO，load-load / load-store / store-store 不乱序，**store-load 可重排**；释放语义通常免费，seq_cst store 用 `xchg` 或 `mfence`。
  - ARM/Power：更弱（load-load、store-store 等都可能重排），因此 acquire/release 也生成 barrier/特殊指令。
- **Store Buffer / Invalidate Queue** 是 x86 上看不到其他核立刻写入的硬件原因。
- **fence**：`std::atomic_thread_fence(memory_order_release/acquire)` 可把普通 relaxed 原子操作“升级”为具有同步语义（例如 release fence + relaxed store 与 acquire load 同步；注意精确配对规则）。简单场景优先直接用带序的原子操作，fence 用于批量/复杂布局优化。
- `std::atomic_signal_fence` 只阻止编译器重排（信号处理场景），不生成 CPU 屏障。

## 6. 经典 Litmus 测试（正确性验证思路）

1. **Message passing**：`data` + `ready`，写侧 relaxed/release 对比，读侧 acquire/relaxed 对比，判断是否允许 `ready==1 && data!=42`。
2. **Store buffering (SB)**：

```text
初始 x = y = 0
线程1: x.store(1); r1 = y.load();
线程2: y.store(1); r2 = x.load();
问题: r1 == 0 && r2 == 0 是否可能？
```

   - x86 TSO 下 seq_cst 禁止（store-load 乱序需 `mfence`/`xchg`），relaxed 允许。
   - 这是理解 `seq_cst` 全局顺序与 `relaxed` 区别的最小例子。
3. **Dekker / IRIW** 等：用来检验全局可见性与顺序。

- 验证工具：litmus/herd7（C11/C++11 内存模型模型检查）、CDSChecker、relacy（并发算法模型检查）；TSan 查 data race 但不能验证内存序正确性。
- 证明方法：对每个共享数据访问列出依赖的 happens-before 边（sequenced-before + synchronizes-with），画出偏序图，说明每个写都 happens-before 对应的读。

## 7. 常见错误清单

1. 以为 `volatile` 提供同步/原子性。
2. 只给写加 `release`，读侧用 `relaxed`（没有 acquire 就没有同步）。
3. 以为 `relaxed` 的 RMW 自带同步（没有 release/acquire 配对）。
4. 忘记用 `compare_exchange_weak` 循环（可能伪失败）或 `strong` 用在内层。
5. 在依赖链上使用 `memory_order_consume` 期望编译器支持语义（实际等同/退化）。
6. 把 `seq_cst` 当万能且不付出代价；或反过来为省性能到处乱用 `relaxed`。
7. 对多个变量的一致性没有整体发布：要么用锁，要么发布单一指针/索引（见配置热更新）。
8. 只测“跑起来结果对”，没有在弱内存模型/TSan/模型检查下验证。

## 8. 编译运行与示例

```bash
# 主示例
g++ -std=c++14 -O2 -pthread -Wall -Wextra -g example.cpp -o example && ./example

# TSan data race 对照 demo（racy 应报警告，mutex/atomic 应干净）
g++ -std=c++14 -O1 -g -fsanitize=thread -pthread data_race_tsan.cpp -o tsan_demo
# 分别运行：racy（应报错）/ mutex / atomic（应无警告）
./tsan_demo racy
./tsan_demo mutex
./tsan_demo atomic
# Linux 6.8+ 若报 "unexpected memory mapping"，改用：
# setarch $(uname -m) -R ./tsan_demo racy
```

`example.cpp` 覆盖：

1. **message passing**：`relaxed/relaxed`（不安全）vs `release/acquire`（安全）vs
   `release fence + relaxed store / relaxed load + acquire fence`，20 万轮统计失败次数。
   x86 TSO 下 relaxed 也通常为 0 失败（store-store 不乱序），需要 ARM/模型检查才能暴露；
   此处重点是建立正确写法。
2. **store buffering litmus test**：`x.store(1); r1 = y.load();` / `y.store(1); r2 = x.load();`
   20 万轮。relaxed 可复现 `r1==0 && r2==0`（实测约 4 万次），seq_cst 严格为 0——直观理解
   seq_cst 的全局顺序保证与 x86 store-load 重排。
3. **自旋锁**：正确性校验 + 4 线程争用下 `mutex` / `spinlock` / `atomic fetch_add` 耗时对比。
   （本机实测参考：mutex ~50ns/op、spinlock ~40ns/op、atomic ~10ns/op，随机型波动）
4. **引用计数**：`fetch_add(relaxed)` 增加、`fetch_sub(acq_rel)` 减少，最后一个释放者删除对象。

`data_race_tsan.cpp`：`racy`（普通 `long ++` 无同步）应被 TSan 报 data race；`mutex` 与
`atomic` 版本无警告。

## 9. 自测

1. 画出 happens-before 的组成，并举例说明 synchronizes-with 的四种来源。
2. release store 和 acquire load 如何配对？如果 acquire 读到的是 release 之前的旧值，有同步吗？
3. `relaxed` 保证了什么、不保证什么？为什么同一变量的修改顺序仍然一致？
4. `seq_cst` 比 `acq_rel` 多保证了什么？用 store buffering 例子说明。
5. 为什么 DCLP 中写侧用 release、读侧用 acquire？用 `volatile` 错在哪里？
6. fence 的 release/acquire 怎么和 relaxed 原子操作配合？
7. TSan 能发现内存序错误吗？为什么不能？
