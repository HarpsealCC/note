# 14 一次性初始化竞争

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 前置：`../../modern-C++/c++11_14/13_std_mutex/`（`call_once`）、`../03_内存模型深入/`。

## 1. 问题

惰性初始化全局对象/连接池/大配置时，多个线程可能同时首次调用初始化函数：

```cpp
Singleton* get() {
    if (!inst) inst = new Singleton();   // 竞态：两个线程都看到空，构造两次/数据竞争
    return inst;
}
```

目标：**只初始化一次、其他线程等待其完成并看到完整对象**，之后热路径开销尽量小。

## 2. 方案对比

### 2.1 `std::call_once` + `std::once_flag`（C++11）

```cpp
std::once_flag flag;
Singleton* inst = nullptr;

Singleton* get() {
    std::call_once(flag, [] { inst = new Singleton(); });
    return inst;
}
```

- 线程安全；初始化抛异常时不会标记完成，下次调用可重试（异常传播给调用者）。
- 递归调用同一 `once_flag`（初始化函数里又调 `get()`）→ 死锁/UB，禁止。
- 稳态快速路径成本：一次原子检查（实现相关），通常接近普通 load。
- `once_flag` 不可拷贝/移动。

### 2.2 局部静态变量（magic static，C++11 保证线程安全）

```cpp
Singleton& get() {
    static Singleton inst;   // C++11 起：多线程并发首次初始化安全
    return inst;
}
```

- 编译器生成 `guard variable` 检查：已初始化则一次 acquire load 走快速路径；首次进入通过 `__cxa_guard_acquire/release`（内部加锁）完成初始化，其他线程阻塞等待。
- 初始化抛异常：标准规定重试（下次调用再次尝试初始化）。
- 递归初始化同一局部静态变量 → 死锁/UB。
- 析构时机：程序退出时（`atexit` 顺序）；若仍有 detach 线程访问该静态对象 → 析构后使用 UB。
- 跨 TU 静态初始化顺序问题：函数内静态变量在首次调用时初始化，可避免静态初始化顺序 fiasco。
- 需要 `-pthread` 支持。

### 2.3 双重检查锁定（DCLP）+ 原子 acquire/release

```cpp
std::atomic<Singleton*> inst{nullptr};
std::mutex m;

Singleton* get() {
    Singleton* p = inst.load(std::memory_order_acquire);
    if (!p) {
        std::lock_guard<std::mutex> lk(m);
        p = inst.load(std::memory_order_relaxed);
        if (!p) {
            p = new Singleton();
            inst.store(p, std::memory_order_release);
        }
    }
    return p;
}
```

- 读侧 acquire/store release 保证构造完成对读者可见；用 `volatile` 是错误的（无同步语义）。
- 比局部静态变量多写代码，容易写错内存序，标准库已有方案时没必要手写。

### 2.4 提前初始化（eager / warm-up）

- 在服务启动阶段单线程完成初始化（或预先触发一次 `get()`），之后请求热路径零首次开销。
- 对低延迟服务很重要：首次调用的 100ms 初始化会变成某个请求的尾延迟尖刺；可以预热所有懒初始化路径。
- 若初始化依赖运行期数据/可能失败，仍需惰性方案。

## 3. 性能关注点

- **稳态快速路径**：局部静态/`call_once` 在初始化完成后通常只是一次 atomic load acquire（或更轻），成本以 ns 计；但极热路径上反复调用仍可缓存指针/引用到局部。
- **首次初始化并发**：N 个线程同时首次进入，1 个执行初始化，其余阻塞等待（在 guard/once 内部锁上），初始化完成后一起放行；测量各线程等待时间分布。
- **初始化期间异常/重试**：是否会重复执行；业务上初始化函数应幂等或有明确失败策略。
- **guard 变量伪共享**：多个静态变量 guard/对象相邻时的写入竞争（通常一次性，影响小）。

## 4. 实验设计（待补 benchmark）

| 实验 | 说明 |
| --- | --- |
| 首次初始化并发 | N=8/16 线程同时调用 `get()`，初始化函数 sleep/计算 ~100ms；记录每个线程拿到对象的延迟 |
| 方案对比 | `call_once` vs magic static vs DCLP vs eager |
| 稳态开销 | 初始化完成后再循环调用 `get()` 1e8 次，比较 ns/call |
| 局部静态 vs 手动缓存引用 | 热循环里每次调用 `get()` vs 提前保存 `auto& s = get()` |
| 异常重试 | 初始化第一次抛异常，验证第二次成功/失败行为 |

## 5. 常见坑

1. 双重检查锁定用 `volatile` 或 `relaxed` 写指针 → 可能看到未构造完的对象。
2. 初始化函数递归调用同一 `call_once`/局部静态 → 死锁/UB。
3. 退出阶段：`atexit` 析构静态对象时后台线程仍在使用 → use-after-free；`main` 返回前确保线程都 join。
4. 局部静态析构顺序与依赖：静态对象 A 析构函数里访问静态对象 B，B 可能已析构。
5. `call_once` 中抛异常后对象处于部分构造状态，重试前考虑资源清理。
6. 多线程 dlopen / 共享库场景下静态变量的初始化与卸载（了解）。

## 6. 自测

1. 为什么普通 `if (!inst) inst = new T;` 是 data race？可能产生什么后果？
2. `call_once` 初始化函数抛异常后，下次调用会怎样？
3. 局部静态变量从 C++11 起保证线程安全，编译器大致怎么实现（guard variable）？
4. DCLP 里为什么读用 acquire、写用 release？`volatile` 版本错在哪？
5. 为什么低延迟服务要做初始化预热？首次调用会出现在延迟分布哪里？
6. 静态对象析构与后台线程的冲突如何避免？
