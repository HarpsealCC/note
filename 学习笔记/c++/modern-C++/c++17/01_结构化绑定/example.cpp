// 结构化绑定示例（C++17）
#include <array>
#include <iostream>
#include <map>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

struct Point {
    int x;
    int y;
};

constexpr std::pair<int, int> g_pair{1, 2};

constexpr int sum_pair() {
    auto [x, y] = g_pair;
    return x + y;
}
static_assert(sum_pair() == 3);

int main() {
    std::cout << "===== 1. 三种可分解类型：数组 / tuple-like / 聚合类 =====\n";
    {
        int raw[3] = {1, 2, 3};
        auto [r0, r1, r2] = raw; // 拷贝到隐藏变量
        r0 = 100;
        std::cout << "  raw: raw[0]=" << raw[0] << ", r0=" << r0
                  << ", r1=" << r1 << ", r2=" << r2 << '\n';

        auto& [m0, m1, m2] = raw; // 直接绑定数组元素
        m0 = 10;
        std::cout << "  raw after auto&: raw[0]=" << raw[0]
                  << ", m1=" << m1 << ", m2=" << m2 << '\n';

        std::pair<int, std::string> p{7, "seven"};
        auto [id, name] = p;
        std::cout << "  pair: id=" << id << ", name=" << name << '\n';

        std::tuple<int, double, std::string> t{42, 3.14, "pi"};
        auto [ti, td, ts] = t;
        std::cout << "  tuple: " << ti << ", " << td << ", " << ts << '\n';

        std::array<int, 3> a{4, 5, 6};
        auto [ax, ay, az] = a;
        std::cout << "  array: " << ax << " + " << ay << " + " << az
                  << " = " << (ax + ay + az) << '\n';

        Point pt{3, 4};
        auto [px, py] = pt; // 拷贝
        auto& [rx, ry] = pt; // 绑定到 pt 自身
        rx = 30;
        std::cout << "  Point: px=" << px << ", py=" << py
                  << ", pt.x=" << pt.x << ", ry=" << ry << '\n';
    }

    std::cout << "\n===== 2. 隐藏变量与引用语义 =====\n";
    {
        std::pair<int, int> p{1, 2};

        auto [v1, v2] = p; // 拷贝到隐藏变量 e
        v1 = 100;
        std::cout << "  auto:       p={" << p.first << "," << p.second
                  << "}, v1=" << v1 << ", v2=" << v2 << '\n';

        auto& [r1, r2] = p; // 绑定到 p
        r1 = 20;
        std::cout << "  auto&:      p={" << p.first << "," << p.second
                  << "}, r1=" << r1 << ", r2=" << r2 << '\n';

        const auto& [c1, c2] = p; // 只读绑定
        std::cout << "  const auto&: c1=" << c1 << ", c2=" << c2 << '\n';

        auto&& [u1, u2] = p; // 左值时推导为左值引用
        u1 = 30;
        std::cout << "  auto&&(lvalue): p.first=" << p.first
                  << ", u1=" << u1 << ", u2=" << u2 << '\n';

        auto&& [t1, t2] = std::pair<int, int>{5, 6}; // 右值临时对象
        t1 = 50;
        std::cout << "  auto&&(rvalue): t1=" << t1 << ", t2=" << t2 << '\n';

        const auto& [tn, tv] = std::pair<std::string, int>{"temp", 99};
        std::cout << "  const auto&(temporary): " << tn << ", " << tv << '\n';

        static_assert(std::is_same_v<decltype(v1), int>);
        static_assert(std::is_same_v<decltype((v1)), int&>);
    }

    std::cout << "\n===== 3. 遍历 map 与 insert / equal_range =====\n";
    {
        std::map<std::string, int> scores{{"alice", 90}, {"bob", 85}};

        for (const auto& [name, score] : scores) {
            std::cout << "  " << name << " = " << score << '\n';
        }

        for (auto& [name, score] : scores) {
            (void)name; // key 是 const，不能修改
            score += 5;
        }
        std::cout << "  after +5: alice=" << scores["alice"]
                  << ", bob=" << scores["bob"] << '\n';

        auto [it, inserted] = scores.emplace("carol", 77);
        std::cout << "  emplace carol: inserted=" << inserted
                  << ", it->first=" << it->first
                  << ", it->second=" << it->second << '\n';

        if (auto [it2, ok] = scores.emplace("alice", 100); !ok) {
            std::cout << "  alice already exists, value=" << it2->second << '\n';
        }

        auto [first, last] = scores.equal_range("bob");
        if (first != last) {
            std::cout << "  equal_range(bob): " << first->first << " -> "
                      << first->second << '\n';
        }
    }

    std::cout << "\n===== 4. constexpr 函数中的结构化绑定 =====\n";
    {
        std::cout << "  sum_pair() = " << sum_pair() << " (static_assert 通过)\n";
    }

    return 0;
}
