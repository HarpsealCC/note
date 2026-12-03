# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.10)

# 项目名称、版本和描述
project(ImageLite)

# 设置CMake编译最终程序的输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# 添加子模块，每个子模块有单独的 CMakeLists.txt
# add_subdirectory() 必须在 target_link_libraries() 之前，否则目标还不存在
add_subdirectory(libs/core)
add_subdirectory(libs/filters)

# 添加可执行文件
add_executable(ImageLite apps/cli/src/main.cpp)

# 链接 core 和 filter 库
target_link_libraries(ImageLite
   PRIVATE ImageLite_core
   PRIVATE ImageLite_filters
)

# 添加访问头文件的路径
target_include_directories(ImageLite PRIVATE
   PRIVATE libs/core/include
   PRIVATE libs/filters/include
)
