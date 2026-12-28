# 16 线程池（手写实现）

> 类型：工程组件（后续手写实现）。
> 设计思路见 [`../02_thread进阶/`](../02_thread进阶/readme.md)；队列选型与唤醒策略见 [`../07_MPMC与任务队列/`](../07_MPMC与任务队列/readme.md) 与 [`../15_批量合并与batched_notify/`](../15_批量合并与batched_notify/readme.md)。

## 1. 目标与验收

- 固定/可配线程数；`submit` 返回 `std::future`；支持异常传播；支持优雅关闭（排空已提交任务）与立即停止（可选）；析构安全 join。
- 用 TSan 跑通并发正确性；写压测报告（吞吐/延迟、任务耗时 vs 空任务）。
- 先做 C++11/14 版本（`std::function`、无 `jthread`），后续可用 `stop_token`/`jthread` 改造对比。

## 2. 结构

```text
ThreadPool
├── workers_: std::vector<std::thread>
├── queue_:   TaskQueue（mutex + condition_variable；有界/无界）
├── stop_/shutdown 状态
└── submit(F&& f) -> std::future<R>
        └─ make_shared<packaged_task<R()>> → push → notify
```

### 2.1 任务封装

- 最简：`std::function<void()>`（C++11/14 要求可拷贝，无法直接装 move-only 的 `packaged_task`/lambda）。
- 返回 future：`auto task = std::make_shared<std::packaged_task<R()>>(std::forward<F>(f)); auto fut = task->get_future();` 入队 `[task]{ (*task)(); }`。
- 进阶（性能）：自定义任务接口（虚基类 + 小对象内联 / 函数指针 + buffer），减少每次 `std::function` 堆分配；引入 placement new / `std::aligned_storage` 管理生命周期。
- 异常：`packaged_task` 自动把任务异常存入 future；若用自定义任务/`std::function`，worker 里必须 `try/catch` 防止终止进程。

### 2.2 工作线程循环

```cpp
void worker_loop() {
    for (;;) {
        Task t;
        {
            std::unique_lock<std::mutex> lk(m_);
            cv_.wait(lk, [&] { return stop_ || !q_.empty(); });
            if (stop_ && q_.empty()) return;      // 排空模式
            t = std::move(q_.front());
            q_.pop_front();
        }
        run_task(t);   // 锁外执行；try/catch 保护
    }
}
```

- `stop_` 是普通 `bool` 即可（在锁内读写）；或 `std::atomic<bool>` 但等待谓词仍要在锁内检查避免丢唤醒。

### 2.3 关闭语义

| 模式 | 行为 |
| --- | --- |
| 优雅关闭（排空） | 停止接受新任务，worker 执行完队列剩余任务后退出 |
| 立即关闭 | 置 stop 并清空队列（未执行任务对应 future 得到 `broken_promise` 或自定义错误） |

```cpp
void shutdown() {
    { std::lock_guard<std::mutex> lk(m_); stop_ = true; }
    cv_.notify_all();          // 全部唤醒，各自判断队列/stop
}
~ThreadPool() {
    shutdown();
    for (auto& t : workers_) if (t.joinable()) t.join();
}
```

- 关闭后 `submit` 应返回错误/抛异常/拒绝（明确语义并测试）。
- **不能在 worker 任务里调用线程池析构或 join 自己所在线程** → 死锁/`std::system_error`。
- 若有界队列 + 提交者在等待 `not_full_`：shutdown 时也要唤醒等待不落的空间（`notify_all` 并处理 stop）。

### 2.4 动态调度（可选加分）

- 扩容：提交时若队列长度超过阈值且活跃线程不足上限 → 创建新 worker。
- 缩容：worker 空闲等待超时（`cv.wait_for`）且总线程数 > 最小数 → 退出；注意与 stop 的交互和计数同步。
- 工作窃取：更复杂的调度（每 worker 本地队列 + 窃取）；了解即可，先用单队列。

### 2.5 有界队列与背压

- `max_queue_size_`；满时 `not_full_.wait` 或 `submit` 返回 false/抛 `std::runtime_error`。
- 背压策略与延迟指标要配套（排队延迟）。

## 3. 正确性与性能测试清单

- 功能：提交普通函数/lambda/成员函数、参数传递、返回值 future、`get()` 拿到正确结果。
- 异常：任务抛异常不会影响其他任务和 worker，调用方 `get()` 重抛。
- 关闭：提交一批任务后立即析构 → 排空模式全部执行、不丢任务；关闭后 submit 被拒绝。
- 并发：多线程同时 submit，结果总数/和正确；TSan 跑一遍（`g++ -std=c++14 -fsanitize=thread -g -O1 -pthread`）。
- 压测：空任务吞吐（ops/s、ns/op）vs 固定计算任务；线程数 1/2/4/8；有界/无界、notify 策略对比；延迟分位数。
- 内存：任务完成释放；Valgrind/ASan 检查无泄漏（`-fsanitize=address`）。

## 4. 常见坑

1. worker 内提交子任务并 `future.get()` 等待 → 池耗尽时死锁（嵌套池/协作式等待/单独线程）。
2. `std::function` 无法存储 move-only lambda（C++11/14 限制）→ `shared_ptr` 包装（有开销）或自定义任务类型。
3. 析构时队列未排空/未 join → 丢任务或 `std::terminate`。
4. 持锁时 `notify` 或被唤醒线程立即抢锁导致“hurry up and wait”（可实验对比）。
5. 任务抛异常未捕获，`std::function<void()>` 路径直接 terminate。
6. 线程数配置为 `hardware_concurrency()` 返回 0 时未兜底。
7. 无界队列快速提交导致内存暴涨；有界队列阻塞提交时忽略 shutdown 唤醒。
8. 计时 benchmark 中任务被编译器优化掉（空任务循环可能被消除，需副作用）。

## 5. 自测

1. 线程池 `submit` 为什么要用 `packaged_task` + `shared_ptr`？`std::function` 有什么限制？
2. 写出优雅关闭的 worker 谓词与 `shutdown()`；为什么 `notify_all`？
3. 关闭后池中剩余任务怎么处理？`future` 会怎样？
4. 为什么 worker 不能在任务里等同一线程池的子任务结果？怎么解决？
5. 有界队列提交者阻塞时如何响应 shutdown？
6. 怎么用 TSan/ASan 验证线程池正确性？压测要记录哪些指标？
7. 动态扩容/缩容需要哪些状态变量，如何避免竞争？
