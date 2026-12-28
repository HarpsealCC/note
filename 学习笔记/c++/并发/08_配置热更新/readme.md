# 08 读多写少共享配置热更新

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 前置：`../../modern-C++/c++11_14/13_std_mutex/`（读写锁）、`../../modern-C++/c++11_14/02_智能指针/`（shared_ptr）、`../03_内存模型深入/`。

## 1. 场景

- 路由表、行情订阅配置、限流参数等：**读极多、写极少**（比如每笔请求读一次，配置一天改几次）。
- 需求：
  1. 读路径不能有锁竞争/尽量无锁；
  2. 更新是**整体生效**（多字段一致性），不能让读者看到半新半旧的配置；
  3. 更新过程中旧配置仍被读者使用时不能析构（生命周期安全）。

## 2. 方案对比

### 2.1 `mutex` 保护 + 读时拷贝

```cpp
std::mutex m_;
Config cfg_;
Config get() { std::lock_guard<std::mutex> lk(m_); return cfg_; }  // 拷贝一份
void update(const Config& c) { std::lock_guard<std::mutex> lk(m_); cfg_ = c; }
```

- 简单正确；读侧每次都要加锁 + 拷贝整个配置，高并发读时锁争用明显。
- 适合配置很小、读取不频繁。

### 2.2 读写锁 `shared_timed_mutex`（C++14）/ `shared_mutex`（C++17）

```cpp
mutable std::shared_timed_mutex m_;
Config cfg_;
Config get() { std::shared_lock<std::shared_timed_mutex> lk(m_); return cfg_; }
void update(const Config& c) { std::unique_lock<std::shared_timed_mutex> lk(m_); cfg_ = c; }
```

- 多个读者可并发；但读锁也要原子修改读者计数，多核高频读时计数器 cache line 成为热点（可能比想象中慢），写者可能饥饿。
- 读侧若要拷贝配置对象，仍需拷贝成本；可读锁内返回 `shared_ptr` 快照。

### 2.3 `std::atomic<std::shared_ptr<T>>`（C++20）/ `std::atomic_load(&sp)`（C++11）

```cpp
std::shared_ptr<const Config> g_cfg = std::make_shared<const Config>(...);

// 读侧
auto sp = std::atomic_load(&g_cfg);   // 拿到不可变快照，引用计数保证存活
use(*sp);

// 写侧（发布新配置，整体切换）
auto next = std::make_shared<const Config>(new_cfg);
std::atomic_store(&g_cfg, next);      // 旧配置在所有读者释放快照后自动析构
```

- 读侧：一次原子读 + 引用计数增加，无互斥锁；无竞争读接近本地内存访问，但有 shared_ptr 拷贝/析构的原子引用计数开销（见 [`../09_shared_ptr引用计数竞争/`](../09_shared_ptr引用计数竞争/readme.md)）。
- 写侧：构造全新不可变对象，一次性切换指针；读者始终看到某个完整版本。
- 生命周期：读者把 `sp` 保存在局部变量期间旧配置不会被释放，是天然的 RCU 式延迟回收（靠引用计数）。
- 注意：C++11/14 的 `atomic_load/store(&shared_ptr)` 不是无锁实现（实现内部可能加锁）；C++20 的 `std::atomic<std::shared_ptr<T>>` 同样通常非无锁；高并发读的瓶颈会转移到控制块引用计数（热 cache line）。
- 读侧优化：不要把 `atomic_load` 放在每字节/每元素的热循环里；一次事件读一次并持有快照；或每线程缓存并配版本号/时间戳刷新（要权衡过期容忍度）。

### 2.4 双缓冲 / RCU / hazard pointer

- 双缓冲：读者读当前 buffer，写者写另一份后切换；需 epoch/引用计数保证旧 buffer 清空后再复用。
- RCU（读侧几乎零开销，写侧等待 grace period）；用户态库 liburcu；实现复杂度高。
- 低延迟、读侧极致性能且能控制读者临界区时使用；C++11/14 标准库不提供。

### 2.5 每线程缓存 + 版本号

- 全局 `std::atomic<uint64_t> version`；读线程本地保存 `(snapshot, local_version)`，每次先 `version.load(acquire)`（relaxed 也行，配合刷新），不相等才重新取新配置。
- 优点：热路径仅一次 atomic load；缺点：读者可能短暂看到旧版本，需要业务容忍；本地快照需自身持有 `shared_ptr` 或安全生命周期。
- 适合“配置更新需要尽快但允许短暂延迟”的场景。

## 3. 内存序与一致性

- 发布新配置必须是 **release**（或 seq_cst）写，读者 **acquire** 读，保证新对象构造完成（所有字段初始化）对读者可见。
- 一致性靠“换指针”而不是逐个字段修改：读者拿到的 `shared_ptr` 永远指向完整不可变对象。
- 旧对象的析构发生在最后一个 `shared_ptr` 释放的线程中；若析构很重，可能影响读者尾延迟，可考虑延后回收（放入回收队列由后台线程释放）。

## 4. 实验设计（待补 benchmark）

| 变量 | 取值 |
| --- | --- |
| 实现 | mutex / shared_timed_mutex / atomic_load(shared_ptr) / 每线程版本号 |
| 读写比 | 100:1、1000:1、10000:1；写线程 1 个 |
| 读线程数 | 1 / 2 / 4 / 8 / 超订 |
| 配置大小 | 小（几十字节）vs 中（几 KB，拷贝成本明显）vs 读写字段分离 |
| 读侧持有时间 | 只用一次 vs 持有一段时间（影响引用计数生命周期） |
| 指标 | 读吞吐（ops/s）、读延迟 p50/p99/p999、写更新延迟、更新期间读延迟抖动 |

## 5. 常见坑

1. 拿着配置对象的**裸指针/引用**跨过当前这次读取使用，旧对象可能已被替换并释放 → 悬空；应在使用期间持有 `shared_ptr`。
2. 用 `atomic_store` 前忘了配置对象需不可变（`const` 或明确不再修改）。
3. 读者更新后旧配置析构开销落在热线程上（尾延迟尖刺）。
4. 读写锁读多时计数器伪共享/争用反而慢；以为读写锁一定比 mutex 快。
5. 在 C++11 中直接对 `shared_ptr` 对象赋值（`g_cfg = next`）而不是 `std::atomic_store` → data race。
6. 逐字段更新共享配置，读者看到不一致状态。
7. 忘记 `atomic_load` 也需要 `#include <memory>` 且需按指针传。

## 6. 自测

1. 为什么热更新推荐“整体替换不可变对象指针”而不是加锁改字段？
2. `std::atomic_load/store(&shared_ptr)` 的读写两侧分别保证了什么？旧对象何时析构？
3. 读写锁在高并发读下为什么可能不如预期？瓶颈在哪？
4. 每线程版本号方案为什么热路径只需要一次原子 load？它牺牲了什么？
5. C++11 中对 `shared_ptr` 直接赋值为什么是 data race？正确写法是什么？
6. 读者只持有裸指针使用配置有什么生命周期风险？怎么避免？
