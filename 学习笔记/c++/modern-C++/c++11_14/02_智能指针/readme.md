# 02 智能指针

> TODO(impl): 理解 `shared_ptr` 控制块、强弱引用计数原子操作、`make_shared` 内存布局，以及 `unique_ptr` 零开销与自定义 deleter 类型擦除实现（libstdc++ `bits/shared_ptr_base.h`）


## 1. `unique_ptr`：独占所有权
- 独占拥有对象，**不能拷贝，只能移动**（`std::move`）
- 默认 deleter 为空类，EBO 优化后大小与裸指针相同（8 字节），几乎零开销
- 关键 API：`make_unique<T>(args...)`、`get()`、`release()`、`reset()`
- 数组：`std::unique_ptr<T[]>` + `std::make_unique<T[]>(n)`，析构调用 `delete[]`
- 自定义 deleter 是类型的一部分：`std::unique_ptr<FILE, decltype(&std::fclose)>`

```cpp
auto p = std::make_unique<Resource>("a");
take_ownership(std::move(p));          // 所有权通过函数参数转移
auto raw = p.release();                // 放弃所有权，返回裸指针（危险，少用）
p.reset(new Resource("b"));            // 释放旧对象并接管新对象
```

**适用场景**：成员变量持有对象（pimpl）、工厂函数返回、容器里存多态对象 `std::vector<std::unique_ptr<Base>>`、作为函数参数明确表达“所有权转移”。

### pimpl 与不完整类型（坑）

**pimpl（pointer to implementation）**：把类的私有实现放到一个只做前向声明的嵌套类 `Impl` 中，头文件里只保留一个指向它的指针（通常 `unique_ptr<Impl>`），把实现细节、私有成员和额外头文件依赖全部挪进 `.cpp`。

**目的**：减少头文件依赖、加快编译、隐藏实现细节、保持 ABI 稳定（改私有成员不改变对象大小和布局）。

```cpp
// widget.h
#include <memory>

class Widget {
public:
    Widget();
    ~Widget();                            // 析构声明在头文件，定义必须在 .cpp
    Widget(Widget&&) noexcept;            // 因声明了析构，移动操作需显式声明
    Widget& operator=(Widget&&) noexcept;
private:
    class Impl;                           // 前向声明：此处 Impl 是“不完整类型”
    std::unique_ptr<Impl> pimpl_;
};
```

```cpp
// widget.cpp
#include "widget.h"

class Widget::Impl {                      // 只有在这里 Impl 才是完整类型
    int data_ = 0;
public:
    void work() { /* ... */ }
};

Widget::Widget() : pimpl_(std::make_unique<Impl>()) {}
Widget::~Widget() = default;              // 关键：在 Impl 完整的位置定义析构
Widget::Widget(Widget&&) noexcept = default;
Widget& Widget::operator=(Widget&&) noexcept = default;
```

**为什么会报错**：
- 如果析构函数没有声明（或只在头文件里 `= default`），编译器会在每个使用 `Widget` 的 `.cpp` 中隐式生成 `~Widget()` 的内联代码
- 生成析构代码需要析构成员 `pimpl_` → 调用 `unique_ptr<Impl>::~unique_ptr()` → 调用 `default_delete<Impl>::operator()` 里的 `delete pimpl_`
- `delete` 要求知道 `Impl` 的完整定义（大小、析构函数），但头文件里只有前向声明 `class Impl;`，于是编译报错：
  - `error: invalid application of 'sizeof' to incomplete type 'Widget::Impl'`
  - 或 `static assertion failed: can't delete pointer to incomplete type`
- 解法：把 `~Widget()` 的定义放到 `widget.cpp`（这里 `Impl` 完整）。同理，需要接触 `unique_ptr<Impl>` 的成员函数、移动构造/移动赋值也应放在 `.cpp` 定义；而且声明了析构函数后移动操作不再被隐式声明，所以要在头文件显式声明、在 `.cpp` 里 `= default`（或在 `.cpp` 里手写实现）。

**为什么 `shared_ptr` 没有这个问题**：
- `shared_ptr` 在构造对象时（此时 `Impl` 在 `.cpp` 中完整）就把 **deleter 类型擦除存进控制块**
- `shared_ptr` 析构只做引用计数 -1，并通过控制块里保存的 deleter 函数调用销毁对象，编译期不需要 `Impl` 的完整类型
- 所以 pimpl 用 `std::shared_ptr<Impl>` 时，析构函数可以在头文件 `= default`
- 代价：多一次控制块分配/原子计数；并且默认拷贝 `Widget` 会浅拷贝、共享同一个 `Impl`。pimpl 通常想要值语义（深拷贝），需要自己在 `.cpp` 中实现拷贝构造和拷贝赋值（`make_shared<Impl>(*other.pimpl_)`）

**其他注意**：
- pimpl 每次构造有一次额外堆分配、每次成员访问多一次指针跳转；性能敏感的热路径对象（如 HFT 高频结构）要权衡，普通业务类/库接口更适合
- 如果 `Impl` 需要访问外层 `Widget`，可以在 `Impl` 中保存 `Widget*` 或传引用
- 另一种规避不完整类型的写法是头文件用 `std::unique_ptr<Impl, void(*)(Impl*)>` 并在 `.cpp` 提供销毁函数，但常见做法还是把析构定义放 `.cpp`

## 2. `shared_ptr`：共享所有权

### 内部结构（重点）

`shared_ptr` 由两部分组成（通常 16 字节）：
1. 对象指针：指向被管理的对象
2. 控制块指针：控制块里有**强引用计数 use_count**、**弱引用计数 weak_count**、deleter、allocator

```cpp
std::shared_ptr<T> sp;   // { T* ptr; control_block* cb; }
```

- 拷贝 `shared_ptr` → 强引用计数原子 +1；析构 → 原子 -1，为 0 时销毁对象
- 强引用计数为 0 时对象析构；**强引用和弱引用计数都为 0 时控制块才释放**
- `make_shared<T>` 把对象和控制块分配在**同一块内存**里（一次分配，更快、更省）；缺点：`weak_ptr` 还活着时整块内存都不能释放

```cpp
auto sp = std::make_shared<Resource>("shared");  // use_count = 1
auto sp2 = sp;                                    // use_count = 2
std::cout << sp.use_count();
```

### 构造方式与坑

- 优先 `std::make_shared<T>(args...)`：异常安全、少一次分配
- **不要用同一个裸指针构造两个 `shared_ptr`**：会创建两个控制块，导致 double free
  ```cpp
  T* raw = new T;
  std::shared_ptr<T> a(raw);
  std::shared_ptr<T> b(raw);   // 错误！两个控制块
  ```
- **不要在类成员函数里写 `shared_ptr<Self>(this)`**：同样会新建控制块，应继承 `enable_shared_from_this`（见第 4 节）
- 自定义 deleter 时必须用 `shared_ptr<T>(raw, deleter)`，不能用 `make_shared`：
  ```cpp
  std::shared_ptr<FILE> f(std::fopen("a.txt", "r"),
                          [](FILE* fp) { if (fp) std::fclose(fp); });
  ```
- 数组：C++17 起 `std::make_shared<T[]>(n)` 可用；更早版本要手写 deleter `std::default_delete<T[]>`

### aliasing constructor（别名构造）

共享同一个控制块、保活整个对象，但指向其内部成员/子对象：

```cpp
auto owner = std::make_shared<std::vector<int>>(1024);
std::shared_ptr<int> elem(owner, &(*owner)[0]);  // 指向首元素，owner 生命周期延长
```

常用于缓冲区切片、访问向量内部元素而不拷贝。`shared_ptr<void>` 也能用同样方式持有类型擦除的 deleter：
`std::shared_ptr<void> p(raw, [](void* q){ delete static_cast<Foo*>(q); });`

## 3. `weak_ptr`：不拥有对象的观察者

- 从 `shared_ptr` 构造，**不增加强引用计数**（只增加弱引用计数）
- 不拥有对象，**不能解引用**（没有 `operator*` / `operator->` / `get()`），必须 `lock()` 升级成 `shared_ptr`
- 对象销毁后 `weak_ptr` 仍然存在（控制块要等弱引用也为 0 才释放），但已经无法访问对象

### 常用 API

| API | 说明 |
| --- | --- |
| `std::weak_ptr<T> wp;` | 构造空 `weak_ptr`，`expired()==true` |
| `std::weak_ptr<T> wp(sp);` / `wp = sp;` | 从 `shared_ptr` 构造/赋值，不增加强引用计数 |
| `std::weak_ptr<T> wp2(wp);` / `wp2 = wp;` | 拷贝，增加弱引用计数，不影响强引用计数 |
| `wp.lock()` | 尝试提升为 `shared_ptr<T>`；对象已销毁返回空 `shared_ptr` |
| `wp.expired()` | 对象是否已销毁（等价于 `use_count()==0`） |
| `wp.use_count()` | 返回强引用计数（多线程下只是近似值；不要用它判断能否安全访问） |
| `wp.reset()` | 释放弱引用并置空 |
| `wp.swap(other)` | 交换两个 `weak_ptr` |
| `wp.owner_before(other)` | 按控制块排序（可作 `set/map` 的 key，配合 `std::owner_less`） |
| 派生类 → 基类转换 | `weak_ptr<Base> wb = weak_ptr<Derived>`（与 `shared_ptr` 一致的转换构造） |

```cpp
std::weak_ptr<Resource> wp = sp;   // 不增加强引用计数
if (auto locked = wp.lock()) {     // locked 是 shared_ptr<Resource>
    // 对象还活着，locked 存在期间保活
} else {
    // 对象已销毁
}
wp.reset();                        // 放弃观察
```

**`lock()` vs `expired()`**：单线程里两者都能判断对象是否存活；多线程下不要先 `expired()` 再 `lock()`（两次检查之间对象可能被别的线程销毁）。正确做法是直接 `lock()`，检查返回的 `shared_ptr` 是否为空，并在其生命周期内使用。

### 使用场景

1. **打破循环引用**：双向链表/父子节点/观察者里一方用 `weak_ptr`（见 `example.cpp`）
2. **观察者 / 回调安全访问**：对象可能已销毁，`lock()` 失败就跳过，不强行续命
3. **缓存**：缓存存 `weak_ptr`，不延长对象寿命；`lock()` 失败则重新创建
4. `enable_shared_from_this` 内部就是靠 `weak_ptr` 实现

### 示例

完整可运行示例见 [`weak_ptr_example.cpp`](weak_ptr_example.cpp)

## 4. `enable_shared_from_this`

> 源码级剖析（SFINAE、ADL、隐藏友元、访问检查、精简复刻）：[`enable_shared_from_this源码剖析.md`](enable_shared_from_this源码剖析.md)
> 实战示例（cppreference 风格 `Good`/`Best`/`Bad` 对照）：[`enable_shared_from_this_example.cpp`](enable_shared_from_this_example.cpp)

**问题场景**：对象被 `shared_ptr` 管理，成员函数里需要把“指向自己的 `shared_ptr`”交给异步回调/线程池/socket 回调，以延长对象生命周期，如果调用方本身就持有shared_ptr，直接传过去或者lambda捕获就行：

```cpp
class Session : public std::enable_shared_from_this<Session> {
public:
    void start() {
        auto self = shared_from_this();           // 得到指向自己的 shared_ptr
        timer_.schedule([self] { self->on_timeout(); });  // 回调期间保活
    }
    void on_timeout();
};
```

**原理**：
- 内部有一个 `std::weak_ptr<T> _M_weak_this`；对象首次被 `shared_ptr` 接管时，自动把 `_M_weak_this` 绑定到对应控制块
- `shared_from_this()` 等价于从 `_M_weak_this` 提升出 `shared_ptr`，对象已销毁或未绑定则抛 `std::bad_weak_ptr`
- C++17 新增 `weak_from_this()`，返回 `weak_ptr`（未绑定时为空，不抛异常）
- 编译期如何探测基类（SFINAE/ADL/隐藏友元）见上方源码剖析文档

**前提与坑**：
- 对象必须已经由 `shared_ptr`（或 `make_shared`）管理；直接栈对象或裸 `new` 后调用会抛 `std::bad_weak_ptr`
- 不要在构造函数里调用 `shared_from_this()`（此时控制块还没绑上，即使对象正在被 make_shared 创建）；析构函数里调用也可能抛异常
- 若只需“对象活着时调用，死了就跳过”，优先用 `weak_ptr` 观察者模式，而不是无条件 `shared_from_this()` 保活

## 5. 常见面试题 / 坑汇总

1. `shared_ptr` 是线程安全的吗？
   - 控制块的引用计数增减是**原子操作**，多线程拷贝/析构同一个 `shared_ptr` 对象本身是安全的（但并发读写同一个 `shared_ptr` 变量仍需锁或 `atomic<shared_ptr>`）
   - 被管理对象本身**不是**线程安全的，需要自己加锁
   - `use_count()` 在多线程下只是一个近似值
2. 循环引用：`A` 持有 `shared_ptr<B>`，`B` 持有 `shared_ptr<A>`，两者永远不释放；解决：一方改 `weak_ptr`
3. `shared_ptr` 传参：
   - 只读使用 → `const T&` 或 `T&`/`T*`，别拷贝 `shared_ptr`
   - 需要共享所有权 → 值传递 `shared_ptr<T>`
   - “可能为空/可能接管” → `shared_ptr<T>` 值传递或 `const shared_ptr<T>&`
4. `unique_ptr` vs `shared_ptr` 选择：默认 `unique_ptr`，只有在确实多方共享生命周期时才用 `shared_ptr`；`shared_ptr` 有原子计数和 16 字节开销
5. `shared_ptr` 大小：通常 16 字节（2 个指针），`unique_ptr` 通常 8 字节

## 6. 自己实现简易 `shared_ptr`

见同目录 `simple_shared_ptr.cpp`，核心结构：

```cpp
template <typename T>
class SimpleSharedPtr {
    struct ControlBlock {
        T* ptr;
        std::atomic<long> strong{1};
    };
    ControlBlock* cb_ = nullptr;
    // 拷贝：cb_->strong.fetch_add(1)
    // 析构：fetch_sub(1)，减之前为 1 则 delete ptr + delete cb_
};
```

要点：
- 多个智能指针共享同一个 `ControlBlock`：拷贝 = `cb_` 指针复制 + 计数 `fetch_add(1)`（`relaxed`）；析构用 `fetch_sub(1, acq_rel) == 1` 判断最后一个持有者
- 拷贝赋值要处理自赋值（先 `release()` 再接管对方）；移动构造/赋值偷走 `cb_` 并把对方置空
- 引用计数用 `std::atomic` 保证并发拷贝/析构安全；被管理对象本身仍非线程安全
- 扩展 `weak_ptr` 的思路：控制块加 `std::atomic<long> weak`，对象在 `strong==0` 时析构、控制块在 `weak==0` 才释放；`lock()` 即 `strong` 非 0 时 +1

## 7. 编译运行

```bash
g++ -std=c++20 -Wall -Wextra -g example.cpp -o example && ./example
g++ -std=c++20 -Wall -Wextra -g weak_ptr_example.cpp -o weak_ptr_example && ./weak_ptr_example
g++ -std=c++20 -Wall -Wextra -g simple_shared_ptr.cpp -o simple_shared_ptr && ./simple_shared_ptr
g++ -std=c++20 -Wall -Wextra -g enable_shared_from_this_example.cpp -o enable_shared_from_this_example && ./enable_shared_from_this_example
# 用 ASan 观察 Bad 的 double free 调用栈：
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address enable_shared_from_this_example.cpp -o enable_shared_from_this_example_asan && ./enable_shared_from_this_example_asan
```

> 注意：`enable_shared_from_this_example.cpp` 的 `testBad()` 故意演示 `shared_ptr<Bad>(this)` 造成的 double free，运行到最后会以 `double free or corruption` / `Aborted` 结束，这是预期行为；想正常跑完可临时注释掉 `main` 里的 `testBad()`。

## 8. 自测

1. `std::unique_ptr` 为什么不能拷贝？如何转移所有权？
2. 写出 `shared_ptr` 的控制块里有哪些内容，`make_shared` 相比 `shared_ptr(new T)` 的两个优点和一个小缺点。
3. 如何用 `weak_ptr` 打破循环引用？`lock()` 和 `expired()` 的区别是什么？
4. `enable_shared_from_this` 解决什么问题？在构造函数里调用 `shared_from_this()` 会怎样？
5. 为什么同一个裸指针不能初始化两个 `shared_ptr`？
