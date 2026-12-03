cmake_minimum_required(VERSION 3.10)

# 项目名 + 语言
project(HelloCMake LANGUAGES CXX)

# 可执行文件：hello <- main.cpp
add_executable(hello main.cpp)
