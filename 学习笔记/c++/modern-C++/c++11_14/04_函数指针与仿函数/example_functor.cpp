// 04 仿函数（函数对象）作为算法/容器/智能指针模板参数的示例（C++11/14）
#include <algorithm>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <numeric>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

// ---------- 仿函数定义 ----------
struct Greater {
    bool operator()(int a, int b) const { return a > b; }
};

struct DoubleOp {
    int operator()(int v) const { return v * 2; }
};

// 带状态仿函数：判断是否大于阈值
struct GreaterThan {
    int threshold;
    explicit GreaterThan(int t) : threshold(t) {}
    bool operator()(int v) const { return v > threshold; }
};

// 带状态的 set 比较器：按与 pivot 的距离排序，距离相同按值排序（保证全序）
struct NearTo {
    int pivot;
    explicit NearTo(int p) : pivot(p) {}
    bool operator()(int a, int b) const {
        int da = (a >= pivot ? a - pivot : pivot - a);
        int db = (b >= pivot ? b - pivot : pivot - b);
        if (da != db) return da < db;
        return a < b;
    }
};

// map 比较器：先按长度，再按字典序，保证是 strict weak ordering
struct LengthLexi {
    bool operator()(const std::string& a, const std::string& b) const {
        if (a.size() != b.size()) return a.size() < b.size();
        return a < b;
    }
};

// 模板化 operator() 的仿函数（泛型仿函数）
struct Print {
    template <typename T>
    void operator()(const T& v) const {
        std::cout << v << ' ';
    }
};

// 带种子的自定义 hash
struct SeededStringHash {
    std::size_t seed;
    explicit SeededStringHash(std::size_t s = 0) : seed(s) {}
    std::size_t operator()(const std::string& s) const noexcept {
        return std::hash<std::string>{}(s) ^ seed;
    }
};

// 带状态的 deleter 仿函数
struct CountDeleter {
    int* count;
    void operator()(int* p) const {
        ++(*count);
        delete p;
    }
};

int main() {
    std::cout << "===== 1. 仿函数作为算法参数 =====\n";
    std::vector<int> v = {5, 1, 4, 2, 3};

    std::vector<int> desc = v;
    std::sort(desc.begin(), desc.end(), Greater{});
    std::cout << "  sort Greater:";
    for (int x : desc) std::cout << ' ' << x;
    std::cout << '\n';

    GreaterThan gt(2);
    auto it = std::find_if(v.begin(), v.end(), gt);
    std::cout << "  find_if (>2): " << (it != v.end() ? *it : -1) << '\n';
    std::cout << "  count_if (>2): " << std::count_if(v.begin(), v.end(), gt) << '\n';

    std::vector<int> doubled(v.size());
    std::transform(v.begin(), v.end(), doubled.begin(), DoubleOp{});
    std::cout << "  transform DoubleOp:";
    for (int x : doubled) std::cout << ' ' << x;
    std::cout << '\n';

    int sum = std::accumulate(v.begin(), v.end(), 0, std::plus<int>());
    std::cout << "  accumulate std::plus: " << sum << '\n';

    std::cout << "  for_each Print: ";
    std::for_each(v.begin(), v.end(), Print{});
    std::cout << '\n';

    std::cout << "\n===== 2. 仿函数作为容器模板参数 =====\n";
    std::set<int, Greater> s = {3, 1, 4, 1, 5};
    std::cout << "  set<int, Greater>:";
    for (int x : s) std::cout << ' ' << x;
    std::cout << "  (降序)\n";

    NearTo near{10};
    std::set<int, NearTo> near_set(near);  // 有状态比较器通过构造传入
    for (int x : {10, 9, 12, 7, 15}) near_set.insert(x);
    std::cout << "  set<int, NearTo(10)> (按距离):";
    for (int x : near_set) std::cout << ' ' << x;
    std::cout << '\n';

    std::map<std::string, int, LengthLexi> m;
    m["pear"] = 1;
    m["fig"] = 2;
    m["apple"] = 3;
    m["kiwi"] = 4;
    std::cout << "  map<LengthLexi>:";
    for (const auto& kv : m) std::cout << ' ' << kv.first;
    std::cout << '\n';

    // Compare(a, b) 为 true 表示 a 优先级低于 b；Greater 得到小顶堆
    std::priority_queue<int, std::vector<int>, Greater> pq;
    for (int x : {3, 1, 4, 1, 5}) pq.push(x);
    std::cout << "  priority_queue Greater top (min-heap) = " << pq.top() << '\n';

    std::unordered_map<std::string, int, SeededStringHash> umap(0, SeededStringHash(42));
    umap["a"] = 1;
    umap["b"] = 2;
    std::cout << "  unordered_map with seeded hash: a=" << umap["a"]
              << ", b=" << umap["b"] << '\n';

    std::cout << "\n===== 3. unique_ptr 的 deleter 仿函数（带状态）=====\n";
    int deleted_count = 0;
    {
        std::unique_ptr<int, CountDeleter> p(new int(7), CountDeleter{&deleted_count});
        std::cout << "  *p = " << *p << '\n';
    }
    std::cout << "  deleted_count = " << deleted_count << '\n';

    return 0;
}
