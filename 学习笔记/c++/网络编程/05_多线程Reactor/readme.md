# 05 多线程 Reactor

> 状态：⏳ 待展开（示例 `multi_reactor.cpp` 待补）  
> 目标：实现 muduo 风格的 "one loop per thread" 主从 Reactor，利用多核处理连接；与 `../并发/` 的线程池章节联动。

## 学习目标

- 理解主从 Reactor（master-worker）架构与事件循环线程组织方式
- 掌握新连接在 sub Reactor 之间的分配（round-robin）
- 学会跨线程安全地投递任务、管理连接对象生命周期
- 区分"网络 I/O 线程"和"业务计算线程池"的职责

## 内容大纲

- [ ] 架构：
  ```text
  main thread        主 Reactor：只负责 accept 新连接（listen_fd 所在 loop）
      │  round-robin 分发
      ├── EventLoopThread 1 -> sub Reactor：多个已建立连接（conn_fd）
      ├── EventLoopThread 2 -> sub Reactor
      └── ...
  业务线程池（../并发/）：处理耗时逻辑 / 计算任务，不阻塞 IO loop
  ```
- [ ] `EventLoopThread`：线程内创建 EventLoop 并 `loop()`，主线程通过 promise/条件变量拿到 loop 指针
- [ ] `EventLoopThreadPool`：启动 N 个子线程，每个线程一个 EventLoop；`next_loop()` 轮询分配
- [ ] Acceptor 收到新连接后，在 sub loop 中创建 `TcpConnection`（通过 `queue_in_loop`）
- [ ] 跨线程回调与生命周期：
  - 连接对象由 `std::shared_ptr<TcpConnection>` 管理（对应 `../并发/` 的 shared_ptr 专题）
  - 回调捕获 `weak_ptr` 防止对象已析构后仍被调用（参见 `../学习计划.md` 附录 A）
  - 连接关闭：`close` 回调中 `queue_in_loop` 回所属 loop 执行 `remove_connection`，避免在自身的回调里删自己（配合 `std::shared_ptr` 延迟释放）
- [ ] 与线程池的关系：Reactor 线程只做非阻塞 IO + 轻量回调；重计算交给线程池，结果通过 `queue_in_loop` 回到 IO 线程再发送
- [ ] 示例：`multi_reactor.cpp`
  - 1 个主 Reactor 线程 + N 个（默认 CPU 核数）sub Reactor 线程
  - echo 服务，用 `wrk` 或自己写的小压测客户端验证多核扩展性
  - 对比实验：单线程 Reactor vs 多线程 Reactor 的吞吐/p99 延迟（用 `taskset`/`perf`）
- [ ] 改造点检查：哪些代码从单线程版变成需要线程安全？（连接列表、日志、任务队列）

## 常见坑点（待补）

- 在 main 线程直接操作 sub loop 的 Channel/连接对象 → 数据竞争
- 跨线程使用 `std::shared_ptr` 拷贝/销毁的引用计数竞争（可用 `std::atomic_load/store` 或明确锁保护）
- 回调里捕获裸 `this` → 连接已释放后 use-after-free
- IO 线程里做耗时操作（磁盘/大计算）拖慢整个 loop
- `queue_in_loop` 内任务重入导致死锁或顺序错乱

## 自测题（待填）

1. 为什么 listen_fd（Acceptor）放在主 Reactor，而 conn_fd 放在 sub Reactor？
2. 跨线程如何把任务投递到指定 EventLoop 执行？`queue_in_loop` 内部需要哪些同步措施？
3. 连接关闭时为什么建议 `queue_in_loop` 后再执行清理，而不是直接在回调里 `reset`？
4. 网络 I/O 和业务线程池的边界怎么划分？为什么不能在 IO loop 里跑重计算？

## 参考

- 陈硕《Linux 多线程服务器编程》第 6、9 章；muduo `TcpServer` / `TcpConnection` / `EventLoopThreadPool` 源码
- `../学习计划.md` 附录 A（`weak_ptr` 做观察者、RAII fd、跨线程配置更新）
