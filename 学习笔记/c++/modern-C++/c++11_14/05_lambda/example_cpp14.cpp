// C++14 lambda：泛型 lambda、初始化捕获（含 move 捕获）、递归 lambda
#include <algorithm>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct Resource {
    std::string name;
    explicit Resource(std::string n) : name(std::move(n)) {
        std::cout << "  + Resource(" << name << ")\n";
    }
    ~Resource() { std::cout << "  - Resource(" << name << ")\n"; }
    void work() const { std::cout << "  " << name << " working\n"; }
};

int main() {
    std::cout << "===== 1. 泛型 lambda =====\n";
    auto add = [](auto a, auto b) { return a + b; };
    std::cout << "  add(1, 2) = " << add(1, 2) << '\n';
    std::cout << "  add(1.5, 2.25) = " << add(1.5, 2.25) << '\n';
    std::cout << "  add(string, string) = " << add(std::string("a"), std::string("b")) << '\n';

    std::vector<int> nums = {5, 1, 4, 2, 3};
    std::sort(nums.begin(), nums.end(),
              [](auto lhs, auto rhs) { return lhs < rhs; });  // 泛型比较器
    std::cout << "  sorted:";
    for (int v : nums) std::cout << ' ' << v;
    std::cout << '\n';

    auto print_with_prefix = [](const std::string& prefix, const auto& value) {
        std::cout << "  " << prefix << value << '\n';
    };
    print_with_prefix("int: ", 42);
    print_with_prefix("double: ", 3.14);

    std::cout << "\n===== 2. 初始化捕获（init-capture）=====\n";
    int base = 10;
    auto f = [n = base * 2](int v) { return n + v; };
    std::cout << "  f(5) = " << f(5) << "  (n = base*2 = 20)\n";

    int x = 1;
    auto g = [&r = x] { ++r; };  // 初始化捕获里做引用捕获
    g();
    g();
    std::cout << "  after g() twice, x = " << x << '\n';

    std::cout << "\n===== 3. move 捕获（C++11 做不到）=====\n";
    auto ptr = std::make_unique<Resource>("moved");
    auto use_ptr = [p = std::move(ptr)] { p->work(); };
    std::cout << "  ptr after move is null? " << (ptr == nullptr) << '\n';
    use_ptr();
    // lambda 析构时 p 释放 Resource

    std::cout << "\n===== 4. 递归 lambda（泛型 lambda 自传参）=====\n";
    auto fact = [](auto self, int n) -> int {
        return n <= 1 ? 1 : n * self(self, n - 1);
    };
    std::cout << "  fact(5) = " << fact(fact, 5) << '\n';

    std::cout << "\n===== 5. std::function 与 lambda =====\n";
    std::function<int(int)> square = [](int v) { return v * v; };
    std::cout << "  square(6) = " << square(6) << '\n';

    return 0;
}
