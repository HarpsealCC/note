// inline 变量示例（C++17，多翻译单元）
#include "inline_var.h"

#include <iostream>

static_assert(kMaxItems == 100);

int main() {
    std::cout << "===== 1. 头文件中的 inline 变量 =====\n";
    std::cout << "  kAppName = " << kAppName << '\n';
    std::cout << "  kMaxItems = " << kMaxItems << " (static_assert 通过)\n";

    std::cout << "\n===== 2. 跨翻译单元共享同一个变量 =====\n";
    std::cout << "  initial g_shared_counter = " << g_shared_counter << '\n';
    std::cout << "  initial Config::instance_count = " << Config::instance_count
              << '\n';

    ++g_shared_counter;       // 在 example.cpp 中修改
    ++Config::instance_count; // 在 example.cpp 中修改

    increment_from_other_tu(); // 在 other_tu.cpp 中修改

    std::cout << "  after both TUs increment:\n";
    std::cout << "    g_shared_counter = " << g_shared_counter << '\n';
    std::cout << "    Config::instance_count = " << Config::instance_count
              << '\n';

    std::cout << "\n===== 3. 地址唯一性 =====\n";
    std::cout << "  &g_shared_counter == address_in_other_tu ? "
              << (counter_address_in_other_tu() == &g_shared_counter) << '\n';
    std::cout << "  &Config::kPi == address_in_other_tu ?          "
              << (pi_address_in_other_tu() == &Config::kPi) << '\n';
    std::cout << "  Config::kPi = " << Config::kPi << '\n';

    return 0;
}
