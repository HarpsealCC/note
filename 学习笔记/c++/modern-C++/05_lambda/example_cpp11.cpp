// C++11 lambda 基础语法、捕获方式、mutable、函数指针转换、std::function 入门
#include <functional>
#include <iostream>
#include <string>

struct Widget {
    int value = 7;

    void show_via_this() {
        // [this] 捕获当前对象指针；[=] 在成员函数里同样是捕获 this 指针
        auto f = [this] { std::cout << "  Widget::value = " << value << '\n'; };
        f();
    }
};

void call_plain(int (*fp)(int)) {
    std::cout << "  call_plain: " << fp(10) << '\n';
}

int main() {
    std::cout << "===== 1. 基本语法与返回类型推导 =====\n";
    auto add = [](int a, int b) { return a + b; };  // 单 return，可省略返回类型
    std::cout << "  add(2, 3) = " << add(2, 3) << '\n';

    auto add_explicit = [](int a, int b) -> int { return a + b; };
    std::cout << "  add_explicit(4, 5) = " << add_explicit(4, 5) << '\n';

    std::cout << "\n===== 2. 按值捕获：创建时快照 =====\n";
    int x = 1;
    auto by_value = [x] { return x; };
    x = 100;
    std::cout << "  x = " << x << ", by_value() = " << by_value()
              << "  (快照仍是 1)\n";

    std::cout << "\n===== 3. 按引用捕获：看到后续修改 =====\n";
    auto by_ref = [&x] { return x; };
    std::cout << "  by_ref() = " << by_ref() << '\n';
    x = 200;
    std::cout << "  after x = 200, by_ref() = " << by_ref() << '\n';

    std::cout << "\n===== 4. mutable：修改闭包内的副本 =====\n";
    int cnt = 0;
    auto counter = [cnt]() mutable {
        ++cnt;
        return cnt;
    };
    std::cout << "  counter() = " << counter() << '\n';
    std::cout << "  counter() = " << counter() << '\n';
    std::cout << "  outer cnt = " << cnt << "  (闭包改的是自己的副本)\n";

    std::cout << "\n===== 5. 混合捕获 =====\n";
    int a = 1, b = 2;
    auto mixed = [a, &b]() mutable {
        ++a;   // 修改按值捕获的副本
        ++b;   // 修改原变量
        return a * 10 + b;
    };
    std::cout << "  mixed() = " << mixed() << '\n';
    std::cout << "  a = " << a << ", b = " << b << '\n';

    std::cout << "\n===== 6. 无捕获 lambda -> 函数指针 =====\n";
    int (*fp)(int) = [](int v) { return v * 2; };
    std::cout << "  fp(21) = " << fp(21) << '\n';
    call_plain([](int v) { return v + 1; });

    std::cout << "\n===== 7. 成员函数中的 this 捕获 =====\n";
    Widget w;
    w.show_via_this();

    std::cout << "\n===== 8. std::function 入门 =====\n";
    std::function<int(int)> fn = [](int v) { return v + 100; };
    std::cout << "  fn(1) = " << fn(1) << '\n';

    std::string prefix = "hello";
    std::function<std::string(const std::string&)> greet =
        [prefix](const std::string& name) { return prefix + ", " + name; };
    std::cout << "  greet(\"world\") = " << greet("world") << '\n';

    return 0;
}
