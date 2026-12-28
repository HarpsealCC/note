# 01 std::future / promise / async 进阶

> 前置：`../../modern-C++/c++11_14/18_std_future/readme.md`（基础 API 已覆盖）。
> 本篇只讲**工程里会踩的坑与组合用法**；示例代码后续补到本目录 `example.cpp`。

## 1. 核心模型回顾

```text
写入端                              读取端
std::promise<T>      ──共享状态──>   std::future<T>（只能 get 一次）
std::packaged_task    ──共享状态──>   std::future<T>（可放进任务队列）
std::async            ──共享状态──>   std::future<T>（策略决定是否新线程）
                                     std::shared_future<T>（可拷贝、可多次 get）
```

共享状态自带同步：写入结果/异常 happens-before `get()` 返回，不需要额外加锁。

## 2. 进阶坑点

### 2.1 `std::async` 的析构阻塞陷阱

- 标准规定：由 `std::async` 创建的共享状态，在**最后一个引用它的 future 析构时**，如果任务尚未完成，析构会**阻塞等待任务结束**（`launch::async` 策略）。
- 直接丢弃返回值：`std::async(std::launch::async, work);` —— 临时 future 立刻析构，等价于同步调用。
- 把 future 留在循环里不复用也不保存，会在每轮末尾等待，失去并发意义。

```cpp
// 错误：循环里每个临时 future 析构都会阻塞
for (int i = 0; i < 8; ++i)
    std::async(std::launch::async, task, i);   // 串行执行

// 正确：收集起来，最后统一 get
std::vector<std::future<void>> fs;
for (int i = 0; i < 8; ++i)
    fs.push_back(std::async(std::launch::async, task, i));
for (auto& f : fs) f.get();
```

> 注意：这不是 `future` 的普遍行为。`promise`/`packaged_task` 得到的 future 析构**不会**等待任务完成。

### 2.2 默认启动策略是 `async | deferred`

- 不传 `std::launch::async` 时，实现可以任选策略：可能新开线程，也可能**延迟执行**（直到 `get()`/`wait()` 时才在调用线程同步跑）。
- 需要确定并发时必须显式写 `std::launch::async`。
- 带 `deferred` 的 future，`wait_for(0ms)` 返回 `std::future_status::deferred`，不是 `ready`。

### 2.3 线程内异常与跨线程异常

- 线程函数里未捕获的异常会直接 `std::terminate`，不会传到 `join()` 的那一端。
- `promise::set_exception` / `packaged_task` 会保存异常，`future::get()` 时重新抛出（原始类型仍然保留）。
- `promise`/`packaged_task` 未设置值就析构 → 共享状态存 `broken_promise`，`get()` 抛 `std::future_error`（`future_errc::broken_promise`）。

```cpp
try {
    auto v = fut.get();
} catch (const std::runtime_error& e) {
    // 任务里抛出的原始异常
} catch (const std::future_error& e) {
    // broken_promise / no_state / already_retrieved 等
}
```

### 2.4 线程池里怎么拿返回值

`std::thread` 不能直接返回结果；标准做法是把 `std::packaged_task` 放进队列：

```cpp
template <class F>
auto submit(F&& f) -> std::future<decltype(f())> {
    using R = decltype(f());
    auto task = std::make_shared<std::packaged_task<R()>>(std::forward<F>(f));
    std::future<R> fut = task->get_future();
    queue_.push([task] { (*task)(); });   // packaged_task 只能移动，用 shared_ptr 包装
    return fut;
}
```

- `packaged_task` 不可拷贝只能移动；C++11/14 的 `std::function<void()>` 要求可拷贝，所以通常用 `shared_ptr` 包一层（或者自己写支持 move-only 的任务类型）。
- 任务执行中抛异常不会杀掉工作线程（异常被存进共享状态），由调用方 `get()` 决定如何处理。

### 2.5 `future` 不能取消、不能续接

- 标准 `future` 没有 `cancel()`；`future::then` 之类的链式接口没有进入标准。
- 超时只能 `wait_for`/`wait_until`，超时后任务仍在后台运行（或 deferred 仍未执行）。
- 需要取消 → 自己用 `std::atomic<bool>` / 后续的 `stop_token` + 协作式检查；需要回调链 → 自己封装或使用第三方库。

### 2.6 共享状态与对象生命周期

- `promise`、`packaged_task`、`async` 分别和对应 `future` 共享同一个共享状态；写入端对象销毁不影响已经拿到 future 的读取端（除了 `broken_promise`）。
- `shared_future` 适合“一次初始化、多个线程等待同一结果”：所有线程各持一份副本调用 `get()`。
- `future::share()` 之后原 `future` 失效（`valid() == false`）。

## 3. 选型速查

| 场景 | 选择 |
| --- | --- |
| 一次性结果/异常跨线程传递 | `promise` + `future` |
| 立即后台执行一个任务 | `std::async(std::launch::async, ...)`，并保存 future |
| 放进自己的线程池执行并拿结果 | `packaged_task` + `future` |
| 多线程等同一个结果/广播 | `shared_future` |
| 需要取消 / 回调链 / 超时后终止任务 | 标准库不够，自己封装 |

## 4. 示例规划（待补 `example.cpp`）

- `std::async` 析构阻塞：计时对比“丢弃临时 future” vs “保存到 vector”。
- `deferred` 策略：打印执行线程 id。
- `promise::set_exception` 与 `broken_promise` 的异常类型。
- `packaged_task` + 简易队列提交任务返回 future。
- `shared_future` 多线程同时 `get()`。
- 线程函数未捕获异常 → 确认 `terminate`（单独进程演示）。

## 5. 自测

1. 为什么 `std::async(std::launch::async, f);` 常常等价于同步调用？哪个对象的析构导致的？
2. `std::async` 不指定策略时会发生什么？怎么判断拿到的是 `deferred`？
3. `promise` 未 `set_value` 就析构，`future::get()` 抛什么异常？
4. 为什么线程池里提交 `packaged_task` 通常要用 `shared_ptr` 包一层？
5. `future` 超时后任务被取消了吗？标准库有哪些取消机制？（C++11/14）
6. `shared_future::get()` 返回什么类型？为什么可以调用多次？
