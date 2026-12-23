// C++11 decltype：推导规则、不求值、尾置返回类型、std::declval
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// 只声明不定义：用于 decltype 的推导（deferred 绑定，不求值）
int& lref_fn();
int&& rref_fn();
int val_fn();

int side_effect() {
    std::cout << "  [side_effect called!]\n";
    return 1;
}

struct S {
    int m = 0;
    const int cm = 1;
};

// 尾置返回类型 + std::forward + decltype
template <typename T, typename U>
auto add(T&& a, U&& b) -> decltype(std::forward<T>(a) + std::forward<U>(b)) {
    return std::forward<T>(a) + std::forward<U>(b);
}

// 返回容器元素引用（保留容器 operator[] 返回的引用类型）
template <typename Container>
auto first_element(Container& c) -> decltype(c[0]) {
    return c[0];
}

int main() {
    std::cout << "===== 1. decltype 基础规则 =====\n";
    int x = 0;
    int& r = x;
    const int cx = 1;
    const int& cr = x;

    static_assert(std::is_same<decltype(x), int>::value, "decltype(x) == int");
    static_assert(std::is_same<decltype((x)), int&>::value, "decltype((x)) == int&");
    static_assert(std::is_same<decltype(r), int&>::value, "decltype(r) == int&");
    static_assert(std::is_same<decltype(cx), const int>::value, "decltype(cx) == const int");
    static_assert(std::is_same<decltype(cr), const int&>::value, "decltype(cr) == const int&");
    static_assert(std::is_same<decltype(x + 1), int>::value, "x + 1 prvalue");
    static_assert(std::is_same<decltype(std::move(x)), int&&>::value, "std::move(x) xvalue");

    // 成员访问：不加括号 vs 加括号
    S s;
    static_assert(std::is_same<decltype(s.m), int>::value, "s.m declared type");
    static_assert(std::is_same<decltype((s.m)), int&>::value, "(s.m) lvalue");
    static_assert(std::is_same<decltype(s.cm), const int>::value, "s.cm declared type");
    static_assert(std::is_same<decltype((s.cm)), const int&>::value, "(s.cm) const lvalue");
    std::cout << "  static_asserts passed\n";

    std::cout << "\n===== 2. 函数返回类型的 decltype =====\n";
    static_assert(std::is_same<decltype(lref_fn()), int&>::value, "returns int&");
    static_assert(std::is_same<decltype(rref_fn()), int&&>::value, "returns int&&");
    static_assert(std::is_same<decltype(val_fn()), int>::value, "returns int");
    std::cout << "  lref_fn/rref_fn/val_fn types verified at compile time\n";

    std::cout << "\n===== 3. decltype 不求值 =====\n";
    std::cout << "  before decltype(side_effect())\n";
    decltype(side_effect()) value = 5;  // 不会调用 side_effect()
    std::cout << "  after decltype, value = " << value << " (side_effect 未执行)\n";

    std::cout << "\n===== 4. decltype 和 auto 的区别 =====\n";
    auto a1 = x;             // int（去掉引用）
    auto a2 = r;             // int
    auto& a3 = r;            // int&
    decltype(r) d1 = x;      // int&
    static_assert(std::is_same<decltype(a1), int>::value, "auto drops ref");
    static_assert(std::is_same<decltype(a2), int>::value, "auto drops ref");
    static_assert(std::is_same<decltype(a3), int&>::value, "auto& keeps ref");
    static_assert(std::is_same<decltype(d1), int&>::value, "decltype keeps ref");
    d1 = 7;
    std::cout << "  after d1 = 7, x = " << x << '\n';

    std::cout << "\n===== 5. 类型别名与容器元素 =====\n";
    std::vector<int> v{10, 20, 30};
    using SizeType = decltype(v.size());
    using IterValue = decltype(*v.begin());
    static_assert(std::is_same<SizeType, std::vector<int>::size_type>::value, "size type");
    static_assert(std::is_same<IterValue, int&>::value, "*v.begin() is int&");
    static_assert(std::is_same<std::remove_reference<IterValue>::type, int>::value,
                  "remove_reference gives int");
    first_element(v) = 99;  // 返回 int&，可写
    std::cout << "  v[0] after first_element(v) = 99: " << v[0] << '\n';

    std::cout << "\n===== 6. 尾置返回类型与 std::declval =====\n";
    static_assert(std::is_same<decltype(add(1, 2)), int>::value, "add(int,int) -> int");
    static_assert(std::is_same<decltype(add(std::string("a"), std::string("b"))),
                               std::string>::value,
                  "add(string,string) -> string");
    using SumType = decltype(std::declval<int>() + std::declval<double>());
    static_assert(std::is_same<SumType, double>::value, "int + double -> double");
    std::cout << "  add(2, 3) = " << add(2, 3)
              << ", add(string) = " << add(std::string("a"), std::string("b")) << '\n';

    return 0;
}
