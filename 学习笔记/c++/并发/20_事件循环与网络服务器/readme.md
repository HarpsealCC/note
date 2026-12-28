# 20 事件循环与网络服务器结合

> 类型：工程组件（后续手写实现，与 `../../网络编程/` 联动）。
> 关联：[`../16_线程池/`](../16_线程池/readme.md)、[`../17_定时器与时间轮/`](../17_定时器与时间轮/readme.md)、[`../18_有界阻塞队列与无锁环形队列/`](../18_有界阻塞队列与无锁环形队列/readme.md)。

## 1. 目标模型（one loop per thread，muduo 风格）

```text
main loop (accept)
   ├── 分发新连接到 sub loop（round-robin / 最少连接）
sub loop 1 (epoll + timerfd)   sub loop 2 (epoll + timerfd)   ...
   └── 每个连接固定归属一个 loop；连接读写、超时、状态全在该 loop 线程处理
thread pool（可选）
   └── 阻塞/计算密集任务（数据库查询、编码、重计算）交给 worker，完成后投递回 loop 线程
```

- 核心原则：**一个连接/缓冲区只属于一个事件循环线程**，避免多线程同时操作 same fd / 同一连接状态 → 大幅简化并发正确性。
- 跨线程操作通过 `runInLoop(fn)` / `queueInLoop(fn)` 投递给目标 loop；若已在目标线程可直接执行。
- 线程数：通常 loop 线程数 = 核数（或按连接量/负载调整）；线程池用于阻塞任务，避免卡住事件循环。

## 2. 关键组件与并发衔接

### 2.1 事件循环（Reactor）

- `epoll_wait` 等待事件；处理读/写/错误；非阻塞 fd + 边缘/水平触发选择（ET 需要一次读到 `EAGAIN`）。
- 统一处理三类事件源：**IO fd**、**定时器（timerfd）**、**跨线程唤醒（eventfd / socketpair）**。
- 唤醒机制：跨线程 `queueInLoop` 入队后写 `eventfd`，`epoll_wait` 立即返回处理队列（否则通知到达时 loop 可能正在睡眠）。

### 2.2 与队列/线程池结合

- **跨线程任务队列**：队列可用 mutex + cv 或 SPSC（每个 worker→loop 一对 SPSC？更常见：loop 有自己的任务队列 + eventfd 唤醒，生产者加锁入队）。每个 loop 只由自己的线程消费任务队列，可视为单消费者（MPSC 场景）。
- **提交阻塞任务到线程池**：`loop->runInLoop` 里不要阻塞；重活 `pool.submit(...)`，完成后 `loop->queueInLoop` 回到连接所属 loop 更新状态/发送响应（注意连接可能已关闭：用 `weak_ptr`/连接 id 校验，见学习计划 weak_ptr 安全回调）。
- **定时器**：连接超时交给 loop 的定时器（timerfd + 最小堆/时间轮，见 17），不另起线程。

### 2.3 生命周期与关闭

- 连接对象由 `shared_ptr` 管理，事件回调用 `weak_ptr` 或 loop 线程内保证；跨线程回调需校验连接是否还存活。
- 优雅退出：停止 accept → 处理完 pending 任务/定时器 → 关闭连接 → 停止 loop 线程（`wakeup` 让 `epoll_wait` 返回）→ join 线程池。
- 不要在线程内 join 自己/销毁自身所属 loop；析构流程要避免回调中销毁正在处理的对象（`defer` 到循环下一轮，muduo 的 `EventLoop::runInLoop`/析构排队思路）。

## 3. 手写 mini server 路线图（与学习计划 M5 对应）

1. **echo server 单 loop**：socket、bind/listen、epoll、非阻塞 accept、读写缓冲区。
2. **多 loop + 分发**：main loop accept，交给 sub loop（round-robin）；连接归属固定 loop。
3. **定时器**：空闲超时踢连接、定时任务（timerfd 集成 epoll）。
4. **线程池**：耗时逻辑异步化 + 回到 loop 发响应；跨线程 `queueInLoop` + eventfd 唤醒。
5. **HTTP 精简版**：解析请求行/头、路由、keep-alive、超时；缓冲区复用/零拷贝优化。
6. **优雅退出与压测**：`shutdown` 语义；压测工具（wrk 或自写客户端）测 QPS/延迟分位数；perf 分析热点。

## 4. 性能与并发要点

- 每连接每 loop 绑定，减少锁与 cache line 迁移（对比全局锁/全局队列）。
- 减少拷贝：`readv`/`writev`、发送缓冲区、Buffer 复用；避免在 loop 线程动态分配大块内存（内存池）。
- `epoll` 边缘触发 vs 水平触发：ET 减少事件通知次数但需要完整循环读写；LT 更简单。
- 超订与 CPU 亲和：loop 线程绑核可选；阻塞任务线程池大小单独配。
- 注意 `epoll_wait` 的 timeout 与定时器最小到期时间对齐，避免忙轮询或无谓延迟。
- 压测指标：QPS、延迟 p50/p99/p999、连接数、CPU 利用率、`perf stat` 上下文切换/缓存 miss；观察 CPU 核间均衡（是否某个 loop 过载）。

## 5. 常见坑

1. 跨线程直接操作连接/socket/缓冲区（无锁同步）→ data race/乱序发送。
2. 在 loop 线程执行阻塞操作（同步磁盘/DB/大计算）→ 整个 loop 卡住。
3. 唤醒机制缺失：跨线程入队后没写 eventfd，loop 正在 `epoll_wait` 睡眠直到超时。
4. 回调里销毁连接对象导致正在执行的成员函数访问已释放内存（回调内 `shared_ptr` 自保或延迟销毁）。
5. 信号处理（SIGPIPE 忽略、优雅退出信号）在循环线程里用不安全的同步操作。
6. fd 泄漏：关闭连接未 `close`/未从 epoll 移除；错误路径遗漏。
7. 定时器回调持有连接裸指针，连接先关闭 → use-after-free。
8. 线程池任务完成后回到已关闭的连接 loop/对象。

## 6. 待补示例/链接

- [ ] `../网络编程/` 模块建立后补齐：epoll echo、多 loop、timerfd、eventfd 跨线程唤醒最小示例。
- [ ] 对应压测报告与 per 模块性能对比（单 loop vs 多 loop、是否线程池）。

## 7. 自测

1. 为什么“一个连接固定一个 loop 线程”能简化并发设计？
2. 跨线程向 loop 提交任务需要哪些机制？为什么要有 eventfd/wakeup？
3. 事件循环里为什么不能阻塞？长任务怎么处理、结果怎么回到 loop？
4. 连接对象跨线程回调的生命周期风险如何避免？
5. 定时器如何与 epoll 集成而不单独开定时线程？
6. 优雅退出一个多 loop 服务器的步骤？
7. 压测 mini server 时应观察哪些指标定位瓶颈？
