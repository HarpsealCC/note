// C++11/14 杂项特性示例：auto、nullptr、range-for、using、enum class、override/final
#include <array>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

// using 类型别名与模板别名
using IntAlias = int;
template <typename T>
using VecAlias = std::vector<T>;

// enum class
enum class Color : unsigned char { Red = 1, Green = 2, Blue = 3 };

// override / final
struct Base {
    virtual ~Base() = default;
    virtual void foo() const { std::cout << "  Base::foo\n"; }
    virtual void bar() { std::cout << "  Base::bar\n"; }
};

struct Derived : Base {
    void foo() const override { std::cout << "  Derived::foo\n"; }
    void bar() final { std::cout << "  Derived::bar (final)\n"; }
};

// 自定义支持 range-for 的容器
struct IntBox {
    int data[3] = {10, 20, 30};
    const int* begin() const { return data; }
    const int* end() const { return data + 3; }
};

// 重载：nullptr 明确选择指针版本
void which(int) { std::cout << "  which(int)\n"; }
void which(char*) { std::cout << "  which(char*)\n"; }

template <typename T>
void deduce_nullptr(T) {
    std::cout << "  deduce_nullptr: is nullptr_t = "
              << std::is_same<T, std::nullptr_t>::value << '\n';
}

// C++14 auto 返回类型推导
auto cpp14_add(int a, int b) {
    return a + b;
}

int main() {
    std::cout << "===== 1. auto 推导规则 =====\n";
    {
        int x = 0;
        const int cx = 1;
        int& r = x;

        auto a = x;          // int
        auto b = cx;         // int（顶层 const 丢弃）
        auto c = r;          // int（引用丢弃）
        auto& d = x;         // int&
        const auto& e = x;   // const int&
        auto&& f = x;        // int&（万能引用折叠）
        auto&& g = 42;       // int&&

        static_assert(std::is_same<decltype(a), int>::value, "auto strips ref/cv");
        static_assert(std::is_same<decltype(b), int>::value, "auto strips top const");
        static_assert(std::is_same<decltype(c), int>::value, "auto strips ref");
        static_assert(std::is_same<decltype(d), int&>::value, "auto& keeps ref");
        static_assert(std::is_same<decltype(e), const int&>::value, "const auto&");
        static_assert(std::is_same<decltype(f), int&>::value, "auto&& lvalue -> int&");
        static_assert(std::is_same<decltype(g), int&&>::value, "auto&& rvalue -> int&&");

        d = 7;
        std::cout << "  x = " << x << " (d is int& to x)\n";
        std::cout << "  cpp14_add(2, 3) = " << cpp14_add(2, 3) << " (auto return deduction)\n";
        (void)f;
        (void)g;
    }

    std::cout << "\n===== 2. nullptr =====\n";
    {
        std::nullptr_t np = nullptr;
        (void)np;
        int* p = nullptr;
        std::cout << "  p == nullptr? " << (p == nullptr) << ", if (!p) -> " << (!p) << '\n';

        // which(NULL);   // 可能歧义/选到 int（取决于实现 NULL 定义）
        which(nullptr);   // 明确选 char* 版本
        deduce_nullptr(nullptr);

        // int bad = nullptr;  // 编译错误：nullptr 不能隐式转整数
    }

    std::cout << "\n===== 3. range-based for =====\n";
    {
        std::vector<int> v{1, 2, 3, 4};

        std::cout << "  copy:";
        for (int x : v) {
            x *= 10;
            std::cout << ' ' << x;
        }
        std::cout << "  (原 vector 未变:";
        for (int x : v) std::cout << ' ' << x;
        std::cout << ")\n";

        for (int& x : v) x *= 2;  // 引用修改
        std::cout << "  after int& *2:";
        for (int x : v) std::cout << ' ' << x;
        std::cout << '\n';

        const auto& first = v[0];
        std::cout << "  const auto& first = " << first << '\n';

        int arr[] = {7, 8};
        std::cout << "  array:";
        for (int x : arr) std::cout << ' ' << x;
        std::cout << '\n';

        std::map<std::string, int> m{{"a", 1}, {"b", 2}};
        std::cout << "  map:";
        for (const auto& kv : m) std::cout << ' ' << kv.first << '=' << kv.second;
        std::cout << '\n';

        IntBox box;
        std::cout << "  IntBox:";
        for (int x : box) std::cout << ' ' << x;
        std::cout << '\n';

        for (int x : {5, 6}) std::cout << "  initializer_list: " << x << '\n';
    }

    std::cout << "\n===== 4. using 类型别名 / 模板别名 =====\n";
    {
        static_assert(std::is_same<IntAlias, int>::value, "alias is not new type");
        VecAlias<int> v{1, 2, 3};
        static_assert(std::is_same<VecAlias<int>, std::vector<int>>::value, "template alias");
        std::cout << "  VecAlias<int> size = " << v.size() << '\n';
    }

    std::cout << "\n===== 5. enum class =====\n";
    {
        Color c = Color::Green;
        std::cout << "  sizeof(Color) = " << sizeof(Color)
                  << ", static_cast<int>(c) = " << static_cast<int>(c) << '\n';
        if (c == Color::Green) std::cout << "  c is Green\n";
        switch (c) {
            case Color::Red: std::cout << "  Red\n"; break;
            case Color::Green: std::cout << "  Green\n"; break;
            case Color::Blue: std::cout << "  Blue\n"; break;
        }
        // int bad = c;          // 编译错误：enum class 不隐式转 int
        // Color other = 2;      // 编译错误：不能从 int 隐式转 enum class
    }

    std::cout << "\n===== 6. override / final =====\n";
    {
        Derived d;
        Base& b = d;
        b.foo();   // Derived::foo
        b.bar();   // Derived::bar
        // struct Sub : Derived { void bar() override {} };  // 编译错误：bar 是 final
    }

    std::cout << "\n===== 7. C++14 数字字面量 / make_unique / static_assert =====\n";
    {
        int million = 1'000'000;
        int mask = 0b1010'1100;
        std::cout << "  million = " << million << ", binary mask = " << mask << '\n';

        auto p = std::make_unique<int>(42);
        std::cout << "  make_unique value = " << *p << '\n';
        static_assert(sizeof(int) >= 4, "int should be at least 4 bytes");
    }

    return 0;
}
