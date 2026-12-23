// 类型萃取与 SFINAE 示例（C++14）
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// C++11/14 自定义 void_t（std::void_t 是 C++17）
template <typename...>
using void_t = void;

// ---------- 自定义萃取：成员类型/成员函数/表达式 ----------
template <typename T, typename = void>
struct has_value_type : std::false_type {};

template <typename T>
struct has_value_type<T, void_t<typename T::value_type>> : std::true_type {};

template <typename T, typename = void>
struct has_size : std::false_type {};

template <typename T>
struct has_size<T, void_t<decltype(std::declval<const T&>().size())>> : std::true_type {};

template <typename T, typename U, typename = void>
struct can_add : std::false_type {};

template <typename T, typename U>
struct can_add<T, U, void_t<decltype(std::declval<T>() + std::declval<U>())>>
    : std::true_type {};

// ---------- enable_if：返回类型 ----------
template <typename T>
typename std::enable_if<std::is_integral<T>::value, T>::type
twice(T x) {
    return x * 2;
}

template <typename T>
typename std::enable_if<std::is_floating_point<T>::value, T>::type
twice(T x) {
    return x * 2.0;
}

// enable_if 放在模板参数默认值
template <typename T, typename std::enable_if<std::is_pointer<T>::value, int>::type = 0>
void only_pointer(T) {
    std::cout << "  only_pointer: pointer accepted\n";
}

// ---------- SFINAE 选择重载 ----------
template <typename T>
typename std::enable_if<has_size<T>::value, std::size_t>::type
get_size(const T& x) {
    return x.size();
}

template <typename T>
typename std::enable_if<!has_size<T>::value, std::size_t>::type
get_size(const T&) {
    return 0;
}

// 表达式 SFINAE：只有当 T 有 size() 时此重载才可行（这里用 decltype 写返回类型）
template <typename T>
auto size_via_decltype(const T& x) -> decltype(x.size()) {
    return x.size();
}

// ---------- tag dispatch ----------
template <typename T>
void print_kind_impl(T, std::true_type) {
    std::cout << "  print_kind: integral\n";
}
template <typename T>
void print_kind_impl(T, std::false_type) {
    std::cout << "  print_kind: not integral\n";
}
template <typename T>
void print_kind(T v) {
    print_kind_impl(v, std::is_integral<T>{});
}

int main() {
    std::cout << "===== 1. type_traits 基础（C++11/14 用 ::value） =====\n";
    static_assert(std::is_same<std::remove_reference<int&>::type, int>::value, "remove_reference");
    static_assert(std::is_same<std::remove_reference_t<int&>, int>::value, "C++14 _t alias");
    static_assert(std::is_integral<int>::value, "int is integral");
    static_assert(!std::is_integral<double>::value, "double not integral");
    static_assert(std::is_pointer<int*>::value, "int* is pointer");
    static_assert(std::is_same<std::conditional<(sizeof(int) == 4), int, long>::type,
                               int>::value,
                  "conditional");
    using Decayed = std::decay<const int&>::type;
    static_assert(std::is_same<Decayed, int>::value, "decay");
    std::cout << "  static_asserts passed\n";

    std::cout << "\n===== 2. 自定义萃取：void_t 检测 =====\n";
    std::cout << "  has_value_type<vector<int>> = " << has_value_type<std::vector<int>>::value
              << ", has_value_type<int> = " << has_value_type<int>::value << '\n';
    std::cout << "  has_size<string> = " << has_size<std::string>::value
              << ", has_size<int> = " << has_size<int>::value << '\n';
    std::cout << "  can_add<int,int> = " << can_add<int, int>::value
              << ", can_add<int,string> = " << can_add<int, std::string>::value << '\n';
    static_assert(has_value_type<std::vector<int>>::value, "vector has value_type");
    static_assert(!has_value_type<int>::value, "int has no value_type");
    static_assert(has_size<std::string>::value, "string has size");
    static_assert(!has_size<int>::value, "int has no size");
    static_assert(can_add<int, int>::value, "int+int valid");
    static_assert(!can_add<int, std::string>::value, "int+string invalid");

    std::cout << "\n===== 3. enable_if 分派 =====\n";
    std::cout << "  twice(21) = " << twice(21) << " (integral)\n";
    std::cout << "  twice(1.5) = " << twice(1.5) << " (floating)\n";
    only_pointer(static_cast<int*>(nullptr));
    // twice(std::string("a"));  // 编译错误：无匹配重载（被 SFINAE 移除）

    std::cout << "\n===== 4. SFINAE 选择重载：has_size =====\n";
    std::vector<int> v{1, 2, 3};
    std::cout << "  get_size(vector) = " << get_size(v) << '\n';
    std::cout << "  get_size(int 42) = " << get_size(42) << '\n';
    std::cout << "  size_via_decltype(vector) = " << size_via_decltype(v) << '\n';

    std::cout << "\n===== 5. tag dispatch 编译期分支 =====\n";
    print_kind(42);
    print_kind(std::string("hello"));

    return 0;
}
