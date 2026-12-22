// = default / = delete、继承中的特殊成员函数、虚析构、默认成员初始化
#include <iostream>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

// 不可拷贝但可移动
class NonCopyable {
public:
    NonCopyable() = default;
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;
    NonCopyable(NonCopyable&&) noexcept = default;
    NonCopyable& operator=(NonCopyable&&) noexcept = default;
    ~NonCopyable() = default;
};

class Resource : public NonCopyable {
public:
    explicit Resource(int id) : id_(new int(id)) { std::cout << "  + Resource(" << *id_ << ")\n"; }
    ~Resource() {
        if (id_) std::cout << "  - Resource(" << *id_ << ")\n";
    }

    // 注意：声明了析构函数会抑制隐式移动，这里显式恢复
    Resource(Resource&&) noexcept = default;
    Resource& operator=(Resource&&) noexcept = default;

private:
    std::unique_ptr<int> id_;
};

// 声明析构会抑制隐式移动，这里显式恢复；默认成员初始化器
struct WithDtor {
    std::string name = "default";

    explicit WithDtor(std::string n) : name(std::move(n)) {}
    ~WithDtor() { std::cout << "  ~WithDtor(" << name << ")\n"; }

    WithDtor(const WithDtor&) = default;
    WithDtor& operator=(const WithDtor&) = default;
    WithDtor(WithDtor&&) noexcept = default;
    WithDtor& operator=(WithDtor&&) noexcept = default;
};

// 多态基类：虚析构
struct Base {
    virtual ~Base() = default;
    Base() = default;
    Base(const Base&) = default;
    Base& operator=(const Base&) = default;
    Base(Base&&) noexcept = default;
    Base& operator=(Base&&) noexcept = default;

    virtual void who() const { std::cout << "  Base\n"; }
};

struct Derived : Base {
    std::unique_ptr<int> p = std::make_unique<int>(42);  // 不可拷贝成员

    void who() const override { std::cout << "  Derived p=" << *p << '\n'; }
};

int main() {
    std::cout << "===== 1. = delete：不可拷贝、可移动 =====\n";
    static_assert(!std::is_copy_constructible<Resource>::value, "Resource should not be copyable");
    static_assert(std::is_move_constructible<Resource>::value, "Resource should be movable");

    Resource r1(1);
    Resource r2(std::move(r1));  // move 可以
    (void)r2;
    // Resource r3(r1);         // 编译错误：调用了 deleted 的拷贝构造

    std::cout << "\n===== 2. 声明析构后显式 = default 恢复移动 =====\n";
    WithDtor w1("w1");
    WithDtor w2 = std::move(w1);  // 隐式移动在声明析构后被抑制，这里显式 default 恢复
    std::cout << "  w1.name = '" << w1.name << "'\n";
    std::cout << "  w2.name = '" << w2.name << "'\n";

    std::cout << "\n===== 3. 派生类含 unique_ptr：拷贝被删除、移动可用 =====\n";
    static_assert(!std::is_copy_constructible<Derived>::value, "Derived should not be copyable");
    static_assert(std::is_move_constructible<Derived>::value, "Derived should be movable");

    Derived d1;
    d1.who();
    Derived d2 = std::move(d1);
    d2.who();
    std::cout << "  after move: d1.p == nullptr? " << (d1.p == nullptr) << '\n';

    std::cout << "\n===== 4. 通过基类指针析构（虚析构）=====\n";
    std::unique_ptr<Base> bp = std::make_unique<Derived>();
    bp->who();  // 离开作用域通过 Base* 正确析构 Derived（虚析构）

    return 0;
}
