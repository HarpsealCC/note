# 04 C++17 / C++20 并发（后置）

> 按学习计划，第一阶段先掌握 C++11/14；本目录**只列要点与选型**，等进入第二阶段再展开讲解与示例。
> 现在遇到时知道“有这个东西、大概解决什么问题”即可。

## 1. `std::shared_mutex`（C++17）

- C++14 已有 `std::shared_timed_mutex`（`../../modern-C++/c++11_14/13_std_mutex/readme.md`）。
- `std::shared_mutex` 去掉了超时接口，轻量一些；配合 `std::shared_lock`（读锁）与 `std::unique_lock`（写锁）。
- 读写锁并不天然更快：读锁内部也要原子更新读者计数，读并发高时反而可能争用同一 cache line；写者可能饥饿。实验见 [`../08_配置热更新/`](../08_配置热更新/readme.md)。

## 2. `std::jthread` / `std::stop_token`（C++20）

- `std::jthread`：析构时自动 `join()`；构造时可传入 `stop_token`，线程函数按约定接收 `std::stop_token` 作为首参。
- 协作式取消三件套：
  - `std::stop_source`：发起停止请求（`request_stop()`）。
  - `std::stop_token`：线程内查询 `stop_requested()`、注册 `stop_callback`。
  - `std::stop_callback`：停止请求到来时触发回调（可用来唤醒阻塞的 condition_variable 等待）。
- 典型用法：`jthread` + `condition_variable_any` + `stop_callback` 唤醒等待，替代手写 `atomic<bool> stop_` 标志。
- 编译器支持需确认（g++ 11.4 可用，需 `-std=c++20`）。

## 3. `std::atomic<std::shared_ptr<T>>`（C++20）与 `atomic_load/store`（C++11）

- C++11 提供自由函数重载 `std::atomic_load(&sp)` / `std::atomic_store(&sp, new_sp)`，可以对 `shared_ptr` 做原子读写。
- 限制：不是特化，底层实现常使用内部锁/全局表（libstdc++ 早期实现用锁），不保证无锁，性能一般。
- C++20 的 `std::atomic<std::shared_ptr<T>>` 是正式偏特化，语义相同（支持 `load/store/exchange/compare_exchange`），实现通常仍不是真正无锁。
- 用途：读多写少的共享配置热更新（读侧无数据竞争地拿到一份 `shared_ptr` 快照，旧对象在最后一个读者释放后自动销毁）。见 [`../08_配置热更新/`](../08_配置热更新/readme.md)。

## 4. 协程（C++20）

- **无栈协程**：`co_await` / `co_yield` / `co_return` + `promise_type`，编译器生成状态机，挂起点不保存完整调用栈。
- 与并发：协程本身不提供并行，只是写异步代码更顺；需要搭配调度器/执行器（事件循环、线程池）或第三方库（asio 的 awaitable 等）。
- 与有栈协程（如 libco/云风 coroutine）对比：无栈切换开销小、内存可控，但只能在协程函数内部挂起、调试/栈回溯较难。
- 当前阶段了解即可，不作为求职主攻。

## 5. 其他顺手了解（C++20 同步 / 原子扩展）

- `std::atomic<T>::wait/notify_one/notify_all`：原子值上的等待/唤醒，替代简单的 `atomic<bool>` 自旋或 cv 模式。
- `std::latch` / `std::barrier` / `std::counting_semaphore`：一次性倒计时、循环屏障、计数信号量；测试中可用 `barrier` 做线程统一起跑。
- `std::atomic_ref<T>`：对普通对象做原子操作（要求对齐足够）。
- `std::ssize` 等无关并发的不列。

## 6. 待办

- [ ] 进入第二阶段后补：jthread/stop_token 示例、atomic<shared_ptr> 热更新对比实验、协程最小示例。
- [ ] 编译验证 g++ 11.4 `-std=c++20` 下各特性可用性。

## 7. 自测

1. `shared_mutex` 和 `shared_timed_mutex` 有什么区别？什么时候选哪个？
2. `jthread` 相比 `thread` 多了哪些行为？`stop_token` 是“强制杀死线程”吗？
3. `std::atomic_load(shared_ptr*)` 为什么通常不是无锁的？C++20 的 `std::atomic<std::shared_ptr<T>>` 改善了什么？
4. 无栈协程和线程的区别？协程能提升 CPU 并行度吗？
5. `latch`、`barrier`、`semaphore` 分别适合什么场景？
