cmake_minimum_required(VERSION 3.16)
project(cpp_network_programming LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 可执行文件统一输出到 build/bin/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

add_compile_options(-Wall -Wextra -Wpedantic -Wshadow)

# 每完成一章示例，在对应目录加 CMakeLists.txt 后在这里 add_subdirectory
add_subdirectory(01_socket基础)
