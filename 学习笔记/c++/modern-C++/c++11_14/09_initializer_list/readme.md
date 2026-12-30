# 09 列表初始化与 initializer_list（C++11 / C++14）

> TODO(impl): 理解 `initializer_list` 背后 `const T[N]` 数组的生成与生命周期、重载决议中 initializer_list 构造优先级的实现

> 本章包含两块内容：**列表初始化语法（`T x{a, b}`）**和**`std::initializer_list<T>` 类型**。两者经常一起用，也是常见坑的来源。

## 1. 列表初始化（brace initialization）

C++11 引入的统一初始化语法：

```cpp
int x{42};              // 直接列表初始化
int y = {42};           // 拷贝列表初始化
double d{3};            // 宽化：int -> double，允许

struct Point { int x; int y; };
Point p{1, 2};          // 聚合初始化
Point q{1};             // y 值初始化为 0
int arr[]{1, 2, 3};     // 数组
std::array<int, 3> a{1, 2, 3};

std::vector<int> v{1, 2, 3};
std::map<std::string, int> m{{"a", 1}, {"b", 2}};

f({1, 2, 3});           // 作为函数实参（需要参数类型是 initializer_list 或可列表初始化）
return {1, 2};          // 返回值
Widget w{};             // 避免 Most Vexing Parse
```

### 直接列表初始化 vs 拷贝列表初始化

- 直接列表初始化 `T x{args}`：允许调用 `explicit` 构造函数
- 拷贝列表初始化 `T x = {args}`：不允许选择 `explicit` 构造函数，否则编译错误

### 解决 Most Vexing Parse

```cpp
Widget w();   // 函数声明！不是创建对象
Widget w{};   // 创建对象（调用默认构造）
```

### 禁止窄化转换（narrowing）

列表初始化比 `=`/`()` 更严格，禁止有信息丢失的隐式转换：

```cpp
int a{3.14};        // 错误：浮点 -> 整数（总是窄化）
char c{1000};       // 错误：常量 1000 超出 char 范围
unsigned u{-1};     // 错误：负数不能表示
int x = 3.14;       // 可以编译（截断，可能只有警告）
```

- `double d{3};` 可以（int → double 是宽化）
- 常量能精确表示时整数间转换允许，例如 `char c{100}` 可以
- 浮点转整数即使值是整数值（如 `int x{3.0}`）在列表初始化中也属于窄化，编译错误

### 空 `{}` 的含义

- 标量：`int x{};` → 0（值初始化）
- 类：`T t{};` → **调用默认构造函数**（不是空 `initializer_list` 构造，除非没有默认构造）

### `auto` 与花括号（注意歧义）

```cpp
auto a = {1, 2, 3};   // std::initializer_list<int>
auto b{1};            // 当前编译器（N3922 规则）推导为 int
```

实际写法建议：需要 initializer_list 时明确写 `std::initializer_list<int>` 或容器；不要依赖 `auto` + 花括号的推导细节。（C++17 后规则进一步明确，后置阶段再细讲。）

## 2. `std::initializer_list<T>`

### 本质

`std::initializer_list<T>` 是一个**轻量级视图对象**（`<initializer_list>`），背后是编译器生成的 `const T[N]` 数组：

- 内部大致只有“指向数组首元素的 `const T*`”和“元素个数”（64 位下 `sizeof` 通常是 16）
- 只有 `begin()`、`end()`、`size()`，**不是容器**：没有 `push_back`/`insert`/`operator[]`
- 迭代器类型是 `const T*`，**元素是 const**，不能修改
- 从花括号列表自动构造：`std::initializer_list<int> il{1, 2, 3};`；空列表 `{}` 的 `size() == 0`

### 作为函数参数

按值传参很轻（拷贝两个机器字）：

```cpp
void print(std::initializer_list<int> il) {
    for (int v : il) std::cout << v << ' ';
}

print({1, 2, 3});
print({});          // 空列表
```

标准库中的例子：
- `std::vector<int> v{1, 2, 3};`
- `std::max({3, 1, 5, 2})` / `std::min({...})`
- `for (int x : {1, 2, 3})`（range-for）

### 自定义类接收 initializer_list

```cpp
class IntList {
public:
    IntList(std::initializer_list<int> il) : data_(il) {}
private:
    std::vector<int> data_;
};

IntList list{1, 2, 3};
```

- 构造函数里用 `il.begin()`/`il.end()` 遍历即可
- 存数据时要**拷贝到自己的容器里**，不能保存 `initializer_list` 本身（见生命周期坑）

### 自定义类的最小用法与空 `{}`

```cpp
class A {
public:
    A(std::initializer_list<int> il);  // 不是默认构造：参数 il 没有默认值
};

A a;        // 编译错误：没有默认构造函数（用户声明了构造函数，编译器不再隐式生成 A()）
A b{};      // OK：空花括号传入空 initializer_list，il.size() == 0
A c{1, 2};  // OK：initializer_list 大小 2

// 如果构造函数不是 explicit，拷贝列表初始化也可以：
A d = {1, 2};   // OK（explicit 时编译错误）
```

> 若类同时有默认构造函数 `A()` 和 `A(initializer_list<int>)`：`A x;` 和 `A x{}` 都调用**默认构造**；只有非空列表 `A{1,2}` 才调用 `initializer_list` 构造。想用无参调用 initializer_list 构造，需要给它默认实参 `A(initializer_list<int> = {})`。

### 常见支持 `initializer_list` 构造的标准库类型

| 类别 | 类型 | 用法 |
| --- | --- | --- |
| 顺序容器 | `vector`、`deque`、`list`、`forward_list` | `std::vector<int> v{1,2,3};`；另有 `assign(il)` 等 |
| 关联容器 | `set`、`multiset`、`map`、`multimap` | `std::set<int> s{3,1,2};`；map 元素是 `pair<const K, T>`，写嵌套花括号 `map<string,int> m{{"a",1},{"b",2}};` |
| 无序关联容器 | `unordered_set`、`unordered_multiset`、`unordered_map`、`unordered_multimap` | `unordered_set<int> us{1,2,3};`，哈希/键相等默认可用 |
| 字符串 | `std::string` | `std::string s{'a','b','c'};` 走 `initializer_list<char>`；而 `std::string s{"abc"};` 走 `const char*` 构造 |
| 数值数组 | `std::valarray` | `std::valarray<int> va{1,2,3};` |
| **不是** initializer_list 构造 | `std::array<T,N>` | 聚合初始化（`array<int,3> a{1,2,3};`），不是 `initializer_list` 构造函数 |
| **没有** initializer_list 构造 | `stack`、`queue`、`priority_queue` | 容器适配器，不能直接 `stack<int> s{1,2,3};`；可以从底层容器或迭代器构造，例如 `std::stack<int> s(std::deque<int>{1,2,3});` |
| 非标准库容器 | 自定义类 | 定义 `T(std::initializer_list<V>)` 构造函数即可接受花括号列表，如上面的 `A` 或 `example_basic.cpp` 中的 `IntList` |

### 元素是 const，无法真正移动

```cpp
std::initializer_list<int> il{1, 2, 3};
// *il.begin() = 10;  // 错误：*il.begin() 是 const int&
```

因为元素类型是 `const T`，即使对元素 `std::move` 也只能得到 `const T&&`，会匹配拷贝构造而不是移动构造。大数据/大对象不要指望通过 `initializer_list` 搬移。

## 3. 重载决议：initializer_list 构造函数的坑

如果类有 `std::initializer_list<T>` 构造函数，用花括号初始化时会**优先考虑**它，导致 `()` 和 `{}` 行为完全不同：

```cpp
std::vector<int> v1(10, 1);   // 10 个元素，每个都是 1
std::vector<int> v2{10, 1};   // 2 个元素：10 和 1
std::vector<int> v3{10};      // 1 个元素：10（不是 10 个 0）
std::vector<int> v4{};        // 空 vector（默认构造）
```

- `vector(10, 1)` 调 `(size_type, const T&)` 构造
- `vector{10, 1}` 调 `initializer_list<int>` 构造
- `vector{10}` → initializer_list 只有一个元素
- 元素类型转换失败/窄化时报错（`vector<int> v{1.5}`），不要指望自动回退到其他构造
- 对于**空 `{}`**：如果类有默认构造函数，`T{}` 调默认构造，而不是空 `initializer_list` 构造

## 4. 生命周期坑（重点）

`initializer_list` 只是**查看**编译器生成的底层数组，不拥有元素：

1. **不要返回 `std::initializer_list`**

   ```cpp
   std::initializer_list<int> bad() {
       return {1, 2, 3};   // 危险：返回后底层数组生命结束，拿到的是悬空视图
   }
   auto il = bad();        // 不能使用 il!
   ```

2. **不要存成员/长期持有**

   ```cpp
   struct Holder {
       std::initializer_list<int> il;  // 不要这样
       explicit Holder(std::initializer_list<int> x) : il(x) {}
   };
   Holder h{1, 2, 3};  // 构造结束后临时数组销毁，h.il 悬空
   ```

3. **拷贝 `initializer_list` 是浅拷贝**

   ```cpp
   auto il1 = {1, 2, 3};
   auto il2 = il1;  // 只拷贝指针+size，仍指向同一份底层数组
   ```
   底层数组的生命周期绑定在最初那个 `initializer_list` 对象上（绑定到引用时由引用延长），`il1` 销毁后 `il2` 不能再用。

4. **函数调用期间、range-for 循环内是安全的**

   ```cpp
   print({1, 2, 3});              // 数组活到整个表达式结束
   for (int x : {1, 2, 3}) { ... } // 数组活到循环结束
   ```

5. 需要保存列表数据时，应该把它拷贝进 `std::vector` / 自己的容器，而不是保存 `initializer_list`。

## 5. 与之前章节的联系

- **移动语义（08）**：initializer_list 元素 const，无法 move 走，只能拷贝
- **容器（04/05）**：`vector`/`map` 等都有 initializer_list 构造；与 `emplace_back`/模板转发相比，initializer_list 构造往往有拷贝开销，不适合大对象批量插入
- **函数指针/仿函数（04）**：`std::max({a,b,c})` 是算法使用 initializer_list 的典型例子

## 6. 编译运行

```bash
g++ -std=c++14 -Wall -Wextra -g example_basic.cpp -o example_basic && ./example_basic
g++ -std=c++14 -Wall -Wextra -g example_pitfalls.cpp -o example_pitfalls && ./example_pitfalls
```

- `example_basic.cpp`：列表初始化标量/聚合/数组/容器、窄化转换（注释错误示例）、函数参数、`std::max({...})`、`range-for`、自定义类 `IntList`、const 元素检查
- `example_pitfalls.cpp`：`vector(10,1)` vs `vector{10,1}` vs `vector{10}` vs `vector{}`、自定义类默认构造与 initializer_list 构造的选择、const 元素 `std::move` 仍走拷贝、返回/成员保存 initializer_list 的危险写法（注释说明）

## 7. 自测

1. `std::vector<int> v1(10, 1)`、`v2{10, 1}`、`v3{10}` 各有什么元素？为什么？
2. 什么是窄化转换？列出 `int x{3.14}`、`double d{3}`、`char c{1000}` 能否通过列表初始化。
3. `std::initializer_list<T>` 的本质是什么？它有哪些成员函数？为什么不是容器？
4. 为什么不能返回 `std::initializer_list<T>` 或把它存为成员？
5. `auto a = {1,2}` 和 `auto b{1}` 分别推导为什么类型？
6. `std::initializer_list` 的元素为什么不能通过 `std::move` 移走？
7. 空 `{}` 初始化类对象时调用默认构造还是 `initializer_list` 构造？
