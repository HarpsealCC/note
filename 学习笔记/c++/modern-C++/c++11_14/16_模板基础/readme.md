# 16 模板基础（C++11 / C++14）

> TODO(impl): 理解模板实例化与两阶段名字查找、依赖名/`typename`/`template` 处理、偏特化偏序选择算法与可变参数模板展开

> 模板是 C++ 泛型编程和编译期多态的基础。本章只讲 C++11/14 范围内的基础：函数模板/类模板、推导、特化、非类型参数、成员模板、可变参数模板、依赖名等。
> 配套阅读：已有笔记 [`../../c++_template/basics/`](../../c++_template/basics/)（《C++ Templates 第二版》随书例子），以及 [`../17_类型萃取与SFINAE/`](../17_类型萃取与SFINAE/readme.md)（traits/SFINAE）；CRTP/静态派发等编译期多态专题归到第二阶段 C++17。

## 1. 函数模板与类模板

### 函数模板

```cpp
template <typename T>
T max_value(T a, T b) {
    return a > b ? a : b;
}

max_value(1, 2);                 // T = int
max_value(1.5, 2.5);             // T = double
max_value(std::string("a"), std::string("b"));  // T = std::string
max_value<double>(1, 2);         // 显式指定 T = double
```

- `template <typename T>` 与 `template <class T>` 等价（推荐 `typename` 更语义清晰）
- 模板实参推导：按实参类型推导 `T`，数组/函数参数会退化（decay）；`const`/引用在按值参数上会被去掉
- 模板**定义通常必须放在头文件**（需要实例化代码可见）；或用显式实例化
- 模板可以重载、可以和普通函数共存；重载决议参与推导后的比较
- 函数模板**不能偏特化**，需要特化时用重载或类模板偏特化

> 配套阅读：`../../c++_template/basics/max1.hpp`、`max3val.cpp`、`max3ref.cpp`、`maxauto.hpp`、`maxdecltype.hpp`

### 类模板

```cpp
template <typename T>
class Stack {
    std::vector<T> data_;
public:
    void push(const T& v) { data_.push_back(v); }
    void pop() { data_.pop_back(); }
    bool empty() const { return data_.empty(); }
};

Stack<int> s;
s.push(1);
```

- 使用类模板必须显式给出模板实参（C++17 CTAD 后置）
- 类模板的成员函数在类外定义需要重复模板声明：
  ```cpp
  template <typename T>
  void Stack<T>::push(const T& v) { data_.push_back(v); }
  ```
- 类模板的静态成员每个实例化类型各一份
- 成员函数只有被使用时才会实例化（延迟实例化）

> 配套阅读：`../../c++_template/basics/stack1.hpp`、`stack3.hpp`、`stack1test.cpp`

## 2. 非类型模板参数与默认模板实参

```cpp
template <int N>
struct FixedBuffer {
    int data[N]{};
    constexpr int size() const { return N; }
};

FixedBuffer<16> buf;

template <typename T = int, int N = 10>
struct Defaulted { T data[N]; };
```

- 非类型模板参数可以是整型、枚举、指针/引用（C++11/14 限制），不能是浮点/字符串字面量（C++17/20 放宽）
- **默认模板实参**：类模板 C++98 支持；函数模板的默认模板实参是 C++11 新增
  ```cpp
  template <typename T = int>
  T zero() { return T(); }
  zero();      // T = int
  zero<double>();
  ```
- 非类型参数使模板实例化在编译期不同（`FixedBuffer<16>` 和 `FixedBuffer<32>` 是不同类型）

## 3. 全特化与类模板偏特化

### 全特化（explicit specialization）

主模板的某一组具体实参完全写死，不再保留模板参数：

```cpp
template <typename T>
struct TypeName {
    static const char* name() { return "unknown"; }
};

template <>
struct TypeName<int> {                 // 全特化：T 固定为 int，没有可推导参数
    static const char* name() { return "int"; }
};
```

### 偏特化（partial specialization）

**本质：偏特化仍然是一个泛化模板**——它有自己的 `template<...>` 参数，不是某一个具体类型；只是在主模板的 `T` 上规定了**更具体的匹配条件/模式**（例如指针 `T*`、引用 `T&`/`T&&`、顶层 `const T`、数组 `T[N]`/`T[]`、函数指针 `R(*)(Args...)`、某个模板实例 `vector<T, Alloc>` 等），仍保留一部分泛化能力。

```cpp
template <typename T>
struct TypeName {                      // 主模板（primary template）
    static const char* name() { return "unknown"; }
};

template <typename T>
struct TypeName<T*> {                  // 偏特化：匹配所有指针，T 仍可变化
    static const char* name() { return "pointer"; }
};

template <typename T>
struct TypeName<T&> {                  // 匹配左值引用
    static const char* name() { return "lvalue ref"; }
};

template <typename T>
struct TypeName<T&&> {                 // 匹配右值引用
    static const char* name() { return "rvalue ref"; }
};

template <typename T>
struct TypeName<const T> {             // 匹配顶层 const
    static const char* name() { return "const T"; }
};

template <typename T, std::size_t N>
struct TypeName<T[N]> {                // 匹配已知长度数组
    static const char* name() { return "array T[N]"; }
};

template <typename T>
struct TypeName<T[]> {                 // 匹配未知长度数组
    static const char* name() { return "array T[]"; }
};

template <typename R, typename... Args>
struct TypeName<R (*)(Args...)> {      // 匹配函数指针（Args... 用可变参数模板）
    static const char* name() { return "function pointer"; }
};

template <typename T, typename Alloc>
struct TypeName<std::vector<T, Alloc>> {  // 匹配某模板的实例化
    static const char* name() { return "vector<T, Alloc>"; }
};
```

多参数类模板也可以只固定其中一部分：

```cpp
template <typename T, typename U>
struct Pair {};

template <typename T>
struct Pair<T, int> {};                // 第二个参数固定为 int，第一个仍泛化
```

### 选择规则

实例化 `TypeName<X>` 时：

1. 若有**全特化**完全匹配 -> 选全特化
2. 否则在所有匹配的偏特化中选**最特化**的那个（偏序/partial ordering：匹配范围更窄的更优）
3. 多个偏特化都能匹配且互不比较（incomparable）-> **二义性编译错误**
4. 都不匹配 -> 回退主模板

例如：

```cpp
template <typename T, typename U>
struct X<T*, U> {};      // 匹配：第一个参数是指针
template <typename T, typename U>
struct X<T, U*> {};      // 匹配：第二个参数是指针

X<int*, int*> x;         // 两个偏特化都匹配且无法比较谁更特化 -> 二义性错误
```

而 `TypeName<const int*>` 命中 `T*`（`T = const int`，指向 const int 的指针，顶层不是 const），`TypeName<const int>` 命中 `const T`，`TypeName<int[4]>` 命中 `T[N]`，`TypeName<int(*)(int, double)>` 命中函数指针偏特化。

### 限制与注意

- **只能特化类模板**（C++14 起变量模板也支持；别名模板不能偏特化/全特化）
- **函数模板不能偏特化**，只能用重载实现类似效果；函数模板可以全特化，但一般也建议用重载代替
- 偏特化模板参数必须能从其模式中推导出来（例如 `template <class T, class U> struct X<T*>` 中 U 未出现在模式里，非法）
- 偏特化之间要注意覆盖关系，避免二义性
- 偏特化最典型应用：**类型萃取**（`std::remove_reference`、`std::is_pointer`、迭代器 traits、`std::unique_ptr<T[]>` 的特化等），见 [`../17_类型萃取与SFINAE/readme.md`](../17_类型萃取与SFINAE/readme.md)

> 配套阅读：`../../c++_template/basics/arrays.hpp`、`arrays.cpp`（数组/指针/引用的偏特化实践）

## 4. 成员函数模板与依赖名

```cpp
template <typename T>
class Converter {
    T value_;
public:
    explicit Converter(T v) : value_(v) {}

    template <typename U>
    U convert() const { return static_cast<U>(value_); }
};

Converter<double> c(3.14);
int i = c.convert<int>();
```

**依赖名（dependent name）的两个关键字**：

```cpp
template <typename T>
struct Wrapper {
    // T::value_type 是依赖类型：必须加 typename 告诉编译器这是类型
    typename T::value_type value;

    void call() {
        // 如果 t_.template foo<int>() 依赖模板成员函数，需加 template
        // t_.template foo<int>();
    }
};
```

- `typename T::type`：访问依赖类型的嵌套类型必须写 `typename`
- `obj.template func<U>()`：调用依赖类型的成员模板时用 `template` 消歧义
- 其他细节参考 `../../c++_template/names/`、`inherit/`、`specialmemtmpl*`

> 配套阅读：`../../c++_template/basics/specialmemtmpl1.cpp`、`specialmemtmpl2.hpp`、`specialmemtmpl3.cpp`

## 5. 可变参数模板（C++11）

```cpp
template <typename... Args>
void print_all(Args... args) {
    std::cout << "count = " << sizeof...(args) << '\n';
    // C++11/14 用递归展开（C++17 有折叠表达式）
    print_impl(args...);
}

void print_impl() {}                        // 递归终止

template <typename T, typename... Rest>
void print_impl(const T& first, const Rest&... rest) {
    std::cout << first << ' ';
    print_impl(rest...);                    // 展开参数包
}

print_all(1, 2.5, "hi");                    // count = 3
```

- `typename... Args` / `class... Args` 模板参数包；`Args... args` 函数参数包
- `sizeof...(args)` 编译期得到参数个数
- 展开：`func(args...)` 递归/逐个展开；C++11 中常用递归函数或初始化列表技巧
- `std::forward<Args>(args)...` 完美转发参数包（见 01 章）；`make_unique`/`emplace_back` 就是例子
- C++17 折叠表达式（`(args + ...)`）、`if constexpr` 后置

> 配套阅读：`../../c++_template/basics/varprint1.hpp`、`foreach.hpp`、`foreachinvoke.hpp`、`invoke.hpp`、`invokeret.hpp`

## 6. 模板别名与模板模板参数（了解）

```cpp
template <typename T>
using Vec = std::vector<T>;          // 模板别名（C++11）

Vec<int> v;
```

- 模板模板参数：`template <template <typename> class Container> class X {};`（了解即可；标准库如 `std::unique_ptr<T, D>`、allocator 模板参数常见）
- 模板与前面章节：`unique_ptr<T, Deleter>`、`initializer_list<T>`、`std::function<...>`、迭代器/容器、`decltype`/`constexpr`/`static_assert` 都依赖模板
- 编译期多态（CRTP、静态派发、重载多态）归到第二阶段 C++17 专题

## 7. 编译运行

```bash
g++ -std=c++14 -Wall -Wextra -g example.cpp -o example && ./example
```

`example.cpp` 覆盖：函数模板推导/显式实参、类模板、非类型模板参数与默认模板实参、全特化/偏特化、成员函数模板、`typename` 依赖名（简单示例）、可变参数模板递归展开、模板别名。

## 8. 自测

1. 函数模板和类模板的定义为什么通常放头文件？模板实参推导对数组/引用/const 怎么处理？
2. 非类型模板参数在 C++11/14 中允许哪些类型？默认模板实参在函数模板上是哪个标准引入的？
3. 全特化和偏特化的区别？为什么函数模板不能偏特化？
4. `typename T::value_type` 为什么必须加 `typename`？`template` 关键字在什么场景需要？
5. 可变参数模板如何写递归展开？`sizeof...(args)` 是什么？
6. 模板别名和 `typedef` 的区别？模板模板参数长什么样？
