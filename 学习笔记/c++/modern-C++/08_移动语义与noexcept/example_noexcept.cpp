// noexcept 示例：查询、条件 noexcept、vector 扩容时的 move vs copy 回退
#include <iostream>
#include <type_traits>
#include <utility>
#include <vector>

// 1) 移动构造 noexcept：vector 扩容时会选择移动
struct MoveNoexcept {
    static int copies;
    static int moves;
    int value = 0;

    explicit MoveNoexcept(int v = 0) : value(v) {}
    MoveNoexcept(const MoveNoexcept& other) : value(other.value) {
        ++copies;
        std::cout << "    [MoveNoexcept copy]\n";
    }
    MoveNoexcept(MoveNoexcept&& other) noexcept : value(other.value) {
        ++moves;
        std::cout << "    [MoveNoexcept move]\n";
    }
};
int MoveNoexcept::copies = 0;
int MoveNoexcept::moves = 0;

// 2) 移动构造可能抛异常：vector 扩容为了强异常安全会退化为拷贝
struct MoveThrowing {
    static int copies;
    static int moves;
    int value = 0;

    explicit MoveThrowing(int v = 0) : value(v) {}
    MoveThrowing(const MoveThrowing& other) : value(other.value) {
        ++copies;
        std::cout << "    [MoveThrowing copy]\n";
    }
    MoveThrowing(MoveThrowing&& other) noexcept(false) : value(other.value) {
        ++moves;
        std::cout << "    [MoveThrowing move]\n";
    }
};
int MoveThrowing::copies = 0;
int MoveThrowing::moves = 0;

// 3) 条件 noexcept：根据成员是否 nothrow move constructible 决定
template <typename T>
struct Wrapper {
    T value;

    explicit Wrapper(T v) : value(std::move(v)) {}

    Wrapper(Wrapper&& other) noexcept(std::is_nothrow_move_constructible<T>::value)
        : value(std::move(other.value)) {}

    Wrapper(const Wrapper&) = default;
    Wrapper& operator=(const Wrapper&) = default;
    Wrapper& operator=(Wrapper&&) = default;
};

// 普通函数的 noexcept 查询
void may_throw() { std::cout << "  may_throw\n"; }
void no_throw() noexcept { std::cout << "  no_throw\n"; }

int main() {
    std::cout << "===== 1. noexcept 查询 =====\n";
    std::cout << "  noexcept(may_throw()) = " << noexcept(may_throw()) << '\n';
    std::cout << "  noexcept(no_throw())  = " << noexcept(no_throw()) << '\n';

    std::cout << "  is_nothrow_move_constructible<MoveNoexcept> = "
              << std::is_nothrow_move_constructible<MoveNoexcept>::value << '\n';
    std::cout << "  is_nothrow_move_constructible<MoveThrowing> = "
              << std::is_nothrow_move_constructible<MoveThrowing>::value << '\n';
    std::cout << "  Wrapper<MoveNoexcept> nothrow move? "
              << std::is_nothrow_move_constructible<Wrapper<MoveNoexcept>>::value << '\n';
    std::cout << "  Wrapper<MoveThrowing> nothrow move? "
              << std::is_nothrow_move_constructible<Wrapper<MoveThrowing>>::value << '\n';

    std::cout << "\n===== 2. vector 扩容：noexcept 移动 -> move =====\n";
    {
        std::vector<MoveNoexcept> v;
        v.reserve(1);
        v.emplace_back(1);
        v.emplace_back(2);
        v.emplace_back(3);  // 触发扩容，应该 move 旧元素
        std::cout << "  copies=" << MoveNoexcept::copies
                  << ", moves=" << MoveNoexcept::moves << '\n';
    }

    std::cout << "\n===== 3. vector 扩容：可能抛的移动 -> 回退 copy =====\n";
    {
        std::vector<MoveThrowing> v;
        v.reserve(1);
        v.emplace_back(1);
        v.emplace_back(2);
        v.emplace_back(3);  // 触发扩容，为了强异常安全拷贝旧元素
        std::cout << "  copies=" << MoveThrowing::copies
                  << ", moves=" << MoveThrowing::moves << '\n';
    }

    std::cout << "\n===== 4. std::move_if_noexcept =====\n";
    {
        MoveNoexcept a(1);
        MoveThrowing b(2);
        auto&& r1 = std::move_if_noexcept(a);  // MoveNoexcept：nothrow move -> T&&
        auto&& r2 = std::move_if_noexcept(b);  // MoveThrowing：可能抛 -> const T&
        std::cout << "  MoveNoexcept result is rvalue ref? "
                  << std::is_rvalue_reference<decltype(r1)>::value << '\n';
        std::cout << "  MoveThrowing result is lvalue ref? "
                  << std::is_lvalue_reference<decltype(r2)>::value << '\n';
        std::cout << "  r1.value=" << r1.value << ", r2.value=" << r2.value << '\n';
    }

    return 0;
}
