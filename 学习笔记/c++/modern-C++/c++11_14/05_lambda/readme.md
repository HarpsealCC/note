# 05 lambda（C++11 / C++14）

> TODO(impl): 理解 lambda 闭包类型的编译器生成、捕获成员布局、无捕获 lambda 转函数指针，以及 `std::function` 类型擦除/SBO/堆分配实现（libstdc++ `bits/std_function.h`）

> 当前阶段只讲 C++11 和 C++14 的 lambda。后续 C++17 的 `constexpr` lambda / `*this` 拷贝捕获、C++20 的模板 lambda 等留到第二阶段补充。

## 1. 基本语法与闭包本质

```cpp
auto add = [](int a, int b) { return a + b; };          // 无捕获
auto add2 = [](int a, int b) -> int { return a + b; };  // 显式返回类型
add(1, 2);  // 像普通函数一样调用
```

- 语法：`[捕获列表](参数列表) -> 返回类型 { 函数体 }`
- 返回类型推导：**C++11** 只有函数体是“单独的 `return expr;`”（或无 return、即 void）时才能省略返回类型，否则需要 `-> T`；**C++14** 放宽了推导规则（泛型 lambda 也依赖它）
- lambda 表达式产生一个**唯一的匿名闭包类型**（closure type），`auto f = ...` 拿到的就是这个类型的对象：
  - 每个 lambda 表达式的类型都不同，即使写法一模一样
  - 捕获的变量本质上是闭包对象的成员
- 闭包类型的 `operator()` **默认是 `const`**，所以按值捕获的变量默认不能修改；要修改需加 `mutable`
- **无捕获 lambda** 可以隐式转换成函数指针；有捕获的不能：

```cpp
void (*fp)(int) = [](int x) { return; };  // OK
int k = 1;
// void (*fp2)(int) = [k](int) {};        // 错误：有捕获
```

## 2. 捕获方式

| 写法 | 含义 |
| --- | --- |
| `[]` | 不捕获任何变量 |
| `[x]` | 按值捕获 `x`：**lambda 创建时**拷贝一份存储在闭包中 |
| `[&x]` | 按引用捕获 `x`：闭包保存引用，访问的是原变量 |
| `[=]` | 默认按值捕获用到的局部变量（成员函数中还会捕获 `this` 指针） |
| `[&]` | 默认按引用捕获用到的局部变量 |
| `[this]` | 捕获当前对象指针（成员函数中） |
| `[&, x]` / `[=, &x]` | 混合：默认方式 + 显式例外（显式指定的优先） |

注意：
- 只能捕获**当前作用域内的自动（局部）变量**，不能捕获全局变量/静态变量/枚举常量（它们本来就能直接访问）
- 按值捕获是**创建时快照**，之后原变量再改不影响闭包里的副本：
  ```cpp
  int x = 1;
  auto f = [x] { return x; };
  x = 100;
  // f() 仍然返回 1
  ```
- 按引用捕获会看到后续修改；`mutable` 只影响按值捕获的副本，不影响按引用捕获
- 成员函数里的 `[=]` 捕获的是 **`this` 指针**（不是拷贝整个对象），所以对象销毁后再调用 lambda 同样会悬空
- 按值捕获的变量可能很大（拷贝开销）；能接受就用引用，或显式捕获需要的小块数据

```cpp
class Widget {
    int value_ = 0;
public:
    auto getter() {
        return [this] { return value_; };  // 捕获 this 指针，依赖 Widget 活着
    }
};
```

## 3. `mutable`

闭包对象的 `operator()` 默认 `const`，按值捕获的成员在 `operator()` 内不能改：

```cpp
int cnt = 0;
auto f = [cnt]() mutable { return ++cnt; };
f();  // 1
f();  // 2（改的是闭包里的副本，外面的 cnt 仍为 0）
```

`mutable` 加在参数列表后、返回类型或函数体前。

## 4. 生命周期陷阱（重点）

1. **引用捕获悬空**：lambda 被保存/返回/交给线程，引用的局部变量已销毁 → UB
   ```cpp
   std::function<int()> make() {
       int x = 42;
       return [&x] { return x; };  // x 已销毁，悬空引用
   }
   ```
2. **`this` 悬空**：异步回调捕获 `[this]`，对象先析构后回调执行 → UB；对象由 `shared_ptr` 管理时用 `shared_from_this()` / `weak_ptr` 保活或观察
3. **按值捕获的是快照**：需要在回调执行时读取外部最新状态，应捕获引用/指针或 `shared_ptr`
4. **循环引用**：lambda 捕获 `shared_ptr` 又被该对象持有（如成员 `std::function`）容易形成环；可改用 `weak_ptr`
5. 值捕获在 lambda **创建时**发生；如果闭包被拷贝，它拷贝的是闭包对象本身（包括捕获的副本）

## 5. C++14 的演进

### 5.1 泛型 lambda（generic lambda）

参数写 `auto`，编译器生成一个模板化的 `operator()`：

```cpp
auto add = [](auto a, auto b) { return a + b; };
add(1, 2);        // int
add(1.5, 2.5);    // double
```

- 每个不同的参数类型组合会实例化不同的 `operator()`；`a`、`b` 类型可以不同
- 常用于排序比较器、通用打印、`std::find_if` 谓词等（如 `[](const auto& v) { return v.size() > 2; }`）

### 5.2 初始化捕获（init-capture）

C++14 允许在捕获列表里定义新变量并初始化：

```cpp
int base = 10;
auto f = [n = base * 2](int x) { return n + x; };  // n 是闭包成员

// move 捕获：把 move-only 对象搬进 lambda（C++11 做不到，只能拷贝/引用）
auto ptr = std::make_unique<Resource>();
auto g = [p = std::move(ptr)] { p->work(); };
```

- `n` / `p` 只在 lambda 体内可见，是闭包对象的成员
- 可以显式写 `&x = ...` 做引用捕获，或者 `[x = expr]` 按值捕获结果
- **move-only 捕获**是 C++14 常见用法：`unique_ptr`、`std::thread` 等移交进回调/lambda
- 注意：C++14 的 `std::function` 要求存储的可调用对象可拷贝，move-only 的 lambda 不能直接放进 `std::function`（用 `auto` 保存或包一层 `shared_ptr`）

### 5.3 递归 lambda（C++14 泛型 lambda 的常用技巧）

```cpp
auto fact = [](auto self, int n) -> int {
    return n <= 1 ? 1 : n * self(self, n - 1);
};
fact(fact, 5);  // 120
```

（C++11 没有泛型 lambda，只能借助 `std::function` 或函数对象；C++23 的 deducing this 会更优雅，后置。）

## 6. `std::function` 与额外开销

`std::function<R(Args...)>` 是类型擦除的函数包装器，可存 lambda、函数指针（成员函数与非成员函数）、仿函数与std::bind：

```cpp
#include <functional>

std::function<int(int)> fn = [](int x) { return x + 1; };
fn(1);  // 2
```

适合：需要存储**不同捕获/不同类型**的可调用对象（回调表、事件处理器、API 接口参数、递归 lambda），或者需要运行期重新赋值。

### 开销来源（以 libstdc++ 为例）

**1) 对象本身变大**

`std::function` 内部大致是：

```
_Any_data 存储区（16 字节，小对象优化缓冲） + manager 函数指针（拷贝/移动/销毁） + invoker 函数指针
```

64 位 libstdc++ 下实测：

```cpp
sizeof(std::function<void()>)   == 32   // 32 字节，还要存两份函数指针
sizeof([]{})                    == 1    // 无捕获 lambda
sizeof([a, b]{})                == 8    // 捕获两个 int 的闭包
sizeof([big = Big{}]{})         == 64   // 捕获 64 字节结构体
```

**2) 调用要走间接函数指针，通常无法内联**

`fn(args)` 实际是调用内部保存的 invoker 函数指针，再由 invoker 去调用真实的 lambda。类型在 `std::function` 这一层被擦除了：

- 编译器看不到具体闭包类型，**不能内联**进去，每次调用多一次间接跳转
- 对 `auto f = [](int x){...}; f(1);` 这种局部 lambda，编译器知道类型，通常直接内联、常量折叠、消除无副作用调用；`std::function` 通常做不到
- 热路径（每秒百万次以上的 tick/handle 回调）累积起来开销明显

**3) 大捕获会堆分配；拷贝也会分配**

libstdc++ 的 `_Any_data` 只有 16 字节做**小对象优化（SBO）**：

- 闭包大小 ≤ 16 字节且对齐合适：直接放在 `std::function` 内部，**不发生堆分配**
- 闭包更大：构造 `std::function` 时 `operator new` 分配一块堆内存存闭包，析构时 `delete`；拷贝 `std::function` 也会再次分配并拷贝闭包
- 实测（g++ 11.4 / libstdc++）：

```
small capture (2 个 int, 8B)  构造 allocations = 0
big capture   (64B)           构造 allocations = 1
copy of big std::function      allocations = 1
```

- `std::function` 不支持自定义 allocator，大捕获每次创建都走默认 `new/delete`，频繁构造/销毁时还会有分配器和内存碎片开销
- 注意 SBO 的容量/对齐阈值是**实现相关**的，不能依赖“我的闭包一定不分配”

**4) 其他限制/成本**

- 被存储的可调用对象必须**可拷贝**：C++14 里 move-only lambda（捕获了 `unique_ptr`）不能直接放进 `std::function`（可以用 `auto` 保存，或者包一层 `shared_ptr`；C++23 的 `std::move_only_function` 才原生支持）
- 拷贝 `std::function` 会深拷贝它保存的闭包（包括捕获的状态），不只是复制一个指针
- 空 `std::function` 调用会抛 `std::bad_function_call`；用之前要 `if (fn)` 判空，多一个分支
- `std::function` 的移动通常是“偷指针/搬内联缓冲”，比较便宜，但被移走之后的源对象变为空
- 生命周期陷阱同样存在：保存了悬空引用捕获的 lambda，调用时照样 UB

### 怎么避免 / 什么时候才用

- **局部/热点回调**：优先 `auto f = lambda;` 或直接传 lambda 给函数模板（`template <class F> void foo(F&& f)`），零类型擦除、可内联
- **不需要状态的 C 风格回调**：直接函数指针（更小、无分配）
- **确实需要运行时统一存各种可调用对象**（回调注册表、事件表、接口上的 `std::function` 参数、递归 lambda）再用 `std::function`；使用时可考虑：构造一次复用、传 `const std::function&` 避免拷贝、捕获尽量小（能＜16B 更好）、不要把 `std::function` 放在高频构造路径里

## 7. 编译运行

```bash
g++ -std=c++11 -Wall -Wextra -g example_cpp11.cpp -o example_cpp11 && ./example_cpp11
g++ -std=c++14 -Wall -Wextra -g example_cpp14.cpp -o example_cpp14 && ./example_cpp14
g++ -std=c++14 -Wall -Wextra -g example_lambda_algo_container.cpp -o example_lambda_algo_container && ./example_lambda_algo_container
```

## 8. 自测

1. lambda 表达式产生的闭包对象，捕获的变量存在哪里？`operator()` 默认是 const 吗？`mutable` 改变了什么？
2. `[x]` 按值捕获，在 lambda 创建后修改 `x`，lambda 内看到的是新值还是旧值？`[&x]` 呢？
3. 无捕获 lambda 和有捕获 lambda 转换为函数指针有什么区别？
4. 成员函数里写 `[=]`，闭包实际捕获了什么？为什么异步回调里捕获 `this` 危险？
5. C++14 的泛型 lambda 和初始化捕获分别解决了什么问题？如何把 `unique_ptr` 移进 lambda？
6. `std::function` 相比 `auto` 保存 lambda 有什么额外开销？什么时候才值得用？
