# `enable_shared_from_this` 源码剖析（libstdc++）

> 对应笔记：[`readme.md`](readme.md) 第 4 节。
> 环境：GCC 13 libstdc++（`/usr/include/c++/13/bits/shared_ptr_base.h`、`shared_ptr.h`），本机 2026-12-17 核对。不同 GCC 版本行号可能略有偏移，代码逻辑一致。

`enable_shared_from_this<X>` 让类 `X` 在“被 `shared_ptr` 接管”时，自动在内部保存一个指向自己的 `weak_ptr`，从而能在成员函数里通过 `shared_from_this()` 拿到指向自己的 `shared_ptr`。

它要解决三个问题：

1. **何时触发**：`shared_ptr` 接管裸指针时怎么发现并初始化对象里的 `_M_weak_this`？
2. **编译期探测**：怎么判断 `X` 是否（可访问且无歧义地）继承了某个 `enable_shared_from_this` 基类？没有的话如何做到零代价？
3. **运行期初始化**：找对基类子对象后，把哪个指针和哪个控制块塞进 `_M_weak_this`？

---

## 前置知识点

看懂后面的实现需要五个基础：**友元（隐藏友元）**、**ADL**、**SFINAE**、**decltype**、**私有继承与访问控制**。它们在这段代码里是串在一起用的：

```
ADL 找到隐藏友元 → 重载决议检查 D* → Base* 转换（public、无歧义）
→ decltype 表达式良构 → void_t 命中偏特化 → __has_esft_base::value == true
→ enable_if 选出真分支重载 → 运行期调用 _M_weak_assign 初始化 weak_ptr
```

### 1. 友元（friend）与隐藏友元

`friend` 允许非成员函数或另一个类访问当前类的 private/protected 成员。

```cpp
namespace my {
class A {
    int x_ = 42;
    // 定义在类内部，但它是命名空间 my 里的非成员函数（隐藏友元）
    friend int get_x(const A& a) { return a.x_; }
};
}  // namespace my

int v = get_x(my::A{});  // 只能通过 ADL 找到（见下一节）
```

“隐藏友元（hidden friend）”指**只在类内定义的 friend 函数**：它不会像普通函数那样被名字查找看到，只有通过 ADL 才会进入候选集。

本文中的两个用法：
- `enable_shared_from_this` 里的 `friend const enable_shared_from_this* __enable_shared_from_this_base(...)` 是隐藏友元，专门给 ADL 探测用；
- `friend class __shared_ptr;` 让 `__shared_ptr` 能调用 `enable_shared_from_this` 的私有成员 `_M_weak_assign` 和访问 `_M_weak_this`。

### 2. ADL（Argument-Dependent Lookup，实参依赖查找）

无限定调用函数（如 `func(a)`）时，除了普通名字查找外，编译器还会到**实参类型关联的命名空间/类**里查找：

- 实参是指针/引用时先去掉引用和指针，看所指类型；
- 关联类包括该类本身、它的**直接和间接基类**、闭包类等；
- 关联命名空间包括关联类所在的命名空间以及模板实参所在的命名空间。

隐藏友元**只能靠 ADL 找到**：当 `_Yp*` 继承自 `enable_shared_from_this<X>` 时，`enable_shared_from_this<X>` 是 `_Yp` 的基类，属于关联类，于是定义在它内部的隐藏友元 `__enable_shared_from_this_base` 进入重载候选集；不继承就没有这个基类，ADL 找不到任何候选，调用表达式不合法。

简化示例：

```cpp
namespace my {
struct Base {
    friend int probe(const Base*) { return 1; }  // 隐藏友元
};
}
struct Derived : my::Base {};

int a = probe(static_cast<my::Base*>(nullptr));  // OK，ADL 找到
// probe(static_cast<Derived*>(nullptr));         // 也 OK：Derived* → Base* 转换后匹配
// struct Unrelated {};
// probe(static_cast<Unrelated*>(nullptr));        // 编译错误：找不到 probe
```

> 注意：ADL 找到候选只是第一步，还要经过重载决议检查参数转换是否可行；私有继承/二义性会在这一步被刷掉（见第 5 点）。

### 3. SFINAE 与 `__void_t` 探测惯用法

**SFINAE**（Substitution Failure Is Not An Error）：模板实参替换失败时，只要失败发生在“立即上下文”中，就把该候选从重载集中移除，而不是报编译错误。利用这一点可以在编译期探测某个表达式/类型是否存在。

```cpp
template <class T, class = void>
struct has_member_type : std::false_type {};

template <class T>
struct has_member_type<T, std::void_t<typename T::value_type>> : std::true_type {};

struct WithType { using value_type = int; };
struct Without {};
static_assert(has_member_type<WithType>::value);
static_assert(!has_member_type<Without>::value);
```

- `std::void_t<X>`（libstdc++ 内部叫 `__void_t`）：先对 `X` 做模板实参替换；`X` 合法就得到 `void`，从而匹配偏特化；`X` 不合法则替换失败、回退到主模板 `false_type`。
- 本文的 `X` 是 `__esft_base_t<_Yp>` = 一个由 `decltype(...)` 定义的别名模板，表达式不合法时别名实例化失败，同样触发 SFINAE 回退。
- 相关工具 **`std::declval<T>()`**：在**不求值上下文**（`decltype`/`sizeof` 内）产生一个 `T&&` 类型的表达式，用来“假装”有一个 `T` 类型的实参，不需要真的构造对象。

### 4. `decltype`

`decltype(expr)` 在编译期得到表达式类型，且**编码了值类别**：

```cpp
int x = 0;
int& r = x;
decltype(x)      // int（不加括号的变量名：取声明类型）
decltype((x))    // int&（加括号是 lvalue 表达式）
decltype(r)      // int&
decltype(std::move(x))  // int&&
decltype(x + 1)  // int（prvalue）
```

本文中：

```cpp
using __esft_base_t = decltype(__enable_shared_from_this_base(
      std::declval<const __shared_count<_Lp>&>(),
      std::declval<_Yp*>()));
```

- 如果调用合法（`_Yp` 有可访问且无歧义的 ESFT 基类），`__esft_base_t<_Yp>` 就是隐藏友元的返回类型 `const enable_shared_from_this<X>*`；
- 如果调用不合法（找不到函数、私有继承、二义），别名模板替换失败，交给上一节的 SFINAE 机制处理；
- 探测结果不只是布尔值，`__esft_base_t<Good>` 还编码了“基类到底是哪个 `enable_shared_from_this<X>`”。

### 5. 私有继承与访问控制

```cpp
class Base { public: void f(); };
class Pub : public Base {};   // is-a：类外可把 Pub* 转成 Base*
class Priv : private Base {}; // 实现继承：类外不能把 Priv* 转成 Base*，也不能访问 f()
```

- 在 `Priv` 的成员函数**内部**，可以访问基类成员、可以完成 `Priv* → Base*` 的转换；
- 在类外（例如 `__shared_ptr` 的成员函数里），`Priv* → Base*` 的转换不可访问，转换失败；
- 本文的探测是在 `__shared_ptr` 内部做的，所以私有继承 `enable_shared_from_this` 的类在 `__shared_ptr` 上下文里转换不可行，候选被丢弃，`__has_esft_base` 为 `false`；
- 后果：`shared_ptr` 不会初始化它的 `_M_weak_this`，即便在 `Priv` 自己的成员函数里调用 `shared_from_this()` 能编译（类内可访问基类），运行时也会抛 `bad_weak_ptr`。

此外**多继承的二义性**也在这个阶段暴露：如果一个类同时继承了两个 `enable_shared_from_this<...>` 基类，`D*` 到任一基类指针的转换都存在，重载决议无法选出唯一最佳匹配 → 二义 → 替换失败 → `__has_esft_base` 为 `false`。

---

## 0. 触发时机

`__shared_ptr` 接管裸指针的所有构造函数都会调用 `_M_enable_shared_from_this_with(__p)`，见 `shared_ptr_base.h`：

| 位置（行号） | 场景 |
| --- | --- |
| 1473 | `__shared_ptr(_Yp* __p)` 裸指针构造 |
| 1482 | `__shared_ptr(_Yp* __p, _Deleter __d)` 裸指针 + 删除器 |
| 1492 | `__shared_ptr(_Yp* __p, _Deleter __d, _Alloc __a)` 裸指针 + 删除器 + 分配器 |
| 1563 | `__shared_ptr(unique_ptr<_Yp, _Del>&)` 从 `unique_ptr` 接管 |
| 1579 | C++14 兼容的数组版 `unique_ptr` 接管 |
| 1713 | `allocate_shared` 内部构造（`make_shared` 也走这条路径） |

也就是说，**只要 `shared_ptr` 一拿到所有权，就会尝试初始化对象里的 `_M_weak_this`**。

---

## 1. 两个重载 + `enable_if` 分派

`shared_ptr_base.h:1755-1766`：

```cpp
template<typename _Yp, typename _Yp2 = typename remove_cv<_Yp>::type>
typename enable_if<__has_esft_base<_Yp2>::value>::type
_M_enable_shared_from_this_with(_Yp* __p) noexcept
{
    if (auto __base = __enable_shared_from_this_base(_M_refcount, __p))
        __base->_M_weak_assign(const_cast<_Yp2*>(__p), _M_refcount);
}

template<typename _Yp, typename _Yp2 = typename remove_cv<_Yp>::type>
typename enable_if<!__has_esft_base<_Yp2>::value>::type
_M_enable_shared_from_this_with(_Yp*) noexcept
{ }
```

- **真分支**（`__has_esft_base<_Yp2>::value == true`）：调用辅助函数拿到 `enable_shared_from_this` 基类子对象指针 `__base`，再通过它把 `weak_this` 指向 `__p` 和控制块 `_M_refcount`。
- **假分支**：空函数，无任何运行期开销。
- `_Yp2` 是去掉 cv 的 `_Yp`：`shared_ptr<const T>` 接管 `const T*` 时仍能探测 `T` 的基类；初始化时 `_M_weak_this` 需要非 const 指针，所以用 `const_cast<_Yp2*>(__p)`（`_M_weak_this` 本身是 `mutable`）。

---

## 2. 核心：`__has_esft_base` 怎么探测

`shared_ptr_base.h:1741-1753`：

```cpp
template<typename _Yp>
using __esft_base_t = decltype(__enable_shared_from_this_base(
      std::declval<const __shared_count<_Lp>&>(),
      std::declval<_Yp*>()));

// Detect an accessible and unambiguous enable_shared_from_this base.
template<typename _Yp, typename = void>
struct __has_esft_base
: false_type { };

template<typename _Yp>
struct __has_esft_base<_Yp, __void_t<__esft_base_t<_Yp>>>
: __not_<is_array<_Tp>> { }; // No enable shared_from_this for arrays
```

### a) `__esft_base_t<_Yp>` 是 `decltype` 别名模板

如果里面的函数调用表达式不合法（找不到函数、转换不可访问、歧义……），别名模板的实例化在“立即上下文”中失败（SFINAE）。

### b) 部分特化依赖 `__void_t`

`__void_t<X>` 等价于 C++17 `std::void_t<X>`：只要 `X` 是合法类型就得到 `void`，否则替换失败，回退到主模板 `false_type`。因此：

- `__esft_base_t<_Yp>` 合法 → 匹配特化 → `__has_esft_base<_Yp>::value` 为 `__not_<is_array<_Tp>>::value`（`shared_ptr<T[]>` 被显式排除）
- 不合法 → 主模板 → `false`

### c) 那个函数是谁？靠 ADL 找

整个标准库里 `__enable_shared_from_this_base` **没有任何命名空间级声明**，它只以**隐藏友元（hidden friend）**的形式定义在 `enable_shared_from_this` 类内（`shared_ptr.h:964-967`）：

```cpp
// Found by ADL when this is an associated class.
friend const enable_shared_from_this*
__enable_shared_from_this_base(const __shared_count<>&,
                               const enable_shared_from_this* __p)
{ return __p; }
```

`shared_ptr_base.h` 里的调用是**无限定**的，所以只能靠 ADL（实参依赖查找）：

- 实参 `_Yp*` 的关联类包含 `_Yp` 的基类；
- 如果 `_Yp` 继承自 `enable_shared_from_this<X>`，ADL 就会把这个友元捞进候选集；
- 第一个参数 `const __shared_count<_Lp>&` 是个“标签”实参，同时区分 `_Lock_policy` 版本（内部版友元签名不同）。

### d) 能否选中友元，取决于重载决议里的指针转换

第二参 `_Yp*` 要转成 `const enable_shared_from_this<X>*`，这是派生类到基类的标准转换，必须满足：

| 条件 | `Good` | `Bad`（private 继承） | 不继承 | 双 ESFT 基类 |
| --- | --- | --- | --- | --- |
| `_Yp` 有 ESFT 基类（ADL 捞到友元） | ✓ | ✓ | ✗（找不到名字） | ✓ |
| 基类在调用点（`__shared_ptr` 内部）可访问 | public ✓ | private ✗ | — | — |
| 基类无歧义 | ✓ | ✓ | — | ✗（二义） |
| 结果 | `decltype` 良构 | 替换失败 | 替换失败 | 替换失败 |

关键点：**访问检查发生在调用表达式的上下文（`__shared_ptr` 内部），而不是在 `Bad` 自己类里**。

私有继承时 `Bad::get()` 自己能访问基类所以编译能过，但 `Bad* → enable_shared_from_this<Bad>*` 的转换在 `__shared_ptr` 上下文中不可访问，候选不可行，SFINAE 失败，`__has_esft_base<Bad>::value == false`。

> 顺带：`__esft_base_t<Good>` 的推导结果是 `const enable_shared_from_this<Good>*`，也就是把“基类是哪个类型”编码进了表达式，而不只是布尔值。

---

## 3. 初始化真正发生的地方（1759-1760）

`__has_esft_base` 为真后，1759 行再次调用同一个函数（这次是普通运行期调用），得到基类子对象指针 `__base`，然后：

```cpp
__base->_M_weak_assign(const_cast<_Yp2*>(__p), _M_refcount);
```

- `_M_weak_assign` 是 `enable_shared_from_this` 的 private 成员，`__shared_ptr` 是它的 friend（`shared_ptr.h:969-970`），所以能调。
- 它转调 `weak_ptr::_M_assign(__p, __n)`：把 `_M_weak_this` 的指针指向 `__p`，并把控制块 `shared_count` 赋给 `weak_ptr`（**不增加强引用计数，只增弱引用**）。
- `_M_weak_this` 是 `mutable`，所以 `const enable_shared_from_this<X>* __base` 也能写。

之后 `shared_from_this()` 就是：

```cpp
shared_ptr<_Tp> shared_from_this()
{ return shared_ptr<_Tp>(this->_M_weak_this); }
```

即从 `weak_ptr` 提升成 `shared_ptr`，共享同一控制块（所以 `use_count` 从 1 变 2）；如果 `_M_weak_this` 从未被赋值（如私有继承 `Bad`）或已过期，提升失败抛 `bad_weak_ptr`。C++17 的 `weak_from_this()` 直接返回 `this->_M_weak_this`。

---

## 4. uml图
```plantuml
@startuml
skinparam classAttributeIconSize 0
skinparam linetype ortho

class "A" as A {
    - int data_
    + A()
    + shared_from_this() : shared_ptr<A>
}

class "enable_shared_from_this<A>" as ESFT {
    # enable_shared_from_this()
    # ~enable_shared_from_this()
    + shared_from_this() : shared_ptr<A>
    + shared_from_this() const : shared_ptr<const A>
    + weak_from_this() : weak_ptr<A>
    - mutable weak_ptr<A> _M_weak_this
    - _M_weak_assign(T* p, const __shared_count& n)
    .. friend ..
    + friend __enable_shared_from_this_base(ref, p) : const enable_shared_from_this*
    + friend class __shared_ptr
}

class "shared_ptr<A>" as SP {
    - A* _M_ptr
    - __shared_count _M_refcount
    + shared_ptr(A* p)
    + get() : A*
    + operator bool() const : explicit
    + use_count() : long
    - _M_enable_shared_from_this_with(A* p)
}

class "weak_ptr<A>" as WP {
    + lock() : shared_ptr<A>
    + expired() : bool
    + use_count() : long
}

' 1. A 公有继承 enable_shared_from_this<A>
A --|> ESFT : public 继承\n(CRTP 惯用法)

' 2. shared_ptr 拥有 A
SP *-- A : 拥有所有权 (_M_ptr)

' 3. enable_shared_from_this 持有 weak_ptr 成员
ESFT *-- WP : 成员 _M_weak_this

' 4. weak_ptr 弱引用 A
WP ..> A : 弱引用 (不拥有)

' 5. enable_shared_from_this 是 shared_ptr 的友元
ESFT ..> SP : friend\n授予访问 _M_weak_this\n_M_weak_assign 权限

@enduml
```

## 5. 精简复刻（已用 g++ 验证）

把 libstdc++ 的套路抽出来：

```cpp
#include <memory>
#include <type_traits>

namespace my {
template <class T>
struct esft {
    mutable std::weak_ptr<T> weak;
private:
    friend const esft* __esft_base(const int&, const esft* p) { return p; }
};
}  // namespace my

template <class T>
using esft_base_t = decltype(__esft_base(std::declval<const int&>(),
                                         std::declval<T*>()));

template <class T, class = void>
struct has_esft : std::false_type {};
template <class T>
struct has_esft<T, std::void_t<esft_base_t<T>>> : std::true_type {};

struct Good : my::esft<Good> {};
struct Bad  : private my::esft<Bad> {};
struct None {};
struct Dual : my::esft<Dual>, my::esft<Good> {};

static_assert(has_esft<Good>::value);
static_assert(!has_esft<Bad>::value);    // 私有继承
static_assert(!has_esft<None>::value);   // 无基类
static_assert(!has_esft<Dual>::value);   // 二义
static_assert(std::is_same_v<esft_base_t<Good>, const my::esft<Good>*>);
```

编译：`g++ -std=c++20 -Wall -Wextra esft_demo.cpp -o esft_demo`

---

## 6. 几个容易忽略的推论

1. **不完整类型**：如果 `shared_ptr` 构造时 `_Yp` 还是不完整类型，ADL 看不到基类，SFINAE 静默失败，后续 `shared_from_this()` 抛 `bad_weak_ptr`。
2. **基类模板参数不匹配**：`struct D : enable_shared_from_this<Base>`，被 `shared_ptr<D>` 接管时探测仍然成功（`D*` 能转成 `enable_shared_from_this<Base>*`），`shared_from_this()` 返回 `shared_ptr<Base>`，而不是 `shared_ptr<D>`。
3. **多个 ESFT 基类**：即使都是 public 也检测失败（二义），不会“随便挑一个”。
4. **数组**：`shared_ptr<T[]>` 被 `__not_<is_array<_Tp>>` 显式排除。
5. **非标准内部版**：`std::__enable_shared_from_this`（`shared_ptr_base.h:2170` 附近）是同一套机制，只是 friend 签名和锁策略模板参数不同（`__shared_count<_Lp>` / `__shared_ptr<_Tp, _Lp>`）。
6. **构造/析构中调用**：`_M_weak_this` 是在对象构造完成、`shared_ptr` 接管时才赋值的，在对象自己的构造函数体里调用 `shared_from_this()` 会失败（控制块还没绑定）。
7. **拷贝**：`enable_shared_from_this` 的拷贝构造不复制 `_M_weak_this`（默认构造为空 weak_ptr），拷贝出来的对象若再被新的 `shared_ptr` 接管会重新绑定。

---

## 7. 自测

1. 为什么 `enable_shared_from_this` 要用隐藏友元 + ADL，而不是普通成员函数/自由函数？
2. 私有继承 `enable_shared_from_this` 时，`shared_ptr` 会怎样？为什么在类内部能访问基类却仍探测失败？
3. `shared_ptr<const T>` 构造时 `__has_esft_base` 为什么用去掉 cv 的 `_Yp2`？
4. `struct D : enable_shared_from_this<Base>` 被 `shared_ptr<D>` 接管后，`shared_from_this()` 返回什么类型？
5. 对象构造到一半时调用 `shared_from_this()` 为什么不行？
