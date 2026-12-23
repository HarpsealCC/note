// 列表初始化与 std::initializer_list 基础示例（C++11/14）
#include <algorithm>
#include <array>
#include <initializer_list>
#include <iostream>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

struct Point {
    int x;
    int y;
};

// 自定义类：接收 initializer_list 构造
class IntList {
    std::vector<int> data_;

public:
    IntList(std::initializer_list<int> il) : data_(il) {}
    void print(const char* tag) const {
        std::cout << "  " << tag << ':';
        for (int v : data_) std::cout << ' ' << v;
        std::cout << " (size=" << data_.size() << ")\n";
    }
};

void print_list(const char* tag, std::initializer_list<int> il) {
    std::cout << "  " << tag << " (size=" << il.size() << "):";
    for (int v : il) std::cout << ' ' << v;
    std::cout << '\n';
}

int main() {
    std::cout << "===== 1. 基本列表初始化与聚合初始化 =====\n";
    int x{42};
    int y = {7};
    double d{3};  // 宽化，允许
    std::cout << "  x=" << x << ", y=" << y << ", d=" << d << '\n';

    Point p{1, 2};
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
    Point q{10};  // y 值初始化为 0（故意只初始化一个成员，提示未填成员为 0）
#pragma GCC diagnostic pop
    std::cout << "  p=(" << p.x << ", " << p.y << "), q=(" << q.x << ", " << q.y << ")\n";

    int arr[]{1, 2, 3};
    std::array<int, 3> a{4, 5, 6};
    std::cout << "  arr[2]=" << arr[2] << ", a[1]=" << a[1] << '\n';

    std::cout << "  int z{} = " << int{} << ", int z2{} -> ";
    int z2{};
    std::cout << z2 << '\n';

    // 窄化转换：下面注释掉的写法在列表初始化中编译错误
    // int bad1{3.14};     // 错误：double -> int 窄化
    // char bad2{1000};    // 错误：超出 char 范围
    // unsigned bad3{-1};  // 错误：负数无法表示

    std::cout << "\n===== 2. 容器列表初始化 =====\n";
    std::vector<int> v{1, 2, 3, 4};
    std::map<std::string, int> m{{"apple", 1}, {"pear", 2}};
    std::cout << "  vector size=" << v.size() << ',';
    for (int n : v) std::cout << ' ' << n;
    std::cout << '\n';
    std::cout << "  map: apple=" << m["apple"] << ", pear=" << m["pear"] << '\n';

    std::cout << "\n===== 3. 函数参数与算法 =====\n";
    print_list("list", {1, 2, 3});
    print_list("empty", {});
    std::cout << "  std::max({3,1,5,2}) = " << std::max({3, 1, 5, 2}) << '\n';

    std::cout << "  range-for {2,4,6}:";
    for (int n : {2, 4, 6}) std::cout << ' ' << n;
    std::cout << '\n';

    std::cout << "\n===== 4. 自定义类与 initializer_list =====\n";
    IntList list{1, 2, 3};
    list.print("IntList");
    IntList empty_list{};
    empty_list.print("IntList{}");

    std::cout << "\n===== 5. initializer_list 的性质 =====\n";
    std::initializer_list<int> il{1, 2, 3};
    std::cout << "  sizeof(initializer_list<int>) = " << sizeof(il)
              << ", size = " << il.size() << '\n';
    static_assert(std::is_const<std::remove_reference<decltype(*il.begin())>::type>::value,
                  "initializer_list elements are const");

    // *il.begin() = 10;  // 编译错误：元素是 const

    auto deduced_list = {1, 2, 3};  // initializer_list<int>
    auto deduced_single{1};         // 当前编译器推导为 int
    static_assert(std::is_same<decltype(deduced_list), std::initializer_list<int>>::value,
                  "auto = {..} deduces initializer_list");
    static_assert(std::is_same<decltype(deduced_single), int>::value,
                  "auto {single} deduces int on current compilers");
    (void)deduced_list;
    (void)deduced_single;

    return 0;
}
