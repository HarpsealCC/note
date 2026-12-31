// if constexpr 示例（C++17）
#include <iostream>
#include <string>
#include <type_traits>

// 根据不同 T 实例化不同分支，返回类型也随之不同
template <typename T>
auto describe(T value) {
    if constexpr (std::is_pointer_v<T>) {
        return *value;
    } else if constexpr (std::is_integral_v<T>) {
        return value + 1;
    } else {
        return value;
    }
}

// 递归模板的终止条件
template <int N>
constexpr int factorial() {
    if constexpr (N == 0) {
        return 1;
    } else {
        return N * factorial<N - 1>();
    }
}
static_assert(factorial<0>() == 1);
static_assert(factorial<5>() == 120);

// 可变参数模板：参数包为空时不实例化递归调用
template <typename T, typename... Rest>
void print_all(const T& first, const Rest&... rest) {
    std::cout << first;
    if constexpr (sizeof...(rest) > 0) {
        std::cout << ", ";
        print_all(rest...);
    }
}

int main() {
    std::cout << "===== 1. 按类型选择分支 =====\n";
    int x = 41;
    const int cx = 7;

    static_assert(std::is_same_v<decltype(describe(1)), int>);
    static_assert(std::is_same_v<decltype(describe(1.0)), double>);
    static_assert(std::is_same_v<decltype(describe(&x)), int>);
    static_assert(std::is_same_v<decltype(describe(std::string("a"))), std::string>);

    std::cout << "  describe(41) = " << describe(41) << '\n';
    std::cout << "  describe(3.5) = " << describe(3.5) << '\n';
    std::cout << "  describe(&x) = " << describe(&x) << '\n';
    std::cout << "  describe(&cx) = " << describe(&cx) << '\n';
    std::cout << "  describe(string(\"hi\")) = " << describe(std::string("hi")) << '\n';

    std::cout << "\n===== 2. 编译期递归终止 =====\n";
    std::cout << "  factorial<0>() = " << factorial<0>() << '\n';
    std::cout << "  factorial<5>() = " << factorial<5>() << '\n';

    std::cout << "\n===== 3. 可变参数模板中的 if constexpr =====\n";
    std::cout << "  print_all(1, \"two\", 3.5): ";
    print_all(1, "two", 3.5);
    std::cout << '\n';

    std::cout << "  print_all(\"only\"): ";
    print_all("only");
    std::cout << '\n';

    return 0;
}
