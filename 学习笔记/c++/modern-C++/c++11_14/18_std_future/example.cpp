// std::future / promise / async / packaged_task / shared_future 示例（C++11/14）
#include <chrono>
#include <exception>
#include <future>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

using namespace std::chrono_literals;

int main() {
    std::cout << "===== 1. promise + future：跨线程传值 =====\n";
    {
        std::promise<int> prom;
        std::future<int> fut = prom.get_future();

        std::thread producer([&prom] {
            std::this_thread::sleep_for(30ms);
            prom.set_value(42);
        });

        auto status = fut.wait_for(10ms);
        std::cout << "  wait_for(10ms) -> "
                  << (status == std::future_status::timeout ? "timeout" : "ready") << '\n';

        int value = fut.get();  // 阻塞等待结果
        std::cout << "  fut.get() = " << value
                  << ", valid after get = " << fut.valid() << '\n';
        producer.join();
    }

    std::cout << "\n===== 2. promise.set_exception：异常跨线程重抛 =====\n";
    {
        std::promise<std::string> prom;
        std::future<std::string> fut = prom.get_future();
        std::thread t([&prom] {
            prom.set_exception(std::make_exception_ptr(
                std::runtime_error("boom from worker")));
        });
        try {
            fut.get();
        } catch (const std::exception& e) {
            std::cout << "  caught: " << e.what() << '\n';
        }
        t.join();
    }

    std::cout << "\n===== 3. broken promise：promise 未设置就销毁 =====\n";
    {
        std::future<int> fut;
        {
            std::promise<int> prom;
            fut = prom.get_future();
        }  // prom 析构但未 set_value
        try {
            fut.get();
        } catch (const std::future_error& e) {
            std::cout << "  future_error: " << e.what() << '\n';
        }
    }

    std::cout << "\n===== 4. std::async(launch::async) + 异常传播 =====\n";
    {
        auto fut = std::async(std::launch::async, [] {
            return 6 * 7;
        });
        std::cout << "  async result = " << fut.get() << '\n';

        auto fail = std::async(std::launch::async, [] () -> int {
            throw std::runtime_error("async error");
        });
        try {
            fail.get();
        } catch (const std::exception& e) {
            std::cout << "  async exception: " << e.what() << '\n';
        }
    }

    std::cout << "\n===== 5. std::async(launch::deferred)：延迟/同线程执行 =====\n";
    {
        auto main_id = std::this_thread::get_id();
        auto fut = std::async(std::launch::deferred, [main_id] {
            std::cout << "  deferred running, same thread as main? "
                      << (std::this_thread::get_id() == main_id)
                      << ", id=" << std::this_thread::get_id() << '\n';
            return 99;
        });
        std::this_thread::sleep_for(20ms);
        auto st = fut.wait_for(0ms);
        std::cout << "  wait_for(0ms) -> "
                  << (st == std::future_status::deferred ? "deferred" : "not deferred") << '\n';
        std::cout << "  fut.get() = " << fut.get() << " (执行发生在 get 时)\n";
    }

    std::cout << "\n===== 6. async future 析构阻塞演示 =====\n";
    {
        auto t0 = std::chrono::steady_clock::now();
        {
            auto fut = std::async(std::launch::async, [] {
                std::this_thread::sleep_for(50ms);
                return 1;
            });
            // fut 离开作用域析构时会等待任务结束
        }
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - t0).count();
        std::cout << "  scope with async future took ~" << elapsed
                  << " ms (析构等待任务完成)\n";
    }

    std::cout << "\n===== 7. std::packaged_task =====\n";
    {
        std::packaged_task<int(int)> task([](int x) { return x * x; });
        std::future<int> fut = task.get_future();

        std::thread worker(std::move(task), 9);  // packaged_task 只能 move
        std::cout << "  packaged_task result = " << fut.get() << '\n';
        worker.join();
    }

    std::cout << "\n===== 8. std::shared_future：多线程共享结果 =====\n";
    {
        std::promise<std::string> prom;
        std::shared_future<std::string> sf = prom.get_future().share();

        std::thread w1([sf] { std::cout << "  waiter1 got: " << sf.get() << '\n'; });
        std::thread w2([sf] { std::cout << "  waiter2 got: " << sf.get() << '\n'; });
        std::this_thread::sleep_for(10ms);
        prom.set_value("hello shared_future");
        w1.join();
        w2.join();
    }

    return 0;
}
