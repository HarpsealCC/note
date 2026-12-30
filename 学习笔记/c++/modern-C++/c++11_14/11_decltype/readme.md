# 11 decltype（C++11 / C++14）

> TODO(impl): 理解 `decltype`/`decltype(auto)`/`declval` 在编译器类型系统中的实现、值类别编码与尾置返回类型推导

> `decltype` 用来在编译期获取表达式类型，是 `auto`、尾置返回类型、模板返回类型推导、SFINAE/type traits 的基础工具。本章讲 C++11 的 `decltype` 规则与常见用法，以及 C++14 的 `decltype(auto)`。

## 1. 基本概念

```cpp
decltype(expr)
```

- 得到 `expr` 的类型，**不求值**（unevaluated operand）：不会执行函数、不会产生副作用
- 只需要表达式在语法/语义上合法（例如函数只要有声明即可用于 `decltype(f())`，不需要定义）
- 与 `auto` 不同：`decltype` 保留引用和 `const` 等限定符，并会按表达式的**值类别**推导引用类型

## 2. 推导规则（重点）

三条规则（C++11 起）：

1. **不加括号的变量名 / 函数参数名**：结果就是它**声明的类型**
2. **不加括号的类成员访问** `obj.member`：结果就是该成员**声明的类型**
3. **其他表达式**：按值类别决定：
   - 表达式是 lvalue → `T&`
   - 表达式是 xvalue → `T&&`
   - 表达式是 prvalue → `T`（非引用）

```cpp
int x = 0;
int& r = x;
const int cx = 1;
const int& cr = x;

decltype(x)            // int
decltype((x))          // int&（加括号后是 lvalue 表达式，走规则 3）
decltype(r)            // int&（声明类型就是 int&）
decltype(cx)           // const int
decltype(cr)           // const int&
decltype(x + 1)        // int（prvalue）
decltype(std::move(x)) // int&&（xvalue）

struct S { int m = 0; const int cm = 1; };
S s;
decltype(s.m)          // int（规则 2：成员声明类型）
decltype((s.m))        // int&（规则 3：lvalue）
decltype(s.cm)         // const int
decltype((s.cm))       // const int&
```

对函数调用表达式也适用：

```cpp
int& lref_fn();
int&& rref_fn();
int val_fn();

decltype(lref_fn())  // int&
decltype(rref_fn())  // int&&
decltype(val_fn())   // int
```

### `decltype` vs `auto`

```cpp
int x = 0;
int& r = x;
const int cx = 1;

auto a = x;          // int
auto b = r;          // int（auto 丢弃引用）
auto& c = r;         // int&
auto d = cx;         // int（auto 丢弃顶层 const）

decltype(x)          // int
decltype(r)          // int&（保留引用）
decltype(cx)         // const int（保留 const）
```

`auto` 类似于模板参数推导（默认去引用/去顶层 const）；`decltype` 完全按表达式规则来。

## 3. 常见使用场景

### 3.1 定义类型别名

```cpp
std::vector<int> v;
using SizeType = decltype(v.size());     // std::vector<int>::size_type
using ElemType = decltype(*v.begin());   // int&（迭代器解引用是 lvalue！）
```

注意 `decltype(*it)` 通常是引用类型，要拿元素本身类型常需 `std::remove_reference` / `std::decay`。

### 3.2 尾置返回类型（C++11）

当返回类型依赖函数参数、而参数还没进入作用域时，用 `auto f(...) -> decltype(...)`：

```cpp
template <typename T, typename U>
auto add(T&& a, U&& b) -> decltype(std::forward<T>(a) + std::forward<U>(b)) {
    return std::forward<T>(a) + std::forward<U>(b);
}
```

- `add(1, 2)` 返回 `int`
- `add(std::string("a"), std::string("b"))` 返回 `std::string`
- 参数在尾置返回类型中已经可以被引用；如果用前置返回类型，参数名不在作用域里

### 3.3 `std::declval`（`<utility>`）

在**不求值上下文**中“假装”有一个 `T` 类型的表达式（通常用于 `decltype`/`sizeof`）：

```cpp
template <typename T>
T&& declval();  // 只有声明，不能在运行期调用

using SumType = decltype(std::declval<int>() + std::declval<double>());  // double
using RefType = decltype(std::declval<T&>());  // T&（若 T = int 则 int&）
```

常用于：
- 拼接模板表达式类型：`decltype(declval<T>() + declval<U>())`
- 类型探测/SFINAE（例如前面 `enable_shared_from_this` 源码剖析中的 `__esft_base_t` 用 `std::declval<_Yp*>()`）
- 配合 `std::void_t` 做“表达式是否合法”的检测

### 3.4 容器/迭代器推导元素类型

```cpp
template <typename Container>
auto first_value(Container& c) -> decltype(c[0]) {
    return c[0];
}
```

## 4. C++14 `decltype(auto)`

### 变量

`decltype(auto)` 用 `decltype` 的规则推导变量类型（区别于 `auto` 的去引用）：

```cpp
int x = 10;
decltype(auto) a = x;    // int
decltype(auto) b = (x);  // int&（(x) 是 lvalue）
b = 20;                  // 修改 x
```

### 返回类型

```cpp
decltype(auto) by_value(int v) { return v; }        // 返回 int
int& passthrough(int& x) { return x; }
decltype(auto) by_ref(int& x) { return (x); }       // 返回 int&（(x) 是 lvalue）
decltype(auto) by_ref2(int& x) { return x; }        // x 声明类型是 int& -> 也返回 int&
```

对比 `auto` 返回类型：`auto f(int& x) { return x; }` 会丢掉引用返回 `int`；`decltype(auto)` 可保留引用。

### 坑：`decltype(auto)` + `return (...)` 悬空引用

```cpp
decltype(auto) bad() {
    int local = 42;
    return (local);   // 推导为 int&，返回局部变量引用 -> 悬空！
}
```

- `return local;` → `decltype(local)` 是 `int` → 返回值（安全）
- `return (local);` → 括号使其成为 lvalue → `decltype((local))` 是 `int&` → 返回引用（悬空）
- 局部变量、临时对象一定要避免 `return (x)` 这种写法

### 其他

- `std::vector<int> v{1,2,3}; decltype(auto) e = v[0];` → `int&`（`v[0]` 是 lvalue），可直接修改 `v[0]`
- C++11/14 中 lambda 表达式不能出现在 `decltype` 等不求值上下文中（该项限制在 C++20 放开）
- `decltype` 会做语法和访问检查，表达式非法仍然编译错误（不是“完全不检查”）

## 5. 编译运行

```bash
g++ -std=c++11 -Wall -Wextra -g example_cpp11.cpp -o example_cpp11 && ./example_cpp11
g++ -std=c++14 -Wall -Wextra -g example_cpp14.cpp -o example_cpp14 && ./example_cpp14
```

- `example_cpp11.cpp`：`decltype` 三条规则、`decltype` vs `auto`、不求值演示、成员访问括号差异、函数返回引用/值、类型别名、尾置返回类型 + `std::forward`/`std::declval`、`remove_reference`
- `example_cpp14.cpp`：`decltype(auto)` 变量、返回类型（值 vs 引用）、`return x` vs `return (x)`、修改外部对象、悬空引用反例说明

## 6. 自测

1. `decltype(x)` 和 `decltype((x))` 有什么区别？
2. `decltype(obj.member)` 和 `decltype((obj.member))` 呢？
3. 写出 `decltype` 的三条推导规则；xvalue 表达式推导成什么？
4. `auto` 和 `decltype` 在推导引用和 const 时有什么不同？
5. 什么时候需要尾置返回类型 `auto f(...) -> decltype(...)`？
6. `std::declval` 的作用是什么？为什么它不能真正被调用？
7. `decltype(auto)` 返回值时，`return x;` 和 `return (x);` 有什么危险区别？
