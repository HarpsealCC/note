# 使用函数封装创建库，简化代码
add_ImageLite_module_func(ImageLite_core TRUE
    src/core.cpp
    src/image.cpp
)

# 开启位置无关代码、隐藏内部实现符号
set_target_properties(ImageLite_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON # 相当于 GCC/Clang 中的 -fPIC 。作用：告诉编译器生成的机器码不使用绝对内存地址，而是使用相对地址。
    CXX_VISIBILITY_PRESET hidden # 相当于 GCC/Clang 中的 -fvisibility=hidden。作用：默认将库里面的所有函数、类（统称"符号"）都"藏"起来，不暴露给外部。
)

# 获取并打印 ImageLite_core 的符号可见性设置，验证是否正确应用了 CXX_VISIBILITY_PRESET
get_target_property(VISIBILITY ImageLite_core CXX_VISIBILITY_PRESET)
message("Visibility for ImageLite_core: ${VISIBILITY}")

# 根据构建类型（Debug 或 Release）动态设置 C++ 预编译宏：
# - Debug 模式：定义 IMAGELITE_DEBUG（调试代码）和 IMAGELITE_ENABLE_LOGGING（日志）
# - Release 模式：定义 IMAGELITE_RELEASE（用于禁用调试特性，提升性能）
# 调试/发布标记只给自己用
target_compile_definitions(ImageLite_core PRIVATE
    $<$<CONFIG:Debug>:IMAGELITE_DEBUG>
    $<$<CONFIG:Release>:IMAGELITE_RELEASE>
)
# 日志宏要被使用 core 的库（filters 里也用了 LOG_*）看到，所以用 PUBLIC
target_compile_definitions(ImageLite_core PUBLIC
    $<$<CONFIG:Debug>:IMAGELITE_ENABLE_LOGGING>
)
