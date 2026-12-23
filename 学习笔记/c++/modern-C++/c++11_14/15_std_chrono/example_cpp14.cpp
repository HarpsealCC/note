// C++14 std::chrono 示例：时间字面量、计时封装、wait_for / try_lock_for 超时
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>

using namespace std::chrono_literals;

template <typename F>
long long measure_ns(F&& fn) {
    auto start = std::chrono::steady_clock::now();
    fn();
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
}

template <typename F>
double measure_ms(F&& fn) {
    auto start = std::chrono::steady_clock::now();
    fn();
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

template <typename Duration>
void print_duration(const char* tag, Duration d) {
    auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(d).count();
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(d).count();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(d).count();
    auto s = std::chrono::duration_cast<std::chrono::seconds>(d).count();
    std::cout << "  " << tag << ": " << d.count() << " (raw) -> "
              << ns << " ns / " << us << " us / " << ms << " ms / " << s << " s\n";
}

int main() {
    std::cout << "===== 1. C++14 时间字面量 =====\n";
    {
        auto a = 100ms;
        auto b = 1s;
        auto c = 2min;
        auto d = 1h;
        auto e = 500us;
        auto f = 100ns;
        auto g = 1.5s;  // 浮点字面量

        std::cout << "  100ms.count()=" << a.count()
                  << ", 1s=" << b.count()
                  << ", 2min=" << c.count()
                  << ", 1h=" << d.count()
                  << ", 500us=" << e.count()
                  << ", 100ns=" << f.count() << '\n';
        std::cout << "  1.5s.count()=" << g.count()
                  << " (duration<long double>, seconds="
                  << std::chrono::duration_cast<std::chrono::milliseconds>(g).count() << "ms)\n";

        print_duration("1500ms", 1500ms);
        print_duration("1s + 500ms", 1s + 500ms);
        print_duration("2min", 2min);
        (void)d;
    }

    std::cout << "\n===== 2. 计时封装：ns 与 ms =====\n";
    {
        long long ns = measure_ns([] {
            // 简单的被测工作：计算累加
            volatile long long sum = 0;
            for (long long i = 0; i < 100000; ++i) sum += i;
        });
        std::cout << "  measure_ns(sum loop) = " << ns << " ns\n";

        double ms = measure_ms([] {
            std::this_thread::sleep_for(15ms);
        });
        std::cout << "  measure_ms(sleep 15ms) = " << ms << " ms\n";
    }

    std::cout << "\n===== 3. sleep_for / sleep_until（字面量） =====\n";
    {
        auto t0 = std::chrono::steady_clock::now();
        std::this_thread::sleep_for(20ms);
        auto t1 = std::chrono::steady_clock::now();
        std::cout << "  sleep_for(20ms) actual = "
                  << std::chrono::duration<double, std::milli>(t1 - t0).count() << " ms\n";

        auto deadline = std::chrono::steady_clock::now() + 30ms;
        std::this_thread::sleep_until(deadline);
        auto t2 = std::chrono::steady_clock::now();
        std::cout << "  slept until deadline? " << (t2 >= deadline) << '\n';
    }

    std::cout << "\n===== 4. condition_variable::wait_for 超时 =====\n";
    {
        std::mutex m;
        std::condition_variable cv;
        bool ready = false;

        {
            std::unique_lock<std::mutex> lk(m);
            bool ok = cv.wait_for(lk, 30ms, [&] { return ready; });
            std::cout << "  wait_for(30ms) with no notify -> " << ok << " (timeout)\n";
        }

        std::thread notifier([&] {
            std::this_thread::sleep_for(10ms);
            {
                std::lock_guard<std::mutex> lk(m);
                ready = true;
            }
            cv.notify_one();
        });

        {
            std::unique_lock<std::mutex> lk(m);
            auto t0 = std::chrono::steady_clock::now();
            bool ok = cv.wait_for(lk, 200ms, [&] { return ready; });
            auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - t0).count();
            std::cout << "  wait_for(200ms) with notify after 10ms -> ok=" << ok
                      << ", elapsed ~" << elapsed_ms << " ms\n";
        }
        notifier.join();
    }

    std::cout << "\n===== 5. timed_mutex::try_lock_for 超时 =====\n";
    {
        std::timed_mutex tm;
        {
            std::lock_guard<std::timed_mutex> holder(tm);
            // 另一个线程尝试锁定 20ms 超时
            bool locked_ok = false;
            std::thread waiter([&] {
                std::unique_lock<std::timed_mutex> lk(tm, 20ms);
                locked_ok = lk.owns_lock();
            });
            waiter.join();
            std::cout << "  try_lock_for(20ms) while held -> " << locked_ok << " (timeout)\n";
        }
        {
            std::unique_lock<std::timed_mutex> lk(tm, 20ms);
            std::cout << "  try_lock_for(20ms) after release -> " << lk.owns_lock() << '\n';
        }
    }

    return 0;
}
