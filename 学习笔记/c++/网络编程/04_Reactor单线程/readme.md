# 04 单线程 Reactor

> 状态：⏳ 待展开（示例 `reactor_echo.cpp` 待补）  
> 目标：把 02/03 的裸 epoll 代码整理成 Reactor 模式的事件循环组件，加入定时器与跨线程唤醒，为 05 章多线程 Reactor 打基础。

## 学习目标

- 理解 Reactor 模式：`EventLoop` 统一等待事件、分发回调
- 实现核心类：`EventLoop`、`Channel`、`Poller`（epoll 封装）、`TimerQueue`
- 理解回调的注册/注销时机与对象生命周期问题
- 掌握 `eventfd` 唤醒事件循环、`timerfd` 或最小堆实现定时器

## 内容大纲

- [ ] Reactor 模型：
  ```text
  EventLoop
    while (!quit):
      active_channels = poller.poll(timeout)   # epoll_wait
      for ch in active_channels:
        ch.handle_event()                      # 执行 read/write/error 回调
      do_pending_functors()                    # 执行投递进来的任务
  ```
- [ ] `Channel`：封装 fd + 感兴趣的事件 + 回调（`read_callback` / `write_callback` / `error_callback` / `close_callback`）
  - `enable_reading()` / `disable_reading()` / `disable_all()` 实际调用 `epoll_ctl(MOD)`
  - 只负责事件注册与分发，不拥有 fd
- [ ] `Poller`：封装 `epoll_create1` / `epoll_ctl` / `epoll_wait`，维护 `fd -> Channel*` 映射（`std::unordered_map` 或 `epoll_data.ptr`）
- [ ] 定时器：
  - `timerfd_create` + 注册进 epoll（最简洁，精度由内核保证）
  - 或 muduo 风格 `TimerQueue`：最小堆 `std::priority_queue` + 首个到期时间作为 `epoll_wait` timeout
  - 对比：定时器数量大时最小堆更省 fd
- [ ] 跨线程唤醒：`eventfd` 注册到 epoll，`loop->run_in_loop(fn)` / `loop->queue_in_loop(fn)`
  - 在 loop 线程内直接执行；其他线程把任务放进队列并 `write(eventfd)` 唤醒
  - `do_pending_functors` 用 `swap` 取出任务队列再执行，避免执行中持锁/重入
- [ ] 生命周期：
  - 对象在回调里自我销毁（如关闭连接）时不能用栈上裸指针回调，muduo 在 05 章用 `shared_ptr` + `weak_ptr` 处理；单线程版至少要知道"回调执行期间对象可能被删"
- [ ] 示例：`reactor_echo.cpp`
  - 单线程 Reactor + 长度前缀 echo（复用 03 章的 Buffer/分帧逻辑）
  - 加一个 `EventLoop::run_after(delay, fn)` 定时任务示例（如定时打印连接数）
  - 用 `strace -e trace=epoll_wait,epoll_ctl,eventfd2,timerfd_create` 观察事件循环

## 常见坑点（待补）

- `epoll_wait` 超时时间算错导致定时器延迟或 busy loop
- 在回调里 `delete` 自己后又访问成员（use-after-free）
- `queue_in_loop` 队列非线程安全，必须加锁
- `eventfd` 未设非阻塞/未读空，导致重复唤醒或阻塞
- 文件描述符关闭前未从 Channel 注销

## 自测题（待填）

1. Reactor 模式的核心组成部分有哪些？各自职责是什么？
2. `enable_reading` 的本质是什么系统调用？
3. 为什么需要 `eventfd` 唤醒事件循环？`run_in_loop` 和 `queue_in_loop` 有什么区别？
4. `timerfd` 和最小堆两种定时器方案的优缺点？

## 参考

- 陈硕《Linux 多线程服务器编程》第 5 章（EventLoop / Channel / Poller / TimerQueue）；muduo 源码
- `man 2 eventfd`、`man 2 timerfd_create`
