// C++14 constexpr：局部变量、循环、if/switch、多 return、非 const 成员函数
#include <array>
#include <iostream>

// C++14：循环 + 局部变量
constexpr int fact(int n) {
    int result = 1;
    for (int i = 2; i <= n; ++i) {
        result *= i;
    }
    return result;
}

// C++14：if + 局部变量 + 循环
constexpr int fib(int n) {
    if (n <= 1) return n;
    int a = 0;
    int b = 1;
    for (int i = 2; i <= n; ++i) {
        int c = a + b;
        a = b;
        b = c;
    }
    return b;
}

// C++14：多 return / if
constexpr int sign(int n) {
    if (n > 0) return 1;
    if (n < 0) return -1;
    return 0;
}

// C++14：constexpr 成员函数不再隐含 const
struct Counter {
    int value;

    constexpr Counter(int v = 0) : value(v) {}
    constexpr void add(int n) { value += n; }  // 修改自身
    constexpr int get() const { return value; }
};

// 编译期构造、修改、读取
constexpr int test_counter() {
    Counter c(1);
    c.add(2);
    c.add(10);
    return c.get();
}

static_assert(fact(5) == 120, "fact");
static_assert(fib(10) == 55, "fib");
static_assert(sign(-5) == -1 && sign(0) == 0 && sign(5) == 1, "sign");
static_assert(test_counter() == 13, "counter");

int main() {
    std::cout << "===== 1. C++14 constexpr 循环函数 =====\n";
    std::cout << "  fact(5) = " << fact(5) << ", fib(10) = " << fib(10) << '\n';
    std::cout << "  sign(-5) = " << sign(-5) << ", sign(0) = " << sign(0)
              << ", sign(5) = " << sign(5) << '\n';

    std::cout << "\n===== 2. 编译期用于数组/模板实参 =====\n";
    std::array<int, fib(10)> arr{};  // 55 个元素
    int buf[fact(4)]{};              // 24 个元素
    std::cout << "  array size = " << arr.size()
              << ", buf elements = " << sizeof(buf) / sizeof(buf[0]) << '\n';

    std::cout << "\n===== 3. 编译期修改对象状态 =====\n";
    constexpr int v = test_counter();
    std::cout << "  test_counter() = " << v << '\n';

    std::cout << "\n===== 4. 同一函数运行期调用 =====\n";
    int n = 7;
    std::cout << "  fact(n) = " << fact(n) << ", fib(n) = " << fib(n) << '\n';

    return 0;
}
