// 必须/适合作为成员的操作符：operator[]、operator()、operator->、赋值、一元运算
#include <cstddef>
#include <iostream>
#include <ostream>

// 1. operator[]：必须成员，const / 非 const 两个版本
class IntArray {
    static const std::size_t kSize = 5;
    int data_[kSize] = {1, 2, 3, 4, 5};

public:
    std::size_t size() const { return kSize; }

    int& operator[](std::size_t i) { return data_[i]; }              // 可写
    const int& operator[](std::size_t i) const { return data_[i]; }  // 只读

    friend std::ostream& operator<<(std::ostream& os, const IntArray& a) {
        os << '[';
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (i != 0) os << ", ";
            os << a.data_[i];
        }
        return os << ']';
    }
};

// 2. operator()：仿函数（函数调用运算符），必须成员
struct Adder {
    int base;
    int operator()(int a, int b) const { return base + a + b; }
};

// 3. operator->：成员，p->member 会递归调用直到得到裸指针
struct Box {
    int value = 42;
    int get() const { return value; }
};

struct BoxHolder {
    Box box;
    Box* operator->() { return &box; }
    const Box* operator->() const { return &box; }
    Box& operator*() { return box; }
};

// 4. 赋值运算符必须是成员（这里是自定义的简单类型，演示签名）
struct Counter {
    int value = 0;

    Counter& operator=(const Counter& other) {
        if (this != &other) {  // 自赋值检查
            value = other.value;
        }
        return *this;
    }

    // 一元运算符
    bool operator!() const { return value == 0; }
    int operator+() const { return value; }
    int operator-() const { return -value; }
};

void read_only(const IntArray& arr) {
    // arr[0] = 10;  // 编译错误：const 对象调用 const operator[] 返回 const int&
    std::cout << "  const arr[0] = " << arr[0] << '\n';
}

int main() {
    std::cout << "===== 1. operator[] const / 非 const =====\n";
    IntArray arr;
    std::cout << "  arr = " << arr << '\n';
    arr[1] = 20;  // 调用非 const 版本，返回 int&
    std::cout << "  arr[1]=20 -> arr = " << arr << '\n';
    read_only(arr);

    std::cout << "\n===== 2. operator() 仿函数 =====\n";
    Adder add10{10};
    std::cout << "  add10(1, 2) = " << add10(1, 2) << '\n';

    std::cout << "\n===== 3. operator-> 与 operator* =====\n";
    BoxHolder holder;
    std::cout << "  holder->get() = " << holder->get() << '\n';
    (*holder).value = 7;
    std::cout << "  after (*holder).value = 7: " << holder->get() << '\n';

    const BoxHolder const_holder;
    std::cout << "  const_holder->get() = " << const_holder->get() << '\n';

    std::cout << "\n===== 4. 赋值与一元运算符 =====\n";
    Counter c1;
    Counter c2;
    c2.value = 5;
    c1 = c2;
    std::cout << "  c1 = c2 -> c1.value = " << c1.value << '\n';
    std::cout << "  !c2 = " << !c2 << ", +c2 = " << +c2 << ", -c2 = " << -c2 << '\n';

    return 0;
}
