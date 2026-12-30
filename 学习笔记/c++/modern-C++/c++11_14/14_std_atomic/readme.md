# 14 std::atomic（C++11 / C++14）

> TODO(impl): 理解 libstdc++ `std::atomic` 在 x86 上的实现（`lock` 前缀、memory_order 生成指令/fence）、`is_lock_free`、CAS/ABA 与对齐/伪共享

> 原子操作用于对**单个变量**做无锁（或尽量无锁）的并发访问，避免 data race。本章讲 `std::atomic<T>` 的基本操作、CAS、`atomic_flag` 与自旋锁，以及 `memory_order` 的直观入门；深入内存模型放到后续 `并发/` 模块。

## 1. 为什么需要原子操作

- 多个线程读写同一个普通变量且无同步是 **data race → 未定义行为**
- `volatile` 只告诉编译器“别优化掉这次访问”，**不提供原子性和跨线程同步**，不能当同步原语用
- mutex 能保护任意复合操作/多个变量，但有加锁、上下文切换、阻塞开销
- atomic 适合：单个计数器/标志位/指针交换/CAS 等简单状态；**多个变量之间的复合操作仍需要 mutex 或 CAS 事务设计**

## 2. `std::atomic<T>` 基础

```cpp
#include <atomic>

std::atomic<int> counter{0};
std::atomic<bool> ready{false};
std::atomic<int*> ptr{nullptr};
```

- 允许的 `T`：可平凡复制（trivially copyable）类型；常用 `bool`、整数、指针。标准提供 `std::atomic_int`、`atomic_bool`、`atomic_long`、`atomic_size_t` 等 typedef
- `std::atomic` **不可拷贝、不可移动**（不能放进需要拷贝的容器，不能按值传参；按引用或指针传）
- `is_lock_free()`：查询实现是否使用无锁指令；**不是所有 `atomic<T>` 都保证无锁**（可能用内部锁），`std::atomic_flag` 是标准保证无锁的原子布尔类型
- atomic 只保证**单次操作**对单个对象原子；`a.load()`、`a.store()`、`a.fetch_add()` 是原子的，但 `a.load() + 1; a.store(...)` 整体不是原子的

## 3. 基本操作

```cpp
std::atomic<int> a{10};

int v = a.load();        // 读取
a.store(20);             // 写入
int old = a.exchange(30); // 写入新值，返回旧值（old == 20）

a.fetch_add(5);          // 原子加 5，返回旧值
a.fetch_sub(3);
a.fetch_and(0xff);       // 整型支持 & | ^
a.fetch_or(0x0f);
a.fetch_xor(0x01);

++a; a++; --a;           // 对整型/指针支持自增自减（返回类型不同：前置返回引用/后置返回值）
a += 2; a -= 1;
```

### CAS：compare_exchange

```cpp
bool compare_exchange_strong(T& expected, T desired);
bool compare_exchange_weak(T& expected, T desired);
```

语义：
- 若当前值 == `expected`：把 `desired` 写入并返回 `true`
- 否则：把当前值写回 `expected` 并返回 `false`
- **`weak` 版本可能出现伪失败（spurious failure）**，即使值相等也返回 false，通常用于循环；`strong` 不伪失败

典型 CAS 循环（原子加 1）：

```cpp
std::atomic<int> counter{0};
int expected = counter.load();
while (!counter.compare_exchange_weak(expected, expected + 1)) {
    // 失败时 expected 已被更新为当前值，直接重试
}
```

坑：
- 失败后 `expected` 会被改写，循环中不要把它当固定值
- CAS 的 **ABA 问题**：值从 A 变 B 又变回 A，CAS 仍判定成功（在指针/无锁数据结构里要配合版本号/标签或 hazard pointer 等，后续无锁队列章节展开）
- `weak` 在循环里用，一次尝试/非循环场景可用 `strong`

## 4. 内存序 `memory_order` 入门

原子操作的重载可以指定内存序，默认是 `std::memory_order_seq_cst`：

```cpp
a.load(std::memory_order_relaxed);
a.store(1, std::memory_order_release);
int v = a.load(std::memory_order_acquire);
a.fetch_add(1, std::memory_order_relaxed);
a.compare_exchange_weak(expected, desired, std::memory_order_acq_rel,
                        std::memory_order_relaxed);
```

| 内存序 | 直观含义 | 常见用途 |
| --- | --- | --- |
| `relaxed` | 只保证该原子变量操作本身的原子性/修改顺序，**不**提供跨线程的先后顺序/可见性保证 | 统计计数器 `fetch_add(relaxed)` |
| `acquire` | 用于 load：之后的操作能看到 release 之前的写入 | 读标志/指针后访问被发布的数据 |
| `release` | 用于 store：之前的写入在该 store 对其他线程可见 | 发布数据后置标志 |
| `acq_rel` | 读改写操作用，兼具 acquire + release | RMW 同步 |
| `seq_cst` | 全局顺序一致（所有线程看到同样的操作顺序），默认值、最直观 | 不确定时的默认选择、复杂同步 |
| `consume` | 数据依赖顺序（C++11 语义） | 不推荐，编译器实现弱，通常用 acquire 替代 |

典型 release/acquire 发布模式：

```cpp
int payload = 0;
std::atomic<bool> ready{false};

// 生产者线程
payload = 42;
ready.store(true, std::memory_order_release);

// 消费者线程
while (!ready.load(std::memory_order_acquire)) { /* spin */ }
int got = payload;  // 一定看到 42（release 之前的写对 acquire 之后可见）
```

- 操作与内存序的限制：`load` 不能用 `release`/`acq_rel`；`store` 不能用 `acquire`/`acq_rel`；RMW 两种都可用
- `relaxed` 仍保证某个原子变量自身的修改顺序一致，只是不约束其他内存的可见顺序
- 更完整的内存模型（happens-before、synchronizes-with、顺序一致性形式化、fence）放到 `并发/` 模块

## 5. `std::atomic_flag` 与自旋锁

`std::atomic_flag` 是标准保证无锁的原子布尔类型（C++11 初始化用 `ATOMIC_FLAG_INIT`）：

```cpp
#include <atomic>

std::atomic_flag flag = ATOMIC_FLAG_INIT;
bool was_set = flag.test_and_set(std::memory_order_acquire);  // 置 true 并返回旧值
flag.clear(std::memory_order_release);                         // 清零
```

最简单的自旋锁（spinlock）：

```cpp
class SpinLock {
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;

public:
    void lock() noexcept {
        while (flag_.test_and_set(std::memory_order_acquire)) {
            std::this_thread::yield();  // 可选
        }
    }
    void unlock() noexcept {
        flag_.clear(std::memory_order_release);
    }
};
```

- 自旋锁适合**临界区极短**且线程数不多于核数的场景；长时间自旋会浪费 CPU
- 阻塞/长时间临界区用 `std::mutex`；自旋锁不保证公平，可能有饥饿
- `lock_guard<SpinLock>` 也可以直接接管这种自定义锁（提供 `lock`/`unlock` 即可）

## 6. 常见坑

1. **`counter++` 不是原子的**（对普通变量是 UB；对 `atomic` 的 `++` 才是原子 RMW）
2. 多个 atomic 变量之间的复合操作不整体原子：如 `if (a.load() && b.load())` 不能保证同时成立，需要用 mutex 或设计成一个状态变量/CAS
3. 用 `std::atomic<T>` 保护的普通变量并不自动同步：必须配合正确的 memory_order（release/acquire 或默认 seq_cst）建立同步关系
4. `memory_order_relaxed` 不是“没同步也没关系”，原子性仍在，只是不提供跨线程顺序保证
5. `volatile` ≠ atomic
6. `is_lock_free()` 不保证一定无锁；`atomic_flag` 才被标准保证无锁
7. 多个线程频繁竞争同一个 atomic（同一 cache line）会性能下降；**false sharing** 留到 `内存/`/`并发/` 再细讲
8. ABA 问题：CAS 只比较值，不比较“历史”

## 7. 性能对比：锁 vs 原子操作 vs 内存序

见同目录 `benchmark.cpp`。编译运行（建议 `-O2`）：

```bash
g++ -std=c++14 -O2 -pthread -Wall -Wextra -g benchmark.cpp -o benchmark && ./benchmark
```

### 测试内容介绍

- **指标 `ns/op`**：总耗时（纳秒）/ 总操作数。单线程里是一次循环迭代的平均耗时；多线程里分母是所有线程的操作总数，衡量的是整体吞吐（ns/op 越小吞吐越高）。每项跑多轮取最小值
- **线程起跑隔离**：多线程测试用 `ready`/`go` 原子 barrier 让所有线程就绪后同时起跑，计时不包含线程创建开销
- **单线程无竞争（2,000,000 次）**：
  - `mutex+plain`：每次 `lock_guard` 加锁 + `++plain` + 解锁
  - `spinlock+plain`：每次 `atomic_flag` 自旋锁加锁 + `++plain` + 解锁
  - `atomic fetch_add` relaxed / seq_cst：每次一次原子自增
  - `CAS loop`：每次先 `load` 再循环 `compare_exchange_weak` 直到自增成功（含失败重试）
  - `atomic store` relaxed / release / seq_cst：每次一次原子写
  - `atomic load` relaxed / acquire / seq_cst：每次一次原子读（用编译器屏障防止 load 被提出循环）
- **多线程竞争（T=2、T=4，每线程 500,000 次）**：同一批线程分别用上面 7 种方式累加共享计数（含“线程本地累加 + 结尾一次 `fetch_add`”），观察竞争下的吞吐
- **多线程独立变量（T=4，每线程 500,000 次）**：每个线程只操作自己的 `alignas(64)` atomic（每变量独占一条 cache line，避免伪共享与跨核 cache line 迁移），分别测 store relaxed/release/seq_cst、load relaxed/acquire/seq_cst、fetch_add relaxed/acq_rel/seq_cst，反映多核并行时各内存序指令的吞吐代价
- **内存序汇编对照**：对 `store`/`load`/`fetch_add` 不同内存序在 `-O2` 下查看 x86-64 生成指令

### 性能收益点在哪

| 对比/做法 | 性能收益的来源 |
| --- | --- |
| 线程本地累加 + 末尾合并 vs 每次共享 atomic | 把每次操作都要抢的**同一 cache line**变成线程私有数据：没有 `lock` 前缀、没有缓存一致性协议来回失效（cache line bouncing）；本地变量还能放寄存器；最后只做线程数次原子加 |
| `atomic` RMW vs `mutex` | 单变量自增只需一条 `lock add`（硬件原子 RMW）；mutex 要走加锁/解锁两段路径、内存序和所有权管理，竞争时还涉及 futex 睡眠/唤醒与调度切换 |
| `fetch_add` vs CAS 循环 | `fetch_add` 一条硬件原子 RMW 完成，无重试；CAS 需要 `load` + `lock cmpxchg`，高竞争下 CAS 失败要重试，每次重试都产生额外的一致性流量和指令 |
| 自旋锁 vs mutex（短临界区） | 自旋避免系统调用和上下文切换，短临界区/线程数≤核数时收益明显；但竞争严重时所有线程在共享 cache line 上空转，cache line 反复失效、CPU 被浪费，反而更慢 |
| `release/acquire`、`relaxed` vs `seq_cst` store | x86-64 TSO 下 release store 就是 `mov`，seq_cst store 需要 `xchg`（隐含全屏障）代价更高；纯计数器不需要跨线程顺序，`relaxed` 只付原子性代价；ARM 弱内存模型下 acquire/release 也会体现为专门指令 |
| RMW 上 relaxed vs seq_cst 差距小 | x86 的 RMW 本身已有 `lock` 前缀，等价于全屏障，所以内存序换不来额外收益 |
| 分片计数器 / 对齐 | 把热点分担到不同 cache line（或每线程独立计数），避免伪共享和多核同时争抢同一 cache line |

### 最佳实践结论

1. **尽量不共享**：能用线程本地变量/分片计数，就不要每次操作都抢同一个共享变量；必须汇总时采用“线程本地累加 + 最后一次性 `fetch_add` 合并”，这是差距最大的一项（比每次抢 atomic 快几十倍）
2. **单变量简单更新用 `std::atomic` + 原子 RMW**：`fetch_add`/`fetch_sub`/`exchange` 优先；不要写成 `load()` 再 `store()` 的非原子复合操作
3. **CAS 只用于复合读改写逻辑**（需要根据旧值计算新值/多字段状态）：能用 `fetch_add` 就不要手写 CAS 循环；高竞争下 CAS 重试开销大，且要警惕 ABA 问题
4. **复杂操作/多变量用 mutex**：临界区尽量短，持锁期间不要做 IO、sleep、耗时计算；竞争激烈时 mutex 往往比自旋锁更快（会让出 CPU）
5. **自旋锁只适合临界区极短、线程数不超过核数**：高竞争时所有线程空转烧 CPU、争抢同一 cache line，反而比 mutex 慢
6. **内存序按需选择，正确性优先**：
   - 先用默认 `seq_cst` 保证正确
   - 纯统计计数器用 `relaxed` 即可
   - 发布数据/等待标志用 `release`（store）+ `acquire`（load）
   - 不要用 `volatile` 代替 atomic；不要用多个 atomic 拼出“整体原子”的复合操作
   - x86-64 是强内存模型，`acquire/release` 往往与 `relaxed` 指令相同、几乎免费，而 `seq_cst` 的 store 会变成 `xchg`（更贵）；ARM 等弱内存模型下 acquire/release 有真实开销——**代码要按标准语义保证正确，不能依赖 x86 免费**
7. **注意伪共享**：多个线程频繁写同一 cache line 上的不同 atomic/计数器也会互相拖慢，必要时分片或 `alignas(64)`（后续内存/并发章节展开）

### 一次实际运行输出

环境：4 核 x86-64，g++ 11.4，`-O2 -pthread`。每项取多轮最小值；微基准受频率/负载影响会波动，只看数量级和趋势。

```text
hardware_concurrency = 4

=== Single-thread (uncontended), ns/op (min of 5) ===
  mutex+plain                         6.74
  spinlock+plain                      6.84
  atomic fetch_add relaxed            5.02
  atomic fetch_add seq_cst            5.03
  CAS loop relaxed                    6.37
  atomic store relaxed                0.11
  atomic store release                0.11
  atomic store seq_cst                3.44
  atomic load relaxed                 0.20
  atomic load acquire                 0.20
  atomic load seq_cst                 0.20

=== Multi-thread contended T=2, 500000 ops/thread, ns/op (min of 5) ===
  mutex+plain                        23.16
  spinlock+plain                     30.65
  atomic fetch_add relaxed           11.53
  atomic fetch_add seq_cst           12.62
  CAS loop relaxed                   15.49
  CAS loop seq_cst                   12.60
  thread-local + fetch_add            0.31

=== Multi-thread contended T=4, 500000 ops/thread, ns/op (min of 5) ===
  mutex+plain                        39.25
  spinlock+plain                     60.68
  atomic fetch_add relaxed           22.94
  atomic fetch_add seq_cst           20.67
  CAS loop relaxed                   39.43
  CAS loop seq_cst                   42.62
  thread-local + fetch_add            0.17

=== Multi-thread independent vars T=4, 500000 ops/thread, ns/op (min of 5) ===
  store relaxed                       0.15
  store release                       0.22
  store seq_cst                       1.69
  load relaxed                        0.21
  load acquire                        0.37
  load seq_cst                        0.21
  fetch_add relaxed                   1.45
  fetch_add acq_rel                   1.42
  fetch_add seq_cst                   1.38
```

### 关于内存序的补充

本机 x86-64 汇编对照：

| 操作 | 汇编 | 说明 |
| --- | --- | --- |
| `store(relaxed)` / `store(release)` | `mov` | 相同指令 |
| `store(seq_cst)` | `xchg` | 隐含全屏障，明显更慢（~3~5 ns vs <1 ns） |
| `load(relaxed)` / `load(acquire)` | `mov` | 相同指令 |
| `fetch_add(relaxed/seq_cst)` | `lock add` | RMW 自带 lock，两者相同 |

- 多线程独立变量测试里每个变量 `alignas(64)` 独占 cache line，避免伪共享：`store(seq_cst)` 约 1.69ns，而 `store(relaxed/release)` 约 0.15~0.22ns，直接体现 `xchg` 全屏障代价；`load` 各顺序、`fetch_add` 各顺序在 x86 上几乎相同（都是 `mov`/`lock add`）
- 线程本地累加与 load 基准中加了编译器屏障，防止循环被优化成闭式求和/把 load 提出循环；线程创建时间通过 barrier 排除在计时外

## 8. 编译运行

```bash
g++ -std=c++14 -pthread -Wall -Wextra -g example.cpp -o example && ./example
g++ -std=c++14 -O2 -pthread -Wall -Wextra -g benchmark.cpp -o benchmark && ./benchmark
```

`example.cpp` 覆盖：`atomic<int>` 多线程 `fetch_add` 计数、`atomic<bool>` 停止标志、`exchange`、`compare_exchange_strong/weak` 失败更新 expected、CAS 循环计数、`atomic_flag` 自旋锁、`release/acquire` 发布数据、`is_lock_free()`。

## 9. 自测

1. `volatile int` 和 `std::atomic<int>` 有什么区别？为什么 volatile 不能做同步？
2. `std::atomic` 支持哪些类型？为什么不可拷贝？
3. `compare_exchange_weak` 和 `strong` 有什么区别？失败时 `expected` 发生了什么？
4. 什么情况下 `std::atomic` 仍然需要配合 mutex/CAS 才能保证正确性？
5. `memory_order_relaxed`、`acquire`、`release`、`seq_cst` 分别保证什么？
6. 用 `release`/`acquire` 写一个“生产者发布数据，消费者看到数据”的例子。
7. `std::atomic_flag` 和 `SpinLock` 怎么写？自旋锁适合什么场景？
8. 什么是 ABA 问题？
9. 为什么在 x86-64 上 `seq_cst` 的 store 比 `release` 慢，而 `fetch_add` 的 relaxed/seq_cst 几乎一样？到 ARM 上会有什么不同？
