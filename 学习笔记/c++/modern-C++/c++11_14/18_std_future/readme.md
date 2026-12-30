# 18 std::future / std::promise / std::async

> TODO(impl): 理解 `std::future` / `std::promise` / `std::async` / `packaged_task` 的底层实现（libstdc++ `<future>` 的共享状态、状态机、`async` 启动策略、future 析构阻塞源码）

> 线程间传递结果、异常和异步任务的 C++11 标准库工具（`<future>`）。包括 `future`、`shared_future`、`promise`、`packaged_task`、`async`。  
> 注意：这些都是 **C++11** 引入的；`future::then` 等链式接口未进入标准。

## 1. 什么是 `std::future`

`std::future<T>` 是 C++11 `<future>` 提供的**异步结果句柄**（可以理解成“未来某个结果的提货凭证/取餐号”）：

- 它**本身不执行任何任务**，只是一块“共享状态（shared state）”的只读访问入口
- 生产者（`promise`、`packaged_task`、`std::async`）在某个时候把结果或异常写入共享状态；消费者拿着对应的 `future` 等待并取出结果
- 典型过程：先拿到 `future`，任务在后台跑；需要结果时 `get()` 阻塞直到就绪并取走值（或者 `wait()` 只等不取）
- **不可拷贝，只能移动**：`future` 代表对结果的一次性访问权；`get()` 只能调用一次，取完后 `valid() == false`
- 如果生产者保存了异常，`get()` 会把异常**重新抛出**；生产者没写结果就销毁 → `broken_promise` 异常
- 没有返回值的任务用 `std::future<void>`；需要多线程/多次读取同一结果用 `std::shared_future<T>`（可拷贝）
- 得到 `future` 的常见来源：
  - `std::promise<T>::get_future()`
  - `std::packaged_task<R(Args...)>::get_future()`
  - `std::async(...)` 的返回值
  - `std::future::share()` 转成 `shared_future`

```cpp
std::future<int> fut = std::async(std::launch::async, [] { return 42; });
// 此时任务可能在后台执行，结果还没好
int v = fut.get();   // 阻塞等待结果就绪，取走 42（之后 fut.valid() == false）
```

`future` 提供的主要接口：

| 接口 | 作用 |
| --- | --- |
| `get()` | 阻塞直到结果就绪，返回结果（值/void）；有异常则重抛；只能调用一次 |
| `wait()` | 阻塞等待结果就绪，但不取结果 |
| `wait_for(duration)` / `wait_until(time_point)` | 带超时等待，返回 `ready` / `timeout` / `deferred` |
| `valid()` | 是否关联着有效的共享状态（`get()` 之后变 false） |

### 核心模型：共享状态（shared state）

`promise` / `packaged_task` / `async` 都会创建一个共享状态，一端写入结果或异常，另一端通过 `future` 读取：

```text
写入端（producer）                   读取端（consumer）
std::promise<T>        ──共享状态──>   std::future<T>
 - set_value(v)                        - get() 阻塞等待结果
 - set_exception(eptr)                 - wait() / wait_for() / wait_until()
 - get_future()                        - 只能 get 一次（future 不可拷贝）
std::async / packaged_task             std::shared_future<T> 可拷贝、可多次 get
```

- 共享状态内部自带同步：写入结果 happens-before `get()` 返回，不需要额外加锁
- `std::future<T>`：**不可拷贝，只能移动**；`get()` 只能调用一次（之后 `valid() == false`）
- `std::shared_future<T>`：可拷贝，多个线程可同时等待/多次 `get()`
- `get()` 如果任务/ promise 保存了异常，会把异常**重新抛出**（不会吞掉）
- `future` 状态：`std::future_status::ready` / `timeout` / `deferred`

## 2. `std::promise` + `std::future`

```cpp
#include <future>

std::promise<int> prom;
std::future<int> fut = prom.get_future();

std::thread t([&prom] {
    // ... 计算 ...
    prom.set_value(42);                 // 写入结果
    // prom.set_exception(std::make_exception_ptr(std::runtime_error("err")));
});
int value = fut.get();                  // 阻塞直到结果就绪；异常会在这里重抛
t.join();
```

要点：
- `get_future()` 只能调用一次；每个 promise 对应一个 future
- `set_value`/`set_exception` 只能设置一次，重复设置抛 `std::future_error`（`future_errc::promise_already_satisfied`）
- **broken promise**：promise 析构时还没设置结果 → future 变为 ready 但保存 `future_errc::broken_promise` 异常，`get()` 抛 `std::future_error`
- 等待方式：
  - `fut.get()`：阻塞取结果（异常重抛）
  - `fut.wait()`：只等待就绪，不取结果
  - `fut.wait_for(duration)` / `fut.wait_until(time_point)`：带超时，返回 `future_status`
  - `fut.valid()`：共享状态是否有效

## 3. `std::async`：启动异步任务

```cpp
auto fut = std::async(std::launch::async, [] {
    return 6 * 7;
});
int r = fut.get();   // 42
```

启动策略：
| 策略 | 含义 |
| --- | --- |
| `std::launch::async` | 在新线程异步执行（立即开始） |
| `std::launch::deferred` | 延迟执行：直到调用 `wait()`/`get()` 才在**调用线程**执行，不会额外创建线程 |
| `std::launch::async \| std::launch::deferred` | 默认（如果不传 policy）：由实现选择，可能是 async 也可能是 deferred |

**重要坑**：
- 默认策略不确定是否新线程；需要并发就用 `std::launch::async`，需要惰性就用 `deferred`
- **`std::async` 返回的 `future` 析构时如果任务仍在执行，会阻塞等待任务完成**（因为需要保证任务线程结束）；所以 `
  std::async(...)` 不保存 future 时会在表达式结束时就阻塞，看起来像同步调用
- `future.get()` 会传播 async 任务里的异常
- `wait_for` 对 `deferred` 任务返回 `future_status::deferred`（不会执行）；调用 `get()`/`wait()` 才真正执行

## 4. `std::packaged_task`：把可调用对象包装成任务

**`packaged_task` 只负责“打包”任务和 future，它本身不创建线程、也不负责执行任务**：它把可调用对象和一块共享状态绑定在一起（`get_future()` 拿到对应的 `future`），**在哪里被调用（`task(args...)`），任务就在哪里执行**：

- 调用线程里直接 `task(args...)` → 同步执行
- `std::move(task)` 给 `std::thread` / `std::async` → 在异步线程执行
- 放进线程池任务队列 → 由线程池工作线程调度执行

```cpp
std::packaged_task<int(int)> task([](int x) { return x * x; });
std::future<int> fut = task.get_future();   // 先拿 future，注意要在交出 task 之前拿
```

**三种执行方式：**

```cpp
// 1) 同步执行：当前线程直接调用 task
{
    std::packaged_task<int(int)> task([](int x) { return x * x; });
    auto fut = task.get_future();
    task(5);                         // 就在当前线程执行
    std::cout << fut.get() << '\n';  // 25
}

// 2) 新线程异步执行
{
    std::packaged_task<int(int)> task([](int x) { return x * x; });
    auto fut = task.get_future();
    std::thread t(std::move(task), 9);  // packaged_task 只能 move
    std::cout << fut.get() << '\n';     // 81（在 worker 线程执行）
    t.join();
}

// 3) 线程池调度（把 packaged_task 放进任务队列，由工作线程取出来调用）
//    队列里存 std::function<void()> 等可调用对象，包装时：
//    auto task = std::make_shared<std::packaged_task<int(int)>>(fn);
//    auto fut = task->get_future();
//    pool.post([task] { (*task)(arg); });   // 工作线程里调用 *task(arg)
//    auto result = fut.get();                // 调用方等待结果
```

要点：
- `packaged_task` 构造后任务就绑定好了；**执行时机完全由你决定**（调用它才会执行，不调用就一直是待执行状态）
- `get_future()` 必须在任务被移动/交出前调用；每个 packaged_task 只能 `get_future()` 一次
- 调用 `task(args...)` 会执行函数并把返回值或异常存入共享状态；`future.get()` 拿结果/重抛异常
- 只能移动不能拷贝；支持 `operator()`、`valid()`、`reset()`、`swap`
- 未调用就被销毁 → `broken_promise`，对应 `future.get()` 会抛 `std::future_error`
- 正因为“打包后执行位置无关”，`packaged_task` 很适合作为**线程池任务**：任务队列只存打包好的可调用对象，由哪个线程执行都可以

## 5. `std::shared_future`：多线程共享结果

```cpp
std::promise<std::string> prom;
auto sf = prom.get_future().share();   // future -> shared_future

std::thread waiter1([sf] { std::cout << sf.get() << '\n'; });
std::thread waiter2([sf] { std::cout << sf.get() << '\n'; });
prom.set_value("hello");
waiter1.join();
waiter2.join();
```

- `std::shared_future` 可拷贝，`get()` 可调用多次；`get()` 返回 `const T&`（非 void）
- 由 `std::future::share()` 或构造得到
- 多个线程都等待同一结果时使用；也可以每个线程各拿一份 `shared_future` 副本

## 6. 怎么选

| 场景 | 选择 |
| --- | --- |
| 一个线程计算，另一个线程/主线程等结果或异常 | `promise` + `future` |
| 直接启动一个函数异步执行 | `std::async(std::launch::async, ...)` |
| 放进线程池/任务队列稍后执行、需要拿结果 | `std::packaged_task` |
| 多个线程等同一个结果、多次读取 | `std::shared_future` |
| 复杂流水线/链式异步回调 | C++11/14 标准没有（`future::then` 未入标准），需要自己组合或等后续/其他库 |

## 7. 常见坑

1. **`std::async` 默认策略可能是 deferred**：不传 `std::launch::async` 不保证真的开了新线程
2. **未保存 async 返回的 future**：临时 future 析构会阻塞等待任务完成
3. `future.get()` 只能调一次（`future` 不可拷贝）；需要多次读取用 `shared_future`
4. `promise`/`packaged_task` 未 set 就析构 → `broken_promise`，`get()` 抛 `future_error`
5. `packaged_task`/`future` 不可拷贝只能移动，传线程要用 `std::move`
6. `wait_for` 超时不会取消任务；任务仍在后台跑（或 deferred 尚未执行）
7. 注意 `future` 对象生命周期：promise/async/shared state 的关系

## 8. 编译运行

```bash
g++ -std=c++14 -pthread -Wall -Wextra -g example.cpp -o example && ./example
```

`example.cpp` 覆盖：`promise`+`future` 跨线程取值、`wait_for` 超时/ready、`set_exception` 异常重抛、broken_promise、`std::async` async/deferred 策略与线程 id、future 析构阻塞演示、`packaged_task`、`shared_future` 多线程共享读取。

## 9. 自测

1. `future`、`shared_future`、`promise`、`packaged_task`、`async` 各自负责什么？
2. 为什么 `future` 不能拷贝、`get()` 只能调一次？需要多线程读同一结果怎么办？
3. 默认 `std::async` 的启动策略是什么？用 `deferred` 时任务在哪个线程执行？
4. 不保存 `std::async` 返回的 future 会怎样？为什么？
5. promise 析构前没 `set_value` 会怎样？`future::get()` 会抛什么？
6. `packaged_task` 和 `promise` 有什么区别？各自适合什么场景？
7. `wait_for` 返回 `timeout` 时任务被取消了吗？
