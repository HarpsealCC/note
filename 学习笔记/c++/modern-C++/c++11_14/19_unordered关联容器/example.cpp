// unordered_map / unordered_multimap / unordered_set / unordered_multiset 示例（C++11）
#include <algorithm>
#include <cstddef>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

struct Point {
    int x;
    int y;

    bool operator==(const Point& other) const {
        return x == other.x && y == other.y;
    }
};

struct PointHash {
    std::size_t operator()(const Point& p) const noexcept {
        std::size_t h1 = std::hash<int>{}(p.x);
        std::size_t h2 = std::hash<int>{}(p.y);
        return h1 ^ (h2 + 0x9e3779b9u + (h1 << 6) + (h1 >> 2));
    }
};

int main() {
    std::cout << "===== 1. unordered_map：唯一键 =====\n";
    {
        std::unordered_map<std::string, int> mp;

        auto r1 = mp.emplace("alice", 90);
        std::cout << "  emplace(alice, 90): inserted=" << r1.second
                  << ", value=" << r1.first->second << '\n';

        auto r2 = mp.emplace("alice", 100); // 键已存在，不覆盖
        std::cout << "  emplace(alice, 100): inserted=" << r2.second
                  << ", existing value=" << r2.first->second << '\n';

        mp["bob"] = 85;   // 不存在 -> 插入
        mp["alice"] = 95; // 已存在 -> 覆盖
        std::cout << "  after operator[]: alice=" << mp["alice"]
                  << ", bob=" << mp["bob"] << '\n';

        auto it = mp.find("bob");
        if (it != mp.end()) {
            std::cout << "  find(bob) -> " << it->second << '\n';
        }
        std::cout << "  find(nobody) == end(): "
                  << (mp.find("nobody") == mp.end()) << '\n';
        std::cout << "  count(alice)=" << mp.count("alice")
                  << ", count(nobody)=" << mp.count("nobody") << '\n';

        try {
            std::cout << "  at(bob)=" << mp.at("bob") << '\n';
            (void)mp.at("nobody");
        } catch (const std::out_of_range& e) {
            std::cout << "  at(nobody) threw: " << e.what() << '\n';
        }

        std::size_t before = mp.size();
        int v = mp["missing"]; // 只读查找用 operator[] 会插入默认值 0
        std::cout << "  operator[] on missing key: before=" << before
                  << ", after=" << mp.size() << ", value=" << v << '\n';
    }

    std::cout << "\n===== 2. unordered_multimap：重复键与 equal_range =====\n";
    {
        std::unordered_multimap<std::string, int> mm;
        mm.emplace("a", 1);
        mm.emplace("a", 2);
        mm.emplace("b", 3);
        mm.emplace("a", 4);

        std::cout << "  size=" << mm.size() << ", count(a)=" << mm.count("a") << '\n';

        std::cout << "  full iteration (order unspecified):";
        for (const auto& kv : mm) {
            std::cout << " (" << kv.first << "," << kv.second << ")";
        }
        std::cout << '\n';

        auto range = mm.equal_range("a");
        std::vector<int> values;
        for (auto rit = range.first; rit != range.second; ++rit) {
            values.push_back(rit->second);
        }
        std::cout << "  equal_range(a) size=" << values.size() << ", order as stored:";
        for (std::size_t i = 0; i < values.size(); ++i) {
            std::cout << ' ' << values[i];
        }
        std::cout << '\n';

        std::sort(values.begin(), values.end());
        std::cout << "  equal_range(a) sorted values:";
        for (std::size_t i = 0; i < values.size(); ++i) {
            std::cout << ' ' << values[i];
        }
        std::cout << '\n';

        auto fit = mm.find("a");
        if (fit != mm.end()) {
            std::cout << "  find(a) returns only one element: " << fit->second << '\n';
        }

        std::size_t erased = mm.erase("a");
        std::cout << "  erase(a) removed " << erased
                  << ", remaining size=" << mm.size() << '\n';
    }

    std::cout << "\n===== 3. unordered_set / unordered_multiset =====\n";
    {
        std::unordered_set<int> us{1, 2, 3, 2, 1};
        std::cout << "  unordered_set size=" << us.size() << " (duplicates dropped)\n";

        auto ins = us.insert(2);
        std::cout << "  insert(2) again: inserted=" << ins.second
                  << ", *first=" << *ins.first << '\n';

        std::unordered_multiset<int> ums{1, 1, 2, 3, 3};
        std::cout << "  unordered_multiset size=" << ums.size()
                  << ", count(1)=" << ums.count(1) << '\n';

        auto range = ums.equal_range(1);
        int count = 0;
        for (auto it = range.first; it != range.second; ++it) {
            ++count;
        }
        std::cout << "  equal_range(1) length=" << count << '\n';
    }

    std::cout << "\n===== 4. bucket / load_factor / reserve / rehash =====\n";
    {
        std::unordered_map<int, int> m;
        std::cout << "  initial: bucket_count=" << m.bucket_count()
                  << ", load_factor=" << m.load_factor()
                  << ", max_load_factor=" << m.max_load_factor() << '\n';

        m.reserve(100);
        std::cout << "  after reserve(100): bucket_count=" << m.bucket_count() << '\n';

        for (int i = 0; i < 100; ++i) {
            m.emplace(i, i * i);
        }
        std::cout << "  after 100 inserts: size=" << m.size()
                  << ", bucket_count=" << m.bucket_count()
                  << ", load_factor=" << m.load_factor() << '\n';

        m.rehash(256);
        std::cout << "  after rehash(256): bucket_count=" << m.bucket_count() << '\n';

        std::size_t b = m.bucket(42);
        std::cout << "  bucket(42)=" << b
                  << ", bucket_size(bucket(42))=" << m.bucket_size(b) << '\n';
    }

    std::cout << "\n===== 5. 自定义 key：Point + PointHash =====\n";
    {
        std::unordered_map<Point, std::string, PointHash> pmap;
        pmap.emplace(Point{1, 2}, "one");
        pmap.emplace(Point{3, 4}, "two");

        auto it = pmap.find(Point{1, 2});
        if (it != pmap.end()) {
            std::cout << "  find(Point{1,2}) -> " << it->second << '\n';
        }

        auto ins = pmap.emplace(Point{1, 2}, "again");
        std::cout << "  duplicate Point insert: inserted=" << ins.second
                  << ", value=" << ins.first->second << '\n';
    }

    std::cout << "\n===== 6. unordered_map<K, vector<V>>：同 key 值保留顺序 =====\n";
    {
        std::unordered_map<std::string, std::vector<int>> grouped;
        grouped["a"].push_back(1);
        grouped["a"].push_back(2);
        grouped["b"].push_back(3);
        grouped["a"].push_back(4);

        std::cout << "  grouped[a]:";
        const std::vector<int>& a_values = grouped["a"];
        for (std::size_t i = 0; i < a_values.size(); ++i) {
            std::cout << ' ' << a_values[i];
        }
        std::cout << '\n';
    }

    return 0;
}
