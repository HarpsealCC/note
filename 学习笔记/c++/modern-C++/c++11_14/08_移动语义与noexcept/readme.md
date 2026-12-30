# 08 移动语义与 noexcept（C++11 / C++14）

> TODO(impl): 理解 `std::vector` 扩容与 `move_if_noexcept` 实现、`noexcept` 对异常表/代码生成的影响、`std::exchange` 实现

> `01`/`03`/`06` 已经零散用过移动构造、`std::move`、`noexcept`。本章定位为**深入与查漏补缺**：什么时候移动不会真正发生、`std::exchange`/`std::swap`、拷贝省略（RVO/NRVO）、`noexcept` 与 `vector` 扩容。

## 1. 移动语义回顾

- 移动 = **资源所有权转移**（指针/句柄搬家 + 源对象置空），不是搬运内存字节
- 触发条件：用 xvalue（`std::move(x)`、返回 `T&&` 等）去构造/赋值，且类型有可用的移动构造/移动赋值
- 典型移动实现（必须 `noexcept`，并把源对象置空）：

```cpp
Buffer(Buffer&& other) noexcept
    : data_(std::exchange(other.data_, nullptr)),
      size_(std::exchange(other.size_, 0)) {}
```

- 默认生成的移动构造对**裸指针成员只是复制指针值**，不会把源对象置空；有析构 `delete` 的类必须手写移动（或改用 `unique_ptr`）
- 移动后的对象处于 **valid but unspecified state**：可以析构/重新赋值，不能依赖原来的值。`unique_ptr` 移动后为空；`std::string`/`vector` 通常变空但标准只保证有效未指定

## 2. 什么时候 `std::move` 并不会真正移动

| 情况 | 结果 |
| --- | --- |
| `const` 对象：`std::move(const_obj)` | 得到 `const T&&`，不能绑定 `T&&` → **拷贝** |
| 类型没有移动构造（声明了拷贝构造/拷贝赋值/析构，隐式移动被抑制） | → **拷贝** |
| 移动构造不是 `noexcept` 且拷贝可用（如 `vector` 扩容） | 库内部使用 `std::move_if_noexcept` → **拷贝** |
| `return std::move(local);` | 阻止 NRVO，可能多一次移动/拷贝 |
| 成员是 `const` 或不可移动 | 整体移动被删除或退化为拷贝 |
| 对 `int` 等标量 `std::move(i)` | 只是 `static_cast<int&&>`，没有资源可偷，后续仍是复制 |
| 移动构造被 `= delete` | 编译报错，不会悄悄回退 |

另外注意同名但不同的两个 `std::move`：
- `std::move(x)`（`<utility>`）：把表达式转成 xvalue
- `std::move(first, last, out)`（`<algorithm>`）：把区间元素搬移到另一个区间

## 3. 常用工具：`std::exchange` 与 `std::swap`

### 3.1 `std::exchange`（C++14, `<utility>`）

把 `new_value` 赋给 `obj`，并**返回 `obj` 的旧值**：

```cpp
int old = std::exchange(x, 5);   // 等价于：int old = x; x = 5;
```

大致实现：

```cpp
template <class T, class U = T>
T exchange(T& obj, U&& new_value) {
    T old_value = std::move(obj);
    obj = std::forward<U>(new_value);
    return old_value;
}
```

常见场景：
- 移动构造/赋值：`data_ = std::exchange(other.data_, nullptr);`（偷走并置空源对象）
- reset/清理旧资源：`int old_fd = std::exchange(fd_, -1); if (old_fd >= 0) ::close(old_fd);`
- 状态切换：`bool was_active = std::exchange(active_, false);`

坑：
- **不做自赋值保护**，移动赋值仍要自己写 `if (this != &other)`
- `new_value` 不要引用 `obj` 自身（先 move 旧值再赋回去行为怪异）
- 返回旧值是按值返回，可能发生一次移动/拷贝；旧值若是裸资源指针要自己释放

### 3.2 `std::exchange` 与 `std::swap` 的区别

| 对比 | `std::swap(a, b)` | `std::exchange(a, new_value)` |
| --- | --- | --- |
| 修改对象 | **两个**，`a`、`b` 互换内容 | **一个**，只改 `a` |
| 返回值 | `void` | `a` 的旧值 |
| 第二参数 | 另一个同类型对象，也被修改 | 新值；若传左值本身不变，要搬移需 `std::move(b)` |
| 典型用途 | 两个正常对象交换、copy-and-swap | 移动构造/赋值“偷走并置空源对象”、reset 旧资源、状态切换 |
| 实现 | 通常三次移动 | 一次移动构造旧值 + 一次赋值 |

```cpp
int* p = &x;
int* q = &y;
std::swap(p, q);                    // p=&y, q=&x（两个都变了）
int* old = std::exchange(p, q);     // p=&y, old=&x, q 仍=&y
int* old2 = std::exchange(p, nullptr); // p=nullptr, old2=&y
```

移动赋值里的两种写法：

```cpp
// A: exchange + 先释放自己的旧资源
Buffer& operator=(Buffer&& other) noexcept {
    if (this != &other) {
        delete[] data_;
        data_ = std::exchange(other.data_, nullptr);
        size_ = std::exchange(other.size_, 0);
    }
    return *this;
}

// B: swap：把旧资源交给 other，让 other 析构时释放
Buffer& operator=(Buffer&& other) noexcept {
    swap(other);
    return *this;
}
```

## 4. RVO / NRVO / 拷贝省略（C++11 / C++14）

### 概念

- **拷贝省略（copy elision）**：不调用拷贝/移动构造函数，直接在目标位置构造对象。C++11/14 允许编译器做这个优化，但**不是强制**（C++17 才引入部分保证拷贝消除，后置）
- **RVO（Return Value Optimization）**：返回临时对象时省略：

  ```cpp
  Buffer make_rvo() {
      return Buffer(5);   // 直接在调用方目标位置构造
  }
  ```

- **NRVO（Named Return Value Optimization）**：返回**具名局部变量**时省略：

  ```cpp
  Buffer make_nrvo() {
      Buffer b(5);
      return b;           // 不拷贝/移动，直接在目标位置构造
  }
  ```

### 底层视角：返回槽与隐藏指针

RVO/NRVO 的本质就是**调用方先为返回值预留存储（返回槽），被调函数直接在这块内存上构造对象**，全过程不经过局部临时对象：

- 对于类类型返回值，System V ABI 下通常由调用方传一个**隐藏指针**（如 `rdi`，即 sret 指针）指向返回槽；被调函数把返回值直接构造到 `[rdi]` 上，`rax` 返回该地址。小标量则直接放寄存器（`rax` 等）
- **RVO**：`return Tracked("rvo");` 里的临时对象直接构造在返回槽
- **NRVO**：`Tracked t("nrvo"); return t;` 里的局部变量 `t` 直接构造在返回槽，`t` 和返回对象是同一个对象；它不会在函数返回时析构，而是由调用方端拿到它的对象负责析构
- 如果调用方又用返回值初始化对象（`Tracked a = make_nrvo();`），返回槽就是 `a` 的存储，整条链路上只有一次构造，没有拷贝/移动
- 反过来，单看函数 `make_nrvo()` 的汇编，它长这样（伪代码）：
  ```asm
  make_nrvo(Tracked* sret):     ; rdi = 返回槽地址
      ; 直接以 rdi 作为 this 调用 Tracked 构造函数
      ; 返回 rdi
  ```
- 也能解释为什么 `return std::move(t);` 不能 NRVO：NRVO 要求 return 表达式是局部变量名本身；`std::move(t)` 是一个函数调用产生的 xvalue 表达式，只能走移动构造把 `t` 搬到返回槽
- 注：C++17 的保证拷贝消除（guaranteed copy elision）进一步把 prvalue 直接初始化语义标准化，C++11/14 阶段只需理解为“编译器允许的优化”

### 与移动的关系

- 如果编译器没有做省略（例如关闭优化或复杂函数），C++11 起返回局部变量会把它当作**右值**尝试移动构造（而不是拷贝）
- **不要写 `return std::move(local);`**：这会让表达式变成 xvalue，**阻止 NRVO**，反而可能多一次移动，甚至当局部变量是 `const`/不可移动时变成拷贝
- 可以用 `-fno-elide-constructors` 关闭拷贝省略，观察构造/拷贝/移动的次数变化：

```bash
g++ -std=c++14 -fno-elide-constructors -Wall -Wextra -g example_move_fallback.cpp -o example_no_elide && ./example_no_elide
```

### 其他拷贝省略场景（了解）

- 临时对象初始化同类型对象：`T x = T();`
- `throw` 表达式
- 异常处理 `catch` 参数

## 5. `noexcept` 详解

### 语法

```cpp
void f() noexcept;                          // 承诺不抛异常
void g() noexcept(true);                    // 同上
void h() noexcept(false);                   // 可能抛异常（默认）
void k() noexcept(std::is_nothrow_move_constructible_v<T>);  // 条件 noexcept（C++17 trait，C++14 可用 ::value）
void q() noexcept(noexcept(expr));          // 根据表达式是否可能抛来决定
```

C++14 中 type traits 写法：

```cpp
template <typename T>
struct Wrapper {
    T value;
    Wrapper(Wrapper&& other) noexcept(std::is_nothrow_move_constructible<T>::value)
        : value(std::move(other.value)) {}
};
```

### 运行时语义与注意

- 在 `noexcept` 函数中抛出异常 → 直接调用 `std::terminate()`（栈是否展开由实现决定，不要依赖它清理资源）
- 析构函数和 `swap` 通常应当不抛（析构默认隐式 `noexcept(true)`）
- 适合标 `noexcept`：只做指针交换/置空、不分配的移动构造/移动赋值、`swap`、简单的 getter
- **不要滥用**：如果函数内部可能分配内存/调用可能抛的代码，硬标 `noexcept` 会让异常直接变成 `std::terminate`；不确定就不标
- 查询函数是否 `noexcept`：`noexcept(f())` 运算符；`std::is_nothrow_move_constructible<T>`、`std::is_nothrow_move_assignable<T>`、`std::is_nothrow_swappable<T>`（C++17）
- 注：`noexcept` 成为函数类型的一部分是 C++17 的变化，C++11/14 暂不深入

### 异常安全等级（回顾）

- **不抛保证**：操作绝不抛异常（`noexcept`）
- **强保证**：失败时状态回滚到调用前（copy-and-swap 是典型实现）
- **基本保证**：失败后对象仍是有效状态，但内容可能改变
- **无保证**：失败后对象状态未定义

## 6. `noexcept` 与 `std::vector` 扩容 / `std::move_if_noexcept`

`std::vector` 扩容时，为了保证分配新内存或构造新元素失败时仍满足强异常安全，会选择：

- 移动构造是 `noexcept`（或类型不可拷贝）→ **移动**旧元素
- 移动构造可能抛且类型可拷贝 → **拷贝**旧元素

这就是为什么移动构造/移动赋值加 `noexcept` 很重要：不加会性能回退成拷贝。`std::move_if_noexcept`（`<utility>`）就是做这个选择：返回 `const T&`（拷贝）或 `T&&`（移动）。

```cpp
// 伪代码
for (auto& e : old_storage) {
    if (std::is_nothrow_move_constructible<T>::value || !std::is_copy_constructible<T>::value)
        new_storage(i) = std::move(e);
    else
        new_storage(i) = e;
}
```

## 7. 示例与编译运行

```bash
g++ -std=c++14 -Wall -Wextra -g example_move_fallback.cpp -o example_move_fallback && ./example_move_fallback
g++ -std=c++14 -Wall -Wextra -g example_noexcept.cpp -o example_noexcept && ./example_noexcept
# 关闭拷贝省略，观察 RVO/NRVO 的差异
g++ -std=c++14 -fno-elide-constructors -Wall -Wextra -g example_move_fallback.cpp -o example_move_no_elide && ./example_move_no_elide
```

- `example_move_fallback.cpp`：const 对象 `std::move` 退化拷贝、只可拷贝类型、`return std::move(local)` 抑制 NRVO、RVO/NRVO 计数、`std::exchange` 实现移动构造/赋值、reset 旧资源、swap vs exchange
- `example_noexcept.cpp`：`noexcept` 查询、条件 `noexcept`、`vector` 扩容时 noexcept 移动 vs 可能抛移动的拷贝回退、`move_if_noexcept` 行为

## 8. 自测

1. `std::move` 之后对象一定被“搬空”了吗？有哪些情况 `std::move` 不会真正移动？
2. `std::exchange` 和 `std::swap` 的区别是什么？各自适合什么场景？
3. 什么是 RVO 和 NRVO？为什么 `return std::move(local);` 通常不好？
4. `noexcept` 函数内部抛异常会怎样？为什么移动构造通常要标 `noexcept`？
5. `std::vector` 扩容时什么时候会从移动退化成拷贝？`std::move_if_noexcept` 起什么作用？
6. 强异常安全、基本异常安全、不抛保证分别是什么意思？copy-and-swap 提供哪一种？
7. `std::move(x)` 和 `std::move(first, last, out)` 是同一个东西吗？
