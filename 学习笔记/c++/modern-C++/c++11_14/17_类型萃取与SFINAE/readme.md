# 17 类型萃取与 SFINAE（C++11 / C++14）

> TODO(impl): 理解 libstdc++ `type_traits`/`enable_if` 实现、SFINAE 替换失败与重载决议的内部机制，以及 C++20 concepts 如何取代 SFINAE

> 类型萃取（type traits）在编译期查询/变换类型；SFINAE 是在编译期根据表达式/类型是否合法来启用或禁用重载。二者是标准库实现、`enable_shared_from_this` 源码、模板库（muduo/folly/stl）读源码的基本功。
> 配套阅读：已有笔记 [`../../c++_template/traits/`](../../c++_template/traits/)（`isvalid.hpp`、`hasmember.hpp`、`hastype.hpp`、`hasplus.hpp`、`hasbegin.hpp`、`decay.hpp`、`ifthenelse.hpp` 等）和 [`../../c++_template/utils/`](../../c++_template/utils/)（`traits1.cpp`、`traits2.cpp`、`isconstructible.cpp`）。

## 1. `std::type_traits` 基础

头文件 `<type_traits>`，所有萃取结果通常是 `std::integral_constant<bool, ...>` 派生（`true_type` / `false_type`），通过 `Trait<T>::value` 取布尔值。

### 常见类型

```cpp
#include <type_traits>

std::is_same<T, U>::value          // 类型是否相同
std::is_integral<T>::value         // 是否整数
std::is_pointer<T>::value          // 是否指针
std::is_const<T>::value            // 是否 const
std::is_constructible<T, Args...>::value  // 能否用 Args 构造 T
std::is_convertible<From, To>::value      // 能否隐式转换
std::is_nothrow_move_constructible<T>::value // 是否 nothrow 移动构造（见 08 章）
```

### 类型变换

```cpp
std::remove_reference<T>::type       // 去引用（见 01 章）
std::remove_cv<T>::type              // 去 const/volatile
std::decay<T>::type                  // 去引用 + 去 cv + 数组/函数退化
std::add_pointer<T>::type
std::conditional<Cond, T, F>::type   // 编译期 if/else 选类型
```

### C++11/14 写法差异（重要）

- `Trait<T>::value`：C++11/14 通用；**`_v` 变量模板（`is_same_v` 等）是 C++17**，C++11/14 不要写
- `_t` 别名（`remove_reference_t<T>`、`decay_t<T>`、`enable_if_t<...>`）是 **C++14**；C++11 要写 `typename Trait<T>::type`
- `std::void_t` 是 **C++17**；C++11/14 自己写：
  ```cpp
  template <typename...>
  using void_t = void;
  ```

```cpp
static_assert(std::is_same<std::remove_reference<int&>::type, int>::value, "");
static_assert(std::is_same<std::remove_reference_t<int&>, int>::value, "");  // C++14

using Chosen = std::conditional<(sizeof(int) == 4), int, long>::type;
```

## 2. 自定义萃取：`void_t` 检测惯用法

利用 SFINAE 探测某个类型/表达式是否存在：

```cpp
template <typename...>
using void_t = void;   // C++11/14 自定义

// 检测 T::value_type 是否存在
template <typename T, typename = void>
struct has_value_type : std::false_type {};

template <typename T>
struct has_value_type<T, void_t<typename T::value_type>> : std::true_type {};

// 检测 const T& 是否有 size() 成员函数
template <typename T, typename = void>
struct has_size : std::false_type {};

template <typename T>
struct has_size<T, void_t<decltype(std::declval<const T&>().size())>> : std::true_type {};

// 检测 T + U 表达式是否合法（declval + decltype）
template <typename T, typename U, typename = void>
struct can_add : std::false_type {};

template <typename T, typename U>
struct can_add<T, U, void_t<decltype(std::declval<T>() + std::declval<U>())>>
    : std::true_type {};
```

- `std::declval<T>()` 位于 `<utility>`，只在 `decltype`/`sizeof` 等不求值上下文里使用（见 11 章）
- 检测表达式不合法 → `void_t<...>` 替换失败 → 退回主模板 `false_type`
- 配套阅读：`../../c++_template/traits/isvalid.hpp`、`hasmember.hpp`、`hastype.hpp`、`hasplus.hpp`、`hasbegin.hpp`

## 3. SFINAE

**SFINAE = Substitution Failure Is Not An Error**：模板实参替换过程中，如果某个候选的替换失败发生在“立即上下文”中，就把这个候选从重载集中移除，而不是编译错误。

### 3.1 `std::enable_if`

最常用的 SFINAE 工具：

```cpp
template <typename T>
typename std::enable_if<std::is_integral<T>::value, T>::type
twice(T x) {
    return x * 2;   // 只对整型启用
}

// C++14 可简写
template <typename T>
std::enable_if_t<std::is_integral<T>::value, T>
twice14(T x) { return x * 2; }
```

常见位置：
- **返回类型**：`enable_if<cond, Result>::type`
- **模板参数默认值**：
  ```cpp
  template <typename T, typename std::enable_if<std::is_pointer<T>::value, int>::type = 0>
  void only_pointer(T) {}
  ```
- **返回类型的表达式检测**：
  ```cpp
  template <typename T>
  auto get_size(const T& x) -> decltype(x.size()) { return x.size(); }
  ```
  若 `T` 没有 `size()`，这个候选被 SFINAE 移除；可以再提供一个 `enable_if<!has_size<T>::value>` 的备用重载。

### 3.2 SFINAE 选择重载

```cpp
template <typename T>
typename std::enable_if<has_size<T>::value, std::size_t>::type
get_size(const T& x) { return x.size(); }

template <typename T>
typename std::enable_if<!has_size<T>::value, std::size_t>::type
get_size(const T&) { return 0; }

get_size(std::vector<int>{});   // 调第一个
get_size(42);                    // 调第二个
```

### 3.3 Tag dispatch（标签分派）

用 `true_type`/`false_type` 重载在编译期分支（C++17 `if constexpr` 之前的常用手段）：

```cpp
template <typename T>
void print_type_impl(T, std::true_type) {
    std::cout << "integral\n";
}
template <typename T>
void print_type_impl(T, std::false_type) {
    std::cout << "not integral\n";
}

template <typename T>
void print_type(T v) {
    print_type_impl(v, std::is_integral<T>{});   // 编译期选择
}
```

### 3.4 常见坑

1. **只有“立即上下文”中的替换失败才 SFINAE**：函数体内部实例化失败（比如调用了不存在的方法）是硬错误
2. 访问私有成员导致的失败不总是被 SFINAE 掉；检测成员时要确保语境正确
3. 多个 SFINAE 重载可能同时匹配造成二义；条件要互斥（如 `cond` / `!cond`）
4. `enable_if` 依赖模板参数推导；如果模板参数没参与推导或不依赖，会得不到预期结果
5. `std::is_convertible`、`std::is_constructible` 等本身在不可访问/歧义时可能是 false 或触发硬错误，按标准语义使用
6. C++17 `if constexpr`、C++20 concepts/requires 会大幅简化/取代 SFINAE，但读标准库和老代码仍必须能看懂

## 4. 与前面章节的联系

- `enable_shared_from_this` 源码剖析：`__has_esft_base` 用 `decltype` + ADL + `void_t` 做 SFINAE 探测（见 `02_智能指针/`）
- `08_移动语义与noexcept`：`std::is_nothrow_move_constructible`、`move_if_noexcept`
- `11_decltype`：`decltype` + `std::declval` 是表达式 SFINAE 的基础
- `16_模板基础`：偏特化/重载是 traits 和 SFINAE 的载体
- 编译期多态（归档到第二阶段 C++17）：重载派发、CRTP 等静态多态设计

## 5. 编译运行

```bash
g++ -std=c++14 -Wall -Wextra -g example.cpp -o example && ./example
```

`example.cpp` 覆盖：`is_same`/`is_integral`/`remove_reference`/`decay`/`conditional`、自定义 `void_t` 检测 `has_value_type`/`has_size`/`can_add`、`enable_if` 返回类型与模板参数、表达式 SFINAE `decltype(x.size())`、SFINAE 重载分派、tag dispatch。

## 6. 自测

1. `std::is_same<T,U>::value` 和 `std::is_same_v<T,U>` 在 C++11/14 中哪个可用？`_t` 别名是什么标准引入的？`std::void_t` 呢？
2. 用 `void_t` 写一个 `has_size<T>` 检测。
3. SFINAE 的“立即上下文”是什么意思？哪些错误不会被 SFINAE 掉？
4. `std::enable_if` 可以放在哪些位置？各有什么适用场景？
5. 写一个 `get_size`，对 `std::vector` 返回 `size()`，对其他类型返回 0（用 SFINAE 或 tag dispatch）。
6. `decltype(std::declval<T>().foo())` 这种表达式 SFINAE 如何工作？
7. 什么是 tag dispatch？和 C++17 `if constexpr` 相比有什么优缺点？
