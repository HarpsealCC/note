// 入门示例：类型萃取 + 标签继承 + 标签分发 / if constexpr（C++17）
#include <iostream>
#include <type_traits>

// ============================================================
// 第 1 步：自定义类型萃取器，继承 std::true_type / std::false_type
// ============================================================
template <typename T>
struct is_pointer_like : std::false_type {};

template <typename T>
struct is_pointer_like<T*> : std::true_type {};

static_assert(!is_pointer_like<int>::value);
static_assert(is_pointer_like<int*>::value);
static_assert(std::is_same_v<is_pointer_like<int*>::type, std::true_type>);

// ============================================================
// 第 2 步：用标签类型做重载分发（tag dispatch）
// ============================================================
template <typename T>
void show_impl(T value, std::true_type tag) {
    (void)tag;
    std::cout << "  tag dispatch: pointer -> " << *value << '\n';
}

template <typename T>
void show_impl(T value, std::false_type tag) {
    (void)tag;
    std::cout << "  tag dispatch: value   -> " << value << '\n';
}

template <typename T>
void show_tag(T value) {
    // is_pointer_like<int*> 继承自 std::true_type，匹配 true_type 重载
    // is_pointer_like<int>  继承自 std::false_type，匹配 false_type 重载
    show_impl(value, is_pointer_like<T>{});
}

// ============================================================
// 第 3 步：用 if constexpr 写同一件事（不再需要标签重载）
// ============================================================
template <typename T>
void show_if_constexpr(T value) {
    if constexpr (is_pointer_like<T>::value) {
        std::cout << "  if constexpr: pointer -> " << *value << '\n';
    } else {
        std::cout << "  if constexpr: value   -> " << value << '\n';
    }
}

int main() {
    int x = 42;

    std::cout << "===== 1. 标签分发（trait 继承 true_type/false_type）=====\n";
    show_tag(&x);
    show_tag(7);

    std::cout << "\n===== 2. if constexpr（trait 的 ::value 作为条件）=====\n";
    show_if_constexpr(&x);
    show_if_constexpr(7);

    return 0;
}
