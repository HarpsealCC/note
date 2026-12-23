// C++14 decltype(auto)：变量与返回类型的推导、引用 vs 值、悬空引用坑
#include <iostream>
#include <type_traits>
#include <vector>

// 值返回：return x 不加括号，decltype(x) 是 int
decltype(auto) return_value(int x) {
    return x;
}

// 引用返回：(x) 是 lvalue，decltype((x)) 是 int&
decltype(auto) return_ref(int& x) {
    return (x);
}

// 对 vector 的 operator[] 返回 int&，decltype(auto) 保留引用
decltype(auto) first_of(std::vector<int>& v) {
    return v[0];
}

// auto 返回类型会丢掉引用（推导为 int）：
auto auto_return(int& x) {
    return x;
}

// 危险示例（只注释，不调用）：
// decltype(auto) dangling() {
//     int local = 42;
//     return (local);   // decltype((local)) == int& -> 返回局部变量引用，悬空！
// }

int main() {
    std::cout << "===== 1. decltype(auto) 变量 =====\n";
    int x = 10;
    decltype(auto) a = x;      // int
    decltype(auto) b = (x);    // int&
    static_assert(std::is_same<decltype(a), int>::value, "a is int");
    static_assert(std::is_same<decltype(b), int&>::value, "b is int&");

    b = 20;  // 修改的是 x
    std::cout << "  x = " << x << ", a = " << a << ", b = " << b << '\n';

    auto ca = x;  // int
    decltype(auto) cb = (x);  // int&
    static_assert(std::is_same<decltype(ca), int>::value, "auto -> int");
    static_assert(std::is_same<decltype(cb), int&>::value, "decltype(auto) -> int&");

    std::cout << "\n===== 2. decltype(auto) 返回类型 =====\n";
    int v = 5;
    int r1 = return_value(v);
    static_assert(std::is_same<decltype(return_value(v)), int>::value, "returns int");

    int& r2 = return_ref(v);  // 必须用引用接收，否则会拷贝
    static_assert(std::is_same<decltype(return_ref(v)), int&>::value, "returns int&");
    r2 = 50;
    std::cout << "  v after return_ref(v) = 50: " << v
              << ", r1 = " << r1 << '\n';

    auto av = auto_return(v);  // 拷贝，不是引用
    static_assert(std::is_same<decltype(auto_return(v)), int>::value, "auto returns int");
    av = 100;
    (void)av;
    std::cout << "  auto_return copy av=100, v still " << v << '\n';

    std::cout << "\n===== 3. 容器元素的引用推导 =====\n";
    std::vector<int> vec{1, 2, 3};
    decltype(auto) elem = vec[0];  // int&
    static_assert(std::is_same<decltype(elem), int&>::value, "v[0] is int&");
    elem = 99;
    first_of(vec) = 77;
    std::cout << "  vec = " << vec[0] << ", " << vec[1] << ", " << vec[2] << '\n';

    std::cout << "\n===== 4. 容易踩的坑 =====\n";
    std::cout << "  return x;   -> decltype(x)   == int  -> 值返回\n";
    std::cout << "  return (x); -> decltype((x)) == int& -> 引用返回（局部变量会悬空）\n";

    return 0;
}
