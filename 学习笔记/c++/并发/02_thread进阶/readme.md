# 02 std::thread 进阶：线程池、任务队列、优雅退出

> 前置：`../../modern-C++/c++11_14/12_std_thread/readme.md`。
> 本篇偏**设计与模式**；完整手写实现见 [`../16_线程池/`](../16_线程池/readme.md)，任务队列实验见 [`../07_MPMC与任务队列/`](../07_MPMC与任务队列/readme.md)。

## 1. 线程生命周期管理

- `std::thread` 析构时若仍 `joinable()` → 调用 `std::terminate`。任何路径（包括异常）都必须 `join()` 或 `detach()`。
- 用 RAII 包装线程，避免异常路径漏 `join`：

```cpp
class ThreadGuard {
    std::thread t_;
public:
    explicit ThreadGuard(std::thread t) : t_(std::move(t)) {}
    ~ThreadGuard() { if (t_.joinable()) t_.join(); }
    ThreadGuard(const ThreadGuard&) = delete;
    ThreadGuard& operator=(const ThreadGuard&) = delete;
};
```

- `detach()` 出去的线程生命周期不受控：可能访问已析构的局部变量/静态对象，退出时也无法等待。业务代码优先 `join`，`detach` 只用于真正的后台常驻任务且不碰栈上资源。
- C++20 的 `std::jthread` 自动 join + `stop_token` 协作取消（后置，见 [`../04_C++17_20并发后置/`](../04_C++17_20并发后置/readme.md)）。

## 2. 参数传递与悬空引用

- `std::thread` 构造时把参数 **decay-copy** 到内部存储，再传给线程函数；要改外部变量用 `std::ref`。
- 危险点：传指针/引用指向的临时对象在主线程已销毁。

```cpp
void worker(const std::string& s);
std::thread t(worker, std::string("temp"));  // OK：内部存了副本，绑定到 const&
std::thread t2(worker, "literal");           // OK：先转成 std::string 再传
```

- 线程函数按值接收并 `std::move` 进内部对象，move-only 参数可以直接传（不能 `std::ref` 后又在别处用）。
- 成员函数指针 + 对象指针：对象必须活得比线程久。

## 3. 线程内异常

- 线程函数抛出的未捕获异常 → `std::terminate`（整个进程退出）。
- 推荐模式：worker 最外层 `try/catch`，把异常存到 `std::exception_ptr` 或通过 `promise::set_exception` 传回调用方。

```cpp
std::exception_ptr eptr;
std::thread t([&] {
    try { work(); }
    catch (...) { eptr = std::current_exception(); }
});
t.join();
if (eptr) std::rethrow_exception(eptr);
```

## 4. 线程数量与硬件并发

- `std::thread::hardware_concurrency()`：逻辑核数，可能返回 0（需兜底）。
- CPU 密集型：线程数 ≈ 物理/逻辑核数（避免超订，见 [`../10_临界区与锁粒度/`](../10_临界区与锁粒度/readme.md)）。
- IO/阻塞型：可以多于核数，但每线程栈开销（默认 ~8MB 虚拟地址，实际按需提交）与上下文切换成本要计入。
- `std::this_thread::yield()`：提示调度器让出时间片（适合自旋退让，但不要依赖它精确调度）。

## 5. 线程池设计要素

```text
submit(task) ──> [ 任务队列 ] ──> worker 线程 × N
                 mutex + cv          循环: wait 有任务/停止 → pop → 执行
                 （有界/无界）         异常捕获、退出时排空或丢弃
```

要点：

1. **任务表示**
   - `std::function<void()>`：简单，但要求可拷贝，且小任务可能堆分配。
   - `packaged_task` 包装（要 `shared_ptr`）以获得 `future` 返回值。
   - 自定义任务类型（函数指针 + 内联存储 / 虚基类）可减少分配，属于工程优化。
2. **任务队列**
   - `mutex + condition_variable` 最常用；`notify_one` 还是 `notify_all`、批量取任务见 [`../15_批量合并与batched_notify/`](../15_批量合并与batched_notify/readme.md)。
   - 有界队列要处理队满：阻塞提交、抛异常、或丢弃并返回 false。
3. **关闭语义（优雅退出）**
   - 两种：**排空队列后退出**（已提交任务都执行完）vs **立即退出**（丢弃剩余任务）。
   - 标志位（`bool stop_` 或 `std::atomic<bool>`）必须在锁内检查/设置，配合 `cv.notify_all()`；worker 的等待谓词写 `stop_ || !queue.empty()`。
   - `shutdown()` 停止接收新任务 + 唤醒所有 worker；析构里 `shutdown() + join`。
   - 不要在 worker 线程中等待线程池析构/join 自身 → 死锁。
4. **异常安全**
   - worker 捕获每个任务的异常并记录（或交给 `future`），线程不能因单个任务死掉。
5. **动态调整（可选）**
   - 扩容：队列长度超过水位或提交时无空闲 worker 再增线程（注意线程创建本身开销）。
   - 缩容：空闲超时退出，保留最小线程数。
6. **不要在 worker 里阻塞等待同一池里的子任务**
   - 池满时所有 worker 都在等 `future.get()` → 死锁。需要嵌套并发时单独开池或使用工作窃取/协作式等待。

## 6. 与 `std::async` 的对比

| | `std::thread` / 自写线程池 | `std::async` |
| --- | --- | --- |
| 线程复用 | 是 | 否（每次调用可能新线程） |
| 任务排队/限流 | 可控 | 无 |
| 返回值/异常 | 自己用 `packaged_task`/`promise` | 直接 `future` |
| 析构阻塞陷阱 | 无 | 有（async 的 future） |
| 适合 | 长期服务、大量任务 | 临时少量异步任务 |

## 7. 示例规划（待补 `example.cpp`）

- ThreadGuard 异常路径自动 join。
- 未捕获异常导致 terminate（单独可执行/子进程演示）。
- 抛异常通过 `exception_ptr` 传回主线程。
- 线程池骨架：提交任务、拿 future、优雅关闭并排空。

## 8. 自测

1. `std::thread` 析构时仍 `joinable()` 会发生什么？RAII 线程守卫怎么写？
2. `std::thread t(f, std::ref(x))` 和 `std::thread t(f, x)` 有什么区别？什么时候 `std::ref` 会导致悬空？
3. 线程内未捕获异常怎么处理？`exception_ptr` 怎么用？
4. 线程池的“优雅退出”需要哪些状态和谓词？为什么 stop 标志要在锁内检查？
5. 为什么在 worker 里 `future.get()` 等待同一线程池的子任务可能死锁？
6. `notify_one` 和 `notify_all` 在线程池关闭时分别应怎么用？
