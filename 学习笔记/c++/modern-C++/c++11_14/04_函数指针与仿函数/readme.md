# 04 函数指针与仿函数（C++11 / C++14）

> TODO(impl): 理解函数指针/成员函数指针的底层表示与调用、仿函数内联与 `std::mem_fn` 实现

> lambda 的前置章节：先搞清楚 C++ 里“可调用对象”的三种老形态（函数指针、成员函数指针、仿函数），以及它们怎么作为算法/容器的模板参数实际使用。lambda 是编译器生成的匿名仿函数，放在下一章 `05_lambda/`。

## 1. 函数指针

### 语法

```cpp
int add(int a, int b) { return a + b; }
int sub(int a, int b) { return a - b; }

int (*fp)(int, int) = &add;   // 函数指针，& 可省略（函数名退化为指针）
fp(1, 2);                     // 调用方式一
(*fp)(1, 2);                  // 调用方式二（等价）

using BinOp = int (*)(int, int);    // 推荐别名写法（C++11 using）
BinOp op = sub;
```

- 函数指针类型 = `返回类型 (*)(参数类型...)`
- 常见坑：`int* fp(int)` 是“返回 `int*` 的函数声明”，函数指针要加括号 `int (*fp)(int)`
- 指向重载函数时需先确定是哪一个：`static_cast<int(*)(int, int)>(add)`
- 可以为 `nullptr`；调用前要判空

### 实际使用

**1) 作为参数：回调**

```cpp
void register_cb(void (*cb)(int), void* ctx);   // C 风格回调（ctx 传上下文）
```

C 标准库的 `qsort`、`signal`、`pthread_create` 的线程函数等都是这种风格；`qsort` 比较函数靠 `void*` 传递不了状态，只能靠全局变量。

**2) 函数指针表 / 状态机分发表**

```cpp
struct OpEntry { const char* name; int (*fn)(int, int); };
OpEntry table[] = {{"add", add}, {"sub", sub}};
// 按名字查表调用
```

**3) 传给算法/模板**

- `std::sort(v.begin(), v.end(), greater_int)`：函数指针可直接当比较器
- 作为非类型模板参数（编译期确定调用目标）：`template <int (*F)(int, int)> struct X {};`
- 作为 `unique_ptr` 的 deleter 类型：`std::unique_ptr<FILE, int(*)(FILE*)>`（见 02 智能指针）

### 局限

- **不能携带状态**（没有捕获能力），只能靠全局变量或 `void*` 上下文
- 通过指针间接调用，一般无法内联（除非编译器能消去间接调用）
- 泛型能力弱：不同类型/不同签名要写不同函数指针

## 2. 成员函数指针

成员函数指针指向类成员，类型里包含 **类名 + 成员函数签名 + 是否 const**：

```cpp
struct Greeter {
    std::string prefix;
    void greet(const std::string& name) const {
        std::cout << prefix << name << '\n';
    }
    int add(int x) const { return x + 1; }
};

void (Greeter::*pmf)(const std::string&) const = &Greeter::greet;
int (Greeter::*padd)(int) const = &Greeter::add;

Greeter g{"hello "};
(g.*pmf)("world");        // 通过对象调用
Greeter* pg = &g;
(pg->*pmf)("via ptr");    // 通过对象指针调用
```

- 调用必须用 `.*` 或 `->*`，并且需要一个对象
- 指针类型必须匹配 `const` 限定：`const` 成员函数要写 `void (Greeter::*)(...) const`
- 虚函数通过成员函数指针调用仍然是虚调用
- 重载的成员函数取地址同样需要先消歧义
- 指向数据成员：`std::string Greeter::*pdata = &Greeter::prefix;`，用 `g.*pdata` 访问
- 常用简化：`std::mem_fn(&Greeter::greet)`（C++11 `<functional>`）返回可直接 `mem_fn(g, "x")` 调用的包装；可配合 lambda / `std::function` 做回调（见 `05_lambda/`）
- 工程场景：事件分发表、插件/回调注册、`std::thread` 启动成员函数（`std::thread t(&Foo::run, &foo)`）、把成员函数包进回调

> 普通函数指针转换不了成员函数指针，反之亦然。

## 3. 仿函数（函数对象 / functor）

**本质：一个定义了 `operator()` 的类对象**，可以像函数一样用 `obj(args)`。

```cpp
struct Add {
    int operator()(int a, int b) const { return a + b; }
};
Add add;
add(1, 2);  // 3
```

### 核心优势：可以携带状态

```cpp
struct GreaterThan {
    int threshold;
    explicit GreaterThan(int t) : threshold(t) {}
    bool operator()(int v) const { return v > threshold; }
};

GreaterThan gt(2);
gt(5);  // true
gt(1);  // false
```

- 状态存在成员变量里，构造时传入，不需要全局变量或 `void*` 上下文
- `operator()` 通常声明成 `const`（容器/算法可能持有 const 仿函数）；如果在 `const` 方法里要改成员（比如统计调用次数），成员可以加 `mutable`，但不要改变影响排序/哈希结果的状态（否则破坏容器不变量）
- 仿函数还可以有模板化的 `operator()`（C++98 时代就支持的“泛型仿函数”，C++14 泛型 lambda 就是它的语法糖）：

```cpp
struct Print {
    template <typename T>
    void operator()(const T& v) const { std::cout << v << ' '; }
};
std::for_each(v.begin(), v.end(), Print{});
```

### 实际使用一：作为算法参数

```cpp
std::sort(v.begin(), v.end(), Greater{});              // 比较器
auto it = std::find_if(v.begin(), v.end(), gt);        // 谓词
int n = std::count_if(v.begin(), v.end(), gt);         // 计数谓词
std::transform(v.begin(), v.end(), out.begin(), DoubleOp{});
int sum = std::accumulate(v.begin(), v.end(), 0, std::plus<int>());
std::for_each(v.begin(), v.end(), Print{});
```

- 比较器必须满足 **strict weak ordering**：`comp(a,a) == false`、`comp(a,b)` 与 `comp(b,a)` 不能同时为真、传递性；违反会导致 `std::sort` UB
- 谓词/操作函数按值传入算法，带状态仿函数的状态在算法内部是副本（要在外部看到结果要么用引用成员/`std::ref`，要么用返回值）

### 实际使用二：作为容器/智能指针的模板参数

仿函数的类型是模板实参，容器内部持有它的一个实例：

```cpp
// std::set：比较器决定排序规则
std::set<int, Greater> s = {3, 1, 4, 1, 5};   // 降序：5 4 3 1

// std::priority_queue：注意 Compare 语义是反的
// Compare(a, b) 为 true 表示 a 的优先级低于 b；用 Greater 得到小顶堆
std::priority_queue<int, std::vector<int>, Greater> pq;
```

- **有状态比较器**：不能默认构造也没关系，可以通过容器构造函数传入实例：
  ```cpp
  NearTo near{10};
  std::set<int, NearTo> near_set(near);
  ```
  但比较器的状态不能在使用期间改变排序结果（会破坏容器内部有序性）
- **`std::map<std::string, int, LengthLexi>`**：比较器必须提供全序（长度相同按字典序），否则长度相同的 key 会被当成同一个 key
- **`std::unordered_map`**：需要 `Hash` 和 `KeyEqual` 两个仿函数：
  ```cpp
  struct SeededStringHash {
      std::size_t seed;
      std::size_t operator()(const std::string& s) const noexcept {
          return std::hash<std::string>{}(s) ^ seed;
      }
  };
  std::unordered_map<std::string, int, SeededStringHash> umap(0, SeededStringHash{42});
  ```
  要求：`Hash(k)` 对同一个 key 结果稳定、哈希一致相等的 key 必须相等；`KeyEqual` 与 `operator==` 一致
- **`std::unique_ptr<T, Deleter>`**：deleter 是类型的一部分，可以是无状态仿函数、函数指针或带状态仿函数（例如记录释放次数）
- `std::thread` 的构造函数接受任意可调用对象（函数指针、仿函数、成员函数指针 + 对象）

### 函数指针 vs 仿函数

| 对比项 | 函数指针 | 仿函数 |
| --- | --- | --- |
| 携带状态 | 不能（只能全局/`void*`） | 能（成员变量） |
| 内联/性能 | 间接调用，通常不能内联 | 编译期知道具体类型，容易内联 |
| 类型 | 所有同签名函数共用一个指针类型 | 每个仿函数类型唯一 |
| 写起来 | 简单 | C++11 之前要手写 struct；C++11 起用 lambda 代替 |

## 4. 引出 lambda

同一段“降序比较器”，三种可调用对象：

```cpp
// 手写仿函数
struct Greater { bool operator()(int a, int b) const { return a > b; } };
std::sort(v.begin(), v.end(), Greater{});

// 函数指针
bool greater_fn(int a, int b) { return a > b; }
std::sort(v.begin(), v.end(), greater_fn);

// lambda（下一章）：编译器生成的匿名仿函数
std::sort(v.begin(), v.end(), [](int a, int b) { return a > b; });
```

lambda 可以看作“带捕获的仿函数语法糖”：捕获变量就是闭包对象的成员，`operator()` 默认 `const`，`mutable` 去掉 const。

## 5. 编译运行

```bash
g++ -std=c++14 -Wall -Wextra -g example_function_ptr.cpp -o example_function_ptr && ./example_function_ptr
g++ -std=c++14 -Wall -Wextra -g example_functor.cpp -o example_functor && ./example_functor
```

## 6. 自测

1. `int (*fp)(int)` 和 `int* fp(int)` 有什么区别？函数指针赋值时 `&` 能省略吗？
2. 函数指针作为回调有什么局限？`void* ctx` 风格回调怎么解决？
3. 成员函数指针的类型由哪些部分组成？调用成员函数指针为什么必须提供对象？`const` 成员函数怎么声明指针类型？
4. 为什么仿函数比函数指针更容易内联、还能带状态？`operator()` 为什么通常要 `const`？
5. `std::priority_queue<int, std::vector<int>, std::greater<int>>` 是大顶堆还是小顶堆？为什么？
6. 自定义 `std::set` 比较器/`std::unordered_map` 的 Hash 分别要满足什么要求？
7. 把同一个比较器分别用函数指针、仿函数、lambda 写出来。
