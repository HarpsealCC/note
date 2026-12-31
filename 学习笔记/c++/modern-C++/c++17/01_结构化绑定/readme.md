# 01 结构化绑定（Structured Binding）

> TODO(impl): 理解结构化绑定的底层实现（隐藏变量 `e`、数组/数据成员/tuple-like 三种分解路径、`tuple_size`/`tuple_element`/`get<I>` 协议，以及编译器如何把它展开成绑定别名）

> C++17 新增语法：`auto [a, b] = expr;`，把数组、`pair`/`tuple`/`array`、或聚合类的成员一次性“拆”成几个名字。
> 本质不是创建几个独立的拷贝变量，而是给**隐藏变量 `e` 的各个子对象**起别名。

## 1. 基本语法与可分解类型

格式大致是：

```cpp
auto [名字1, 名字2, ...] = 表达式;
auto& [名字1, 名字2, ...] = 表达式;
const auto& [名字1, 名字2, ...] = 表达式;
auto&& [名字1, 名字2, ...] = 表达式;
```

必须用 `auto`（可带 `const`/`&`/`&&`），不能写成 `int [a, b] = ...`。

### 1.1 数组

```cpp
int arr[3] = {1, 2, 3};
auto [a, b, c] = arr;        // 拷贝一份数组到隐藏变量
auto& [ra, rb, rc] = arr;    // 直接绑定到 arr 的元素（不拷贝）
ra = 10;                     // arr[0] 变成 10
```

### 1.2 pair / tuple / array

```cpp
std::pair<int, std::string> p{1, "one"};
auto [id, name] = p;                    // 拷贝 p

std::tuple<int, double, std::string> t{7, 3.14, "pi"};
auto [i, d, s] = t;                     // 每个名字类型可以不同

std::array<int, 3> a{4, 5, 6};
auto [x, y, z] = a;
```

### 1.3 公开成员的聚合类

```cpp
struct Point {
    int x;
    int y;
};

Point pt{3, 4};
auto [px, py] = pt;      // px 是 e.x，py 是 e.y
auto& [rx, ry] = pt;     // 绑定到 pt 本身的成员
rx = 10;                 // pt.x 变成 10
```

要求（C++17）：

- 类的所有**非静态数据成员**都是 `public` 且直接属于该类
- 不能有基类数据成员（继承来的数据成员不能一起分解）
- 不支持 bit-field（位域）

## 2. 隐藏变量 `e`：绑定名不是新变量

`auto [x, y] = expr;` 概念上相当于：

```cpp
auto e = expr;   // 编译器生成的隐藏变量，名字不可见
// x 是 e 的成员 / e[0] / get<0>(e) 的别名
// y 是 e 的成员 / e[1] / get<1>(e) 的别名
```

以结构体为例：

```cpp
Point p{1, 2};
auto [x, y] = p;   // e 是 p 的副本
x = 100;           // 改的是 e.x
// p.x 仍然是 1

auto& [rx, ry] = p; // e 是 p 的引用
rx = 100;           // p.x 也变成 100
```

### 不同限定符的语义

| 写法 | 隐藏变量概念 | 是否拷贝 | 修改绑定名 | 典型场景 |
| --- | --- | --- | --- | --- |
| `auto [a, b] = expr;` | `auto e = expr;` | 拷贝/移动进 `e` | 只改副本，不影响原对象 | 需要副本，或 `expr` 本身是临时对象 |
| `auto& [a, b] = expr;` | `auto& e = expr;` | 不拷贝 | 修改原对象的成员/元素 | 遍历、修改已有容器元素 |
| `const auto& [a, b] = expr;` | `const auto& e = expr;` | 不拷贝 | 不能修改 | 只读遍历大对象、绑定临时对象 |
| `auto&& [a, b] = expr;` | `auto&& e = expr;` | 不拷贝 | 左值时改原对象；右值时改临时对象 | 泛型/转发场景，保留值类别 |
| `const auto [a, b] = expr;` | `const auto e = expr;` | 拷贝 | 不能修改 | 只读副本 |

补充：

- `auto&&` 绑定临时对象时会把临时对象的生命周期延长到当前作用域（和普通 `auto&& r = make_obj();` 一样）
- `const auto&` 同样可以绑定临时对象并延长生命周期
- 绑定名不是普通变量，`decltype(x)` 是**被引用类型**（例如 `int`，不是 `int&`）；想看值类别要写 `decltype((x))`
  ```cpp
  auto [a, b] = std::pair<int, int>{1, 2};
  static_assert(std::is_same_v<decltype(a), int>);
  static_assert(std::is_same_v<decltype((a)), int&>);
  ```

## 3. 常用场景

### 3.1 遍历 map

```cpp
std::map<std::string, int> scores{{"alice", 90}, {"bob", 85}};

for (const auto& [name, score] : scores) {   // 推荐：不拷贝，只读
    std::cout << name << " = " << score << '\n';
}

for (auto& [name, score] : scores) {
    score += 5;          // 可以修改 value
    // name = "x";       // 编译错误：map 的 key 是 const
}
```

注意 `std::map` 的元素类型是 `std::pair<const Key, T>`，所以即使用了 `auto&`，`name` 对应的也是 const key，不能修改。

### 3.2 接收 insert / emplace 的返回值

先看返回值类型（以 `std::map<std::string, int>` 为例）：

```cpp
// insert：插入一个已有的 value_type（pair<const string, int>）或其右值
std::pair<iterator, bool> insert(const value_type& value);
std::pair<iterator, bool> insert(value_type&& value);

// emplace：把参数完美转发，原地构造元素
template <class... Args>
std::pair<iterator, bool> emplace(Args&&... args);
```

`insert` 和 `emplace` 对 `map`/`unordered_map` 这类**键唯一**的容器，返回的都是
`std::pair<iterator, bool>`：

- `first`（迭代器 `it`）：如果插入成功，指向新插入的元素；如果键已存在，指向已存在的那个元素
- `second`（`bool`）：`true` 表示确实插入了新元素，`false` 表示键已存在、没有插入
- 注意 `insert`/`emplace` 在键已经存在时**不会覆盖**原来的值；需要覆盖可以用 C++17 的 `insert_or_assign`
- `emplace` 直接在容器节点里构造元素，通常省去先构造临时 `pair` 再移动/拷贝的开销
- 对于 `std::multimap` / `std::multiset` 这种允许重复键的容器，`insert`/`emplace` 只返回
  `iterator`（没有 `bool`），因为重复键也允许插入

```cpp
auto [it, inserted] = scores.emplace("carol", 77);
// it 的类型：std::map<std::string, int>::iterator
// inserted 的类型：bool
if (inserted) {
    std::cout << "inserted: " << it->first << " -> " << it->second << '\n';
} else {
    std::cout << "already exists: " << it->first << " -> " << it->second << '\n';
}
```

配合 C++17 的 if 初始化语句（后续杂项会展开）：

```cpp
if (auto [it, ok] = scores.emplace("alice", 100); !ok) {
    // alice 已存在，it 指向原来的元素，值为原来的 90
    std::cout << "already exists, value = " << it->second << '\n';
}
```

### 3.3 接收 equal_range 的返回值

`equal_range(key)` 用于查找**所有键等于 `key` 的元素范围**，返回一对迭代器：

```cpp
std::pair<iterator, iterator> equal_range(const key_type& key);
std::pair<const_iterator, const_iterator> equal_range(const key_type& key) const;
```

语义是一个半开区间 `[first, last)`，里面是所有与 `key` 等价的元素：

- 对于 `std::map` / `std::unordered_map`，键是唯一的，所以这个区间最多包含 1 个元素
  - `first != last`：找到了，`first` 指向该元素，`last` 是它后面的迭代器
  - `first == last`：没找到（对有序的 `std::map`，这个位置相当于该键应插入的位置；
    `unordered_map` 无序，位置本身没有顺序含义）
- 对于 `std::multimap` / `std::unordered_multimap`，可能返回多个相等键的元素，可以直接遍历
  `[first, last)`
- 它与 `lower_bound` / `upper_bound` 的关系：
  - `lower_bound(key)`：第一个键**不小于** `key` 的元素
  - `upper_bound(key)`：第一个键**大于** `key` 的元素
  - `equal_range(key)` 等价于同时返回 `{lower_bound(key), upper_bound(key)}`
- 复杂度：`map`/`multimap` 为对数级 `O(log n)`，`unordered_*` 平均为 `O(1)`

```cpp
auto [first, last] = scores.equal_range("bob");
// first / last 的类型都是 std::map<std::string, int>::iterator
if (first != last) {
    std::cout << first->first << " -> " << first->second << '\n';
}
```

函数返回 `std::pair` 或 `std::tuple` 时也可以直接拆开：

```cpp
auto [q, r] = div_result();   // 假设返回 std::pair<int, int>
```

## 4. tuple-like 类型与自定义支持

结构化绑定对非数组、非普通类成员的“tuple 风格”类型，使用下面三个协议：

- `std::tuple_size<E>::value`：元素个数
- `std::tuple_element<I, E>::type`：第 `I` 个元素的类型
- `get<I>(e)`：获取第 `I` 个子对象（成员 `get` 或 ADL 找到的自由 `get`）

`std::pair`、`std::tuple`、`std::array` 都特化了这套协议，所以可以直接拆。

这也意味着自定义类型可以通过特化 `std::tuple_size` / `std::tuple_element` 并提供 `get<I>` 来支持结构化绑定。相关内容会在模板与类型萃取章节展开，这里先了解协议即可。

## 5. 与 constexpr、lambda 的关系

### 5.1 constexpr

GCC 11.4 在 `-std=c++17` 下实测不能直接写：

```cpp
constexpr auto [x, y] = std::pair<int, int>{1, 2};   // 编译失败（GCC 11.4）
```

但可以在 `constexpr` 函数内部使用结构化绑定并参与常量求值：

```cpp
constexpr std::pair<int, int> cp{1, 2};

constexpr int sum() {
    auto [x, y] = cp;
    return x + y;
}

static_assert(sum() == 3);   // 通过
```

### 5.2 lambda 捕获

C++17 早期规范/部分编译器不允许 lambda 直接按名捕获结构化绑定变量，C++20 才明确允许；GCC 11.4 在 `-std=c++17` 下实测已经支持，但跨编译器写代码时建议先赋给普通局部变量：

```cpp
auto [x, y] = p;
auto x_copy = x;
auto f = [x_copy] { return x_copy; };
```

## 6. 常见坑

1. **误以为绑定名会修改原对象**：`auto [a, b] = p;` 拷贝了一份，改 `a` 不影响 `p`；要修改原对象用 `auto&`。
2. **`auto&` 绑定不允许绑定到右值**：`auto& [a, b] = std::pair<int, int>{1, 2};` 编译错误；只读临时对象用 `const auto&` 或 `auto&&`。
3. **修改 map 的 key**：`for (auto& [k, v] : m)` 中 `k` 是 const，不能改。
4. **分解不了继承来的成员**：数据成员分解要求成员都直接属于同一个类；有基类数据成员时会编译失败。
5. **名字数量必须完全匹配**：`auto [a, b] = std::tuple<int, int, int>{1, 2, 3};` 编译错误；不能像 Python 那样用 `_` 忽略（`_` 只是一个普通名字，仍占一个元素）。
6. **生命周期**：返回或保存引用绑定到临时对象的绑定名，可能悬空；按值接收用 `auto [a, b] = make_pair();`，或者用 `const auto&` 绑定临时对象以延长其生命周期。
7. **不要只绑定部分字段**：结构化绑定必须列出全部成员/元素。

## 7. 编译运行

```bash
g++ -std=c++17 -Wall -Wextra -g example.cpp -o example && ./example
```

## 8. 自测

1. `auto [a, b] = p;` 和 `auto& [a, b] = p;` 的本质区别是什么？隐藏变量分别是什么？
2. 遍历 `std::map` 时，为什么 `for (auto& [k, v] : m)` 不能修改 `k`？
3. `auto&& [a, b] = std::pair<int, int>{1, 2};` 中临时对象的生命周期如何？能修改 `a` 吗？
4. `decltype(a)` 和 `decltype((a))` 对于结构化绑定名分别得到什么？
5. 哪些类型可以被结构化绑定？tuple-like 类型依赖哪几个组件？
6. 举一个结构化绑定的实际工程用法（提示：`map::emplace` 或 `equal_range`）。
