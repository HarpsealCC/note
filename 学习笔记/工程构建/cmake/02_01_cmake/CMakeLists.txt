# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.10)

# 项目名称、版本和描述
project(ImageLite)

# 添加可执行文件
add_executable(ImageLite apps/cli/src/main.cpp)
