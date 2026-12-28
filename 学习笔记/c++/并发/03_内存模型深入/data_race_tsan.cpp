// ============================================================================
// 03_内存模型深入/data_race_tsan.cpp
//
// 用 ThreadSanitizer 检测 data race 的对照 demo。
//
// 编译运行（racy 模式会产生 TSan 警告）：
//   g++ -std=c++14 -O1 -g -fsanitize=thread -pthread data_race_tsan.cpp -o tsan_demo
//   ./tsan_demo racy     # 两个线程无同步写同一普通变量 -> TSan 报 data race
//   ./tsan_demo mutex    # mutex 保护 -> TSan 无警告
//   ./tsan_demo atomic   # atomic fetch_add -> TSan 无警告
//
// 若运行时报 "FATAL: ThreadSanitizer: unexpected memory mapping"（Linux 6.8+ 高 ASLR 熵
// 与旧版 TSan 运行时冲突），用关闭 ASLR 的方式运行：
//   setarch $(uname -m) -R ./tsan_demo racy
//
// 注意：\`racy\` 分支的结果按 C++ 标准是未定义行为，可能（但不一定每次都）算错；
//       TSan 的价值是即使结果“碰巧对”也能报出竞争。
// ============================================================================
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

static constexpr int kThreads = 4;
static constexpr int kIters = 100000;

int main(int argc, char** argv) {
    const char* mode = argc > 1 ? argv[1] : "racy";

    long counter = 0;  // 普通非原子变量
    if (std::strcmp(mode, "racy") == 0) {
        std::vector<std::thread> ts;
        for (int i = 0; i < kThreads; ++i)
            ts.emplace_back([&] {
                for (int j = 0; j < kIters; ++j) ++counter;  // data race (UB)
            });
        for (auto& t : ts) t.join();
        std::printf("racy: counter=%ld\n", counter);
    } else if (std::strcmp(mode, "mutex") == 0) {
        std::mutex m;
        std::vector<std::thread> ts;
        for (int i = 0; i < kThreads; ++i)
            ts.emplace_back([&] {
                for (int j = 0; j < kIters; ++j) {
                    std::lock_guard<std::mutex> lk(m);
                    ++counter;
                }
            });
        for (auto& t : ts) t.join();
        std::printf("mutex: counter=%ld\n", counter);
    } else if (std::strcmp(mode, "atomic") == 0) {
        std::atomic<long> acounter{0};
        std::vector<std::thread> ts;
        for (int i = 0; i < kThreads; ++i)
            ts.emplace_back([&] {
                for (int j = 0; j < kIters; ++j)
                    acounter.fetch_add(1, std::memory_order_relaxed);
            });
        for (auto& t : ts) t.join();
        std::printf("atomic: counter=%ld\n", acounter.load());
    } else {
        std::printf("usage: %s [racy|mutex|atomic]\n", argv[0]);
        return 2;
    }
    return 0;
}
