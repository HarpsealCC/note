# 并发

> 本模块用于后续展开并发专题：标准库并发原语进阶、并发数据结构、经典场景性能实验、后端常用并发组件。
> C++11/14 基础原语已在 `../modern-C++/` 完成：`12_std_thread`、`13_std_mutex`（含 `condition_variable`、读写锁）、`14_std_atomic`（含内存序入门与 benchmark）、`18_std_future`。

## 当前状态

- 每个主题一个子目录，内含 `readme.md`（讲解/要点/坑点/实验设计/自测）。
- 路线图讲解已全部展开（2026-12-28）；**示例代码与 benchmark 尚未编写**，后续按主题逐个补 `example.cpp` / `benchmark.cpp` 并更新下方标记。
- 图例：`[讲解]` = readme 已完成；`[示例待补]` = example/benchmark 待写。

## 目录

### 1. 标准库并发原语进阶

- [x] [`01_future_promise_async进阶`](01_future_promise_async进阶/readme.md) — `std::future` / `std::promise` / `std::async` 进阶（返回值、异常跨线程、`future` 析构阻塞陷阱、线程池 submit 拿返回值）`[示例已完成: example.cpp / data_race_tsan.cpp]`
- [x] [`02_thread进阶`](02_thread进阶/readme.md) — `std::thread` 进阶：生命周期/参数/异常、线程池设计要素、任务队列、优雅退出 `[示例待补]`
- [x] [`03_内存模型深入`](03_内存模型深入/readme.md) — happens-before / synchronizes-with、`relaxed` / `acquire` / `release` / `acq_rel` / `seq_cst`、fence、litmus 测试与正确性证明 `[示例已完成: example.cpp / data_race_tsan.cpp]`
- [x] [`04_C++17_20并发后置`](04_C++17_20并发后置/readme.md) — C++17/20 后置：`shared_mutex`、`jthread` / `stop_token`、`atomic<shared_ptr>`、协程（仅要点，第二阶段展开）

### 2. 经典并发场景 / 性能实验（待补 benchmark）

- [x] [`05_伪共享`](05_伪共享/readme.md) — 相邻 atomic vs `alignas(64)` 独立 cache line `[benchmark 已完成: benchmark.cpp]`
- [x] [`06_SPSC环形队列`](06_SPSC环形队列/readme.md) — 无锁（head/tail + release/acquire，批量 push/pop）vs `mutex` + `condition_variable` 队列 `[benchmark 待补]`
- [x] [`07_MPMC与任务队列`](07_MPMC与任务队列/readme.md) — `mutex` + `condition_variable`（`notify_one` vs `notify_all`）vs CAS 无锁队列 vs 自旋等待 `[benchmark 待补]`
- [x] [`08_配置热更新`](08_配置热更新/readme.md) — 读多写少共享配置热更新：`shared_timed_mutex` vs `mutex` vs `atomic<shared_ptr>`（/ `std::atomic_load/store`）`[benchmark 待补]`
- [x] [`09_shared_ptr引用计数竞争`](09_shared_ptr引用计数竞争/readme.md) — 多线程拷贝/销毁同一 `shared_ptr` vs 本地持有 vs `unique_ptr` `[benchmark 待补]`
- [x] [`10_临界区与锁粒度`](10_临界区与锁粒度/readme.md) — 短/长临界区、mutex vs 自旋锁、线程数 ≤ 核数 vs 超订、分段锁 `[benchmark 待补]`
- [x] [`11_等待与唤醒延迟`](11_等待与唤醒延迟/readme.md) — `condition_variable` wait/notify vs 自旋等待（延迟 vs CPU 占用）`[benchmark 待补]`
- [x] [`12_延迟分布`](12_延迟分布/readme.md) — p50 / p99 / p999 / max，而非只看平均 ns/op `[benchmark 待补]`
- [x] [`13_CAS竞争与ABA`](13_CAS竞争与ABA/readme.md) — 无锁栈/队列 CAS 重试、ABA、内存回收思路 `[benchmark 待补]`
- [x] [`14_一次性初始化竞争`](14_一次性初始化竞争/readme.md) — `call_once` / 局部静态变量（magic static）高并发首次初始化 `[benchmark 待补]`
- [x] [`15_批量合并与batched_notify`](15_批量合并与batched_notify/readme.md) — 每次 notify/fetch_add vs 攒批处理 `[benchmark 待补]`

### 3. 工程组件（后续手写实现）

- [x] [`16_线程池`](16_线程池/readme.md) — 任务队列、动态调度、异常安全、退出 `[实现待补]`
- [x] [`17_定时器与时间轮`](17_定时器与时间轮/readme.md) — 最小堆定时器、时间轮、timerfd 集成 `[实现待补]`
- [x] [`18_有界阻塞队列与无锁环形队列`](18_有界阻塞队列与无锁环形队列/readme.md) — 工程封装与接口语义 `[实现待补]`
- [x] [`19_无锁数据结构与内存回收`](19_无锁数据结构与内存回收/readme.md) — hazard pointer / EBR / RCU、无锁队列与栈 `[实现待补]`
- [x] [`20_事件循环与网络服务器`](20_事件循环与网络服务器/readme.md) — 与 `../网络编程/` 联动（one loop per thread + 线程池 + 定时器）`[实现待补]`

### 4. 测量方法要点

- [x] [`21_测量方法要点`](21_测量方法要点/readme.md) — 吞吐 + 延迟分位数、超订线程、payload、伪共享、缓存/优化/起跑 barrier、perf/TSan 工具

> 顶层要点回顾：
> - 同时看吞吐（ops/s / ns/op）和延迟分位数（p50/p99/p999），不只看平均
> - 明确是否超订线程（4 核跑 4 线程 vs 8 线程）
> - 用带 payload 的消息传递而不只是纯计数
> - 注意伪共享、cache line 迁移、编译优化与编译器屏障、线程起跑 barrier
