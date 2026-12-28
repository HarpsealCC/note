// ============================================================================
// 05_伪共享/benchmark.cpp — 伪共享（false sharing）对比基准
//
// 编译运行：
//   g++ -std=c++14 -O2 -pthread -Wall -Wextra -g benchmark.cpp -o benchmark
//   ./benchmark
//
// 对比场景（N = 线程数，4 核机器）：
//   1. atomic 相邻布局：N 个 atomic<long> 紧挨着（共享若干 cache line）
//   2. atomic 独立 cache line：每个计数用 alignas(64) 独占一条 cache line
//   3. 普通 volatile 相邻布局：每线程只写自己的不同变量（无 data race），
//      但变量相邻 -> 仍触发 cache line 迁移（更纯粹地展示伪共享）
//   4. 普通 volatile 独立 cache line：对照基线
//
// 说明：
//   - 线程用 ready/go 原子 barrier 同步起跑，计时不含线程创建。
//   - 每项重复多次取最小耗时，降低调度/频率抖动。
//   - 指标 ns/op = 总耗时 / (每线程迭代数 * 线程数)。
//   - 实际数值取决于 CPU 拓扑（同核 SMT/同 socket/跨 NUMA）、频率与后台负载；
//     用 perf stat / perf c2c 可进一步观察 cache-misses / HITM。
// ============================================================================
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;

static constexpr int kMaxThreads = 4;
static constexpr long kAtomicIters = 2000000;
static constexpr long kRawIters = 20000000;

static inline void cpu_relax() {
#if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#endif
}

// ---------- 布局定义 ----------
struct AtomicAdjacent {
    std::atomic<long> v[kMaxThreads];
    AtomicAdjacent() {
        for (int i = 0; i < kMaxThreads; ++i) v[i].store(0, std::memory_order_relaxed);
    }
};

struct alignas(64) PaddedAtomic {
    std::atomic<long> v{0};
};

struct PaddedAtomicArray {
    PaddedAtomic slots[kMaxThreads];
};

struct alignas(64) RawSlot {
    volatile long v = 0;
};

struct RawAdjacent {
    volatile long v[kMaxThreads] = {0, 0, 0, 0};
};

// 每线程结果槽位按 cache line 对齐，避免主线程写结果/线程回报时伪共享
struct alignas(64) ThreadSync {
    std::atomic<int> arrived{0};
    std::atomic<bool> go{false};
};

// 通用运行器：启动 threads 个线程，等全部就绪后同时起跑并计时
template <class Worker>
static double run_bench(int threads, ThreadSync& sync, Worker&& worker, long iters) {
    sync.arrived.store(0, std::memory_order_relaxed);
    sync.go.store(false, std::memory_order_relaxed);

    std::vector<std::thread> ts;
    ts.reserve(threads);
    for (int t = 0; t < threads; ++t) {
        ts.emplace_back([&, t] {
            sync.arrived.fetch_add(1, std::memory_order_release);
            while (!sync.go.load(std::memory_order_acquire)) cpu_relax();
            worker(t, iters);
        });
    }
    // 等所有线程就绪
    while (sync.arrived.load(std::memory_order_acquire) < threads) cpu_relax();

    auto t0 = Clock::now();
    sync.go.store(true, std::memory_order_release);
    for (auto& th : ts) th.join();
    auto t1 = Clock::now();

    double ns = std::chrono::duration<double, std::nano>(t1 - t0).count();
    return ns / (double(threads) * double(iters));  // ns/op
}

struct Results {
    double atomic_adj = 0;
    double atomic_pad = 0;
    double raw_adj = 0;
    double raw_pad = 0;
};

int main() {
    const int kTrials = 3;
    ThreadSync sync;

    // 预热一次（页表/缓存/频率）
    {
        PaddedAtomicArray warm;
        run_bench(
            2, sync,
            [&](int t, long n) {
                for (long i = 0; i < n / 10; ++i)
                    warm.slots[t].v.fetch_add(1, std::memory_order_relaxed);
            },
            kAtomicIters / 10);
    }

    std::printf("cpu_threads=%u  atomic_iters=%ld  raw_iters=%ld\n",
                std::thread::hardware_concurrency(), kAtomicIters, kRawIters);
    std::printf("%-6s | %-16s | %-16s | %-16s | %-16s\n", "threads",
                "atomic_adjacent", "atomic_padded", "raw_adjacent", "raw_padded");
    std::printf("       | %-16s | %-16s | %-16s | %-16s\n", "(ns/op)", "(ns/op)",
                "(ns/op)", "(ns/op)");

    for (int threads : {1, 2, 4}) {
        Results best;
        best.atomic_adj = best.atomic_pad = best.raw_adj = best.raw_pad = 1e30;

        for (int trial = 0; trial < kTrials; ++trial) {
            // 1. atomic 相邻
            {
                AtomicAdjacent a;
                double ns = run_bench(
                    threads, sync,
                    [&](int t, long n) {
                        for (long i = 0; i < n; ++i)
                            a.v[t].fetch_add(1, std::memory_order_relaxed);
                    },
                    kAtomicIters);
                if (ns < best.atomic_adj) best.atomic_adj = ns;
            }
            // 2. atomic 独立 cache line
            {
                PaddedAtomicArray p;
                double ns = run_bench(
                    threads, sync,
                    [&](int t, long n) {
                        for (long i = 0; i < n; ++i)
                            p.slots[t].v.fetch_add(1, std::memory_order_relaxed);
                    },
                    kAtomicIters);
                if (ns < best.atomic_pad) best.atomic_pad = ns;
            }
            // 3. 普通 volatile 相邻（每线程写自己的独立变量，没有 data race）
            {
                RawAdjacent r;
                double ns = run_bench(
                    threads, sync,
                    [&](int t, long n) {
                        long acc = t;
                        for (long i = 0; i < n; ++i) {
                            acc += 1;
                            r.v[t] = acc;
                        }
                    },
                    kRawIters);
                if (ns < best.raw_adj) best.raw_adj = ns;
            }
            // 4. 普通 volatile 独立 cache line
            {
                RawSlot slots[kMaxThreads];
                double ns = run_bench(
                    threads, sync,
                    [&](int t, long n) {
                        long acc = t;
                        for (long i = 0; i < n; ++i) {
                            acc += 1;
                            slots[t].v = acc;
                        }
                    },
                    kRawIters);
                if (ns < best.raw_pad) best.raw_pad = ns;
            }
        }

        std::printf("%-7d | %-16.2f | %-16.2f | %-16.2f | %-16.2f\n", threads,
                    best.atomic_adj, best.atomic_pad, best.raw_adj, best.raw_pad);
    }

    std::printf(
        "\n提示：相邻 vs 对齐差距越大，伪共享越明显；1 线程时无跨核迁移，两种布局接近。\n"
        "      可用 perf stat -e cache-misses,LLC-load-misses ./benchmark 观察差异。\n");
    return 0;
}
