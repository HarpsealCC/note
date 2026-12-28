# 10 临界区长度 / 锁粒度 / 超订线程

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 前置：`../../modern-C++/c++11_14/13_std_mutex/`、`../03_内存模型深入/`。

## 1. 实验维度

| 维度 | 取值 |
| --- | --- |
| 临界区长度 | 极短（几次加法/赋值，~ns） / 短（几十 ns，小数组写） / 中（~μs，memset/循环） / 长（含 sleep/IO/大计算） |
| 锁类型 | `std::mutex` / 自旋锁（TTAS）/ `spinlock + yield` / `shared_timed_mutex` / 无锁/分段锁 |
| 线程数 | 1 / 2 / 4（=核数） / 8 / 16（超订） |
| 工作负载 | 纯临界区争用（所有线程抢一把锁）vs 无争用（各自独立锁）vs 读多写少 |
| 指标 | 总吞吐 ops/s、ns/op、p50/p99 延迟、CPU 利用率、perf context-switches / futex 数 |

## 2. 关键结论（预期）

1. **无争用**时 `std::mutex` 很快（用户态快速路径，不进入内核）；慢的是**争用**时的 futex 阻塞/唤醒与调度。
2. **临界区极短且线程数 ≤ 核数**：自旋锁可能优于 mutex（避免内核唤醒延迟）；但持锁线程被抢占时其他线程空转，尾部延迟差。
3. **临界区长 / 可能阻塞 / 有 IO**：一律用 mutex（睡眠等待），不要自旋。
4. **超订线程（线程数 > 核数）**：
   - 自旋锁灾难：自旋线程占着 CPU，持锁线程排不上 → 饥饿/雪崩（convoy）。
   - mutex 也变差：上下文切换、cache 抖动；但至少不会烧光 CPU 自旋。
   - 结论：锁竞争时代码里线程数应 ≤ 核数；超订与忙等组合是性能陷阱。
5. **锁粒度**：
   - 粗锁：简单，但串行化全部操作，扩展性差。
   - 细锁：并发好，但多次加解锁、锁顺序死锁、更多 cache line 争用。
   - **分段/条带化（striped / sharded）**：按 key hash 到 N 把独立锁/计数器，兼顾简单与扩展性（`N` 通常为核数倍数，锁本身也要防伪共享）。
   - **每线程本地累积**后周期合并（per-thread counter），减少共享写。
   - 读多写少：读写锁 vs 分段锁 vs 无锁快照，读锁本身也有读者计数争用（见 [`../08_配置热更新/`](../08_配置热更新/readme.md)）。
6. **临界区内禁止**：IO、日志（同步写）、sleep、动态内存分配（可能拿分配器内部锁 / 触发 mmap 缺页）、未知回调、长时间计算。临界区只包含必须原子完成的最小操作；有“准备/收尾”工作移到锁外。
7. **自适应自旋**：`std::mutex` 实现（glibc）在阻塞前有短暂自适应自旋；手动自旋锁可加退避（TTAS + `pause` + yield）。不要无脑自己写 spinlock。

## 3. 典型代码草图

```cpp
// 分段计数器：减少单热点
struct StripedCounter {
    static constexpr size_t kStripes = 16;
    struct alignas(64) Slot { std::atomic<long> v{0}; };
    Slot slots_[kStripes];
    void add(long n, size_t hash) {
        slots_[hash & (kStripes - 1)].v.fetch_add(n, std::memory_order_relaxed);
    }
    long sum() const { long s = 0; for (auto& sl : slots_) s += sl.v.load(); return s; }
};
```

- 即使每线程写自己的槽位，`alignas(64)` 也必须加（若不按 hash 均匀分布会伪共享）。
- 无争用/单热点对比：所有线程对同一个 `std::atomic<long> fetch_add` vs 分段 atomic vs mutex 保护普通变量。

```cpp
// 自旋锁（带 TTAS 与退让）
class SpinLock {
    std::atomic<bool> locked_{false};
public:
    void lock() {
        while (true) {
            if (!locked_.load(std::memory_order_relaxed)) {
                if (!locked_.exchange(true, std::memory_order_acquire)) return;
            }
            // 可选 _mm_pause() / std::this_thread::yield() / 指数退避
        }
    }
    void unlock() { locked_.store(false, std::memory_order_release); }
};
```

## 4. 实验设计（待补 benchmark）

- **矩阵扫描**：临界区长度 × 锁类型 × 线程数（含超订），每格输出吞吐与 p99。
- 临界区用受控工作量（`for` 循环累加/写局部数组/memset/`sleep_for` 模拟）。
- 纯争用场景所有线程抢同一把锁；扩展性场景分段锁/每线程计数器。
- 记录环境：核数、是否超线程、CPU 频率；线程亲和绑定对比不绑定。
- 性能计数器：`perf stat -e context-switches,cpu-migrations,cycles,instructions,cache-misses`；`strace -c` 看 futex 调用数（大量 futex = 频繁阻塞唤醒）。

## 5. 常见坑

1. 只测“无争用”就下结论锁很快/很慢；争用才是分水岭。
2. 自旋锁用在临界区里 `sleep`/IO 或线程数超订。
3. 临界区里 `malloc`/日志/`std::cout`（都可能阻塞或加锁）。
4. 细锁引入不一致：需要同时更新两个受不同锁保护的对象而没有统一顺序 → 死锁或读到中间状态。
5. 用 `volatile` 实现自旋标志（无同步语义）；或自旋 load 没用 atomic acquire。
6. 分段数太少（仍争用）或太多（内存与 cache 压力、锁本身伪共享）。
7. 只报告平均 ns/op 不看尾延迟与 CPU 占用（自旋的低延迟是用 100% CPU 换的）。

## 6. 自测

1. `std::mutex` 无争用时的快速路径为什么快？争用时发生了什么（futex）？
2. 为什么自旋锁在临界区很长或线程超订时很危险？
3. 分段锁/条带化计数器怎么设计？分段数如何选择？
4. 临界区里不能做哪些事？为什么动态内存分配也不行？
5. 读写锁在读多写少时一定优于 mutex 吗？什么时候不一定？
6. 如何用 perf/strace 判断程序锁竞争严重（指标有哪些）？
7. TTAS 自旋锁相比简单 test-and-set 减少了什么浪费？
