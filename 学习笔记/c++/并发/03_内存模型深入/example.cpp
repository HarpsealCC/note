// ============================================================================
// 03_内存模型深入/example.cpp
//
// 编译运行：
//   g++ -std=c++14 -O2 -pthread -Wall -Wextra -g example.cpp -o example
//   ./example
//
// 覆盖内容：
//   1. message passing：relaxed/relaxed（不安全）vs release/acquire（安全）
//   2. fence 版本：release fence + relaxed store / relaxed load + acquire fence
//   3. store buffering (SB) litmus test：relaxed 可能观察到 r1==0 && r2==0，
//      seq_cst 不允许（x86 TSO 下 store-load 可重排，relaxed 能复现）
//   4. 自旋锁（atomic_flag acquire/release）与 mutex / atomic fetch_add 对比
//   5. 引用计数：relaxed 增加 + acq_rel 减少，最后一个引用释放对象
//
// 说明：
//   - message passing 在 x86(TSO) 上很难看到 relaxed 失败（store-store 不乱序），
//     在 ARM/Power 或模型检查工具下才容易暴露；这里重点看代码正确写法。
//   - SB 测试在 x86 上 relaxed 通常能复现 (0,0)，可用来直观理解 seq_cst 的意义。
//   - data race 的 TSan 演示见同目录 data_race_tsan.cpp；若 TSan 报
//     "unexpected memory mapping"（Linux 6.8 高 ASLR 熵），用 setarch $(uname -m) -R 运行。
// ============================================================================
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;

static constexpr int kMessageRounds = 200000;
static constexpr int kSbRounds = 200000;

// x86 pause 指令：自旋等待时降低功耗/流水线惩罚（非 x86 为空操作）
static inline void cpu_relax() {
#if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#endif
}

// 轻量自旋 barrier：用于可复用线程的轮次同步（比 pthread_barrier 快很多，减少测量噪声）
class SpinBarrier {
    const int n_;
    std::atomic<int> count_{0};
    std::atomic<int> generation_{0};

public:
    explicit SpinBarrier(int n) : n_(n) {}
    void wait() {
        int gen = generation_.load(std::memory_order_acquire);
        if (count_.fetch_add(1, std::memory_order_acq_rel) + 1 == n_) {
            count_.store(0, std::memory_order_relaxed);
            generation_.fetch_add(1, std::memory_order_release);
        } else {
            while (generation_.load(std::memory_order_acquire) == gen) cpu_relax();
        }
    }
};

// ----------------------------------------------------------------------------
// 1. message passing：data + ready 标志
// ----------------------------------------------------------------------------
struct MessagePassing {
    int data = 0;
    std::atomic<bool> ready{false};
};

// 两个可复用线程 + 两个 barrier（同步点），避免每轮创建线程的开销
template <std::memory_order StoreOrder, std::memory_order LoadOrder, bool UseFence>
static void run_message_passing(const char* name) {
    MessagePassing mp;
    SpinBarrier bar_start(3), bar_done(3);

    int observed = 0;
    const int kValue = 0x5A5A;

    std::thread writer([&] {
        for (int i = 0; i < kMessageRounds; ++i) {
            bar_start.wait();
            mp.data = kValue;
            if (UseFence)
                std::atomic_thread_fence(std::memory_order_release);
            mp.ready.store(true, StoreOrder);
            bar_done.wait();
        }
    });
    std::thread reader([&] {
        for (int i = 0; i < kMessageRounds; ++i) {
            bar_start.wait();
            while (!mp.ready.load(LoadOrder)) cpu_relax();
            if (UseFence)
                std::atomic_thread_fence(std::memory_order_acquire);
            observed = mp.data;
            bar_done.wait();
        }
    });

    int failures = 0;
    for (int i = 0; i < kMessageRounds; ++i) {
        // 此时两个 worker 都停在 bar_start，重置是安全的
        mp.data = 0;
        mp.ready.store(false, std::memory_order_relaxed);
        bar_start.wait();
        bar_done.wait();
        if (observed != kValue) ++failures;
    }
    writer.join();
    reader.join();
    std::printf("  %-38s rounds=%d  failures=%d\n", name, kMessageRounds, failures);
}

// ----------------------------------------------------------------------------
// 3. store buffering (SB) litmus test
//    线程1: x.store(1); r1 = y.load();
//    线程2: y.store(1); r2 = x.load();
//    relaxed 允许 (r1==0 && r2==0)；seq_cst 不允许
// ----------------------------------------------------------------------------
template <std::memory_order Order>
static void run_store_buffering(const char* name) {
    std::atomic<int> x{0}, y{0};
    // 结果按 cache line 对齐，避免主线程读取结果时的伪共享
    struct alignas(64) Result { int r = 0; };
    Result res1, res2;

    SpinBarrier bar_start(3), bar_done(3);

    std::thread t1([&] {
        for (int i = 0; i < kSbRounds; ++i) {
            bar_start.wait();
            x.store(1, Order);
            res1.r = y.load(Order);
            bar_done.wait();
        }
    });
    std::thread t2([&] {
        for (int i = 0; i < kSbRounds; ++i) {
            bar_start.wait();
            y.store(1, Order);
            res2.r = x.load(Order);
            bar_done.wait();
        }
    });

    int both_zero = 0;
    for (int i = 0; i < kSbRounds; ++i) {
        x.store(0, std::memory_order_relaxed);
        y.store(0, std::memory_order_relaxed);
        bar_start.wait();
        bar_done.wait();
        if (res1.r == 0 && res2.r == 0) ++both_zero;
    }
    t1.join();
    t2.join();
    std::printf("  %-38s rounds=%d  (r1==0 && r2==0)=%d\n", name, kSbRounds, both_zero);
}

// ----------------------------------------------------------------------------
// 4. 自旋锁
// ----------------------------------------------------------------------------
class SpinLock {
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;

public:
    void lock() noexcept {
        while (flag_.test_and_set(std::memory_order_acquire))  // 失败返回 true = 已被占用
            cpu_relax();
    }
    void unlock() noexcept { flag_.clear(std::memory_order_release); }
};

template <class F>
static double time_ms(F&& f) {
    auto t0 = Clock::now();
    f();
    auto t1 = Clock::now();
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}

static void run_lock_benchmark() {
    const int kThreads = 4;
    const int kIters = 300000;

    // 4.1 正确性：自旋锁保护计数器
    {
        long counter = 0;
        SpinLock sl;
        auto worker = [&] {
            for (int i = 0; i < kIters; ++i) {
                sl.lock();
                ++counter;
                sl.unlock();
            }
        };
        std::vector<std::thread> ts;
        for (int i = 0; i < kThreads; ++i) ts.emplace_back(worker);
        for (auto& t : ts) t.join();
        std::printf("  spinlock correctness: counter=%ld expected=%ld %s\n", counter,
                    long(kThreads) * kIters,
                    counter == long(kThreads) * kIters ? "OK" : "FAILED");
    }

    // 4.2 性能对比：mutex / spinlock / atomic fetch_add（所有线程争同一个位置）
    const double total_ops = double(kThreads) * kIters;

    auto bench_mutex = [&] {
        long counter = 0;
        std::mutex m;
        auto worker = [&] {
            for (int i = 0; i < kIters; ++i) {
                std::lock_guard<std::mutex> lk(m);
                ++counter;
            }
        };
        std::vector<std::thread> ts;
        for (int i = 0; i < kThreads; ++i) ts.emplace_back(worker);
        for (auto& t : ts) t.join();
    };
    double ms_mutex = time_ms(bench_mutex);

    auto bench_spin = [&] {
        long counter = 0;
        SpinLock sl;
        auto worker = [&] {
            for (int i = 0; i < kIters; ++i) {
                sl.lock();
                ++counter;
                sl.unlock();
            }
        };
        std::vector<std::thread> ts;
        for (int i = 0; i < kThreads; ++i) ts.emplace_back(worker);
        for (auto& t : ts) t.join();
    };
    double ms_spin = time_ms(bench_spin);

    auto bench_atomic = [&] {
        std::atomic<long> counter{0};
        auto worker = [&] {
            for (int i = 0; i < kIters; ++i)
                counter.fetch_add(1, std::memory_order_relaxed);
        };
        std::vector<std::thread> ts;
        for (int i = 0; i < kThreads; ++i) ts.emplace_back(worker);
        for (auto& t : ts) t.join();
    };
    double ms_atomic = time_ms(bench_atomic);

    std::printf("  [%d threads x %d ops, 争用同一变量] 总 ops=%.0f\n", kThreads, kIters,
                total_ops);
    std::printf("    mutex        : %8.2f ms  (%.1f ns/op)\n", ms_mutex,
                ms_mutex * 1e6 / total_ops);
    std::printf("    spinlock     : %8.2f ms  (%.1f ns/op)\n", ms_spin,
                ms_spin * 1e6 / total_ops);
    std::printf("    atomic add   : %8.2f ms  (%.1f ns/op)\n", ms_atomic,
                ms_atomic * 1e6 / total_ops);
}

// ----------------------------------------------------------------------------
// 5. 引用计数：relaxed 增加 + acq_rel 减少
// ----------------------------------------------------------------------------
struct RefCounted {
    int value;
    std::atomic<int> refs{1};  // 初始由创建者持有 1 个引用

    explicit RefCounted(int v) : value(v) {}

    void add_ref() { refs.fetch_add(1, std::memory_order_relaxed); }

    void release() {
        // 最后一个引用的线程以 acquire 看到其他线程对对象的所有修改，
        // 并以 release 保证本线程的修改也对其他线程可见
        if (refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            std::printf("  last release in thread, deleting RefCounted(value=%d)\n", value);
            delete this;
        }
    }
};

static void run_refcount_demo() {
    RefCounted* obj = new RefCounted(42);
    std::vector<std::thread> ts;
    for (int i = 0; i < 3; ++i) {
        obj->add_ref();  // 调用方保证对象存活时才能 relaxed 增加
        ts.emplace_back([obj, i] {
            // 使用对象（只读/或者写入各自数据后由 acq_rel 同步）
            volatile int v = obj->value;
            (void)v;
            (void)i;
            obj->release();
        });
    }
    for (auto& t : ts) t.join();
    obj->release();  // 主线程释放自己的引用
}

int main() {
    std::printf("=== 1. message passing ===\n");
    run_message_passing<std::memory_order_relaxed, std::memory_order_relaxed, false>(
        "relaxed store + relaxed load (unsafe)");
    run_message_passing<std::memory_order_release, std::memory_order_acquire, false>(
        "release store + acquire load (safe)");
    std::printf("  (x86 TSO 下 relaxed 也可能 0 失败；弱内存模型/模型检查才能暴露)\n");

    std::printf("\n=== 2. fence message passing ===\n");
    run_message_passing<std::memory_order_relaxed, std::memory_order_relaxed, true>(
        "release fence + relaxed store / relaxed load + acquire fence");

    std::printf("\n=== 3. store buffering (SB) litmus test ===\n");
    run_store_buffering<std::memory_order_relaxed>("relaxed (允许 0,0)");
    run_store_buffering<std::memory_order_seq_cst>("seq_cst (禁止 0,0)");

    std::printf("\n=== 4. spinlock / mutex / atomic ===\n");
    run_lock_benchmark();

    std::printf("\n=== 5. reference counting (relaxed inc / acq_rel dec) ===\n");
    run_refcount_demo();

    std::printf("\ndone.\n");
    return 0;
}
