# 03 RAII（资源获取即初始化）

> TODO(impl): 理解异常栈展开与析构调用机制、RAII 在编译器生成的构造/析构与清理代码中的体现

> 独立学习模块。RAII 是 C++ 最核心的资源管理惯用法；智能指针是 RAII 在“堆内存”上的应用，见 [`./2_智能指针/`](../02_智能指针/readme.md)。

## 1. 核心思想

RAII（Resource Acquisition Is Initialization）：**在构造函数中获取资源，在析构函数中释放资源**。

- 资源 = 堆内存、文件描述符、socket、锁、文件句柄、数据库连接、临时目录……
- 依靠 C++ 的确定性析构：对象离开作用域（正常返回、`break`/`continue`、异常栈展开）时析构函数**一定会执行**
- 结果：不会忘记释放，也不会在异常路径上泄漏，代码更简洁

## 2. 标准库里的 RAII

```cpp
std::lock_guard<std::mutex> lock(mtx);       // ctor 加锁，dtor 解锁
std::unique_lock<std::mutex> lk(mtx);        // 更灵活，可中途 unlock
std::ifstream in("a.txt");                   // ctor 打开，dtor 关闭
std::unique_ptr<T> p = std::make_unique<T>(); // ctor 接管，dtor delete
```

## 3. 自己封装 RAII（以文件描述符为例）

```cpp
class Fd {
    int fd_ = -1;
public:
    explicit Fd(int fd) : fd_(fd) {}
    ~Fd() { if (fd_ >= 0) ::close(fd_); }

    // 资源通常不可拷贝（避免 double close），只能移动
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;
    Fd(Fd&& o) noexcept : fd_(std::exchange(o.fd_, -1)) {}
    Fd& operator=(Fd&& o) noexcept {
        if (this != &o) reset(std::exchange(o.fd_, -1));
        return *this;
    }

    void reset(int nfd = -1) {
        if (fd_ >= 0) ::close(fd_);
        fd_ = nfd;
    }
    int get() const { return fd_; }
};
```

要点：
- 析构函数**不要抛异常**（默认 `noexcept`，抛会 `std::terminate`）
- 管理独占资源的类通常禁用拷贝，实现移动语义（`std::exchange` 置空对方）
- 也可以在构造函数里失败抛异常，已构造的成员会自动析构

## 4. `unique_ptr` + 自定义 deleter 做 RAII 包装

不想手写类时，可以用 `unique_ptr` 的类型擦除/自定义删除器快速包装：

```cpp
using FilePtr = std::unique_ptr<FILE, decltype(&std::fclose)>;
FilePtr f(std::fopen("a.txt", "r"), &std::fclose);

using FdPtr = std::unique_ptr<int, void (*)(int*)>;  // 不太自然，通常还是自己写类
```

## 5. scope guard / defer

把任意清理动作绑定到作用域结束，替代 `goto cleanup`：

```cpp
template <class F>
class ScopeExit {
public:
    explicit ScopeExit(F f) : f_(std::move(f)) {}
    ~ScopeExit() { if (active_) f_(); }
    ScopeExit(const ScopeExit&) = delete;
    ScopeExit& operator=(const ScopeExit&) = delete;
    void dismiss() noexcept { active_ = false; }  // 成功时取消执行
private:
    F f_;
    bool active_ = true;
};
```

### “函数失败时自动回滚”是怎么实现的

靠的是**异常栈展开时的析构顺序** + **局部对象逆序析构**：

```cpp
void do_work(bool fail) {
    Connection conn;
    conn.open_conn();                          // 1. 先获取资源

    ScopeExit rollback([&] { conn.rollback(); });  // 2. 资源获取成功后再注册 guard

    if (fail) throw std::runtime_error("fail");    // 3a. 失败：栈展开
    conn.commit();                                 // 3b. 成功：提交并取消回滚
    rollback.dismiss();
}
```

- **失败路径**：抛出异常 → 栈展开，局部对象按构造的逆序析构 → `rollback` 先析构并执行 `conn.rollback()` → 然后 `conn` 析构关闭连接
- **成功路径**：调用 `conn.commit()` 和 `rollback.dismiss()`，guard 析构时不再执行回滚，随后 `conn` 正常关闭
- 如果失败不用异常而是返回错误码，可以在每个错误分支 `return` 前调用 `rollback()`，但 scope guard 在异常场景下才真正“自动”；也可以用 `std::uncaught_exceptions()` 写一个“只在异常时执行”的 `ScopeFail`（C++17），就不需要 `dismiss()` 了
- 更简单的演示写法是在 lambda 里加 `if (fail)` 判断（见 `example.cpp` 早期版本），但实际工程里应由“是否抛异常/是否调用 commit+dismiss”来决定，而不是传一个 bool

### 为什么 `Connection` 和 `ScopeExit` 分开写

- `Connection` 是**资源 RAII**：负责连接的生命周期，析构时无条件关闭连接
- `ScopeExit` 是**通用清理 guard**：负责业务层的“失败补偿动作”（这里是回滚），可以绑定任意 lambda，不用为每种清理动作都写一个类
- 注意**声明顺序**：必须先 `conn.open_conn()`，再声明 `ScopeExit`。因为局部对象逆序析构，guard 必须在 `conn` 之后构造，才能保证失败时先回滚、再关闭连接；如果把 `ScopeExit` 写在 `conn` 前面，析构时会先关闭连接，guard 再访问已销毁的 `conn`，就是悬空引用/UB
- 如果获取资源本身就失败：`Connection` 构造/open 抛异常，此时 guard 还没注册，没有需要回滚的东西，异常直接向上传播即可

工程用途：事务回滚、自动解锁、临时文件清理、性能计时打点、恢复全局状态。

## 6. 常见坑

1. 析构中抛异常 → `std::terminate`
2. 资源类可拷贝导致同一资源释放两次 → 删除拷贝或引用计数
3. 构造顺序：成员按声明顺序构造、逆序析构；成员析构在构造函数体之后
4. 析构函数访问已销毁的成员/全局对象（静态析构顺序 fiasco）
5. RAII 对象的生命周期要覆盖资源的使用期；不要把 RAII 对象按值返回时切走资源（移动要正确置空）

## 7. 编译运行

```bash
g++ -std=c++20 -Wall -Wextra -g example.cpp -o example && ./example
```

## 8. 自测

1. 什么是 RAII？为什么它对异常安全很重要？
2. 为什么管理独占资源的 RAII 类通常禁用拷贝、只允许移动？
3. 为什么析构函数不能抛异常？
4. 用 RAII 包装一个 `socket` fd，需要实现哪些特殊成员函数？
5. 用 scope guard 如何实现“函数失败时自动回滚”？
