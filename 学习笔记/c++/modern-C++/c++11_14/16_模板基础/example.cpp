// 模板基础示例（C++11/14）：函数/类模板、推导、非类型参数、特化、可变参数模板
#include <cstddef>
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// ---------- 1. 函数模板 ----------
template <typename T>
T max_value(T a, T b) {
    return a > b ? a : b;
}

// 函数模板默认模板实参（C++11）
template <typename T = int>
T zero_value() {
    return T();
}

// ---------- 2. 类模板 + 成员函数模板 ----------
template <typename T>
class Stack {
    std::vector<T> data_;

public:
    void push(const T& v) { data_.push_back(v); }
    void pop() { data_.pop_back(); }
    bool empty() const { return data_.empty(); }
    std::size_t size() const { return data_.size(); }

    // 成员函数模板：把任意可转换为 T 的类型压栈
    template <typename U>
    void emplace_convert(U&& v) {
        data_.push_back(T(std::forward<U>(v)));
    }

    const T& top() const { return data_.back(); }
};

// ---------- 3. 非类型模板参数 ----------
template <int N>
struct FixedBuffer {
    int data[N]{};
    constexpr int size() const { return N; }
};

// ---------- 4. 全特化 / 偏特化 ----------
template <typename T>
struct TypeName {
    static const char* name() { return "unknown"; }
};

template <>
struct TypeName<int> {
    static const char* name() { return "int"; }
};

template <typename T>
struct TypeName<T*> {
    static const char* name() { return "pointer"; }
};

template <typename T>
struct TypeName<const T> {
    static const char* name() { return "const T"; }
};

template <typename T>
struct TypeName<T&> {
    static const char* name() { return "T&"; }
};

template <typename T>
struct TypeName<T&&> {
    static const char* name() { return "T&&"; }
};

template <typename T, std::size_t N>
struct TypeName<T[N]> {
    static const char* name() { return "T[N]"; }
};

template <typename T>
struct TypeName<T[]> {
    static const char* name() { return "T[]"; }
};

template <typename R, typename... Args>
struct TypeName<R (*)(Args...)> {
    static const char* name() { return "function pointer"; }
};

template <typename T, typename Alloc>
struct TypeName<std::vector<T, Alloc>> {
    static const char* name() { return "vector<T, Alloc>"; }
};

// ---------- 5. 依赖名：typename ----------
template <typename Container>
typename Container::value_type first_value(const Container& c) {
    // Container::value_type 是依赖类型，必须加 typename
    return c.front();
}

// ---------- 6. 可变参数模板（C++11 递归展开） ----------
void print_impl() {}

template <typename T, typename... Rest>
void print_impl(const T& first, const Rest&... rest) {
    std::cout << first << ' ';
    print_impl(rest...);
}

template <typename... Args>
void print_all(const Args&... args) {
    std::cout << "  count = " << sizeof...(args) << ": ";
    print_impl(args...);
    std::cout << '\n';
}

// 递归求和
template <typename T>
T sum_all(T v) {
    return v;
}

template <typename T, typename... Rest>
T sum_all(T first, Rest... rest) {
    return first + sum_all(rest...);
}

// ---------- 7. 模板别名 ----------
template <typename T>
using VecAlias = std::vector<T>;

int main() {
    std::cout << "===== 1. 函数模板推导 =====\n";
    std::cout << "  max_value(1, 2) = " << max_value(1, 2) << '\n';
    std::cout << "  max_value(1.5, 2.5) = " << max_value(1.5, 2.5) << '\n';
    std::cout << "  max_value<double>(1, 2) = " << max_value<double>(1, 2) << '\n';
    std::cout << "  max_value(string) = "
              << max_value(std::string("a"), std::string("b")) << '\n';
    std::cout << "  zero_value() = " << zero_value() << ", zero_value<double>() = "
              << zero_value<double>() << '\n';

    std::cout << "\n===== 2. 类模板 + 成员函数模板 =====\n";
    Stack<int> st;
    st.push(1);
    st.emplace_convert(2.9);  // double -> int
    st.emplace_convert(3);
    std::cout << "  Stack<int> size = " << st.size() << ", top = " << st.top() << '\n';

    std::cout << "\n===== 3. 非类型模板参数 =====\n";
    FixedBuffer<4> buf4;
    FixedBuffer<8> buf8;
    buf4.data[0] = 10;
    static_assert(sizeof(buf4.data) / sizeof(buf4.data[0]) == 4, "N == 4");
    std::cout << "  buf4.size() = " << buf4.size() << ", buf8.size() = " << buf8.size()
              << ", buf4.data[0] = " << buf4.data[0] << '\n';

    std::cout << "\n===== 4. 全特化 / 偏特化 =====\n";
    std::cout << "  TypeName<double>::name() = " << TypeName<double>::name() << '\n';
    std::cout << "  TypeName<int>::name() = " << TypeName<int>::name() << '\n';
    std::cout << "  TypeName<int*>::name() = " << TypeName<int*>::name() << '\n';
    std::cout << "  TypeName<const int>::name() = " << TypeName<const int>::name() << '\n';
    std::cout << "  TypeName<int&>::name() = " << TypeName<int&>::name() << '\n';
    std::cout << "  TypeName<int&&>::name() = " << TypeName<int&&>::name() << '\n';
    std::cout << "  TypeName<int[4]>::name() = " << TypeName<int[4]>::name() << '\n';
    std::cout << "  TypeName<int[]>::name() = " << TypeName<int[]>::name() << '\n';
    using FnPtr = int (*)(int, double);
    std::cout << "  TypeName<int(*)(int,double)>::name() = " << TypeName<FnPtr>::name() << '\n';
    std::cout << "  TypeName<std::vector<int>>::name() = "
              << TypeName<std::vector<int>>::name() << '\n';

    std::cout << "\n===== 5. 依赖名 typename =====\n";
    std::vector<std::string> names{"alice", "bob"};
    std::cout << "  first_value(names) = " << first_value(names) << '\n';
    static_assert(std::is_same<decltype(first_value(names)), std::string>::value,
                  "Container::value_type resolved");

    std::cout << "\n===== 6. 可变参数模板 =====\n";
    print_all(1, 2.5, "hello", 'x');
    print_all();
    std::cout << "  sum_all(1,2,3,4) = " << sum_all(1, 2, 3, 4) << '\n';
    std::cout << "  sum_all(1.5, 2.5, 3.0) = " << sum_all(1.5, 2.5, 3.0) << '\n';

    std::cout << "\n===== 7. 模板别名 =====\n";
    VecAlias<int> v{1, 2, 3};
    static_assert(std::is_same<VecAlias<int>, std::vector<int>>::value, "template alias");
    std::cout << "  VecAlias<int> size = " << v.size() << '\n';

    return 0;
}
