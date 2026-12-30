# 06 特殊成员函数（C++11 / C++14）

> TODO(impl): 理解编译器隐式声明/删除特殊成员的规则实现、生成代码、`= default`/`= delete` 处理与 RVO/NRVO 在 ABI 层面的体现

> 特殊成员函数是编译器会**自动声明/生成**的一组成员函数。前面 01 移动语义、02 智能指针、03 RAII 都用到了它们，这一章系统整理。

## 1. 六个特殊成员函数

C++11 起一共 6 个：

```cpp
class T {
public:
    T();                          // 1. 默认构造函数
    T(const T&);                  // 2. 拷贝构造函数
    T(T&&) noexcept;              // 3. 移动构造函数（C++11）
    T& operator=(const T&);       // 4. 拷贝赋值运算符
    T& operator=(T&&) noexcept;   // 5. 移动赋值运算符（C++11）
    ~T();                         // 6. 析构函数
};
```

| 函数 | 典型调用场景 | 默认行为 |
| --- | --- | --- |
| 默认构造 | `T t;` / `new T` / 容器默认构造元素 | 默认初始化成员（类成员调其默认构造） |
| 拷贝构造 | `T b(a);`、`T b = a;`、按值传参/返回 | 逐成员拷贝构造（基类、成员、数组逐元素） |
| 移动构造 | `T b(std::move(a));`、返回临时对象 | 逐成员移动构造；标量成员只是复制，源对象不会被自动清零 |
| 拷贝赋值 | `b = a;` | 逐成员拷贝赋值；应返回 `T&` 并处理自赋值 |
| 移动赋值 | `b = std::move(a);` | 逐成员移动赋值；应返回 `T&` |
| 析构 | 对象离开作用域、delete、异常栈展开 | 逐成员析构（逆序） |

## 2. 何时隐式声明/生成（重点）

### 默认构造函数

只有类中**没有任何用户声明的构造函数**时，编译器才隐式声明默认构造函数（`= default` 显式声明也算用户声明）。

### 拷贝/移动的生成规则（C++11/14）

| 用户声明的成员 | 影响 |
| --- | --- |
| 任意构造函数（含拷贝/移动构造） | 不再隐式生成默认构造函数 |
| 拷贝构造、拷贝赋值、移动构造、移动赋值、析构 中任意一个（含 `= delete`、`= default` 写法） | 不再隐式生成移动构造和移动赋值（会退回复制，除非显式 `= default`） |
| 移动构造或移动赋值 | 隐式拷贝构造/拷贝赋值被定义为 **deleted**（防止意外浅拷贝） |
| 拷贝构造、拷贝赋值或析构 | 隐式拷贝构造/拷贝赋值被弃用（deprecated）；建议显式写出来 |

**关键：`= delete` 和 `= default` 都算“用户声明”**，只要类里有这条声明，就会影响隐式生成。

#### 常见误区：delete 拷贝 / 析构 `= default` 会让移动一起消失

1. **删除拷贝构造/拷贝赋值但没写移动**：

   ```cpp
   struct A {
       A() = default;
       A(const A&) = delete;
       A& operator=(const A&) = delete;
       // 没写移动构造/移动赋值
   };
   ```
   用户声明了拷贝操作 → 隐式移动构造/移动赋值**不会被生成**；而拷贝又被删除 → `A` **既不能拷贝也不能移动**（`is_copy_constructible`、`is_move_constructible`、`is_move_assignable` 都是 false）。想要 move-only，必须显式写：
   ```cpp
   A(A&&) noexcept = default;
   A& operator=(A&&) noexcept = default;
   ```

2. **析构函数写成 `~A() = default;`（甚至 `~A() {}`）**：

   ```cpp
   struct B {
       B() = default;
       B(const B&) = default;
       B& operator=(const B&) = default;
       ~B() = default;   // 用户声明析构，哪怕 = default，也抑制隐式移动
   };
   ```
   隐式移动构造/移动赋值不会生成；用右值初始化/赋值时**回退到拷贝构造/拷贝赋值**。注意此时 `std::is_move_constructible<B>::value` 仍然可能是 `true`（因为 `const B&` 拷贝构造能绑定右值），但它底层调用的是拷贝而不是移动；可以观察构造打印或看“移动构造是否是 `noexcept`”来判断（没有隐式移动时可能不是 nothrow move）。修复：显式 `B(B&&) noexcept = default; B& operator=(B&&) noexcept = default;`（或者遵循 Rule of 0，不手写析构/拷贝）。

3. **反过来**：显式声明了移动构造/移动赋值后，隐式拷贝构造/拷贝赋值会被定义为 deleted；如果还需要拷贝，要显式 `B(const B&) = default; B& operator=(const B&) = default;`（前提是成员都可拷贝）。

其他导致特殊成员被删除的情况：
- 有 `const` 成员或引用成员 → 拷贝/移动赋值被删除（无法重新绑定/赋值）
- 有不可拷贝成员（如 `unique_ptr`）→ 拷贝构造/拷贝赋值被删除
- 有不可移动成员 → 移动构造/移动赋值被删除

> 实践记忆：**声明析构函数会抑制隐式移动**，所以带析构的资源类要显式写移动操作（或全部 `= default`）。

## 3. Rule of 0 / 3 / 5

- **Rule of 0（首选）**：成员都用 `std::string`、`std::vector`、智能指针等 RAII 类型，自己不声明任何特殊成员函数，全部用编译器默认生成
- **Rule of 3**：自己管理资源（如裸指针 `new[]`）时，拷贝构造、拷贝赋值、析构必须同时写
  - 只写其中一个 → 浅拷贝 double free、赋值泄漏、自赋值出问题等
- **Rule of 5**：C++11 加上移动构造、移动赋值，共 5 个（析构 + 拷贝 + 移动）

典型：手写 `Buffer`（见 `example_rule_of_five.cpp`）从 Rule of 3 升级到 Rule of 5。

## 4. 拷贝构造与拷贝赋值

```cpp
class Buffer {
public:
    Buffer(const Buffer& other)                  // 拷贝构造：参数必须是 const 引用
        : data_(new int[other.size_]), size_(other.size_) {
        std::copy(other.data_, other.data_ + size_, data_);
    }

    Buffer& operator=(const Buffer& other) {     // 拷贝赋值：返回 T&
        if (this != &other) {                    // 自赋值检查
            Buffer tmp(other);                   // copy-and-swap：先构造副本（可能抛异常）
            swap(tmp);                           // 成功后再交换（noexcept）
        }
        return *this;
    }
};
```

要点：
- 拷贝构造参数是 `const T&`（如果按值传参会无限递归）
- 拷贝赋值返回 `*this` 的引用，支持 `a = b = c`
- 自赋值（`a = a`）要安全：先释放自己再读对方会直接出问题
- copy-and-swap 提供强异常安全（构造临时对象失败时原对象不变）
- 拷贝构造可以声明为 `explicit`（禁止隐式转换）

## 5. 移动构造与移动赋值

```cpp
Buffer(Buffer&& other) noexcept
    : data_(std::exchange(other.data_, nullptr)),
      size_(std::exchange(other.size_, 0)) {}

Buffer& operator=(Buffer&& other) noexcept {
    if (this != &other) {
        delete[] data_;                               // 先释放自己
        data_ = std::exchange(other.data_, nullptr);  // 偷走对方资源并置空
        size_ = std::exchange(other.size_, 0);
    }
    return *this;
}
```

要点：
- **必须 `noexcept`**：`std::vector` 扩容时使用 `move_if_noexcept`，移动构造不是 `noexcept` 时会退化成拷贝（性能坑）
- 移动构造/赋值要**把源对象置空**（`std::exchange`），否则双方析构会 double free
- **默认生成的移动不会清零裸指针成员**：默认移动对裸指针只是复制指针值，源对象仍指向同一块内存；如果类有析构 `delete`，必须手写移动（或改用 `unique_ptr`）
- moved-from 对象处于 **valid but unspecified state**：可以析构、重新赋值，但不能依赖它还有原来的值
- 移动赋值先释放自己的资源，再接管对方的资源；有自赋值可能时也要判断

## 6. `= default` 与 `= delete`

```cpp
class NonCopyable {
public:
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;

    NonCopyable() = default;
    NonCopyable(NonCopyable&&) noexcept = default;
    NonCopyable& operator=(NonCopyable&&) noexcept = default;
    ~NonCopyable() = default;
};
```

- `= default`：让编译器生成默认实现；可写在类内声明处或类外定义处；写在类内时是隐式 inline
- `= delete`：显式删除函数，比 `private` 未定义更清晰（编译期报错信息更好）；删除的函数仍参与重载决议，选到就报错
- 声明了析构函数又想保留默认移动时：
  ```cpp
  ~T() = default;         // 用户声明了析构，抑制隐式移动
  T(T&&) = default;       // 显式恢复
  T& operator=(T&&) = default;
  ```
  如果成员本身不可移动，`= default` 的移动会被定义为 deleted
- `= delete` 也可以删除其他函数（如禁用重载/禁止某种参数类型的转换）

## 7. 继承中的特殊成员函数与虚析构

- 派生类的隐式拷贝/移动会调用基类和成员的对应特殊成员
- 基类/成员不可拷贝（如 `unique_ptr`）→ 派生类拷贝构造被自动删除（除非自己实现深拷贝）
- 基类有 `virtual ~Base()`，派生类析构自动 override；多态基类**必须虚析构**，否则通过基类指针 delete 派生对象是 UB（编译选项 `-Wnon-virtual-dtor` 可提醒）
- 派生类声明析构同样会抑制隐式移动，需要时写 `= default`
- 虚函数带来的动态进发；C++11 `override`/`final` 关键字用于检查重写

## 8. 默认成员初始化（C++11）

```cpp
struct Point {
    int x = 0;        // 默认成员初始化器
    int y = 0;
};
```
- 没有在构造函数初始化列表中显式初始化的成员会用默认成员初始化器
- 引用成员和 const 成员必须初始化

## 9. 特殊用法：限制对象创建位置（仅堆上 / 仅栈上）

### 9.1 不在栈上创建：HeapOnly

核心思路：**让析构函数在类外不可访问**，栈对象离开作用域时必须调用析构函数 → 编译失败；配合私有构造函数 + 静态工厂。

```cpp
class HeapOnly {
public:
    static HeapOnly* create() {
        return new HeapOnly();        // 类内可以访问私有构造/析构
    }
    void destroy() {
        delete this;                  // 类内可以访问私有析构
    }
    static std::unique_ptr<HeapOnly, void (*)(HeapOnly*)> create_unique() {
        return std::unique_ptr<HeapOnly, void (*)(HeapOnly*)>(
            new HeapOnly(), [](HeapOnly* p) { delete p; });  // 成员函数内的 lambda 可访问私有析构
    }

private:
    HeapOnly() = default;
    ~HeapOnly() = default;            // 私有析构：类外不能栈对象 / 不能直接 delete
};
```

- `HeapOnly h;` → 编译错误（析构函数私有）
- `new HeapOnly` 类外也不行（构造函数私有），只能走 `create()`
- `delete p;` → 编译错误，必须 `p->destroy()` 或用带自定义 deleter 的 `unique_ptr`
- `std::make_unique<HeapOnly>()` 也编不过（需要访问构造函数），所以用 `create_unique()`

### 9.2 删除析构函数 `~T() = delete` 能吗？

能阻止栈对象，但**副作用更大**：

```cpp
struct DeletedDtor {
    DeletedDtor() = default;
    ~DeletedDtor() = delete;
};
// DeletedDtor d;                  // 编译错误：析构函数被删除
// DeletedDtor* p = new DeletedDtor();  // 可以 new（构造函数没删）
// delete p;                       // 编译错误：无法执行 delete（析构函数被删除）
```

- 析构函数被删除后，对象**无法正常销毁**：不能 `delete`、不能作为自动/静态/成员对象（这些场景都需要析构）
- 只适合“故意永不析构”的特殊对象（如某些全局单例/裸内存放置对象），一般**不推荐**用 `~T() = delete` 实现 HeapOnly；用私有/受保护析构 + 工厂更可控
- 也不能通过继承/放置 new 完全封死所有创建路径，这只是 API 层面的约束

### 9.3 反过来：只能栈上创建（禁止 `new`）

删除类专属的 `operator new` / `operator new[]`：

```cpp
struct StackOnly {
    StackOnly() = default;
    static void* operator new(std::size_t) = delete;
    static void* operator new[](std::size_t) = delete;
};

StackOnly s;                    // OK，栈对象
// StackOnly* p = new StackOnly(); // 编译错误：operator new 被删除
// std::vector<StackOnly> v(10);   // 也可能编不过（容器用 operator new）
```

- 这个限制只针对普通的 `new` 表达式；placement new / 全局 `::new` 仍可能绕过，不是安全边界
- 常用于禁止堆分配的小型值类型/工具类

## 10. 编译运行

```bash
g++ -std=c++14 -Wall -Wextra -g example_rule_of_five.cpp -o example_rule_of_five && ./example_rule_of_five
g++ -std=c++14 -Wall -Wextra -g example_default_delete.cpp -o example_default_delete && ./example_default_delete
g++ -std=c++14 -Wall -Wextra -g example_creation_restriction.cpp -o example_creation_restriction && ./example_creation_restriction
```

## 11. 自测

1. 六个特殊成员函数分别是什么？各自的默认实现做什么？
2. 声明了析构函数后，移动构造还会隐式生成吗？怎么恢复？不恢复会有什么性能影响？
3. Rule of 0/3/5 分别是什么？为什么优先 Rule of 0？
4. 拷贝赋值为什么返回 `T&`？如何安全处理自赋值？copy-and-swap 有什么好处？
5. 为什么移动构造要加 `noexcept`？`std::vector` 扩容时发生了什么？
6. 默认生成的移动构造对裸指针成员做了什么？为什么会有 double free 风险？
7. `= delete` 和把拷贝构造函数放 private 不实现，有什么区别？
8. 多继承/多态基类为什么需要虚析构？
9. 如何实现“只能在堆上创建”的对象？为什么 `~T() = delete` 不推荐？私有析构函数怎么配合工厂/自定义 deleter？
10. 如何禁止 `new` 但允许栈对象？这种限制是绝对的吗？
