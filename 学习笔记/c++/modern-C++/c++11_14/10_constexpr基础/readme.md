# 10 constexpr 基础（C++11 / C++14）

> TODO(impl): 理解编译器常量求值器（constexpr evaluator）、constexpr 函数的编译期/运行期双路径与 C++14 放宽的实现

> `constexpr` 的核心是**编译期求值**：让变量、函数、构造函数在编译期算出结果。本章只讲 C++11/14 的基础用法及两版之间的放宽；`if constexpr`、`consteval` 等留到 C++17 以后。

## 1. `constexpr` 是什么

- 加在变量上：值在编译期确定（常量表达式）
- 加在函数/构造函数/成员函数上：**当调用上下文需要常量表达式时**在编译期求值，否则就是普通函数在运行期调用
- 常见编译期使用场景：数组大小、模板非类型实参、`case` 标签、`static_assert`、枚举值

```cpp
constexpr int fib(int n) { return n <= 1 ? n : fib(n - 1) + fib(n - 2); }

constexpr int k = fib(10);                      // 编译期算出 55
static_assert(fib(5) == 5, "compile-time check");
std::array<int, fib(10)> arr{};                 // 模板实参 / 数组大小
int buf[fib(6)]{};                              // C++11 常量表达式

int n = 10;
int r = fib(n);                                 // 运行期调用，也能正常工作
```

## 2. `constexpr` 变量

- 必须是**字面类型（literal type）**
- 必须由常量表达式初始化，**隐含 `const`**
- 可以用于编译期需要常量的位置

```cpp
constexpr int N = 10;
constexpr double pi = 3.14159;
constexpr const char* msg = "hello";   // 指向字符串字面量
```

| 写法 | 特点 |
| --- | --- |
| `#define N 10` | 预处理文本替换，无类型/作用域，难调试 |
| `const int N = 10;` | 有类型，但“只读”不一定保证编译期常量（局部 const 可能运行期初始化） |
| `constexpr int N = 10;` | 明确保证是编译期常量表达式，可用于模板实参、数组大小等 |

**静态 constexpr 成员**（C++11/14 的坑）：类内声明 `static constexpr int k = 10;` 时，如果被 ODR-use（例如取地址/绑定引用/传引用），还需要在类外定义一次：

```cpp
struct S {
    static constexpr int k = 10;
};
constexpr int S::k;   // C++11/14 需要；C++17 inline 变量后可省略
```

## 3. `constexpr` 函数（C++11）

### C++11 的函数体限制

C++11 对 `constexpr` 函数体非常严格：

- 只能有一条 `return` 语句（外加 `using`/`typedef`/`static_assert`/空语句）
- **不能**有局部变量、循环、`if` 语句、`switch`、`try`
- 需要条件时只能用**三目运算符 `?:`**，需要循环时只能用**递归**

```cpp
constexpr int fact(int n) {
    return n <= 1 ? 1 : n * fact(n - 1);      // 递归 + 三目
}

constexpr int fib(int n) {
    return n <= 1 ? n : fib(n - 1) + fib(n - 2);
}

constexpr int abs_val(int x) {
    return x >= 0 ? x : -x;                   // 不能写 if
}
```

其他规则：
- `constexpr` 函数隐式 `inline`
- 编译期求值时，实参必须是常量表达式；**传运行期实参时就是普通函数**
- 编译期求值过程中不能有未定义行为（如溢出、越界、解引用空指针），否则编译错误
- 如果不存在任何实参组合能让函数成为常量表达式，程序可能 ill-formed（编译器有时不报错，注意检查）

### 与模板元编程的对比

你已有的 `c++_template/meta/` 里 `pow3enum`/`sqrt1`/`sqrt2` 等是**模板元编程**（靠模板实例化在编译期算），`sqrtconstexpr.hpp` 是 `constexpr` 版：

- 模板元编程写起来更绕（递归模板、偏特化）
- `constexpr` 函数写法接近普通函数，可读性好得多；C++14 放宽后还能写循环
- 两者都能产出编译期常量，常用于 `type_traits`、`static_assert`、模板实参

## 4. 字面类型与 `constexpr` 构造函数/成员函数（C++11）

### 字面类型（literal type）要点

- 标量类型（int、double、指针等）、引用
- 类类型：有 constexpr 构造函数、所有成员是字面类型、析构函数平凡（或 constexpr）等
- `constexpr` 变量/函数操作的对象需要是字面类型

### `constexpr` 构造函数与成员函数（C++11）

- 构造函数体必须为空（`{}`），成员初始化列表用常量表达式
- C++11 的 constexpr 非静态成员函数**隐含 `const`**
- 编译期可以创建对象并用于常量表达式

```cpp
struct Point {
    int x;
    int y;

    constexpr Point(int x_, int y_) : x(x_), y(y_) {}
    constexpr int sum() const { return x + y; }
    constexpr int dist2() const { return x * x + y * y; }
};

constexpr Point p{3, 4};
constexpr int s = p.sum();               // 7
static_assert(p.dist2() == 25, "3-4-5 triangle");
std::array<int, p.sum()> arr{};          // 可以用于模板实参/数组大小
```

## 5. C++14 的放宽

C++14 大幅放宽了 `constexpr` 函数体的限制：

- 允许**局部变量**
- 允许**循环**（`for`/`while`）、`if`/`switch`
- 允许多个 `return`、在函数体内修改局部变量
- 仍不允许：`goto`、`try`/`catch`、`asm`、`static`/`thread_local` 变量、虚函数调用、动态内存分配等（部分限制 C++20 进一步放开）
- `constexpr` 成员函数 C++14 起**不再隐含 `const`**（需要只读就自己标 `const`）

```cpp
constexpr int fact(int n) {             // C++14：循环 + 局部变量
    int result = 1;
    for (int i = 2; i <= n; ++i) result *= i;
    return result;
}

constexpr int fib(int n) {              // C++14：if + 局部变量 + 循环
    if (n <= 1) return n;
    int a = 0, b = 1;
    for (int i = 2; i <= n; ++i) {
        int c = a + b;
        a = b;
        b = c;
    }
    return b;
}

struct Counter {
    int value;
    constexpr Counter(int v = 0) : value(v) {}
    constexpr void add(int n) { value += n; }   // C++14 可以是非 const 成员函数
    constexpr int get() const { return value; }
};

constexpr int test() {                  // 编译期构造、修改、读取
    Counter c(1);
    c.add(2);
    return c.get();
}
static_assert(test() == 3, "constexpr mutation");
```

> C++14 的 `constexpr` 函数仍会在编译期求值失败时给出硬错误（例如递归过深、常量表达式里发生 UB）；编译期递归/运算量受编译器限制（GCC 有 `-fconstexpr-depth`、`-fconstexpr-ops-limit` 等选项）。

## 6. constexpr 函数在运行期调用

`constexpr` 不是“只能在编译期调用”：

```cpp
int x = 10;
int y = fact(x);          // 实参是运行期变量 -> 函数在运行期执行
constexpr int z = fact(5); // 实参是常量表达式 -> 编译期求值
```

也就是说同一个函数有两种求值时机，取决于调用上下文和实参是否为常量表达式。

## 7. 编译运行

```bash
g++ -std=c++11 -Wall -Wextra -g example_cpp11.cpp -o example_cpp11 && ./example_cpp11
g++ -std=c++14 -Wall -Wextra -g example_cpp14.cpp -o example_cpp14 && ./example_cpp14
```

- `example_cpp11.cpp`：constexpr 变量、`static_assert`、递归阶乘/斐波那契（三目 + 递归）、模板/数组大小、`constexpr` 类 `Point`、运行期调用
- `example_cpp14.cpp`：循环版/局部变量版 constexpr 函数、`if`/多 return、constexpr 成员函数修改状态、编译期与运行期求值对比

## 8. 自测

1. `constexpr` 变量和 `const` 变量有什么区别？
2. C++11 的 `constexpr` 函数体有哪些限制？为什么常用递归+三目来写？
3. `constexpr` 函数是不是只能在编译期执行？运行期调用会发生什么？
4. C++11/14 里 `constexpr` 构造函数有什么要求？非静态 `constexpr` 成员函数在 C++11 和 C++14 的 const 默认有什么不同？
5. C++14 相比 C++11 放宽了哪些 `constexpr` 限制？
6. 写出一个用 `constexpr` 计算并作为模板实参的例子。
7. 静态 `constexpr` 数据成员在 C++11/14 中有什么 ODR-use 的坑？
