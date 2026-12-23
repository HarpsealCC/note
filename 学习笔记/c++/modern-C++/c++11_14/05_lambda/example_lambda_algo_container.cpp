// lambda 与算法、容器的配合使用（C++14）
#include <algorithm>
#include <functional>
#include <iostream>
#include <numeric>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

int main() {
    std::cout << "===== 1. lambda 与算法 =====\n";
    std::vector<int> v = {5, 1, 4, 2, 3, 6};

    // std::sort：lambda 作为比较器（降序）
    std::sort(v.begin(), v.end(), [](int a, int b) { return a > b; });
    std::cout << "  sort desc:";
    for (int n : v) std::cout << ' ' << n;
    std::cout << '\n';

    // std::find_if：捕获外部状态的谓词
    int threshold = 3;
    auto it = std::find_if(v.begin(), v.end(),
                           [threshold](int n) { return n < threshold; });
    std::cout << "  find_if (< " << threshold << ") = "
              << (it != v.end() ? *it : -1) << '\n';

    // std::count_if
    int even_count = std::count_if(v.begin(), v.end(),
                                   [](int n) { return n % 2 == 0; });
    std::cout << "  count_if even = " << even_count << '\n';

    // std::transform：按捕获的系数变换
    int factor = 10;
    std::vector<int> scaled(v.size());
    std::transform(v.begin(), v.end(), scaled.begin(),
                   [factor](int n) { return n * factor; });
    std::cout << "  transform *" << factor << ":";
    for (int n : scaled) std::cout << ' ' << n;
    std::cout << '\n';

    // std::accumulate：lambda 作为二元操作
    int total = std::accumulate(v.begin(), v.end(), 0,
                                [factor](int acc, int n) { return acc + n * factor; });
    std::cout << "  accumulate sum*" << factor << " = " << total << '\n';

    // std::remove_if + erase：原地删除偶数
    std::vector<int> filtered = v;
    filtered.erase(std::remove_if(filtered.begin(), filtered.end(),
                                  [](int n) { return n % 2 == 0; }),
                   filtered.end());
    std::cout << "  remove_if even:";
    for (int n : filtered) std::cout << ' ' << n;
    std::cout << '\n';

    std::cout << "\n===== 2. lambda 与容器 =====\n";
    // std::set 自定义比较器：lambda 类型用 decltype 推出，实例在构造时传入
    // （C++14 下 lambda 闭包没有默认构造函数，不能只写类型不传对象）
    auto desc_cmp = [](int a, int b) { return a > b; };
    std::set<int, decltype(desc_cmp)> desc_set(desc_cmp);
    for (int n : {3, 1, 4, 1, 5}) desc_set.insert(n);
    std::cout << "  set desc:";
    for (int n : desc_set) std::cout << ' ' << n;
    std::cout << '\n';

    // std::priority_queue 自定义比较器：greater 语义得到小顶堆
    auto greater_cmp = [](int a, int b) { return a > b; };
    std::priority_queue<int, std::vector<int>, decltype(greater_cmp)> min_pq(greater_cmp);
    for (int n : {3, 1, 4, 1, 5}) min_pq.push(n);
    std::cout << "  priority_queue top = " << min_pq.top() << " (min-heap)\n";

    // std::unordered_map 自定义 hash
    auto str_hash = [](const std::string& s) { return std::hash<std::string>{}(s); };
    std::unordered_map<std::string, int, decltype(str_hash)> counts(0, str_hash);
    counts["apple"] = 1;
    counts["pear"] = 2;
    std::cout << "  umap apple=" << counts["apple"]
              << ", pear=" << counts["pear"] << '\n';

    std::cout << "\n===== 3. std::function 存不同 lambda =====\n";
    int mul = 2;
    std::vector<std::function<int(int)>> ops;
    ops.push_back([](int n) { return n + 1; });
    ops.push_back([mul](int n) { return n * mul; });
    ops.push_back([=](int n) { return n - mul; });
    std::cout << "  ops(5):";
    for (const auto& op : ops) std::cout << ' ' << op(5);
    std::cout << '\n';

    return 0;
}
