// ============================================================================
// 14_std_atomic/benchmark.cpp — 互斥锁 / 原子操作 / 内存序 性能对比基准
//
// 编译运行：
//   g++ -std=c++14 -O2 -pthread -Wall -Wextra -g benchmark.cpp -o benchmark
//   ./benchmark
//
// 测试分三组：
//   1. 单线程无竞争：mutex / 自旋锁 / atomic fetch_add / CAS 循环 / store / load
//      —— 测单核上各原语的指令级开销，op 定义见 main 内各段注释
//   2. 多线程竞争计数（T=2/4）：所有线程累加同一个共享计数
//      —— 测锁竞争、CAS 重试、原子 RMW 争抢同一 cache line 的吞吐差异
//   3. 多线程独立变量（T=4）：每线程操作自己的 alignas(64) atomic
//      —— 排除伪共享/跨核迁移，专注比较不同 memory_order 的吞吐代价
//
// 指标 ns/op = 总耗时 / 总操作数：
//   - 单线程：一次循环迭代的平均耗时
//   - 多线程：总操作数 = 每线程操作数 × 线程数，该值反映整体吞吐的均摊延迟
//   - 每项跑多轮取最小值，降低调度/CPU 频率抖动影响；微基准只看数量级与趋势
//
// 测量注意事项：
//   - 多线程用 ready/go 原子 barrier 让线程就绪后同时起跑，计时不含线程创建
//   - asm volatile 编译器屏障：防止编译器折叠本地自增循环、把原子 load 提出循环
//   - PaddedAtomic 用 alignas(64) 使每个原子独占一条 cache line，避免伪共享
//   - 自旋锁循环里在 x86 上使用 pause 指令降低忙等功耗
// ============================================================================
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;

class SpinLock {
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;

public:
    void lock() noexcept {
        while (flag_.test_and_set(std::memory_order_acquire)) {
#if defined(__x86_64__) || defined(__i386__)
            __builtin_ia32_pause();
#endif
        }
    }
    void unlock() noexcept { flag_.clear(std::memory_order_release); }
};

template <class F>
double bench_min_ns(F&& f, int trials = 5) {
    double best = 1e30;
    for (int t = 0; t < trials; ++t) {
        auto t0 = Clock::now();
        f();
        auto t1 = Clock::now();
        double ns = std::chrono::duration<double, std::nano>(t1 - t0).count();
        if (ns < best) best = ns;
    }
    return best;
}

// ===================== 第二组：多线程竞争计数（mutex vs atomic 等） =====================
// 所有线程对同一个共享计数做 per_thread 次累加，对比不同同步方式：
//   Mutex          : 每次 lock_guard 加锁 + ++plain + 解锁
//   AtomicRelaxed  : 每次 counter.fetch_add(1, relaxed)（硬件原子 RMW，无重试）
//   AtomicSeqCst   : 每次 counter.fetch_add(1, seq_cst)（x86 上与 relaxed 同指令）
//   CasRelaxed     : load 期望值 + compare_exchange_weak 循环直到成功（高竞争会重试）
//   CasSeqCst      : 同上，使用 seq_cst 内存序
//   SpinLock       : atomic_flag 自旋锁 + ++plain + 解锁（忙等，不让出 CPU）
//   LocalThenAdd   : 线程内 local++ 多次，最后 fetch_add 合并一次（最优实践）
enum class Mode {
    Mutex,
    AtomicRelaxed,
    AtomicSeqCst,
    CasRelaxed,
    CasSeqCst,
    SpinLock,
    LocalThenAdd
};

const char* mode_name(Mode m) {
    switch (m) {
        case Mode::Mutex: return "mutex+plain";
        case Mode::AtomicRelaxed: return "atomic fetch_add relaxed";
        case Mode::AtomicSeqCst: return "atomic fetch_add seq_cst";
        case Mode::CasRelaxed: return "CAS loop relaxed";
        case Mode::CasSeqCst: return "CAS loop seq_cst";
        case Mode::SpinLock: return "spinlock+plain";
        case Mode::LocalThenAdd: return "thread-local + fetch_add";
    }
    return "";
}

double run_mt(Mode mode, int threads, long per_thread) {
    double best = 1e30;
    const long total_ops = per_thread * threads;
    for (int trial = 0; trial < 5; ++trial) {
        std::mutex m;
        long plain = 0;
        std::atomic<long> counter{0};
        SpinLock spin;
        std::atomic<int> ready{0};
        std::atomic<bool> go{false};

        auto worker = [&]() {
            ready.fetch_add(1, std::memory_order_release);
            while (!go.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            switch (mode) {
                case Mode::Mutex:
                    for (long i = 0; i < per_thread; ++i) {
                        std::lock_guard<std::mutex> lk(m);
                        ++plain;
                    }
                    break;
                case Mode::AtomicRelaxed:
                    for (long i = 0; i < per_thread; ++i)
                        counter.fetch_add(1, std::memory_order_relaxed);
                    break;
                case Mode::AtomicSeqCst:
                    for (long i = 0; i < per_thread; ++i)
                        counter.fetch_add(1, std::memory_order_seq_cst);
                    break;
                case Mode::CasRelaxed:
                    for (long i = 0; i < per_thread; ++i) {
                        long expected = counter.load(std::memory_order_relaxed);
                        while (!counter.compare_exchange_weak(
                            expected, expected + 1, std::memory_order_relaxed))
                            ;
                    }
                    break;
                case Mode::CasSeqCst:
                    for (long i = 0; i < per_thread; ++i) {
                        long expected = counter.load(std::memory_order_seq_cst);
                        while (!counter.compare_exchange_weak(
                            expected, expected + 1, std::memory_order_seq_cst))
                            ;
                    }
                    break;
                case Mode::SpinLock:
                    for (long i = 0; i < per_thread; ++i) {
                        spin.lock();
                        ++plain;
                        spin.unlock();
                    }
                    break;
                case Mode::LocalThenAdd: {
                    long local = 0;
                    for (long i = 0; i < per_thread; ++i) {
                        ++local;
                        asm volatile("" : "+r"(local));  // 防止编译器把循环折叠成常量
                    }
                    counter.fetch_add(local, std::memory_order_relaxed);
                    break;
                }
            }
        };

        std::vector<std::thread> ts;
        ts.reserve(threads);
        for (int i = 0; i < threads; ++i) ts.emplace_back(worker);
        while (ready.load(std::memory_order_acquire) < threads) std::this_thread::yield();
        auto t0 = Clock::now();
        go.store(true, std::memory_order_release);
        for (auto& t : ts) t.join();
        auto t1 = Clock::now();
        double ns = std::chrono::duration<double, std::nano>(t1 - t0).count();
        if (ns < best) best = ns;
    }
    return best / total_ops;
}

// ===================== 第三组：多线程独立变量（无争抢，测内存序吞吐） =====================
// 每个线程只操作 vars[id].value（PaddedAtomic，独占 cache line）：
//   StoreRelaxed / StoreRelease / StoreSeqCst : 循环 store
//   LoadRelaxed / LoadAcquire / LoadSeqCst    : 循环 load 并累加（带编译器屏障防优化）
//   FetchRelaxed / FetchAcqRel / FetchSeqCst  : 循环 fetch_add(1)
// 目的：排除 cache line 跨核争抢/伪共享，观察不同 memory_order 在多核并行下的代价。
// 典型 x86 现象：store(seq_cst) 生成 xchg 比 mov 慢；load / fetch_add 各顺序接近。
struct alignas(64) PaddedAtomic {
    std::atomic<long> value{0};
};

enum class IndOp {
    StoreRelaxed,
    StoreRelease,
    StoreSeqCst,
    LoadRelaxed,
    LoadAcquire,
    LoadSeqCst,
    FetchRelaxed,
    FetchAcqRel,
    FetchSeqCst
};

const char* ind_name(IndOp op) {
    switch (op) {
        case IndOp::StoreRelaxed: return "store relaxed";
        case IndOp::StoreRelease: return "store release";
        case IndOp::StoreSeqCst: return "store seq_cst";
        case IndOp::LoadRelaxed: return "load relaxed";
        case IndOp::LoadAcquire: return "load acquire";
        case IndOp::LoadSeqCst: return "load seq_cst";
        case IndOp::FetchRelaxed: return "fetch_add relaxed";
        case IndOp::FetchAcqRel: return "fetch_add acq_rel";
        case IndOp::FetchSeqCst: return "fetch_add seq_cst";
    }
    return "";
}

double run_mt_independent(IndOp op, int threads, long per_thread) {
    double best = 1e30;
    const long total_ops = per_thread * threads;
    for (int trial = 0; trial < 5; ++trial) {
        PaddedAtomic vars[8];  // 每条缓存行一个变量，避免伪共享
        std::atomic<int> ready{0};
        std::atomic<bool> go{false};
        long results[8] = {0};

        auto worker = [&](int id) {
            auto& a = vars[id].value;
            ready.fetch_add(1, std::memory_order_release);
            while (!go.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            long sum = 0;
            switch (op) {
                case IndOp::StoreRelaxed:
                    for (long i = 0; i < per_thread; ++i)
                        a.store(i, std::memory_order_relaxed);
                    break;
                case IndOp::StoreRelease:
                    for (long i = 0; i < per_thread; ++i)
                        a.store(i, std::memory_order_release);
                    break;
                case IndOp::StoreSeqCst:
                    for (long i = 0; i < per_thread; ++i)
                        a.store(i, std::memory_order_seq_cst);
                    break;
                case IndOp::LoadRelaxed:
                    for (long i = 0; i < per_thread; ++i) {
                        sum += a.load(std::memory_order_relaxed);
                        asm volatile("" ::: "memory");  // 防止 load 被提出循环
                    }
                    break;
                case IndOp::LoadAcquire:
                    for (long i = 0; i < per_thread; ++i) {
                        sum += a.load(std::memory_order_acquire);
                        asm volatile("" ::: "memory");
                    }
                    break;
                case IndOp::LoadSeqCst:
                    for (long i = 0; i < per_thread; ++i) {
                        sum += a.load(std::memory_order_seq_cst);
                        asm volatile("" ::: "memory");
                    }
                    break;
                case IndOp::FetchRelaxed:
                    for (long i = 0; i < per_thread; ++i)
                        a.fetch_add(1, std::memory_order_relaxed);
                    break;
                case IndOp::FetchAcqRel:
                    for (long i = 0; i < per_thread; ++i)
                        a.fetch_add(1, std::memory_order_acq_rel);
                    break;
                case IndOp::FetchSeqCst:
                    for (long i = 0; i < per_thread; ++i)
                        a.fetch_add(1, std::memory_order_seq_cst);
                    break;
            }
            results[id] = sum;
        };

        std::vector<std::thread> ts;
        ts.reserve(threads);
        for (int i = 0; i < threads; ++i) ts.emplace_back(worker, i);
        while (ready.load(std::memory_order_acquire) < threads) std::this_thread::yield();
        auto t0 = Clock::now();
        go.store(true, std::memory_order_release);
        for (auto& t : ts) t.join();
        auto t1 = Clock::now();
        double ns = std::chrono::duration<double, std::nano>(t1 - t0).count();
        if (ns < best) best = ns;
        (void)results;
    }
    return best / total_ops;
}

int main() {
    printf("hardware_concurrency = %u\n", std::thread::hardware_concurrency());

    // 第一组：单线程无竞争（N = 2,000,000 次）
    // 每项 op 定义：
    //   mutex+plain / spinlock+plain : 一次 lock + ++plain + unlock
    //   fetch_add                     : 一次原子自增
    //   CAS loop                      : 一次成功自增（含失败重试）
    //   store / load                  : 一次原子写 / 读
    // 观察点：无竞争时 mutex 与 atomic 都是几纳秒级；store(seq_cst) 因 xchg 明显更贵。
    printf("\n=== Single-thread (uncontended), ns/op (min of 5) ===\n");
    {
        const long N = 2000000;
        std::mutex m;
        long plain = 0;
        std::atomic<long> a{0};
        SpinLock spin;

        double t = bench_min_ns([&] {
            for (long i = 0; i < N; ++i) {
                std::lock_guard<std::mutex> lk(m);
                ++plain;
            }
        });
        printf("  %-32s %7.2f\n", "mutex+plain", t / N);

        t = bench_min_ns([&] {
            for (long i = 0; i < N; ++i) {
                spin.lock();
                ++plain;
                spin.unlock();
            }
        });
        printf("  %-32s %7.2f\n", "spinlock+plain", t / N);

        t = bench_min_ns([&] {
            for (long i = 0; i < N; ++i) a.fetch_add(1, std::memory_order_relaxed);
        });
        printf("  %-32s %7.2f\n", "atomic fetch_add relaxed", t / N);

        t = bench_min_ns([&] {
            for (long i = 0; i < N; ++i) a.fetch_add(1, std::memory_order_seq_cst);
        });
        printf("  %-32s %7.2f\n", "atomic fetch_add seq_cst", t / N);

        t = bench_min_ns([&] {
            for (long i = 0; i < N; ++i) {
                long expected = a.load(std::memory_order_relaxed);
                while (!a.compare_exchange_weak(expected, expected + 1,
                                                std::memory_order_relaxed))
                    ;
            }
        });
        printf("  %-32s %7.2f\n", "CAS loop relaxed", t / N);

        t = bench_min_ns([&] {
            for (long i = 0; i < N; ++i) a.store(i, std::memory_order_relaxed);
        });
        printf("  %-32s %7.2f\n", "atomic store relaxed", t / N);

        t = bench_min_ns([&] {
            for (long i = 0; i < N; ++i) a.store(i, std::memory_order_release);
        });
        printf("  %-32s %7.2f\n", "atomic store release", t / N);

        t = bench_min_ns([&] {
            for (long i = 0; i < N; ++i) a.store(i, std::memory_order_seq_cst);
        });
        printf("  %-32s %7.2f\n", "atomic store seq_cst", t / N);

        long sink = 0;
        t = bench_min_ns([&] {
            long s = 0;
            for (long i = 0; i < N; ++i) {
                s += a.load(std::memory_order_relaxed);
                asm volatile("" ::: "memory");
            }
            sink += s;
        });
        printf("  %-32s %7.2f\n", "atomic load relaxed", t / N);

        t = bench_min_ns([&] {
            long s = 0;
            for (long i = 0; i < N; ++i) {
                s += a.load(std::memory_order_acquire);
                asm volatile("" ::: "memory");
            }
            sink += s;
        });
        printf("  %-32s %7.2f\n", "atomic load acquire", t / N);

        t = bench_min_ns([&] {
            long s = 0;
            for (long i = 0; i < N; ++i) {
                s += a.load(std::memory_order_seq_cst);
                asm volatile("" ::: "memory");
            }
            sink += s;
        });
        printf("  %-32s %7.2f\n", "atomic load seq_cst", t / N);
        (void)sink;
    }

    // 第二组：多线程竞争计数（T=2 / T=4，每线程 500,000 次）
    // 观察点：thread-local 合并最快；atomic RMW 次之；mutex/自旋锁/CAS 在竞争下更慢。
    for (int threads : {2, 4}) {
        printf("\n=== Multi-thread contended T=%d, 500000 ops/thread, ns/op (min of 5) ===\n",
               threads);
        for (Mode mode : {Mode::Mutex, Mode::SpinLock, Mode::AtomicRelaxed,
                          Mode::AtomicSeqCst, Mode::CasRelaxed, Mode::CasSeqCst,
                          Mode::LocalThenAdd}) {
            double ns = run_mt(mode, threads, 500000);
            printf("  %-32s %7.2f\n", mode_name(mode), ns);
        }
    }

    // 第三组：多线程独立变量（T=4，每线程 500,000 次，无共享/无伪共享）
    // 观察点：x86 上 store(seq_cst) 明显慢于 relaxed/release；load/fetch_add 各内存序接近；
    //         ARM 等弱内存模型上 acquire/release 的差异会更明显。
    printf("\n=== Multi-thread independent vars T=4, 500000 ops/thread, ns/op (min of 5) ===\n");
    for (IndOp op : {IndOp::StoreRelaxed, IndOp::StoreRelease, IndOp::StoreSeqCst,
                     IndOp::LoadRelaxed, IndOp::LoadAcquire, IndOp::LoadSeqCst,
                     IndOp::FetchRelaxed, IndOp::FetchAcqRel, IndOp::FetchSeqCst}) {
        double ns = run_mt_independent(op, 4, 500000);
        printf("  %-32s %7.2f\n", ind_name(op), ns);
    }

    return 0;
}
