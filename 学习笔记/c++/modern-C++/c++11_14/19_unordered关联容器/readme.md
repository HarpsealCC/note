# 19 unordered 关联容器（无序关联容器）

> TODO(impl): 理解 `std::unordered_map`/`unordered_multimap` 的底层实现（libstdc++ `_Hashtable` 的 bucket 数组、节点单链表、hash/取模、rehash/load_factor 扩容、等价键相邻如何维护）

> C++11 新增的哈希表容器家族：`unordered_map`、`unordered_multimap`、`unordered_set`、`unordered_multiset`（头文件 `<unordered_map>`、`<unordered_set>`）。
> 特点是**平均 O(1) 查找**、元素**无序**；与 `map`/`set` 的红黑树（有序、O(log n)）形成对比。

## 1. 容器家族与基本接口

| 容器 | key 是否唯一 | 元素内容 | 查找平均复杂度 |
| --- | --- | --- | --- |
| `unordered_map` | 唯一 | `pair<const Key, T>` | O(1) |
| `unordered_multimap` | 可重复 | `pair<const Key, T>` | O(1) |
| `unordered_set` | 唯一 | `Key` | O(1) |
| `unordered_multiset` | 可重复 | `Key` | O(1) |

`unordered_map` 的模板参数：

```cpp
template <
    class Key,
    class T,
    class Hash = std::hash<Key>,          // hash 仿函数
    class KeyEqual = std::equal_to<Key>,  // 相等判断（默认用 operator==）
    class Allocator = std::allocator<std::pair<const Key, T>>
>
class unordered_map;
```

和 `std::map<Key, T, Compare, Allocator>` 相比，多了一个 `Hash` 参数，`Compare` 换成了 `KeyEqual`。

常用接口：

```cpp
std::unordered_map<std::string, int> m{{"alice", 90}, {"bob", 85}};

auto res = m.emplace("carol", 77);            // std::pair<iterator, bool>（C++11）
bool inserted = res.second;                   // true 表示插入成功；res.first 指向元素
m.insert({"dave", 88});                       // 键不存在才插入
m["eve"] = 70;                                // 不存在则插入，存在则覆盖
int& v = m.at("bob");                         // 不存在抛 std::out_of_range
auto f = m.find("carol");                     // 不存在返回 end()
std::size_t n = m.count("alice");             // 存在返回 1，不存在 0（唯一键容器）
m.erase("dave");                              // 返回删除的元素个数
```

注意：

- `operator[]` **查找失败会插入默认构造的 value**；只查不改时用 `find` 或 `at`
- `unordered_map` 的 `insert`/`emplace` 返回 `std::pair<iterator, bool>`，键已存在时**不覆盖**
- `unordered_multimap` 的 `insert`/`emplace` 返回 `iterator`（允许重复键，没有 `bool`）
- `try_emplace` / `insert_or_assign` 是 C++17 新增；`contains` 是 C++20 新增

## 2. 哈希表核心概念

### 2.1 bucket / hash / KeyEqual

- `Hash(key)` 把 key 映射为 `std::size_t` 的哈希值
- 容器把哈希值映射到某个 **bucket**（桶）中，同一个 bucket 里的元素通过链表/节点结构组织
- `KeyEqual(a, b)` 判断两个 key 是否等价，默认 `std::equal_to<Key>` 使用 `operator==`
- 两个 key 相等（`KeyEqual` 返回 true）时，**必须有相同的 hash 值**；反过来 hash 相同不一定相等（哈希冲突）
- 查找过程：先定位 bucket，再在 bucket 内按 `KeyEqual` 比较
- 平均 O(1)；如果哈希函数很差导致大量冲突，最坏可退化到 O(n)

### 2.2 load_factor / rehash / reserve

```cpp
std::unordered_map<int, int> m;
std::cout << m.bucket_count() << '\n';      // 当前 bucket 数
std::cout << m.load_factor() << '\n';       // size() / bucket_count()
std::cout << m.max_load_factor() << '\n';   // 默认 1.0

m.reserve(1000);   // 预留足够桶，避免插入过程中多次 rehash
m.rehash(2000);    // 设置 bucket 数量下限（具体桶数由实现决定，通常取质数）
```

- `load_factor() == size() / bucket_count()`
- 插入后如果 `load_factor()` 超过 `max_load_factor()`，容器会自动 **rehash**（重建 bucket 数组并重新分布元素）
- `reserve(n)`：预留容量，使插入 `n` 个元素时尽量不 rehash（等价于以 `n / max_load_factor()` 为目标调用 `rehash`）
- `bucket_count()`、`bucket_size(n)`、`bucket(key)` 用于观察桶分布（调试/学习用，生产中不要依赖具体桶号）
- 可以调整 `max_load_factor`：调大减少 rehash/内存，但冲突变多查找变慢；调小查找快但桶更多更占内存

### 2.3 迭代器与 rehash 失效

- `rehash` 会**使所有迭代器失效**、改变元素遍历顺序，但指向元素的引用/指针仍然有效
- `insert` / `emplace` 如果触发 rehash，同样使所有迭代器失效；不触发 rehash 时不影响已有迭代器
- `erase(iterator)` 只让被删除元素的迭代器失效；`erase(key)` 只让被删除元素的迭代器失效
- 遍历容器时不要插入新元素（可能 rehash）；删除时使用 `erase` 返回的下一个迭代器（C++11 起支持）

## 3. 唯一键 vs 重复键

### 3.1 唯一键容器：unordered_map / unordered_set

```cpp
std::unordered_map<std::string, int> m;
m.emplace("a", 1);
m.emplace("a", 2);  // 插入失败，已有 "a" -> 1

m["a"] = 3;         // operator[] 覆盖已有值 -> 3
```

- `emplace`/`insert` 不覆盖已有值，返回 `pair<iterator, bool>`；`bool == false` 时 `iterator` 指向已存在的元素
- `find(key)` 返回 `iterator` 或 `end()`
- `count(key)` 返回 0 或 1（键唯一）
- `equal_range(key)` 返回 `pair<iterator, iterator>`，范围长度最多为 1；对唯一键容器通常直接用 `find` 更直观

### 3.2 重复键容器：unordered_multimap / unordered_multiset

```cpp
std::unordered_multimap<std::string, int> mm;
mm.emplace("a", 1);
mm.emplace("a", 2);
mm.emplace("b", 3);
mm.emplace("a", 4);

std::cout << mm.count("a") << '\n';    // 3

auto range = mm.equal_range("a");      // pair<iterator, iterator>
for (auto it = range.first; it != range.second; ++it) {
    std::cout << it->second << '\n';   // 遍历全部 3 个 "a"
}
```

关键结论：

- **相同 key 的元素在容器迭代顺序中是相邻的**，它们位于同一个 bucket，形成一个连续的 `[first, last)` 区间，这是 `equal_range` 能工作的前提
- 不同 key 可能因哈希冲突落在同一个 bucket，但**不会和等价键组交错**：标准要求等价键在迭代顺序中相邻，插入/rehash 时会把新的等价键放到已有同 key 组旁边，而不是插到其他 key 之间（例如强制 `"a"` 和 `"aa"` 同 bucket，遍历结果是 `aa,aa,a,a,a`，不会出现 `a,aa,a,aa,a`；不同 key 组之间的先后顺序任意）
- 但等价键的**内部先后顺序没有保证**：不保证插入顺序，也不保证按 value 排序；GCC 实测可能输出 `(a,4) (a,2) (a,1)`
- 整个容器的遍历顺序同样无保证；rehash 后可能变化
- `find("a")` 只返回**其中一个**元素，不能拿到全部
- `count("a")` 只能得到个数，不能遍历
- 需要遍历全部等价键元素时用 `equal_range`；注意 **unordered 容器没有 `lower_bound`/`upper_bound`**，这是有序容器的接口

因此：

- 对 `unordered_map`/`unordered_set`（唯一键）：`equal_range` 最多一个元素，日常用 `find`/`count` 即可
- 对 `unordered_multimap`/`unordered_multiset`：需要全部匹配时用 `equal_range`


## 4. 自定义 Hash 与 KeyEqual

自定义类型做 key 时，需要提供：

1. `operator==`（默认 `KeyEqual` 会用），或自定义 `KeyEqual` 仿函数
2. 哈希方式：可以特化 `std::hash<Key>`，或实例化容器时传入自定义 `Hash` 仿函数

```cpp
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

std::unordered_map<Point, std::string, PointHash> pmap;
pmap.emplace(Point{1, 2}, "one");
```

注意：

- `Hash` 和 `KeyEqual` 必须一致：`KeyEqual(a, b) == true` 时必须保证 `Hash(a) == Hash(b)`
- 用自定义 `Hash` 时，模板的 `Hash` 实参直接替换默认的 `std::hash<Point>`，不需要特化 `std::hash`
- 如果不想写 `operator==`，可以再传一个自定义 `KeyEqual`
- `hash` 函数尽量均匀、计算快，并尽量声明 `noexcept`（容器可能移动哈希对象；具体是否要求 noexcept 视标准/实现，写好习惯有帮助）
- **不要把可修改的字段作为 key**：`unordered_map` 的元素类型是 `pair<const Key, T>`，key 自身是 const；`unordered_set` 的元素整体是 const，修改 key 会破坏哈希不变量

## 5. unordered 容器 vs map / set

| 特性 | `unordered_map` | `map` |
| --- | --- | --- |
| 底层结构 | 哈希表（bucket + 节点） | 红黑树 |
| 查找复杂度 | 平均 O(1)，最坏 O(n) | O(log n) |
| 是否有序 | 否，遍历顺序不可依赖 | 是，按 key 有序 |
| 范围查询 (`lower_bound`/`upper_bound`) | 没有 | 有 |
| rehash 影响 | rehash 会让迭代器失效 | 插入不会让迭代器失效 |
| 适用场景 | 高频精确查找、计数、缓存 | 需要有序遍历/范围查询/稳定顺序 |

其他建议：

- 批量插入前可以 `reserve`，减少反复 rehash
- 不可信输入做 key 时注意哈希冲突攻击（需要时使用带随机种子的 Hash）
- 元素很多且追求极致性能时可考虑第三方 flat hash map；标准库 `unordered_map` 是节点式 + bucket 数组，内存开销相对较大
- 内存开销：每个元素一个节点 + bucket 数组；空 `unordered_map` 也可能有一定初始桶开销

## 6. 常见坑

1. **用 `operator[]` 只读查找**：key 不存在时会插入默认值，改变容器大小；只读用 `find`/`at`
2. **依赖遍历顺序**：`unordered_*` 的遍历顺序不保证，不要和插入顺序/字典序绑定
3. **`unordered_multimap::find` 拿不全重复键**：需要全部元素用 `equal_range`
4. **把 `equal_range` 当成有序范围**：它只保证包含所有等价键元素，不保证排序；`unordered_*` 也没有 `lower_bound`/`upper_bound`
5. **自定义 Hash 和 `operator==` 不一致**：相等 key 必须哈希相同，否则同一个逻辑 key 会存多份/查不到
6. **修改容器中的 key**：`unordered_map` 的 key 是 const，`unordered_set` 元素是 const，不能通过迭代器改 key；需要改 key 只能 erase 后重新 insert
7. **rehash 后继续用旧迭代器**：`rehash`/触发扩容的插入会让迭代器失效，指针/引用一般仍有效
8. **以为 `count` 返回 bool**：`count` 返回 `size_type`；在 `unordered_map` 里是 0/1，在 `unordered_multimap` 里可能是任意多个

## 7. 编译运行

```bash
g++ -std=c++11 -Wall -Wextra -g example.cpp -o example && ./example
```

## 8. 自测

1. `unordered_map` 和 `map` 的底层结构、查找复杂度、有序性分别是什么？
2. 为什么 `unordered_multimap` 中相同 key 的元素可以放在一个 `[first, last)` 范围里？为什么又不能依赖它们的顺序？
3. `unordered_map` 的 `insert`/`emplace` 和 `operator[]` 在“键已存在”时的行为有什么区别？
4. `unordered_multimap` 里要遍历某个 key 的所有元素，`find` 为什么不够？应该用什么？
5. `reserve(n)` 和 `rehash(n)` 有什么区别？rehash 会影响哪些东西？
6. 自定义结构体做 `unordered_map` 的 key 需要提供什么？Hash 和 KeyEqual 有什么一致性要求？
7. 如果要求同一个 key 下的多个值保持插入顺序，有哪些实现方式？
