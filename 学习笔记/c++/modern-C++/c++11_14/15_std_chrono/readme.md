# 15 std::chrono（C++11 / C++14）

> TODO(impl): 理解 `steady_clock`/`system_clock` 的底层实现（`clock_gettime`/vDSO）、`duration_cast`/`ratio` 的编译期换算与时间点转换

> 时间类型三件套：`duration`（时长）、`time_point`（时刻）、`clock`（时钟）。本章按“可直接复制使用”的代码块组织，重点覆盖秒/毫秒/微秒/纳秒计时、时间戳、sleep 与超时。

## 1. 三件套总览

| 类型 | 含义 | 常见用法 |
| --- | --- | --- |
| `duration<Rep, Period>` | 时间长度 | 超时、间隔、sleep、运算 |
| `time_point<Clock, Duration>` | 某个时钟上的时刻 | 截止时间、时间戳、`now()` |
| `clock` | 时间源 | `steady_clock` 测耗时；`system_clock` 墙上时间 |

头文件：`<chrono>`；时间字面量（C++14）需要 `using namespace std::chrono_literals;`（或 `std::literals::chrono_literals`）。

## 2. `duration`：时长

```cpp
template <class Rep, class Period = std::ratio<1>> class duration;
```

标准别名：

| 别名 | 单位（秒） | 说明 |
| --- | --- | --- |
| `std::chrono::nanoseconds` | 1e-9 | 纳秒 |
| `std::chrono::microseconds` | 1e-6 | 微秒 |
| `std::chrono::milliseconds` | 1e-3 | 毫秒 |
| `std::chrono::seconds` | 1 | 秒 |
| `std::chrono::minutes` | 60 | 分钟 |
| `std::chrono::hours` | 3600 | 小时 |

### 基本操作

```cpp
auto a = std::chrono::seconds(2);
auto b = std::chrono::milliseconds(500);
auto sum = a + b;                 // 类型 std::chrono::milliseconds（common_type 取更细单位）
long long n = sum.count();        // 2500（单位是毫秒）
auto c = a * 3;                   // 6s
auto d = a - std::chrono::seconds(1);  // 1s
bool smaller = std::chrono::seconds(1) < std::chrono::milliseconds(1500);  // true
```

### 单位换算：`duration_cast`

**隐式转换只能无损（细 → 粗不行）**；向粗单位转换必须 `duration_cast`（向零截断）：

```cpp
// 毫秒 -> 秒、微秒、纳秒
auto dur = std::chrono::milliseconds(1500);

auto sec = std::chrono::duration_cast<std::chrono::seconds>(dur);       // 1s（截断！）
auto ms  = std::chrono::duration_cast<std::chrono::milliseconds>(dur);  // 1500ms
auto us  = std::chrono::duration_cast<std::chrono::microseconds>(dur);  // 1500000us
auto ns  = std::chrono::duration_cast<std::chrono::nanoseconds>(dur);   // 1500000000ns

// 秒 -> 毫秒/微秒/纳秒（细单位）
auto s = std::chrono::seconds(2);
auto s_ms = std::chrono::duration_cast<std::chrono::milliseconds>(s);   // 2000
auto s_us = std::chrono::duration_cast<std::chrono::microseconds>(s);   // 2000000
auto s_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(s);    // 2000000000
```

`duration_cast` 返回的是 `duration` 类型，取数值要 `.count()`：

```cpp
long long ms_val = std::chrono::duration_cast<std::chrono::milliseconds>(dur).count();
```

### 需要小数精度：浮点 duration

`duration_cast` 会截断整数；要保留小数用 `duration<double, Unit>`：

```cpp
auto dur = std::chrono::milliseconds(1500);

// 浮点秒：1.5
double seconds = std::chrono::duration<double>(dur).count();

// 浮点毫秒：1500.0
double millis = std::chrono::duration<double, std::milli>(dur).count();

// 浮点微秒/纳秒
double micros = std::chrono::duration<double, std::micro>(dur).count();
double nanos  = std::chrono::duration<double, std::nano>(dur).count();

// 自定义 duration 类型
using DoubleSeconds = std::chrono::duration<double>;          // 默认 ratio<1> = 秒
using DoubleMillis  = std::chrono::duration<double, std::milli>;
```

### 四舍五入到最近单位（C++11 手写）

C++11/14 没有 `std::chrono::round`（C++17 有）；对正数可以加半个单位再 `duration_cast`：

```cpp
// 1500ms 四舍五入到秒 -> 2s
auto rounded = std::chrono::duration_cast<std::chrono::seconds>(
    dur + std::chrono::milliseconds(500));
```

### C++14 时间字面量

```cpp
using namespace std::chrono_literals;

auto t1 = 100ms;
auto t2 = 1s;
auto t3 = 2min;
auto t4 = 1h;
auto t5 = 500us;
auto t6 = 100ns;
auto t7 = 1.5s;   // C++14 字面量支持浮点，类型是 duration<long double, ratio<1>>
```

> C++11 没有这些后缀，只能写 `std::chrono::milliseconds(100)`、`std::chrono::seconds(1)`。

## 3. `time_point`：时刻

```cpp
auto now = std::chrono::steady_clock::now();                 // 当前时刻
auto epoch = now.time_since_epoch();                         // 从纪元到现在的 duration
auto deadline = now + std::chrono::milliseconds(500);        // 500ms 后的时刻
auto later = deadline + std::chrono::seconds(1);

auto diff = later - now;                                     // time_point - time_point = duration
auto sec = std::chrono::duration_cast<std::chrono::seconds>(diff).count(); // 1（注意 1500ms 截断）

// 改变时间点的表示精度（截断）
auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(now);
auto now_s  = std::chrono::time_point_cast<std::chrono::seconds>(now);
```

- 同一个 `Clock` 的 `time_point` 才能比较/相减；不同 Clock 类型不兼容（编译错误，类型安全）
- `time_point_cast` 只改变存储精度（截断），不改变时钟

## 4. 三种时钟

| Clock | 是否单调 | 典型用途 |
| --- | --- | --- |
| `std::chrono::steady_clock` | **是**（`is_steady == true`） | **测量耗时、超时、benchmark**、`sleep_until` 截止时间 |
| `std::chrono::system_clock` | 否（可能被 NTP/手动校时跳变） | 墙上时间、日志时间戳、`to_time_t`/`from_time_t` |
| `std::chrono::high_resolution_clock` | 实现相关（libstdc++ 通常别名 `system_clock`，MSVC 别名 `steady_clock`） | 一般不用；测耗时请用 `steady_clock` |

> **重要**：测量一段代码/等待的耗时**一定用 `steady_clock`**；用 `system_clock` 时若系统校时，`end - start` 可能为负或跳变。

## 5. 常用代码块（可直接复制）

### 5.1 测量代码耗时：秒 / 毫秒 / 微秒 / 纳秒

```cpp
#include <chrono>

auto start = std::chrono::steady_clock::now();

// ... 被测代码 ...

auto end = std::chrono::steady_clock::now();
auto elapsed = end - start;

// 整数单位（截断）
long long ns  = std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
long long us  = std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
long long ms  = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
long long sec = std::chrono::duration_cast<std::chrono::seconds>(elapsed).count();

// 浮点单位（保留小数，推荐用于展示/统计）
double sec_f = std::chrono::duration<double>(elapsed).count();
double ms_f  = std::chrono::duration<double, std::milli>(elapsed).count();
double us_f  = std::chrono::duration<double, std::micro>(elapsed).count();
double ns_f  = std::chrono::duration<double, std::nano>(elapsed).count();
```

### 5.2 封装成计时函数

```cpp
template <typename F>
double measure_seconds(F&& fn) {
    auto start = std::chrono::steady_clock::now();
    fn();
    char buf[256] = {0};  // 占位防止空函数优化（实际使用可用 asm volatile("" ::: "memory")）
    (void)buf;
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(end - start).count();
}

template <typename F>
long long measure_millis(F&& fn) {
    auto start = std::chrono::steady_clock::now();
    fn();
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
}

template <typename F>
long long measure_micros(F&& fn) {
    auto start = std::chrono::steady_clock::now();
    fn();
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
}

template <typename F>
long long measure_nanos(F&& fn) {
    auto start = std::chrono::steady_clock::now();
    fn();
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
}
```

### 5.3 日志时间戳：system_clock + 格式化

```cpp
#include <chrono>
#include <ctime>
#include <iomanip>   // std::put_time
#include <iostream>

auto now = std::chrono::system_clock::now();
std::time_t tt = std::chrono::system_clock::to_time_t(now);

std::tm tm_buf{};
// 单线程/Windows: std::tm* tm = std::localtime(&tt);
// POSIX 线程安全写法：
localtime_r(&tt, &tm_buf);

std::cout << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S");

// 毫秒部分：
auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
              now.time_since_epoch()) %
          1000;
std::cout << '.' << std::setfill('0') << std::setw(3) << ms.count() << '\n';
```

### 5.4 时间戳毫秒/微秒/纳秒（epoch 数值）

```cpp
auto now = std::chrono::system_clock::now().time_since_epoch();

auto epoch_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
auto epoch_us = std::chrono::duration_cast<std::chrono::microseconds>(now).count();
auto epoch_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
```

### 5.5 `time_t` 与 `time_point` 互转

```cpp
std::time_t tt = std::time(nullptr);
auto tp = std::chrono::system_clock::from_time_t(tt);
std::time_t tt2 = std::chrono::system_clock::to_time_t(tp);
```

### 5.6 sleep：相对时间 / 绝对截止时刻

```cpp
#include <thread>

// 睡 100 毫秒 / 1 秒 / 500 微秒（C++11 写法）
std::this_thread::sleep_for(std::chrono::milliseconds(100));
std::this_thread::sleep_for(std::chrono::seconds(1));
std::this_thread::sleep_for(std::chrono::microseconds(500));

// C++14 写法
// using namespace std::chrono_literals;
// std::this_thread::sleep_for(100ms);

// 睡到某个截止时刻（steady_clock）
auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(200);
std::this_thread::sleep_until(deadline);
```

> `sleep_for/sleep_until` 只保证“至少等待”，实际可能因调度/系统精度睡得更久；不要假设精确醒来。

### 5.7 超时循环（deadline 判断）

```cpp
auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
while (std::chrono::steady_clock::now() < deadline) {
    // 轮询某个条件/重试
    if (ready) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
}
```

### 5.8 与条件变量 / 定时 mutex 配合

```cpp
#include <condition_variable>
#include <mutex>

std::mutex m;
std::condition_variable cv;
bool ready = false;

std::unique_lock<std::mutex> lk(m);
bool ok = cv.wait_for(lk, std::chrono::milliseconds(100), [&] { return ready; });
// 超时返回 false；notify 且 ready==true 返回 true

std::timed_mutex tm;
std::unique_lock<std::timed_mutex> tlk(tm, std::chrono::milliseconds(50));
if (tlk.owns_lock()) {
    // 成功拿到锁
}
```

C++14 配合字面量更简洁：`cv.wait_for(lk, 100ms, ...)`、`std::unique_lock<std::timed_mutex> tlk(tm, 50ms)`。

### 5.9 duration 常用运算封装

```cpp
// 秒 -> 毫秒
inline double to_ms(std::chrono::seconds s) {
    return std::chrono::duration<double, std::milli>(s).count();
}

// 任意 duration 转毫秒浮点
template <typename Duration>
double duration_to_ms(Duration d) {
    return std::chrono::duration<double, std::milli>(d).count();
}

// 任意 duration 转秒浮点
template <typename Duration>
double duration_to_s(Duration d) {
    return std::chrono::duration<double>(d).count();
}
```

## 6. 常见坑

1. **测耗时用 `system_clock`**：系统时间被调整会导致结果为负/跳变；必须用 `steady_clock`
2. **`duration_cast` 截断而非四舍五入**：`1500ms -> 1s`；需要小数用 `duration<double, milli>`，需要四舍五入用 `d + half_unit`（C++17 可用 `std::chrono::round`）
3. **混用不同 Clock 的 time_point**：编译错误（好事），不要强转
4. **溢出/有符号**：`duration` 的 Rep 通常是有符号 64 位；大数乘/转换注意范围；负数 `duration_cast` 向零截断
5. **`sleep_for` 不精确**：调度/系统 tick 导致可能多睡，超时控制用 `steady_clock` 截止时刻判断
6. **`localtime` 返回静态缓冲区**：多线程不安全，POSIX 用 `localtime_r`，Windows 用 `localtime_s`；`put_time` 的格式化字符串跨平台略有差异
7. **`high_resolution_clock` 不可靠**：可能不是单调时钟；统一用 `steady_clock`
8. **C++11 没有时间字面量**：需要 `std::chrono::milliseconds(10)`；C++14 才有 `10ms` 等

## 7. 编译运行

```bash
g++ -std=c++11 -pthread -Wall -Wextra -g example_cpp11.cpp -o example_cpp11 && ./example_cpp11
g++ -std=c++14 -pthread -Wall -Wextra -g example_cpp14.cpp -o example_cpp14 && ./example_cpp14
```

- `example_cpp11.cpp`：duration 别名/算术/换算（秒-毫秒-微秒-纳秒）、浮点 duration、time_point 运算、steady_clock 测量四种单位、system_clock 时间戳与格式化、`sleep_for`/`sleep_until`、deadline 循环
- `example_cpp14.cpp`：时间字面量 `ms/us/ns/s/min/h`、浮点字面量、计时封装模板、`condition_variable::wait_for` 与 `timed_mutex` 超时、`std::chrono::duration` 类型推导打印

## 8. 自测

1. `duration`、`time_point`、`clock` 分别表示什么？各自典型用途？
2. 测量函数耗时为什么必须用 `steady_clock` 而不是 `system_clock`？
3. `duration_cast<milliseconds>(seconds(1))` 和 `duration_cast<seconds>(milliseconds(1500))` 分别得到什么？后者为什么不是 2？
4. 怎么保留毫秒的小数精度？`duration<double, std::milli>` 是什么？
5. C++11 和 C++14 写 100 毫秒分别怎么写？
6. `sleep_for` 能保证精确睡指定时间吗？超时等待应该怎么做？
7. 如何把 `time_point` 格式化成 `YYYY-MM-DD HH:MM:SS` 日志？多线程下 `localtime` 有什么问题？
8. `wait_for` 和 `timed_mutex::try_lock_for` 怎么配合 chrono 使用？
