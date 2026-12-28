# 05 伪共享（false sharing）

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 前置：`../../内存/` 的 cache line 与对象布局；`../03_内存模型深入/`。

## 1. 现象与原理

- CPU cache 以 **cache line** 为最小传输/一致性单位，x86-64 通常 64 字节（可用 `std::hardware_destructive_interference_size`，C++17；C++11/14 直接写 64）。
- **伪共享**：多个线程分别写**不同变量**，但这些变量落在**同一 cache line**。
  - 每个核要写自己那一部分，必须先以独占（Modified）状态拿到整条 cache line。
  - cache line 在核间来回迁移（MESI/MOESI 状态翻转、总线/互联流量），写入并不慢，慢的是所有权转移。
- **真共享**：多线程读写同一变量，是逻辑上的共享，用原子/锁处理；伪共享是**逻辑无关、物理相邻**导致的意外争用。
- 对比：只读共享不会伪共享（多核可同时持有 Shared 状态）；写写、读写混合才出问题。atomic 的 RMW（如 `fetch_add`）尤其敏感，因为每次都要求独占。

## 2. 复现代码草图

```cpp
// 坏：两个计数器相邻，落在同一 cache line
struct Bad {
    std::atomic<long> a{0};
    std::atomic<long> b{0};
};

// 好：每个计数独占一条（甚至多条）cache line
struct alignas(64) PaddedCounter {
    std::atomic<long> v{0};
};
struct Good {
    PaddedCounter a, b;
};
```

- 两个线程各自循环 `a.fetch_add(1, relaxed)` / `b.fetch_add(1, relaxed)`，线程数 2，循环相同次数。
- 注意：单独定义的两个全局变量，编译器/链接器也可能把它们排到相邻地址；结构体/数组元素同样如此（`std::array<std::atomic<long>, N>` 每个元素 8 字节，全部共享几条 cache line）。
- 对齐写法：
  - 成员前 `alignas(64)` 或 `alignas(std::hardware_destructive_interference_size)`；
  - 每线程数据结构用 `struct alignas(64)`；
  - 若担心硬件预取抓取相邻行，可按 128 字节对齐（实践中 64 通常有效）；
  - 把只读字段与频繁写字段分开放（如队列 head/tail 各占一条 cache line，见 [`../06_SPSC环形队列/`](../06_SPSC环形队列/readme.md)）。
- 结果数组本身也要防伪共享：每线程结果用 `alignas(64)` 的槽位分开，否则测量结果会被自己的写入污染。

## 3. 观察工具

- `perf stat`：看 `cache-misses`、`LLC-load-misses`、`cycles`、`IPC` 变化。
- `perf c2c`（需要 debuginfo/root 能力）：直接报告 cache line 争用（HITM）；`perf mem` 类似。
- 现象幅度：同一台机器上相邻 vs 对齐常见差 5~20 倍，取决于核拓扑（同核 SMT 邻居、同 socket、跨 NUMA）。

## 4. 实验设计（待补 benchmark）

| 变量 | 取值 |
| --- | --- |
| 布局 | 相邻（同 cache line）vs `alignas(64)` vs 线程私有后汇总 |
| 操作 | `fetch_add(relaxed)` vs 普通非原子写（不同变量仍是 data race，不能用）；只读 vs 只写 vs 读写 |
| 线程数 | 1 / 2 / 4 / 核数 / 超订 |
| 指标 | ops/s、ns/op、p50/p99 延迟、perf cache-misses / HITM |
| 控制 | 预热、线程 barrier 起跑、结果消耗防优化、CPU 绑定（可选） |

结论预期：伪共享时吞吐随核数增加几乎不涨甚至下降；对齐后近似线性扩展（到内存带宽/互联上限）。

## 5. 规避手段

1. 填充/对齐（`alignas(64)`），每个线程写自己的 cache line。
2. **每线程本地累积**，定期合并（如每线程私有计数器，最后汇总；或 `thread_local` 缓冲后批量 `fetch_add`），见 [`../15_批量合并与batched_notify/`](../15_批量合并与batched_notify/readme.md)。
3. 数据结构设计：把读多写少、写饥饿的字段分开；把头/尾指针分属不同 cache line。
4. 减少共享：sharded/striped 锁和计数（按 key hash 分段）。
5. 注意别过度填充：cache 容量有限，padding 过大浪费内存与 cache 空间。

## 6. 常见坑

- 只测单线程看不出伪共享。
- 用普通非原子变量“因为不同变量”而并行写 → 仍是 data race（UB），应改用 atomic 或每线程独立对象。
- 结构体里相邻原子变量用 `std::atomic<long>` 连续排列，没有 padding。
- 编译器可能把线程私有变量放得相邻（数组/vector 元素），线程在循环里分别更新 `arr[tid]` 也伪共享。
- 对齐只加在变量上不够，还要确保结构体本身对齐（`alignas` 加在类型或成员上）。

## 7. 编译运行（`benchmark.cpp`）

```bash
g++ -std=c++14 -O2 -pthread -Wall -Wextra -g benchmark.cpp -o benchmark && ./benchmark
# 可选观察硬件计数器 / 伪共享指标
perf stat -e cache-misses,LLC-load-misses,cycles,instructions ./benchmark
perf c2c record ./benchmark && perf c2c report
```

`benchmark.cpp` 对比 4 种布局（1/2/4 线程，多次运行取最小 ns/op）：

| 场景 | 说明 |
| --- | --- |
| `atomic_adjacent` | N 个 `atomic<long>` 紧挨着，各自 `fetch_add(relaxed)` |
| `atomic_padded` | 每个 `atomic<long>` 用 `alignas(64)` 独占 cache line |
| `raw_adjacent` | 每线程写自己的独立 `volatile long`（无 data race），变量相邻 |
| `raw_padded` | `alignas(64)` 独立槽位 |

本机（4 逻辑核，g++ 11.4 `-O2`）实测参考：

```text
threads | atomic_adjacent  | atomic_padded    | raw_adjacent     | raw_padded
        | (ns/op)          | (ns/op)          | (ns/op)          | (ns/op)
1       | 3.92             | 3.85             | 0.19             | 0.14
2       | 6.87             | 1.96             | 0.08             | 0.07
4       | 10.63            | 1.80             | 0.12             | 0.10
```

- 单线程时两种布局接近；多线程时相邻 atomic 反而变慢（`fetch_add` 要求独占，cache line 在核间迁移），
  对齐后基本不变，证明伪共享。
- `raw` 场景本机差异不明显（无 lock 前缀、写入本身很便宜，受 CPU/虚拟机缓存一致性实现影响），
  可在物理机/不同核拓扑上复测；以 `perf c2c` 的 HITM 为准。
- 注意 benchmark 用原子 `ready/go` 起跑同步，计时不含线程创建；结果数组按 cache line 对齐。

## 8. 自测

1. 什么是伪共享？为什么只读共享不会伪共享？
2. 用 MESI 状态说明写两个相邻变量为什么变慢。
3. `std::array<std::atomic<long>, 4>` 四个线程各写一个元素，会不会伪共享？怎么改？
4. 为什么 benchmark 的结果数组也要按 cache line 对齐？
5. 列举三种规避伪共享的方法及各自代价。
6. `perf c2c` 看到 HITM 说明什么？
