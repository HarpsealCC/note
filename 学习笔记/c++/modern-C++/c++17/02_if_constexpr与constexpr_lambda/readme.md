# 02 `if constexpr` 与 `constexpr` lambda

> TODO(impl): 理解 `if constexpr` 的编译期分支实现（模板实例化时如何丢弃分支、条件表达式求值、与 SFINAE/重载决议的区别），以及 C++17 `constexpr` lambda 的闭包类型、`constexpr` 调用运算符与常量求值机制

> C++17 让“编译期编程”写起来更自然：
> - `if constexpr`：在模板/编译期条件为真或假时，只实例化/执行其中一个分支
> - `constexpr` lambda：lambda 的调用运算符可以是 `constexpr`，从而在编译期求值（用于 `static_assert`、非类型模板参数等）

## 1. `if constexpr`

### 1.1 基本语法

```cpp
if constexpr (condition) {
    // condition 为 true 时选择
} else if constexpr (condition2) {
    // 前面为 false、condition2 为 true 时选择
} else {
    // 其他情况
}
```

要点：

- `condition` 必须是**编译期常量表达式**（能上下文转换为 `bool`），例如 `std::is_pointer_v<T>`、`sizeof...(rest) > 0`、`N == 0`
- 条件在编译期求值；不是运行时的 `if`
- 在**模板**中，条件为 `false` 的分支**不会被实例化**（discarded statement），因此可以放“只有特定类型 `T` 才合法”的代码
- 在**非模板函数**中，即使条件为 `false`，被丢弃的分支仍然会被完整检查（语法、类型错误照样报错），`if constexpr` 不能替代 `#if 0`
- `if constexpr` 是 C++17 语法，和 C++14 的 `if` 没有关系

### 1.2 根据类型选择代码

```cpp
#include <type_traits>

template <typename T>
auto describe(T value) {
    if constexpr (std::is_pointer_v<T>) {
        return *value;                    // 只有 T 是指针时才实例化
    } else if constexpr (std::is_integral_v<T>) {
        return value + 1;                 // 只有 T 是整数类型时才实例化
    } else {
        return value;                     // 其他类型（如 double、std::string）
    }
}
```

不同 `T` 实例化出的是不同的函数：

- `T = int*`：实例化第一个分支，返回 `int`
- `T = int`：实例化第二个分支，返回 `int`
- `T = double`：实例化最后分支，返回 `double`

注意：`auto` 返回类型会根据**当前实例化中被选中的分支**推导；在每个实例化里只能有一个有效的 `return` 路径（它会被选中）。

C++17 起可以写 `std::is_pointer_v<T>` / `std::is_integral_v<T>`，比 `std::is_pointer<T>::value` 简洁（`::value` 是 C++11 写法；C++14 引入 `_t` 别名模板，C++17 引入 `_v` 变量模板）。

### 1.3 递归模板的终止条件

`if constexpr` 常用于递归模板的 base case，避免递归无限展开：

```cpp
template <int N>
constexpr int factorial() {
    if constexpr (N == 0) {
        return 1;
    } else {
        return N * factorial<N - 1>();
    }
}

static_assert(factorial<0>() == 1);
static_assert(factorial<5>() == 120);
```

`N == 0` 时只实例化 `return 1;` 分支，不会继续实例化 `factorial<-1>`。

### 1.4 可变参数模板：处理最后一个/空参数包

```cpp
template <typename T, typename... Rest>
void print_all(const T& first, const Rest&... rest) {
    std::cout << first;

    if constexpr (sizeof...(rest) > 0) {
        std::cout << ", ";
        print_all(rest...);   // 参数包为空时这一整段不会实例化
    }
}
```

调用 `print_all(1, "two", 3.5);` 输出 `1, two, 3.5`；当 `rest` 为空时，`if constexpr` 为 false，递归调用不会生成，避免要求 `print_all()` 无参版本存在。

## 2. `if constexpr` vs SFINAE / tag dispatch / 重载

| 方式 | 机制 | 优点 | 缺点 |
| --- | --- | --- | --- |
| 重载 | 编译器按参数选择最佳函数 | 简单、自然 | 需要对每种类型写不同重载 |
| SFINAE（`enable_if`/`void_t`） | 替换失败不报错，从候选集移除 | 可参与重载决议、做类型检测 | 语法复杂，错误信息难读 |
| tag dispatch | 用 `std::true_type` / `std::false_type` 重载辅助函数 | 逻辑清晰、兼容 C++11 | 需要多个辅助函数 |
| `if constexpr` | 单个函数体内部编译期选分支 | 集中、直观，模板代码更短 | 只是分支选择，**不改变函数是否参与重载** |

关键区别：

- `if constexpr` **不会把整个函数从重载集中移除**，它只是在函数体内部选分支；如果需要在重载决议阶段排除某个候选，仍然要用 SFINAE / `enable_if`（C++20 可以用 concepts/requires）
- `if constexpr` 的条件必须能编译成常量表达式；如果条件里写了 `value > 0`（运行时值），会编译错误
- 如果条件依赖的类型特征本身需要 SFINAE 来检测（例如“T 是否有 `foo()` 成员”），通常先用 `void_t`/表达式 SFINAE 写出 trait，再用 `if constexpr` 分支；C++20 的 `requires` 表达式会进一步简化
- 丢弃分支的检查规则：非模板中仍会检查；模板中条件为 false 的 discarded branch 不会被实例化

## 3. `constexpr` lambda

### 3.1 基本用法

C++17 起 lambda 的调用运算符可以是 `constexpr`（满足条件时自动成为 `constexpr`，也可以显式写 `constexpr`）：

```cpp
constexpr auto square = [](int x) { return x * x; };
static_assert(square(5) == 25);

constexpr auto square2 = [](int x) constexpr { return x * x; };
static_assert(square2(4) == 16);
```

- `constexpr` lambda 是一个**闭包类型对象**，其 `operator()` 可在常量表达式中调用
- 它**不是“只在编译期运行”**：运行时也可以正常调用；只有在 `static_assert`、`constexpr` 变量、非类型模板参数等要求常量表达式的上下文才会在编译期求值
- C++17 的 lambda 在满足 `constexpr` 函数要求时隐式 `constexpr`；显式 `constexpr` 也能写，便于表达意图

### 3.2 捕获 constexpr 变量

```cpp
constexpr int compute_with_capture(int x) {
    constexpr int base = 10;
    auto add_base = [base](int y) { return y + base; };
    return add_base(x);
}

static_assert(compute_with_capture(5) == 15);
```

- 按值捕获一个 `constexpr` 局部变量后，只要捕获值参与常量表达式，lambda 在编译期调用仍然可用
- 如果捕获的是运行时的普通变量（非 `constexpr`），lambda 不能在 `static_assert` 等常量表达式中求值，但运行时仍可正常使用
- 命名空间作用域的 `constexpr` 变量通常直接使用即可，不需要写捕获列表（捕获静态存储期变量可能产生警告或不符合预期）

### 3.3 泛型 constexpr lambda

```cpp
constexpr auto twice = [](auto x) { return x + x; };
static_assert(twice(21) == 42);
static_assert(twice(10LL) == 20LL);
```

C++17 的泛型 lambda（`auto` 参数，C++14 引入）同样可以是 `constexpr`；不同参数类型实例化出不同的调用运算符。

### 3.4 用作非类型模板参数

```cpp
template <int N>
struct Buffer {
    int data[N];
};

Buffer<square(4)> buf;   // 编译期计算出 16，等价于 Buffer<16>
```

`square` 是 `constexpr` lambda，`square(4)` 在编译期求值为 16，可以作为非类型模板参数。

### 3.5 在 constexpr 函数内部使用 lambda

```cpp
constexpr int poly(int x) {
    auto f = [](int v) { return v * v + 2 * v + 1; };
    return f(x);
}

static_assert(poly(3) == 16);
```

lambda 的 `operator()` 是 `constexpr`，因此可以在 `constexpr` 函数内部参与常量求值；即使不显式写 `constexpr`，C++17 下满足条件也会隐式 `constexpr`。

### 3.6 与 `if constexpr` 结合

泛型 lambda 中也可以使用 `if constexpr` 根据推导出的类型走不同分支：

```cpp
constexpr auto kind = [](auto x) {
    if constexpr (std::is_integral_v<decltype(x)>) {
        return 1;
    } else {
        return 2;
    }
};

static_assert(kind(1) == 1);
static_assert(kind(1.0) == 2);
```

## 4. 常见坑

1. **`if constexpr` 条件写成运行时变量**：如 `if constexpr (n > 0)` 中 `n` 是函数参数，会编译错误；必须是常量表达式。
2. **在非模板中依赖 discarded branch 藏错误**：非模板函数中 `if constexpr (false) { int x = "bad"; }` 仍会报错；`if constexpr` 不是预处理器。
3. **以为 `if constexpr` 能替代 SFINAE**：它不参与重载候选移除；需要“某些类型下该函数不存在”时用 SFINAE/`enable_if` 或 C++20 concepts。
4. **在丢弃分支里使用不完整/非法代码但条件依赖关系没想清楚**：模板中一段代码是否合法取决于实例化时条件，建议用 `std::is_*_v<T>` 等清楚的 trait 写条件。
5. **以为 `constexpr` lambda 只能编译期运行**：它也可以在运行期调用；`constexpr` 表示“可参与常量求值”，不是“强制编译期执行”。
6. **捕获运行时变量后仍要求 `static_assert`**：捕获的值不是常量表达式时，lambda 不能在编译期求值。
7. **忘记 `#include <type_traits>`**：使用 `std::is_pointer_v`、`std::is_integral_v` 等需要 `<type_traits>`。
8. **`constexpr` lambda 的 `mutable`**：`mutable` 会让调用运算符变成非 const，在常量表达式中作为 const 对象调用可能受限；需要修改状态时应重新确认是否真要 constexpr。

## 5. 综合入门示例：trait 继承 + 标签分发 + if constexpr

`example_trait_tag_dispatch.cpp` 用三个小步骤演示三者的配合，代码自包含、无外部依赖。

### 5.1 第 1 步：定义 trait，继承 `std::true_type` / `std::false_type`

```cpp
template <typename T>
struct is_pointer_like : std::false_type {};   // 默认不是指针

template <typename T>
struct is_pointer_like<T*> : std::true_type {}; // 指针偏特化为 true

static_assert(is_pointer_like<int>::value == false);
static_assert(is_pointer_like<int*>::value == true);
static_assert(std::is_same_v<is_pointer_like<int*>::type, std::true_type>);
```

继承 `std::true_type` / `std::false_type` 后，这个 trait 同时拥有：

- `::value`（`true` / `false`），可给 `if constexpr` / `static_assert` 用
- `::type`（`std::true_type` / `std::false_type`），本身也可以作为标签类型
- 由于继承关系，`is_pointer_like<T>{}` 可以隐式转换为对应的 `std::true_type` / `std::false_type`

### 5.2 第 2 步：用标签类型做重载分发（tag dispatch）

```cpp
template <typename T>
void show_impl(T value, std::true_type) {
    std::cout << "pointer -> " << *value << '\n';
}

template <typename T>
void show_impl(T value, std::false_type) {
    std::cout << "value -> " << value << '\n';
}

template <typename T>
void show_tag(T value) {
    show_impl(value, is_pointer_like<T>{});
}
```

传入 `is_pointer_like<int*>{}` 时会匹配 `std::true_type` 重载（转为基类），传入 `is_pointer_like<int>{}` 时匹配 `std::false_type` 重载。

### 5.3 第 3 步：用 `if constexpr` 写同一逻辑

```cpp
template <typename T>
void show_if_constexpr(T value) {
    if constexpr (is_pointer_like<T>::value) {
        std::cout << "pointer -> " << *value << '\n';
    } else {
        std::cout << "value -> " << value << '\n';
    }
}
```

`show_tag` 和 `show_if_constexpr` 对 `int`、`int*` 的行为一致；前者通过重载决议选函数，后者在一个函数体内编译期选分支。

## 6. 编译运行

`if constexpr` 示例：

```bash
g++ -std=c++17 -Wall -Wextra -g example_if_constexpr.cpp -o example_if_constexpr && ./example_if_constexpr
```

`constexpr` lambda 示例：

```bash
g++ -std=c++17 -Wall -Wextra -g example_constexpr_lambda.cpp -o example_constexpr_lambda && ./example_constexpr_lambda
```

trait 继承 + 标签分发 + `if constexpr` 综合示例：

```bash
g++ -std=c++17 -Wall -Wextra -g example_trait_tag_dispatch.cpp -o example_trait_tag_dispatch && ./example_trait_tag_dispatch
```

## 7. 自测

1. `if constexpr` 的条件有什么要求？为什么不能写运行期变量？
2. 为什么模板里的 `if constexpr (false)` 分支可以写不合法的代码，而非模板函数里不行？
3. `if constexpr` 和 SFINAE 的核心区别是什么？什么场景 SFINAE 仍然不可替代？
4. 用 `if constexpr` 写一个递归模板的终止条件（例如 `factorial` 或 `print_all`）。
5. C++17 中 lambda 的调用运算符何时是 `constexpr`？显式写 `constexpr` 的语法是什么？
6. `constexpr` lambda 是否一定在编译期执行？如何验证它在编译期求值？
7. 为什么捕获了普通局部变量的 lambda 不能用于 `static_assert`？

## 8. 进阶索引：c++_template 相关例子（入门后参考）

> 这些是《C++ Templates 第二版》风格的随书代码片段，不是入门材料；先把本章第 5 节的自包含示例看懂，再按需查阅。

- [`boolconstant.hpp`](../../../c++_template/traits/boolconstant.hpp)：手写 `BoolConstant<val>`、`TrueType`、`FalseType`，对应标准库 `std::true_type`/`std::false_type` 的思路
- [`ispointer.hpp`](../../../c++_template/traits/ispointer.hpp)：标准 `std::true_type`/`std::false_type` + 偏特化实现 `IsPointerT<T*>`
- [`issame.hpp`](../../../c++_template/traits/issame.hpp) + [`issame.cpp`](../../../c++_template/traits/issame.cpp)：`IsSameT` 继承 `TrueType`/`FalseType`，再通过 `fooImpl(T, TrueType)` / `fooImpl(T, FalseType)` 重载做标签分发（可直接编译运行）

其余涉及 SFINAE/迭代器萃取/可变参数递归的代码（如 `typeoverload/advance2.hpp`、`advance3.hpp`、`traits/hasbegin.hpp`、`variant/printrec.cpp` 等）依赖较多其他文件，建议学完 `17_类型萃取与SFINAE` 和后续模板章节后再看。
