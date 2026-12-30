# 12 std::thread（C++11 / C++14）

> TODO(impl): 理解 `std::thread` 对 `pthread_create` 的封装、线程生命周期/join/detach、线程局部存储与线程内异常 terminate 机制

> C++11 标准线程库的入口。本章讲线程创建、参数传递、生命周期管理、线程身份/工具和异常处理；共享数据竞争问题引向下一章 `std::mutex`。

## 1. 创建线程

`std::thread` 构造函数接受任意可调用对象 + 参数，线程立即开始执行（具体调度由 OS 决定）：

```cpp
#include <thread>

// 1) 普通函数
std::thread t1(func, arg1, arg2);

// 2) lambda
std::thread t2([](int x) { /* ... */ }, 42);

// 3) 仿函数
struct Task { void operator()() const { /* ... */ } };
std::thread t3(Task{});

// 4) 成员函数指针 + 对象指针/引用
struct Worker { void work(int n) const; };
Worker w;
std::thread t4(&Worker::work, &w, 10);
```

- `std::thread` 不可拷贝，只能移动（`std::thread t5 = std::move(t4);`）
- 线程函数开始执行前，`t.joinable()` 为 true

## 2. 参数传递规则（重点）

`std::thread` 的构造函数会把所有参数**按值拷贝/移动**（decay-copy）到线程内部存储，再传给线程函数，**不会自动传引用**：

```cpp
void modify(int& x) { ++x; }

int value = 0;
// std::thread t(modify, value);       // 编译错误：内部存的是 int 副本，无法绑定 int&
std::thread t(modify, std::ref(value)); // 正确：std::ref 包成 reference_wrapper，进去后解引用成 int&
t.join();
```

要点：
- 需要线程修改外部变量：用 `std::ref(x)` 或 lambda 按引用捕获 `[&x]`；**必须保证被引用对象的生命周期覆盖线程执行期间**
- 传临时对象/局部变量按值拷贝是安全的（线程内部有一份副本）；传指针/引用要自己保证对象活着
- **move-only 参数**：用 `std::move` 转移进线程（如 `unique_ptr`）

```cpp
auto p = std::make_unique<int>(42);
std::thread t([](std::unique_ptr<int> q) { std::cout << *q << '\n'; }, std::move(p));
t.join();
// 此时 p 为 nullptr
```

- 线程函数参数默认按值接收可能导致拷贝开销；不想拷贝时用引用/指针并管理好生命周期
- 多个线程同时用 `std::cout` 输出可能交错（iostream 每个字符操作同步，但多个 `<<` 之间不保证整体原子）

## 3. 生命周期：join、detach、joinable

每个 `std::thread` 对象在析构时必须处于以下二者之一：
- **`join()`**：阻塞等待线程结束并回收资源
- **`detach()`**：分离线程，之后线程在后台独立运行，不再可 join

```cpp
std::thread t([]{ /* ... */ });
if (t.joinable()) {
    t.join();          // 等它结束
}
// 不能重复 join、detach 后不能再 join
```

**关键坑**：如果 `std::thread` 析构时仍然 `joinable()`（既没 join 也没 detach），会直接调用 **`std::terminate()`** 终止程序：

```cpp
{
    std::thread t([]{ /* ... */ });
    // 忘记 join/detach -> 离开作用域析构 -> terminate
}
```

`detach()` 的风险：
- 线程继续访问已经销毁的局部变量/对象 → UB
- 程序退出时 detached 线程可能还没运行完就被终止
- 无法等待其完成、无法获取返回值/异常
- 一般优先 `join`；确实需要后台长驻任务才考虑 `detach` 或自己封装生命周期

> C++20 的 `std::jthread` 会在析构时自动请求停止并 join，属后置内容。

## 4. 线程身份与工具函数

```cpp
std::thread::id id = std::this_thread::get_id();
unsigned n = std::thread::hardware_concurrency();  // 硬件并发线程数提示，可能为 0

std::this_thread::yield();                   // 让出 CPU 给其他线程
std::this_thread::sleep_for(std::chrono::milliseconds(100));
std::this_thread::sleep_until(deadline);     // 配合 std::chrono
```

- `std::thread::id` 可比较、可输出（用于日志/debug）
- `hardware_concurrency()` 返回实现建议的并行度，不是硬限制

## 5. 线程内异常

线程函数里抛出的异常如果**没有在线程内部捕获**，会直接调用 `std::terminate()`（线程边界不会把异常传播到 main）：

```cpp
std::thread t([]{ throw std::runtime_error("boom"); });  // 未捕获 -> terminate
```

跨线程传递异常的正确方式：线程内 `catch (...)` 保存 `std::exception_ptr`，主线程 `join()` 后 `rethrow_exception`（或使用 `std::promise`/`std::future`，后面的并发内容）：

```cpp
std::exception_ptr eptr;
std::thread t([&eptr] {
    try {
        throw std::runtime_error("boom");
    } catch (...) {
        eptr = std::current_exception();
    }
});
t.join();
if (eptr) {
    try { std::rethrow_exception(eptr); }
    catch (const std::exception& e) { /* 处理 */ }
}
```

## 6. 共享数据与下一章

多个线程访问同一块非原子共享数据，且至少有一个写操作、没有任何同步时，就是 **data race → 未定义行为**。`std::thread` 本身不做任何同步，下一章 `13_std_mutex` 用互斥锁保护共享数据。

## 7. 编译运行

```bash
g++ -std=c++14 -pthread -Wall -Wextra -g example.cpp -o example && ./example
```

> Linux 下使用线程库需要链接 pthread：编译/链接加 `-pthread`。

`example.cpp` 覆盖：函数/lambda/仿函数/成员函数启动线程、按值拷贝参数、`std::ref` 引用传参、move-only 参数、`join`/`detach`/`joinable`、线程 id 与 `hardware_concurrency`、`sleep_for`/`yield`、线程内异常与 `exception_ptr` 跨线程传递。

## 8. 自测

1. `std::thread` 构造时参数是怎么传递的？直接传 `int` 变量能给 `int&` 形参吗？怎么改？
2. `std::thread` 析构时仍 `joinable()` 会发生什么？如何避免？
3. `join()` 和 `detach()` 的区别？detach 有哪些风险？
4. 传递给线程的引用/指针参数，生命周期上要注意什么？
5. 如何把 move-only 对象（如 `unique_ptr`）传给线程函数？
6. 线程函数抛出未捕获异常会发生什么？如何把异常传回主线程？
7. `std::this_thread::yield()` 和 `sleep_for()` 有什么区别？
