// 第二个翻译单元：验证 inline 变量跨 TU 共享同一实体
#include "inline_var.h"

int* counter_address_in_other_tu() {
    return &g_shared_counter;
}

const double* pi_address_in_other_tu() {
    return &Config::kPi;
}

void increment_from_other_tu() {
    ++g_shared_counter;
    ++Config::instance_count;
}
