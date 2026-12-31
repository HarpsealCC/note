// constexpr lambda 示例（C++17）
#include <cstddef>
#include <iostream>
#include <type_traits>

// 隐式 constexpr 的 lambda
constexpr auto square = [](int x) { return x * x; };
static_assert(square(5) == 25);

// 显式写 constexpr 的 lambda
constexpr auto square_explicit = [](int x) constexpr { return x * x; };
static_assert(square_explicit(4) == 16);

// 捕获局部 constexpr 变量
constexpr int compute_with_capture(int x) {
    constexpr int base = 10;
    auto add_base = [base](int y) { return y + base; };
    return add_base(x);
}
static_assert(compute_with_capture(5) == 15);

// 泛型 lambda 也可以是 constexpr
constexpr auto twice = [](auto x) { return x + x; };
static_assert(twice(21) == 42);
static_assert(twice(10LL) == 20LL);

// 编译期结果作为非类型模板参数
template <int N>
struct Buffer {
    int data[N];
};
static_assert(sizeof(Buffer<square(4)>) == sizeof(int) * 16);

// constexpr 函数内部使用 lambda
constexpr int poly(int x) {
    auto f = [](int v) { return v * v + 2 * v + 1; };
    return f(x);
}
static_assert(poly(3) == 16);

// constexpr lambda 与 if constexpr 结合
constexpr auto kind = [](auto x) {
    if constexpr (std::is_integral_v<decltype(x)>) {
        return 1;
    } else {
        return 2;
    }
};
static_assert(kind(1) == 1);
static_assert(kind(1.0) == 2);

int main() {
    std::cout << "===== 1. 基本 constexpr lambda =====\n";
    std::cout << "  square(5) = " << square(5) << " (static_assert 验证)\n";
    std::cout << "  square(6) = " << square(6) << " (运行时调用也可以)\n";
    std::cout << "  square_explicit(4) = " << square_explicit(4) << '\n';

    std::cout << "\n===== 2. 捕获局部 constexpr 变量 =====\n";
    std::cout << "  compute_with_capture(7) = " << compute_with_capture(7) << '\n';

    std::cout << "\n===== 3. 泛型 constexpr lambda =====\n";
    std::cout << "  twice(21) = " << twice(21) << '\n';
    std::cout << "  twice(10LL) = " << twice(10LL) << '\n';

    std::cout << "\n===== 4. 作为非类型模板参数 =====\n";
    std::cout << "  Buffer<square(4)> element count = "
              << sizeof(Buffer<square(4)>) / sizeof(int) << '\n';

    std::cout << "\n===== 5. constexpr 函数内的 lambda =====\n";
    std::cout << "  poly(3) = " << poly(3) << '\n';

    std::cout << "\n===== 6. 与 if constexpr 结合 =====\n";
    std::cout << "  kind(1) = " << kind(1) << '\n';
    std::cout << "  kind(1.0) = " << kind(1.0) << '\n';

    std::cout << "\n===== 7. 捕获运行时变量只能运行期调用 =====\n";
    int runtime_base = 10;
    auto add_runtime = [runtime_base](int y) { return y + runtime_base; };
    // 不能 static_assert(add_runtime(5) == 15)：捕获值不是常量表达式
    std::cout << "  add_runtime(5) = " << add_runtime(5) << '\n';

    return 0;
}
