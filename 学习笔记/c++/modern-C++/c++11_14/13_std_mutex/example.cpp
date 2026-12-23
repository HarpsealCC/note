// std::mutex 与 condition_variable 示例
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <iostream>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <vector>

// const 成员函数中加锁需要 mutable mutex
class SafeCounter {
    mutable std::mutex m_;
    int value_ = 0;

public:
    void add(int n) {
        std::lock_guard<std::mutex> lk(m_);
        value_ += n;
    }
    int get() const {
        std::lock_guard<std::mutex> lk(m_);
        return value_;
    }
};

int main() {
    std::cout << "===== 1. mutex + lock_guard 保护共享计数器 =====\n";
    {
        std::mutex mtx;
        long counter = 0;
        std::vector<std::thread> threads;
        for (int i = 0; i < 4; ++i) {
            threads.emplace_back([&] {
                for (int j = 0; j < 50000; ++j) {
                    std::lock_guard<std::mutex> lk(mtx);
                    ++counter;
                }
            });
        }
        for (auto& t : threads) t.join();
        std::cout << "  counter = " << counter << " (expected 200000)\n";
    }

    std::cout << "\n===== 2. unique_lock：defer_lock / try_to_lock / move =====\n";
    {
        std::mutex m;
        std::unique_lock<std::mutex> lk(m, std::defer_lock);
        std::cout << "  after defer_lock: owns_lock = " << lk.owns_lock() << '\n';
        lk.lock();
        std::cout << "  after lock():     owns_lock = " << lk.owns_lock() << '\n';
        lk.unlock();

        std::unique_lock<std::mutex> lk2(m, std::try_to_lock);
        std::cout << "  try_to_lock on free mutex: " << lk2.owns_lock() << '\n';
        std::unique_lock<std::mutex> lk3(std::move(lk2));  // 移动转移锁所有权
        std::cout << "  after move: lk2.owns_lock=" << lk2.owns_lock()
                  << ", lk3.owns_lock=" << lk3.owns_lock() << '\n';
    }

    std::cout << "\n===== 3. std::lock 同时锁两把 mutex（避免死锁）=====\n";
    {
        std::mutex m1, m2;
        int a = 0, b = 0;
        std::thread t1([&] {
            for (int i = 0; i < 10000; ++i) {
                std::lock(m1, m2);
                std::lock_guard<std::mutex> lk1(m1, std::adopt_lock);
                std::lock_guard<std::mutex> lk2(m2, std::adopt_lock);
                ++a;
                ++b;
            }
        });
        std::thread t2([&] {
            for (int i = 0; i < 10000; ++i) {
                std::lock(m1, m2);
                std::lock_guard<std::mutex> lk1(m1, std::adopt_lock);
                std::lock_guard<std::mutex> lk2(m2, std::adopt_lock);
                ++a;
                ++b;
            }
        });
        t1.join();
        t2.join();
        std::cout << "  a = " << a << ", b = " << b << " (expected 20000 20000)\n";
    }

    std::cout << "\n===== 4. call_once 一次性初始化 =====\n";
    {
        std::once_flag flag;
        int resource = 0;
        std::vector<std::thread> threads;
        for (int i = 0; i < 4; ++i) {
            threads.emplace_back([&] {
                std::call_once(flag, [&] {
                    resource = 42;
                    std::cout << "  init executed by thread " << std::this_thread::get_id() << '\n';
                });
            });
        }
        for (auto& t : threads) t.join();
        std::cout << "  resource = " << resource << '\n';
    }

    std::cout << "\n===== 5. recursive_mutex 递归加锁 =====\n";
    {
        std::recursive_mutex rm;
        std::function<int(int)> fact = [&](int n) -> int {
            std::lock_guard<std::recursive_mutex> lk(rm);  // 递归调用会再次加锁
            return n <= 1 ? 1 : n * fact(n - 1);
        };
        std::cout << "  fact(5) with recursive_mutex = " << fact(5) << '\n';
    }

    std::cout << "\n===== 6. timed_mutex 超时加锁 =====\n";
    {
        std::timed_mutex tm;
        std::unique_lock<std::timed_mutex> lk(tm, std::chrono::milliseconds(10));
        std::cout << "  try_lock_for(10ms) on free mutex: " << lk.owns_lock() << '\n';
    }

    std::cout << "\n===== 7. shared_timed_mutex 读写锁 =====\n";
    {
        std::shared_timed_mutex rw;
        {
            std::shared_lock<std::shared_timed_mutex> r1(rw);
            std::shared_lock<std::shared_timed_mutex> r2(rw);
            std::cout << "  two shared readers acquired\n";
        }
        {
            std::unique_lock<std::shared_timed_mutex> w(rw);
            std::cout << "  exclusive writer acquired\n";
        }
    }

    std::cout << "\n===== 8. mutable mutex 在 const 成员函数中使用 =====\n";
    {
        SafeCounter c;
        std::thread t1([&] { c.add(10); });
        std::thread t2([&] { c.add(20); });
        t1.join();
        t2.join();
        std::cout << "  SafeCounter::get() = " << c.get() << '\n';
    }

    std::cout << "\n===== 9. condition_variable：有界生产者-消费者队列 =====\n";
    {
        std::mutex m;
        std::condition_variable not_empty;
        std::condition_variable not_full;
        std::deque<int> queue;
        const std::size_t capacity = 4;
        const int total = 20;
        long sum = 0;

        auto producer = [&] {
            for (int i = 1; i <= total; ++i) {
                std::unique_lock<std::mutex> lk(m);
                not_full.wait(lk, [&] { return queue.size() < capacity; });
                queue.push_back(i);
                lk.unlock();
                not_empty.notify_one();
            }
        };
        auto consumer = [&] {
            for (int i = 0; i < total; ++i) {
                std::unique_lock<std::mutex> lk(m);
                not_empty.wait(lk, [&] { return !queue.empty(); });
                int v = queue.front();
                queue.pop_front();
                sum += v;
                lk.unlock();
                not_full.notify_one();
            }
        };

        std::thread p(producer);
        std::thread c(consumer);
        p.join();
        c.join();
        std::cout << "  consumed sum = " << sum << " (expected 210)\n";
    }

    return 0;
}
