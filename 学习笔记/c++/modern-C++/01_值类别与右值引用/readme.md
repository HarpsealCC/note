# 01 值类别与右值引用

## 1. 值类别（value category）

C++ 的每个表达式都有一个值类别，决定它能怎么被使用、能绑定到什么引用上。

C++11 之后分为三种：

| 类别 | 说明 | 例子 |
| --- | --- | --- |
| lvalue（左值） | 有名字、有确定地址，可以取地址 | 变量 `x`、`*p`、`a[0]`、`++x`、返回左值引用的函数调用 |
| xvalue（将亡值） | 有地址但资源即将被"搬走"，是"右值"的一种 | `std::move(x)`、返回右值引用的函数调用、`static_cast<T&&>(x)` |
| prvalue（纯右值） | 字面量、临时对象，没有确定地址 | `42`、`x + 1`、`std::string("hi")`、返回非引用的函数调用 |

记忆方式：**lvalue + xvalue = glvalue（有地址）**，**xvalue + prvalue = rvalue（可以移动）**。

### 关键规则

1. **有名字的变量永远是 lvalue**，哪怕它的类型是右值引用 `T&&`。
   ```cpp
   int&& r = 1;
   // r 本身是 lvalue，取地址 &r 合法
   ```
2. `std::move` **不移动任何东西**，它只是一个 `static_cast<T&&>`，把表达式转成 xvalue。
3. 右值引用能绑定到右值，不能绑定到左值：
   ```cpp
   int&& a = 1;   // ok
   int x = 1;
   int&& b = x;   // 编译错误
   ```
4. **const 左值引用是"万能接收者"**：`const T&` 可以绑定到左值和右值，但它不能修改，也无法触发移动语义。
5. 取名/带括号对值类别的影响：
   - `decltype(x)` → `int`（变量声明的类型）
   - `decltype((x))` → `int&`（带括号的表达式是 lvalue）
   - `auto&&` / 模板 `T&&` 是"万能引用"（forwarding reference），推导规则见第 2.3 节。

### 常见误区：xvalue 不是“给对象换了个类别”

- **值类别属于表达式，不属于对象/变量**：同一个对象 `x`，写 `x` 是 lvalue 表达式，写 `std::move(x)` 是 xvalue 表达式；对象本身没有变成“将亡对象”。
- 程序员不能“定义”新的值类别（lvalue/xvalue/prvalue 是语言标准规定的），但**可以通过 `std::move` / `static_cast<T&&>` 把一个左值表达式转成 xvalue 表达式**，表达“我不再需要它的原值，允许把资源搬走”。
- `std::move` 本身既不移动也不销毁对象，它只是类型转换；真正搬资源的是随后被选中的移动构造/移动赋值。对 `int` 这类标量，`std::move(i)` 之后依然只是拷贝（没有可偷的资源）。
- 被 move 后的对象仍然存在，处于 **valid but unspecified state**：可以析构、重新赋值，但不应依赖它原来的值（除非类型有明确约定）。
- xvalue 不一定来自 `std::move`：返回 `T&&` 的函数调用、访问右值对象的非静态成员、对右值容器做 `operator[]` 等也会产生 xvalue；反过来，prvalue 在绑定引用/访问成员等场景会被“物化”成临时对象，此时具体对象以 xvalue 形式被使用。

## 2. `std::move` 与 `std::forward`

### 2.0 前置知识：`std::remove_reference` 与 `std::remove_reference_t`

`<type_traits>` 里的类型萃取（type trait），**编译期**去掉类型的引用部分：

- `std::remove_reference<T>::type`：如果 `T` 是 `U&` 或 `U&&`，结果类型是 `U`；否则就是 `T` 本身。它是一个带 `::type` 的类模板（C++11 风格）。
- `std::remove_reference_t<T>`：`typename std::remove_reference<T>::type` 的别名模板（C++14 起），写法更短，二者等价。

```cpp
#include <type_traits>

static_assert(std::is_same_v<std::remove_reference_t<int&>, int>);
static_assert(std::is_same_v<std::remove_reference_t<int&&>, int>);
static_assert(std::is_same_v<std::remove_reference_t<const int&>, const int>);  // 只去引用，保留 const
static_assert(std::is_same_v<std::remove_reference_t<int>, int>);               // 非引用类型不变
// std::remove_reference<int&>::type 与上面 remove_reference_t<int&> 相同，都是 int
```

在本节里的两个用途：

1. **`std::move`**：`std::move(x)` 形参是万能引用 `T&&`，传左值 `int a` 时 `T = int&`。如果直接写 `static_cast<T&&>` 会折叠回 `int&`，还是左值；先 `remove_reference_t<T>` 得到 `int`，再 `&&` 得到 `int&&`，才能无条件转成 xvalue。
2. **`std::forward`**：`remove_reference_t<T>&` 把 `T`（可能是 `U&` 或 `U`）统一规范化成 `U&`，作为普通左值引用参数可以绑定 `arg` 这个左值表达式；返回值再用 `static_cast<T&&>` 靠引用折叠还原左右值。

> 注意：`remove_reference` 只去引用，不去 `const`/`volatile`。需要同时去 cv 时用 `std::remove_cvref_t<T>`（C++20）。

### 2.1 `std::move`

```cpp
std::move(x)   ≈ static_cast<std::remove_reference_t<T>&&>(x)
```

它本身零开销，只是把表达式转成 xvalue；之后得操作会由编译器匹配参数来选择合适的函数来进行处理，
真正的"搬资源"发生在随后调用的**移动构造/移动赋值**里。


### 2.2 完美转发要解决的问题

```cpp
void target(int&);        // 左值
void target(const int&);  // const 左值
void target(int&&);       // 右值

template <typename T>
void wrapper(T&& arg) {
    target(arg);          // 错：arg 有名字，是 lvalue，右值信息丢失！
}
```

- 直接 `target(arg)`：即使实参是右值，形参 `arg` 本身也是 lvalue，永远匹配 `int&` / `const int&`
- 写 `target(std::move(arg))`：左值实参也会被当成右值转走（语义错误）
- **完美转发**：把实参的**值类别和 const 属性原样**转发给下一层函数

### 2.3 万能引用（forwarding reference）与引用折叠

**写法**：模板参数 `T` 紧跟着 `&&`，并且调用时 `T` 由实参推导：

```cpp
template <typename T>
void f(T&& x);        // 万能引用

auto&& y = expr;      // auto&& 同理
```

标准术语叫 **forwarding reference**（“万能引用”是 Scott Meyers 的叫法）。之所以“万能”，不是指它能接受任意类型，而是指在**同一个函数模板**里它能同时接左值和右值，并把实参原本的“左值/右值 + const”信息编码进 `T` 中：

- 传**左值** `int a`：`T` 推导为**左值引用** `int&` → 形参 `T&&` 展开为 `int& &&`，按引用折叠变成 `int&`（左值引用）
- 传**右值** `42`：`T` 推导为**非引用** `int` → 形参 `T&&` 直接就是 `int&&`（右值引用，不涉及折叠）

**引用折叠**：C++ 没有“引用的引用”，但模板推导/别名可能出现 `T& &&` 这种形式，标准规定折叠规则：

- 只要其中一个是 `&`，结果就是 `&`：`T& &&` → `T&`，`T&& &` → `T&`，`T& &` → `T&`
- 只有 `&& &&` 才是右值引用：`T&& &&` → `T&&`

推导结果：

| 实参 | 推导 `T` | 形参 `T&&` 展开 | 折叠结果 |
| --- | --- | --- | --- |
| 左值 `int a` | `int&`（左值引用） | `int& &&` | `int&` |
| const 左值 `const int ca` | `const int&` | `const int& &&` | `const int&` |
| 右值 `42` 或 `std::move(a)` | `int`（非引用） | `int&&` | `int&&`（无需折叠） |

> 对比 `const T&`：它也能接左值和右值，但 `T` 总是被推导成非引用（或 const 引用）且形参永远是 `const T&`，**左右值信息丢失**，所以没法再原样转发出去。万能引用保留了这份信息，这正是它能“万能转发”的原因。

**不是万能引用的常见情况**：
- `const T&&`：带了 const，不能再折叠成左值引用
- `T` 不参与推导：`void f(std::vector<T>&& v)`、类模板 `template <class T> class X { void f(T&&); };`（T 由类模板固定）
- 显式指定模板实参：`f<int>(a)`（没有推导）
- 普通（非模板）函数的 `int&&` 参数

### 2.4 `std::forward` 原理与用法

```cpp
template <typename T>
T&& forward(std::remove_reference_t<T>& arg) noexcept {
    return static_cast<T&&>(arg);
}

template <typename T>
void wrapper(T&& arg) {
    target(std::forward<T>(arg));  // 左值→左值，const 左值→const 左值，右值→右值
}
```

为什么函数签名长这样：

- `std::forward<T>(arg)` 的 `T` 是**外层 `wrapper` 推导出来的 `T`**（可能是 `int&` 也可能是 `int`），必须显式传入，`forward` 自己不推导。
- 形参写成 `std::remove_reference_t<T>&`：先把 `T` 去掉引用得到基础类型 `U`，形参就是普通的 `U&`（左值引用）。因为传进来的 `arg` 是一个**有名字的变量**，它是左值表达式；如果形参只写 `T&&`，在 `T = int` 时就是 `int&&`，反而绑定不了 `arg` 这个左值。写成 `U&` 既能绑定左值，又不会拷贝。
- 返回值 `static_cast<T&&>(arg)` 利用引用折叠：
  - `T = int&`（原实参是左值）：`T&&` 折叠为 `int&` → `static_cast<int&>` → 返回左值引用，保持 lvalue
  - `T = int`（原实参是右值）：`T&&` 就是 `int&&` → `static_cast<int&&>` → 返回右值引用，保持 rvalue
- 和 `std::move` 一样，`std::forward` 本身不产生指令，只是条件类型转换；区别是 `std::move` 无条件变右值，`std::forward<T>` 根据 `T` 决定保持左值还是右值
- 典型应用：`emplace_back`、`make_unique`、工厂函数等把参数原样透传给构造函数

### 2.5 完美转发常见坑

- 只有 `T` 参与推导的 `T&&` 才是万能引用；`void f(const T&&)`、显式 `wrapper<int>(a)` 都是普通右值引用
- 同一参数只 `forward` 一次（比如先打日志再 forward，可能已经被移动）
- 想真正移动一个左值用 `std::move`；`std::forward<T>` 在 `T = int&` 时仍保持左值
- 花括号初始化列表 `{1, 2, 3}` 不能推导 `T&&`
- 类模板里的万能引用构造函数容易"劫持"拷贝/移动构造函数（同类型非 const 左值会精确匹配 `T&&`），需要 concepts / `enable_if` 加约束

## 3. 为什么需要右值引用

- 减少拷贝：临时对象/即将销毁的对象可以把资源（堆内存、文件句柄）直接"偷"过来
- 支撑移动构造/移动赋值、完美转发、unique_ptr 的转移语义

## 4. 编译运行

```bash
g++ -std=c++20 -Wall -Wextra -g example.cpp -o example && ./example
```

## 5. 自测

1. `int x = 0;` 中 `x`、`x + 0`、`std::move(x)`、`++x`、`x++` 分别是什么值类别？
2. `void f(std::string&& s)` 里直接写 `use(s);` 会调用哪个重载？为什么？怎么修正？
3. `std::move(x)` 执行后 `x` 一定能用吗？为什么？
4. 为什么 `const T&` 能绑定右值，但它不是万能方案？
5. `std::move` 和 `std::forward` 的区别？什么时候用哪个？
6. `template <class T> void f(T&& x)` 传入左值 `int a` 时，`T` 和形参类型分别是什么？传入 `42` 呢？
7. 为什么类模板里的万能引用构造函数可能劫持拷贝构造函数？如何避免？
