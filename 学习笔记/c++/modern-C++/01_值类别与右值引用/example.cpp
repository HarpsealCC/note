// 01 值类别与右值引用 —— 手工敲一遍感受每个表达式的值类别
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>

// ---------- 1. 用重载观察实参被当成左值还是右值 ----------
void which(const char* name, int&) { std::cout << name << " -> lvalue\n"; }
void which(const char* name, int&&) { std::cout << name << " -> rvalue\n"; }

// ---------- 2. 接收者重载 ----------
void take(const std::string& s) { std::cout << "  take(const string&): " << s << '\n'; }
void take(std::string&& s) { std::cout << "  take(string&&): " << s << '\n'; }

// 有名字的右值引用参数是 lvalue！
void forward_demo(std::string&& s) {
    take(s);             // s 是 lvalue -> const string&
    take(std::move(s));  // 显式转成右值 -> string&&
}

// ---------- 3. 万能引用（forwarding reference）----------
template <typename T>
void deduce(const char* name, T&&) {
    std::cout << name << ": T = " << (std::is_lvalue_reference_v<T> ? "lvalue ref" : "non-ref")
              << (std::is_const_v<std::remove_reference_t<T>> ? " (const)" : "") << '\n';
}

// ---------- 5. 完美转发 ----------
void target(int&) { std::cout << "target(int&)\n"; }
void target(const int&) { std::cout << "target(const int&)\n"; }
void target(int&&) { std::cout << "target(int&&)\n"; }

template <typename T>
void relay(T&& arg) {
    std::cout << "relay -> ";
    target(std::forward<T>(arg));  // 保持实参的值类别
}

template <typename T>
void relay_bad(T&& arg) {
    std::cout << "relay_bad -> ";
    target(arg);  // arg 有名字，永远是 lvalue，右值信息丢失
}

// ---------- 4. 一个最小 Buffer 观察移动构造函数 ----------
struct Buffer {
    int* data = nullptr;
    std::size_t n = 0;

    explicit Buffer(std::size_t n) : data(new int[n]{}), n(n) {
        std::cout << "  Buffer(size_t): 分配 " << n << " 个 int\n";
    }
    Buffer(const Buffer& other) : data(new int[other.n]{}), n(other.n) {
        for (std::size_t i = 0; i < n; ++i) data[i] = other.data[i];
        std::cout << "  Buffer(const Buffer&): 深拷贝\n";
    }
    Buffer(Buffer&& other) noexcept : data(other.data), n(other.n) {
        other.data = nullptr;
        other.n = 0;
        std::cout << "  Buffer(Buffer&&): 偷走指针\n";
    }
    ~Buffer() { delete[] data; }
};

Buffer make_buffer() {
    Buffer b(10);
    return b;  // C++17 起 NRVO/拷贝省略，通常不会调拷贝或移动构造
}

int main() {
    std::cout << "===== 1. 表达式值类别 =====\n";
    int x = 42;
    which("x", x);                    // lvalue（有名字的变量）
    which("std::move(x)", std::move(x));  // xvalue，可以绑到 int&&
    // which 不能直接传 prvalue，改写：
    std::cout << "x + 1 -> prvalue (rvalue)\n";
    std::cout << "42 -> prvalue (rvalue)\n";

    // 用 decltype 在编译期确认
    static_assert(std::is_same_v<decltype(x), int>);              // 变量类型
    static_assert(std::is_same_v<decltype((x)), int&>);           // 带括号 -> lvalue
    static_assert(std::is_same_v<decltype(x + 1), int>);          // prvalue
    static_assert(std::is_same_v<decltype(std::move(x)), int&&>); // xvalue

    std::cout << "\n===== 2. std::move 只是类型转换 =====\n";
    std::string s = "hello";
    std::string&& r = std::move(s);  // r 绑定到 s，但并没有搬走任何东西
    std::cout << "after std::move(s), s = " << s << ", r = " << r << '\n';
    std::cout << "&s = " << static_cast<const void*>(&s)
              << ", &r = " << static_cast<const void*>(&r) << "  (同一对象)\n";

    std::cout << "\n===== 3. 有名字的右值引用是 lvalue =====\n";
    forward_demo(std::string("abc"));

    std::cout << "\n===== 4. 万能引用推导 =====\n";
    int a = 1;
    const int ca = 2;
    deduce("a (lvalue)", a);              // T = int&
    deduce("ca (const lvalue)", ca);      // T = const int&
    deduce("42 (prvalue)", 42);           // T = int
    deduce("std::move(a)", std::move(a));  // T = int

    std::cout << "\n===== 5. 完美转发 =====\n";
    relay(a);              // T = int&      -> target(int&)
    relay(ca);             // T = const int& -> target(const int&)
    relay(42);             // T = int       -> target(int&&)
    relay(std::move(a));   // T = int       -> target(int&&)
    relay_bad(42);         // 未 forward：arg 是 lvalue -> target(int&)

    std::cout << "\n===== 6. 拷贝 vs 移动 =====\n";
    Buffer b1(5);
    std::cout << "Buffer b2 = b1;\n";
    Buffer b2 = b1;                            // 拷贝构造
    std::cout << "Buffer b3 = std::move(b2);\n";
    Buffer b3 = std::move(b2);                 // 移动构造，b2 被置空
    std::cout << "b2.n after move = " << b2.n << ", b3.n = " << b3.n << '\n';
    std::cout << "Buffer b4 = make_buffer();\n";
    Buffer b4 = make_buffer();                 // C++17 起通常无拷贝/移动
    (void)b3;
    (void)b4;
    return 0;
}
