// C++11 std::chrono 示例：duration 换算、steady_clock 计时、时间戳、sleep
#include <chrono>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <thread>

template <typename F>
double measure_ms_f(F&& fn) {
    auto start = std::chrono::steady_clock::now();
    fn();
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

int main() {
    std::cout << "===== 1. duration：别名、算术与比较 =====\n";
    {
        auto sec = std::chrono::seconds(2);
        auto ms = std::chrono::milliseconds(500);
        auto sum = sec + ms;  // common_type -> milliseconds
        std::cout << "  2s + 500ms = " << sum.count() << " ms\n";
        std::cout << "  sec.count() = " << sec.count() << ", ms.count() = " << ms.count() << '\n';
        std::cout << "  1s < 1500ms ? "
                  << (std::chrono::seconds(1) < std::chrono::milliseconds(1500)) << '\n';
    }

    std::cout << "\n===== 2. 单位换算：秒/毫秒/微秒/纳秒 =====\n";
    {
        auto dur = std::chrono::milliseconds(1500);

        auto sec = std::chrono::duration_cast<std::chrono::seconds>(dur);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(dur);
        auto us = std::chrono::duration_cast<std::chrono::microseconds>(dur);
        auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(dur);

        std::cout << "  1500ms = " << sec.count() << " s (截断) / "
                  << ms.count() << " ms / " << us.count() << " us / "
                  << ns.count() << " ns\n";

        auto s = std::chrono::seconds(2);
        std::cout << "  2s = "
                  << std::chrono::duration_cast<std::chrono::milliseconds>(s).count() << " ms / "
                  << std::chrono::duration_cast<std::chrono::microseconds>(s).count() << " us / "
                  << std::chrono::duration_cast<std::chrono::nanoseconds>(s).count() << " ns\n";

        // 浮点 duration 保留小数
        double sec_f = std::chrono::duration<double>(dur).count();
        double ms_f = std::chrono::duration<double, std::milli>(dur).count();
        double us_f = std::chrono::duration<double, std::micro>(dur).count();
        double ns_f = std::chrono::duration<double, std::nano>(dur).count();
        std::cout << "  floating: " << sec_f << " s / " << ms_f << " ms / "
                  << us_f << " us / " << ns_f << " ns\n";

        // 四舍五入到秒（对正数）
        auto rounded = std::chrono::duration_cast<std::chrono::seconds>(
            dur + std::chrono::milliseconds(500));
        std::cout << "  round(1500ms) = " << rounded.count() << " s\n";
    }

    std::cout << "\n===== 3. steady_clock 测量耗时（多种单位） =====\n";
    {
        auto t0 = std::chrono::steady_clock::now();
        // 被测代码：模拟一点工作（sleep 20ms）
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        auto t1 = std::chrono::steady_clock::now();
        auto elapsed = t1 - t0;

        std::cout << "  elapsed: "
                  << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << " ns / "
                  << std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count() << " us / "
                  << std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() << " ms / "
                  << std::chrono::duration_cast<std::chrono::seconds>(elapsed).count() << " s\n";
        std::cout << "  floating ms = " << std::chrono::duration<double, std::milli>(elapsed).count() << '\n';
        std::cout << "  measure_ms_f(sleep 10ms) = "
                  << measure_ms_f([] { std::this_thread::sleep_for(std::chrono::milliseconds(10)); })
                  << '\n';
    }

    std::cout << "\n===== 4. time_point 运算与截断 =====\n";
    {
        auto now = std::chrono::steady_clock::now();
        auto deadline = now + std::chrono::milliseconds(50);
        auto diff = deadline - now;
        std::cout << "  deadline - now = "
                  << std::chrono::duration_cast<std::chrono::milliseconds>(diff).count() << " ms\n";

        auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(now);
        auto now_s = std::chrono::time_point_cast<std::chrono::seconds>(now);
        auto d_ms = now_ms.time_since_epoch();
        auto d_s = now_s.time_since_epoch();
        std::cout << "  steady_clock is_steady = " << std::chrono::steady_clock::is_steady << '\n';
        std::cout << "  time_point_cast ms/s count = " << d_ms.count() << " / " << d_s.count() << '\n';

        // 睡到截止时刻
        auto start = std::chrono::steady_clock::now();
        std::this_thread::sleep_until(deadline);
        auto slept = std::chrono::steady_clock::now() - start;
        std::cout << "  sleep_until slept >= 40ms? "
                  << (std::chrono::duration_cast<std::chrono::milliseconds>(slept).count() >= 40)
                  << '\n';
    }

    std::cout << "\n===== 5. system_clock 时间戳与格式化 =====\n";
    {
        auto now = std::chrono::system_clock::now();
        std::time_t tt = std::chrono::system_clock::to_time_t(now);
        std::tm tm_buf{};
        localtime_r(&tt, &tm_buf);

        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      now.time_since_epoch()) %
                  1000;
        std::cout << "  formatted: " << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S")
                  << '.' << std::setfill('0') << std::setw(3) << ms.count() << '\n';

        auto epoch_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            now.time_since_epoch()).count();
        auto epoch_us = std::chrono::duration_cast<std::chrono::microseconds>(
                            now.time_since_epoch()).count();
        auto epoch_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            now.time_since_epoch()).count();
        std::cout << "  epoch: " << epoch_ms << " ms / " << epoch_us << " us / "
                  << epoch_ns << " ns\n";

        // time_t <-> time_point
        auto tp = std::chrono::system_clock::from_time_t(tt);
        std::time_t tt2 = std::chrono::system_clock::to_time_t(tp);
        std::cout << "  from_time_t/to_time_t roundtrip equal? " << (tt == tt2) << '\n';
    }

    std::cout << "\n===== 6. sleep_for + deadline 循环 =====\n";
    {
        auto start = std::chrono::steady_clock::now();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        std::this_thread::sleep_for(std::chrono::microseconds(200));
        auto slept_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        std::cout << "  sleep 10ms + 200us -> actual ~" << slept_ms << " ms\n";

        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(30);
        int loops = 0;
        while (std::chrono::steady_clock::now() < deadline) {
            ++loops;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        std::cout << "  deadline loop iterations = " << loops << " (>= 5 ? "
                  << (loops >= 5) << ")\n";
    }

    return 0;
}
