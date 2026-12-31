// inline 变量示例头文件（C++17）
#pragma once

#include <string>

// 命名空间作用域的 inline 变量：所有包含此头文件的翻译单元共享同一个实体
inline int g_shared_counter = 0;

// inline constexpr：头文件里直接定义编译期常量，不需要额外写 .cpp
inline constexpr int kMaxItems = 100;

// 非字面量类型也可以定义 inline 变量（此处 const，避免被修改）
inline const std::string kAppName = "inline-demo";

struct Config {
    // C++17：类内 inline static 数据成员，不需要在 .cpp 里再定义
    static inline int instance_count = 0;

    // C++17：static constexpr 数据成员隐式 inline，同样不需要类外定义
    static constexpr double kPi = 3.141592653589793;
};

// 在另一个翻译单元（other_tu.cpp）中访问上面的变量
int* counter_address_in_other_tu();
const double* pi_address_in_other_tu();
void increment_from_other_tu();
