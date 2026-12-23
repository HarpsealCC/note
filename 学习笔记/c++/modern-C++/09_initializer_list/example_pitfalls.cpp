// initializer_list 常见坑：重载决议、const 元素、生命周期（含危险写法注释）
#include <initializer_list>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

// 同时有默认构造和 initializer_list 构造
struct Choosing {
    int mode;
    Choosing() : mode(0) { std::cout << "  Choosing() default ctor\n"; }
    Choosing(std::initializer_list<int> il) : mode(10 + static_cast<int>(il.size())) {
        std::cout << "  Choosing(initializer_list) size=" << il.size() << '\n';
    }
};

// 观察 const 元素无法 move
struct Item {
    std::string name;
    explicit Item(std::string n) : name(std::move(n)) {
        std::cout << "  [Item ctor] " << name << '\n';
    }
    Item(const Item& other) : name(other.name) {
        std::cout << "  [Item copy] " << name << '\n';
    }
    Item(Item&& other) noexcept : name(std::move(other.name)) {
        std::cout << "  [Item move] " << name << '\n';
    }
};

// 危险：返回 initializer_list（不要这样写；调用后底层数组已销毁）
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winit-list-lifetime"
std::initializer_list<int> bad_make() {
    return {1, 2, 3};
}
#pragma GCC diagnostic pop

// 危险：把 initializer_list 存成成员
struct BadHolder {
    std::initializer_list<int> il;
    explicit BadHolder(std::initializer_list<int> x) : il(x) {}
};

int main() {
    std::cout << "===== 1. vector 的 () 与 {} 重载决议 =====\n";
    std::vector<int> v1(10, 1);  // 10 个 1
    std::vector<int> v2{10, 1};  // 2 个元素：10, 1
    std::vector<int> v3{10};     // 1 个元素：10
    std::vector<int> v4{};       // 空（默认构造）
    std::cout << "  v1(10,1): size=" << v1.size() << ", v1[0]=" << v1[0] << '\n';
    std::cout << "  v2{10,1}: size=" << v2.size() << ", elem=";
    for (int n : v2) std::cout << n << ' ';
    std::cout << '\n';
    std::cout << "  v3{10}:   size=" << v3.size() << ", elem=";
    for (int n : v3) std::cout << n << ' ';
    std::cout << '\n';
    std::cout << "  v4{}:     size=" << v4.size() << '\n';

    std::cout << "\n===== 2. 默认构造 vs initializer_list 构造 =====\n";
    Choosing a;
    Choosing b{};      // 空 {} 调默认构造
    Choosing c{1, 2};  // 非空列表选 initializer_list 构造
    std::cout << "  modes: a=" << a.mode << ", b=" << b.mode << ", c=" << c.mode << '\n';

    std::cout << "\n===== 3. 元素是 const：std::move 仍走拷贝 =====\n";
    {
        std::initializer_list<Item> items{Item("x"), Item("y")};
        std::cout << "  -- std::move(items.begin()[0]) --\n";
        Item moved = std::move(items.begin()[0]);  // const Item&& -> 选拷贝构造
        (void)moved;
    }

    std::cout << "\n===== 4. 生命周期坑（下面是危险写法，仅注释说明）=====\n";
    // std::initializer_list<int> il = bad_make();
    // std::cout << il.size() << '\n';  // UB：底层数组已销毁
    //
    // BadHolder holder{1, 2, 3};
    // // holder.il 悬空：临时数组在构造语句结束后销毁
    //
    // 拷贝 initializer_list 是浅拷贝：
    // auto il1 = {1, 2, 3};
    // auto il2 = il1;  // 指向同一底层数组，不是新数组
    std::cout << "  see comments in source for dangling examples\n";

    // 安全用法：在同一个完整表达式/作用域内使用
    const int sum_holder = [] { return 0; }();
    (void)sum_holder;
    std::cout << "  safe: print_list({...}) / for (int x : {1,2,3}) 期间数组都存活\n";

    return 0;
}
