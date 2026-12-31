# 03 `inline` 变量

> TODO(impl): 理解 `inline` 变量的链接与 ODR 实现（多翻译单元的同名定义如何合并、COMDAT/弱符号、地址唯一性，以及 C++17 `static constexpr` 数据成员隐式 `inline` 的规则）

> C++17 引入 `inline` 变量：允许在头文件中定义**全局变量/静态成员变量**，被多个翻译单元包含时仍然只有一个实体，不会出现 multiple definition 链接错误。
> 典型用途：header-only 常量、全局配置、类静态成员、`inline constexpr` 常量。

## 1. 问题背景：头文件定义变量的困境

假设头文件 `config.h` 想提供一个全局变量 `g_count`：

```cpp
// 如果直接这样写：
int g_count = 0;
```

被 `a.cpp` 和 `b.cpp` 同时 `#include` 后，链接器会报 **multiple definition of `g_count`**：全局变量只能在一个翻译单元中定义。

老办法：

| 做法 | 问题 |
| --- | --- |
| `static int g_count = 0;` 放头文件 | 每个翻译单元各有一份副本（内部链接），改 `a.cpp` 的不影响 `b.cpp`，地址也不同 |
| `const int kMax = 100;` 放头文件 | 命名空间作用域的 `const` 默认是内部链接，每个 TU 各有一份；作为常量通常看不出问题，但取地址/ODR 场景会暴露 |
| 头文件写 `extern int g_count;`，在一个 `.cpp` 里定义 `int g_count = 0;` | 能用，但需要额外 `.cpp`，不方便 header-only |
| 用宏 `#define` | 没有类型检查、没有地址、不参与作用域/命名空间 |

C++17 的 `inline` 变量直接解决这个问题：

```cpp
// C++17：头文件里直接定义，多个 TU 包含也只存在一个实体
inline int g_count = 0;
```

## 2. `inline` 变量的写法与位置

### 2.1 命名空间作用域

```cpp
inline int g_counter = 0;                    // 可修改的全局计数器（谨慎使用）
inline constexpr int kMaxItems = 100;        // 编译期常量，推荐
inline const std::string kAppName = "demo";  // 非字面量类型也可以
```

- 多个翻译单元包含同一个头文件时，这些变量在程序里只有**一个实体**
- `inline constexpr` 常量可以在编译期使用，也可以取地址；地址在所有 TU 中相同
- 命名空间作用域的 `inline` 变量默认是**外部链接**（除非加 `static` 或放在匿名 namespace）

### 2.2 类的静态数据成员

```cpp
struct Config {
    // C++17：类内直接定义 inline static 数据成员
    static inline int instance_count = 0;

    // C++17：static constexpr 数据成员隐式 inline，不需要类外再定义
    static constexpr double kPi = 3.141592653589793;
};
```

- C++17 之前，类内 `static int count = 0;` 不允许；需要在类内声明、在 `.cpp` 里定义
- C++17 的 `static inline` 数据成员可以在类内直接定义（`inline static` 顺序等价）
- C++17 起，`static constexpr` 数据成员**隐式 `inline`**：即使被 ODR-use（比如取地址 `&Config::kPi`），也不需要再写类外定义
- 注意：`static` 数据成员加 `inline` 后仍然通过 `Config::member` 访问，只是解决了定义位置和 ODR 问题

### 2.3 不能用的地方

- **块作用域变量不能加 `inline`**：`void f() { inline int x = 0; }` 编译错误；`inline` 变量只允许命名空间作用域和类的静态数据成员
- `inline` 变量必须有定义；头文件中定义的多个副本必须完全一致（见 ODR）
- `inline` 修饰的是变量定义，不改变类型、作用域、是否 const 等语义

## 3. 语义与 ODR 要点

### 3.1 ODR 是什么

**ODR = One Definition Rule，单一定义规则**：

- 在**同一个翻译单元（TU）**内，每个变量、函数、类类型、枚举、模板最多只能有一个定义
- 在**整个程序**范围内，每个非 `inline` 的变量/函数只能有一个定义
- 但类类型、枚举、`inline` 函数、`inline` 变量、模板实体允许在多个 TU 中各有一个定义，前提是这些定义**完全一致**（同名字、同类型、同作用域、同初始化器、同 token 序列），通常由包含同一个头文件自然满足
- 违反 ODR 可能表现为链接错误（例如头文件定义普通全局变量被多个 TU 包含），也可能是 **IFNDR**（不要求诊断、行为未定义），例如不同 TU 中被宏改成不同内容的 `inline` 变量定义

与本章最相关的两条：

```cpp
// 头文件里
int g = 0;            // 多个 TU 包含 -> multiple definition（违反 ODR）
inline int g2 = 0;    // 多个 TU 包含 -> 合法，合并成一个实体

const int k = 42;     // 命名空间 const 默认内部链接 -> 每个 TU 各一份，不是同一实体
inline constexpr int k2 = 42; // inline 外部链接 -> 整个程序一个实体
```

> 详细说明与更多缩写见 [`术语与缩写.md`](../../../术语与缩写.md)。

### 3.2 多翻译单元合并

标准允许 `inline` 变量在多个翻译单元中出现多个定义，前提是：

- 每个定义在同一个作用域、名字和类型相同
- 定义的内容（token 序列、初始化器）完全相同
- 通常通过 `#include` 同一个头文件自然满足

满足时，链接器把它们合并成**一个实体**：

- 所有翻译单元看到的是同一个对象
- `&var` 在不同翻译单元中地址相同
- 在一个翻译单元中修改，另一个翻译单元能看到（前提是同步正确）

如果不同翻译单元里的定义内容不一致（例如被不同的宏展开成不同的初始值），属于 **ODR violation**，行为未定义，而且编译器/链接器通常不会报错——这是很难排查的坑。

#### 合法示例：允许多个 TU 各有一份相同定义

`shared.h`：

```cpp
#pragma once
inline int g_counter = 0;
```

`a.cpp`：

```cpp
#include "shared.h"

int* address_a() { return &g_counter; }
void inc_a() { ++g_counter; }
```

`b.cpp`：

```cpp
#include "shared.h"

int* address_b() { return &g_counter; }
void inc_b() { ++g_counter; }
```

`main.cpp`：

```cpp
#include "shared.h"
#include <iostream>

int* address_a();
int* address_b();
void inc_a();
void inc_b();

int main() {
    inc_a();
    inc_b();
    std::cout << "g_counter = " << g_counter << '\n';               // 2
    std::cout << "addr_a == addr_b: " << (address_a() == address_b()) << '\n'; // 1
    std::cout << "addr_a == &g_counter: " << (address_a() == &g_counter) << '\n'; // 1
}
```

编译链接（不需要单独编译每个 TU，g++ 会分别编译后再链接）：

```bash
g++ -std=c++17 -Wall -Wextra a.cpp b.cpp main.cpp -o demo && ./demo
```

这里 `a.cpp` 和 `b.cpp` 预处理后都各自有一份 `inline int g_counter = 0;` 的**定义**，也就是“多个翻译单元各有一个定义”；因为名字、类型、初始化器完全相同，符合 ODR，链接器会把它们合并成同一个实体，所以两个文件里取到的地址相同，修改也能互相看到。本目录的 `inline_var.h` + `example.cpp` / `other_tu.cpp` 就是同样结构。

#### 反例：多个 TU 的定义内容不一致（ODR violation）

`bad.h`：

```cpp
#pragma once
inline int g_value = INIT_VALUE;
```

`x.cpp`：

```cpp
#define INIT_VALUE 1
#include "bad.h"

int read_x() { return g_value; }
```

`y.cpp`：

```cpp
#define INIT_VALUE 2
#include "bad.h"

int read_y() { return g_value; }
```

`x.cpp` 展开出 `inline int g_value = 1;`，`y.cpp` 展开出 `inline int g_value = 2;`，两个定义 token 序列不一致，违反 ODR。链接器**可能**把其中一个符号保留下来而不报错，但程序行为已经是未定义（UB/IFNDR）：两个函数读到的初值可能不是你以为的那样。所以 `inline` 变量的定义不要依赖不同 TU 不同的宏；如果确实需要每个 TU 不同，就不要共享同一个 `inline` 变量名。

### 3.3 与普通变量/`static`/`const` 的对比

| 写法（放在头文件） | 链接性 | 实体数量 | 跨 TU 地址相同？ | 修改是否共享？ |
| --- | --- | --- | --- | --- |
| `int g = 0;` | 外部 | 多个定义 → 链接错误 | - | - |
| `static int g = 0;` | 内部 | 每个 TU 一份 | 否 | 否 |
| `const int k = 42;` | 内部（命名空间 const） | 每个 TU 一份 | 否 | 否（本身只读） |
| `extern int g;` + 一个 `.cpp` 定义 | 外部 | 一个 | 是 | 是 |
| `inline int g = 0;` | 外部（inline） | 一个 | 是 | 是 |
| `static inline int g = 0;` | 内部 | 每个 TU 一份 | 否 | 否 |
| `inline constexpr int k = 42;` | 外部（inline） | 一个 | 是 | 只读 |

### 3.4 初始化与全局状态

- `inline` 变量同样具有静态存储期；非 `constexpr` 的动态初始化只会执行一次
- 如果多个全局对象之间存在初始化顺序依赖，仍然有 **static initialization order fiasco** 风险（和普通全局对象一样），跨翻译单元的顺序不确定
- 推荐：
  - 常量优先用 `inline constexpr`
  - 需要运行期初始化/懒加载时，用函数内 `static`（函数局部静态变量在 C++11 起线程安全初始化）或避免全局可变状态
  - 如果确实需要全局可变 `inline` 变量，注意线程安全（配合 `std::atomic`/mutex），并避免在全局初始化阶段修改它
- `inline` 变量是**语言层面的链接/ODR 机制**，不是性能优化提示；它和函数 `inline` 的含义不同

## 4. 多翻译单元示例

本目录用三个文件演示跨翻译单元共享：

- `inline_var.h`：定义 `inline` 变量和 `static inline` / `static constexpr` 静态成员，并声明 other TU 的辅助函数
- `other_tu.cpp`：在第二个翻译单元中返回这些变量的地址、修改变量
- `example.cpp`：在第一个翻译单元修改变量，比较两个 TU 中拿到的地址

核心代码：

```cpp
// inline_var.h
inline int g_shared_counter = 0;
inline constexpr int kMaxItems = 100;

struct Config {
    static inline int instance_count = 0;
    static constexpr double kPi = 3.141592653589793;
};
```

```cpp
// other_tu.cpp
int* counter_address_in_other_tu() {
    return &g_shared_counter;
}

void increment_from_other_tu() {
    ++g_shared_counter;
    ++Config::instance_count;
}
```

运行结果应看到：

- 两个翻译单元各自 `++` 一次后，`g_shared_counter == 2`、`Config::instance_count == 2`
- `counter_address_in_other_tu() == &g_shared_counter` 为真
- `pi_address_in_other_tu() == &Config::kPi` 为真（验证 `static constexpr` 隐式 inline）

## 5. 常见坑

1. **命名空间作用域写 `static inline`**：`static` 让变量变成内部链接，每个 TU 还是各有一份，并没有共享；同理放在匿名 namespace 里也不能跨 TU 共享
2. **头文件里写普通全局变量忘了 `inline`**：多个 TU 包含就 multiple definition；如果写成 `const int` 又变成每个 TU 一份内部链接实体
3. **多个 TU 的定义不一致**：通过宏条件改变 `inline` 变量初始化值、类型或命名空间，导致 ODR violation，行为未定义且难查
4. **命名空间 `const` 和 `inline const` 混淆**：`const int k = 1;` 在不同 TU 中可能是不同地址；需要单一实体用 `inline constexpr`
5. **漏写 `inline` 的类静态成员**：C++17 类内定义非 `constexpr` 静态成员通常要 `inline`；`static constexpr` 隐式 inline 是 C++17 规则，C++14 下需要类外定义
6. **全局可变 `inline` 变量的线程安全**：跨 TU 共享意味着跨线程也可能共享，多个线程同时修改是数据竞争
7. **静态初始化顺序问题**：`inline` 不解决全局对象初始化顺序问题；动态初始化对象之间不要互相依赖
8. **忘了语言版本**：`inline` 变量是 C++17 特性，`-std=c++14` 下无法编译；旧代码常用 `extern` + `.cpp` 或 `constexpr` 函数替代

## 6. 编译运行

```bash
g++ -std=c++17 -Wall -Wextra -g example.cpp other_tu.cpp -o example && ./example
```

## 7. 自测

1. 为什么 `int g = 0;` 放头文件会被多个 TU 包含后报错？`static int g = 0;` 能编译，但为什么仍然不是“全局共享”？
2. `inline` 变量满足 ODR 的条件是什么？不同 TU 中定义不一致会发生什么？
3. `inline constexpr int k = 42;` 和 `constexpr int k = 42;` 放在头文件里有什么区别？
4. C++17 中 `static inline int count = 0;` 和 `static constexpr int k = 1;` 在类内定义时分别有什么规则？
5. 如何验证两个翻译单元中的 `inline` 变量是同一个实体？
6. 哪些地方不能声明 `inline` 变量？
7. 什么场景适合用 `inline` 变量，什么场景更适合用 `inline constexpr` 或函数内局部静态变量？
