// std::thread 基础示例：创建、参数传递、join/detach、id、异常传递
#include <chrono>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

void hello(const char* name) {
    std::cout << "  hello from " << name << ", thread id=" << std::this_thread::get_id() << '\n';
}

void modify(int& x) { ++x; }

struct Task {
    int n;
    void operator()() const {
        std::cout << "  functor Task(" << n << ") running\n";
    }
};

struct Worker {
    int base;
    void work(int n) const {
        std::cout << "  Worker::work: base+n = " << base + n << '\n';
    }
};

int main() {
    std::cout << "===== 1. 普通函数 / lambda / 仿函数 / 成员函数 =====\n";
    std::thread t1(hello, "func");
    t1.join();

    std::thread t2([](int x) { std::cout << "  lambda arg x=" << x << '\n'; }, 42);
    t2.join();

    std::thread t3(Task{7});
    t3.join();

    Worker w{10};
    std::thread t4(&Worker::work, &w, 5);
    t4.join();

    std::cout << "\n===== 2. 参数传递：按值拷贝 vs std::ref =====\n";
    int value = 0;
    // std::thread bad(modify, value);  // 编译错误：int 副本无法绑定 int&
    std::thread t_ref(modify, std::ref(value));
    t_ref.join();
    std::cout << "  after modify with std::ref: value = " << value << '\n';

    std::cout << "\n===== 3. move-only 参数（unique_ptr）=====\n";
    auto ptr = std::make_unique<int>(99);
    std::thread t_move(
        [](std::unique_ptr<int> p) { std::cout << "  thread owns *p = " << *p << '\n'; },
        std::move(ptr));
    t_move.join();
    std::cout << "  after move, ptr == nullptr? " << (ptr == nullptr) << '\n';

    std::cout << "\n===== 4. joinable / join / detach =====\n";
    {
        std::thread t([]{ std::this_thread::sleep_for(std::chrono::milliseconds(20)); });
        std::cout << "  before join: joinable = " << t.joinable() << '\n';
        t.join();
        std::cout << "  after join:  joinable = " << t.joinable() << '\n';
    }
    {
        std::thread t([]{ std::cout << "  detached thread running...\n"; });
        t.detach();
        std::cout << "  after detach: joinable = " << t.joinable() << '\n';
        std::this_thread::sleep_for(std::chrono::milliseconds(50));  // 等 detached 线程执行完
    }

    std::cout << "\n===== 5. 线程 id 与硬件并发数 =====\n";
    std::cout << "  main thread id = " << std::this_thread::get_id() << '\n';
    std::cout << "  hardware_concurrency() = " << std::thread::hardware_concurrency() << '\n';
    std::thread t_id([]{ std::cout << "  worker thread id = " << std::this_thread::get_id()
                                    << ", yielding...\n";
                          std::this_thread::yield(); });
    t_id.join();

    std::cout << "\n===== 6. 线程内异常：exception_ptr 传回主线程 =====\n";
    std::exception_ptr eptr;
    std::thread t_ex([&eptr] {
        try {
            throw std::runtime_error("boom from worker thread");
        } catch (...) {
            eptr = std::current_exception();
        }
    });
    t_ex.join();
    if (eptr) {
        try {
            std::rethrow_exception(eptr);
        } catch (const std::exception& e) {
            std::cout << "  caught in main: " << e.what() << '\n';
        }
    }

    std::cout << "\n===== 7. 批量启动线程并 join =====\n";
    std::vector<std::thread> threads;
    for (int i = 0; i < 3; ++i) {
        threads.emplace_back([](int id) { std::cout << "  batch worker " << id << '\n'; }, i);
    }
    for (auto& t : threads) {
        t.join();
    }

    return 0;
}
