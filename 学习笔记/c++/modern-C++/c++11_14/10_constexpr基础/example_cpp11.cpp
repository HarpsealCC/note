// C++11 constexpr：常量变量、递归函数、模板/数组大小、constexpr 类
#include <array>
#include <iostream>

// C++11 限制：只能单 return，用三目 + 递归
constexpr int square(int x) { return x * x; }
constexpr int abs_val(int x) { return x >= 0 ? x : -x; }
constexpr int fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); }
constexpr int fib(int n) { return n <= 1 ? n : fib(n - 1) + fib(n - 2); }

// 编译期常量用于 static_assert
static_assert(square(5) == 25, "square");
static_assert(abs_val(-3) == 3, "abs");
static_assert(fact(5) == 120, "fact");
static_assert(fib(10) == 55, "fib");

// 编译期常量用于模板实参
template <int N>
struct FixedArray {
    int data[N]{};
    constexpr int size() const { return N; }
};

// constexpr 类（C++11）
struct Point {
    int x;
    int y;

    // C++11 constexpr 构造函数：函数体为空，成员初始化列表用常量表达式
    constexpr Point(int x_, int y_) : x(x_), y(y_) {}

    // C++11 非静态 constexpr 成员函数隐含 const
    constexpr int sum() const { return x + y; }
    constexpr int dist2() const { return x * x + y * y; }
};

constexpr Point p{3, 4};
constexpr int kSum = p.sum();
constexpr int kDist2 = p.dist2();
static_assert(kSum == 7, "Point::sum");
static_assert(kDist2 == 25, "Point::dist2");

int main() {
    std::cout << "===== 1. constexpr 变量与常量 =====\n";
    constexpr int k = fib(10);
    constexpr int N = 6;
    std::cout << "  fib(10) = " << k << ", N = " << N << '\n';

    std::cout << "\n===== 2. 用于数组大小 / 模板实参 =====\n";
    int buf[fib(6)]{};  // fib(6) = 8
    std::cout << "  buf elements = " << sizeof(buf) / sizeof(buf[0]) << '\n';

    FixedArray<fib(6)> fixed{};
    std::array<int, fib(10)> arr{};  // 55 个元素
    std::cout << "  FixedArray<fib(6)>::size() = " << fixed.size() << '\n';
    std::cout << "  std::array<int, fib(10)>::size() = " << arr.size() << '\n';

    std::cout << "\n===== 3. constexpr 类 =====\n";
    std::cout << "  p = (" << p.x << ", " << p.y << "), sum = " << p.sum()
              << ", dist2 = " << p.dist2() << '\n';

    std::cout << "\n===== 4. 运行期调用 constexpr 函数 =====\n";
    int n = 6;
    std::cout << "  fact(n) = " << fact(n) << ", fib(n) = " << fib(n) << '\n';
    std::cout << "  abs_val(n - 10) = " << abs_val(n - 10) << '\n';

    return 0;
}
