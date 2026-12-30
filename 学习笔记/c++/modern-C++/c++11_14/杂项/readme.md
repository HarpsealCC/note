# 杂项（C++11 / C++14 零散特性）

> TODO(impl): 理解 `auto` 推导、range-for 脱糖、`enum class` 布局与 `override`/`final` 的 vtable/编译器检查实现

> 收尾章节：`auto`、`nullptr`、range-based for、`using` 类型别名、`enum class`、`override`/`final`、C++14 数字字面量等零散但常用的特性。  
> 已被前面章节覆盖的不再重复：`= default` / `= delete` 见 [`../06_特殊成员函数/readme.md`](../06_特殊成员函数/readme.md)，`noexcept` 见 [`../08_移动语义与noexcept/readme.md`](../08_移动语义与noexcept/readme.md)。

## 1. `auto`

### 基本规则

- `auto` 推导类似模板参数推导：**丢弃引用和顶层 `const`/`volatile`**，数组退化为指针
- 想保留引用/const 要显式写 `auto&` / `const auto&` / `auto*`
- `auto&&` 是万能引用（配合转发时保留值类别，见 01 章）
- 不能用于函数参数（C++11/14）、不能推导花括号列表的歧义（见 09 章 `auto a={1,2}`）

```cpp
int x = 0;
const int cx = 1;
int& r = x;

auto a = x;             // int
auto b = cx;            // int（顶层 const 被丢弃）
auto c = r;             // int（引用被丢弃）
auto& d = x;            // int&
const auto& e = x;      // const int&
auto&& f = x;           // int&（万能引用折叠）
auto&& g = 42;          // int&&
```

- 迭代器/容器常用：`auto it = v.begin();`、`for (const auto& item : v)`
- C++14 支持 `auto` 函数返回类型推导：
  ```cpp
  auto add(int a, int b) { return a + b; }  // 推导为 int
  ```
- 与 `decltype` 的区别：`auto` 退推导（丢引用/const），`decltype` 保留；见 [`../11_decltype/readme.md`](../11_decltype/readme.md)

## 2. `nullptr`

- 类型是 `std::nullptr_t`（`<cstddef>`），字面量 `nullptr` 是空指针常量
- 替换 C 的 `NULL`/`0`：避免整数与指针重载歧义和模板推导歧义

```cpp
void f(int);        // 重载 1
void f(char*);      // 重载 2
f(NULL);            // C++11 前可能歧义/选到 int（NULL 常是 0）
f(nullptr);         // 明确选择 f(char*)
```

- 可以隐式转换成任意对象指针、函数指针、成员指针（值为空）
- **不能**隐式转换成整数（`int x = nullptr;` 编译错误），比 `NULL` 类型安全
- 模板推导：`template <class T> void g(T); g(nullptr);` 推导为 `std::nullptr_t`，不会误推为 `int`
- 判断空指针：`if (p == nullptr)` / `if (!p)`

## 3. range-based for（范围 for）

```cpp
std::vector<int> v{1, 2, 3};

for (int x : v) { ... }            // 拷贝每个元素（修改不影响原容器）
for (int& x : v) { x *= 2; }       // 引用，可修改原元素
for (const int& x : v) { ... }     // 只读、避免拷贝大对象
for (const auto& x : v) { ... }    // 推荐通用写法（C++11 起）
```

- 等价于 `auto&& __range = range; for (auto it = begin(__range); it != end(__range); ++it) { auto x = *it; ... }`（拷贝/引用取决于声明）
- 支持数组、`std::vector` 等标准容器、`std::initializer_list`、`std::string`、以及自定义类型（提供 `begin()/end()` 成员或 ADL 自由函数）
- 遍历 map：
  ```cpp
  std::map<std::string, int> m{{"a", 1}, {"b", 2}};
  for (const auto& kv : m) {
      std::cout << kv.first << "=" << kv.second << '\n';
  }
  ```
  （`kv.first` 是 `const Key`，`kv.second` 可改）

**常见坑**：
1. 循环体内**不要**对容器增删元素（迭代器失效导致 UB）
2. `for (auto x : v)` 会拷贝；自定义大对象/需要修改一定用 `auto&`/`const auto&`
3. range expression 是临时对象时，生命周期延长到整个循环（安全）；但不要在循环外保存其引用
4. 只支持单层遍历；需要下标时用传统 for 或额外 `i`

## 4. `using` 类型别名

```cpp
typedef int Int1;          // C 风格
using Int2 = int;          // C++11 推荐（更清晰，别名在前）

// 模板别名：typedef 做不到
template <typename T>
using Vec = std::vector<T>;

Vec<int> v{1, 2, 3};
```

- `using` 别名不是新类型，和原类型完全相同（`is_same` 为 true）
- 可以别名函数指针、数组成员、嵌套类型等
- 区分三种 `using`：
  - 类型别名：`using Int = int;`
  - 引入命名空间：`using namespace std;`
  - 引入单个名字：`using std::cout;`
  - 还有类内 `using Base::foo;` 改变访问（后续继承/模板可见性可能用到）
- 对比 `typedef`：模板别名只能 `using`；`using` 可读性更好；`typedef` 在 C 兼容代码里常见

## 5. `enum class`（限定作用域枚举）

```cpp
enum class Color : unsigned char { Red, Green, Blue };

Color c = Color::Red;              // 必须带枚举名限定
if (c == Color::Green) { ... }     // 强类型比较
int v = static_cast<int>(c);       // 不会隐式转 int，必须显式转换
```

- **作用域限定**：枚举值在 `Color::` 下，不污染外层命名空间
- **不隐式转换成整数**：`int x = Color::Red;` 编译错误；普通 `enum` 会隐式转 int
- **可指定底层类型**：`: unsigned char` / `: int` / `: std::uint8_t`，可控大小/ABI/序列化
- 支持前向声明：`enum class Color : int;`（普通未限定 enum 不方便前向声明）
- 可做 switch；不同 enum class 之间不能直接比较
- 普通 `enum` 的取舍：需要和 C 接口/位标志混用时；位运算枚举常用普通 enum + `operator|` 或按需 `enum class` 重载操作符

## 6. `override` / `final`

```cpp
struct Base {
    virtual void foo() const { }
    virtual void bar() { }
    virtual ~Base() = default;
};

struct Derived : Base {
    void foo() const override { }   // 编译期检查确实重写了 Base::foo
    void bar() override final { }   // 重写 + 禁止进一步重写
};

struct FinalClass final : Base { }; // 禁止继承
// struct Sub : FinalClass {};     // 编译错误
```

- `override`：虚函数重写检查，签名/const/参数写错时直接编译报错（防止悄悄变成新虚函数）；**推荐所有重写都加**
- `final`：修饰虚函数（子类不能重写）或类（不能被继承），可用于性能/设计约束
- 多态基类应有 `virtual ~Base() = default;`（见 06 章）
- `override`/`final` 是标识符上下文关键字，不是保留字（可作为变量名，但不建议）

## 7. 其他零散小特性

- **C++14 数字分隔符**：`int million = 1'000'000;`、`double d = 3.141'592;`
- **C++14 二进制字面量**：`int mask = 0b1010'1100;`
- **`std::make_unique`**（C++14）：`auto p = std::make_unique<Foo>(args...);`（为什么不用 `new` 见 02 章）
- **`static_assert`**（C++11/14）：`static_assert(sizeof(int) == 4, "msg");`（编译期断言，见 10 章 constexpr）
- **`thread_local`** 等并发存储期关键字放到 `并发/` 模块展开
- **`= default` / `= delete`**、`noexcept` 已分别见 06、08 章，不再重复

## 8. 编译运行

```bash
g++ -std=c++14 -Wall -Wextra -g example.cpp -o example && ./example
```

`example.cpp` 覆盖：`auto` 推导规则与 `auto&`/`const auto&`/`auto&&`、C++14 `auto` 返回类型、`nullptr` 重载/模板推导/不可转整数、range-for（值/引用/const 引用、数组、map、initializer_list、自定义 begin/end）、`using` 类型别名与模板别名、`enum class`、`override`/`final`、数字分隔符/二进制字面量、`make_unique`。

## 9. 自测

1. `auto` 推导会丢掉引用和顶层 `const` 吗？如何保留？`auto&&` 是什么？
2. `nullptr` 和 `NULL`/`0` 在重载决议和模板推导中有什么区别？为什么 `int x = nullptr;` 不合法？
3. `for (auto x : v)`、`for (auto& x : v)`、`for (const auto& x : v)` 的区别？循环里能否增删元素？
4. `using` 类型别名和 `typedef` 有什么区别？模板别名怎么写？
5. `enum class` 相比普通 `enum` 有哪些优点？如何指定底层类型？
6. `override` 和 `final` 分别解决什么问题？
7. C++14 的数字分隔符和二进制字面量怎么写？
