// std::atomic 示例：原子计数、CAS、atomic_flag 自旋锁、release/acquire
#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

class SpinLock {
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;

public:
    void lock() noexcept {
        while (flag_.test_and_set(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
    }
    void unlock() noexcept { flag_.clear(std::memory_order_release); }
};

int main() {
    std::cout << "===== 1. atomic<int> 多线程计数 =====\n";
    {
        std::atomic<int> counter{0};
        std::vector<std::thread> threads;
        for (int i = 0; i < 4; ++i) {
            threads.emplace_back([&] {
                for (int j = 0; j < 100000; ++j) {
                    counter.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }
        for (auto& t : threads) t.join();
        std::cout << "  counter = " << counter.load() << " (expected 400000)\n";
        std::cout << "  atomic<int>::is_lock_free() = " << counter.is_lock_free() << '\n';
    }

    std::cout << "\n===== 2. load / store / exchange =====\n";
    {
        std::atomic<int> state{1};
        int old1 = state.exchange(2);
        int old2 = state.exchange(3);
        std::cout << "  exchange sequence: old1=" << old1 << ", old2=" << old2
                  << ", current=" << state.load() << '\n';
    }

    std::cout << "\n===== 3. compare_exchange：成功/失败与 expected 更新 =====\n";
    {
        std::atomic<int> value{10};
        int expected = 10;
        bool ok1 = value.compare_exchange_strong(expected, 20);
        std::cout << "  CAS(10->20): ok=" << ok1 << ", value=" << value.load()
                  << ", expected=" << expected << '\n';

        expected = 1;  // 故意给错误期望值
        bool ok2 = value.compare_exchange_strong(expected, 30);
        std::cout << "  CAS(1->30):  ok=" << ok2 << ", value=" << value.load()
                  << ", expected updated=" << expected << '\n';
    }

    std::cout << "\n===== 4. CAS 循环实现原子自增 =====\n";
    {
        std::atomic<int> cas_counter{0};
        std::vector<std::thread> threads;
        for (int i = 0; i < 4; ++i) {
            threads.emplace_back([&] {
                for (int j = 0; j < 20000; ++j) {
                    int expected = cas_counter.load(std::memory_order_relaxed);
                    while (!cas_counter.compare_exchange_weak(
                        expected, expected + 1, std::memory_order_relaxed)) {
                        // 失败时 expected 已更新为最新值，循环重试
                    }
                }
            });
        }
        for (auto& t : threads) t.join();
        std::cout << "  cas_counter = " << cas_counter.load() << " (expected 80000)\n";
    }

    std::cout << "\n===== 5. atomic<bool> 停止标志 =====\n";
    {
        std::atomic<bool> stop{false};
        std::atomic<long> ticks{0};
        std::thread worker([&] {
            while (!stop.load(std::memory_order_acquire)) {
                ticks.fetch_add(1, std::memory_order_relaxed);
                std::this_thread::yield();
            }
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        stop.store(true, std::memory_order_release);
        worker.join();
        std::cout << "  ticks > 0? " << (ticks.load() > 0) << '\n';
    }

    std::cout << "\n===== 6. release/acquire 发布数据 =====\n";
    {
        int payload = 0;
        std::atomic<bool> ready{false};

        std::thread producer([&] {
            payload = 42;
            ready.store(true, std::memory_order_release);  // 发布
        });
        std::thread consumer([&] {
            while (!ready.load(std::memory_order_acquire)) {  // 获取
                std::this_thread::yield();
            }
            std::cout << "  consumer sees payload = " << payload << '\n';
        });
        producer.join();
        consumer.join();
    }

    std::cout << "\n===== 7. atomic_flag 自旋锁 =====\n";
    {
        SpinLock spin;
        long protected_counter = 0;
        std::vector<std::thread> threads;
        for (int i = 0; i < 4; ++i) {
            threads.emplace_back([&] {
                for (int j = 0; j < 20000; ++j) {
                    std::lock_guard<SpinLock> lk(spin);
                    ++protected_counter;
                }
            });
        }
        for (auto& t : threads) t.join();
        std::cout << "  spinlock counter = " << protected_counter << " (expected 80000)\n";
    }

    return 0;
}
