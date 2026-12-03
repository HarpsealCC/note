# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.10)

# 项目名称、版本和描述
project(
    ImageLite
    VERSION 1.0.2
    DESCRIPTION "Simple image processing library and tool built with C++ and CMake"
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 设置CMake编译最终程序的输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
# 设置图片存放目录
set(SAMPLE_IMAGES_DIR ${PROJECT_SOURCE_DIR}/sample_images)

# 定义函数封装子模块代码
function(add_ImageLite_module_func name use_stb)
    # 创建库
    add_library(${name} STATIC
        ${ARGN}
    )

    # 链接头文件和依赖头文件
    target_include_directories(${name}
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    if(use_stb)
        target_include_directories(${name}
            PRIVATE ${PROJECT_SOURCE_DIR}/external/stb
        )
    endif()
endfunction()

# 注意，此参数不支持MSVC，仅用于GCC或Clang
set_directory_properties(PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra"
)

# 添加子模块，每个子模块有单独的 CMakeLists.txt
# add_subdirectory() 必须在 target_link_libraries() 之前，否则目标还不存在
add_subdirectory(libs/core)
add_subdirectory(libs/filters)

# 添加可执行文件
add_executable(ImageLite apps/cli/src/main.cpp)

# 命令一：生成文件OUTPUT模式
add_custom_command(
    OUTPUT "${CMAKE_BINARY_DIR}/build_info.txt" # 在 build 目录下生成 build_info.txt 文件
    COMMAND ${CMAKE_COMMAND} -E echo "ImageLite Build Information" >> "${CMAKE_BINARY_DIR}/build_info.txt" # 写入信息到 build 的 build_info.txt

    # COMMAND ${CMAKE_COMMAND} -E 后面能用简单文件命令（跨平台）
    # 如：copy copy_directory, make_directory, echo, remove, touch 等
    COMMAND ${CMAKE_COMMAND} -E echo "CMake Version: ${CMAKE_VERSION}" >> "${CMAKE_BINARY_DIR}/build_info.txt"
    COMMAND ${CMAKE_COMMAND} -E echo "C++ Compiler: ${CMAKE_CXX_COMPILER_VERSION}" >> "${CMAKE_BINARY_DIR}/build_info.txt"
    COMMAND ${CMAKE_COMMAND} -E echo "System: ${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_VERSION}" >> "${CMAKE_BINARY_DIR}/build_info.txt"
    COMMAND ${CMAKE_COMMAND} -E echo "Project Version: ${PROJECT_VERSION}" >> "${CMAKE_BINARY_DIR}/build_info.txt"
    COMMAND ${CMAKE_COMMAND} -E echo "Project Description: ${PROJECT_DESCRIPTION}" >> "${CMAKE_BINARY_DIR}/build_info.txt"

    COMMENT "成功创建详细的构建信息文件 --> build_info.txt..."
    VERBATIM # 确保命令中的特殊字符被正确处理（跨平台）
)

add_custom_target(
    build_info ALL
    DEPENDS ${CMAKE_BINARY_DIR}/build_info.txt # 触发 add_custom_command(OUTPUT) 生成 build_info.txt
)

# 命令二：在编译前执行指令
add_custom_command(
    TARGET ImageLite # 绑定到 ImageLite 目标
    PRE_BUILD # 在 ImageLite 构建前执行，可选： PRE_LINK 和 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/README.md" "${CMAKE_BINARY_DIR}/bin/README.md"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/temp"
    COMMENT "ImageLite编译前工作：复制 README.md 到 build/bin 目录，并创建 temp 目录..."
)

# 命令三：在编译后执行指令
add_custom_command(
    TARGET ImageLite
    POST_BUILD # 在 ImageLite 构建后执行
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${CMAKE_BINARY_DIR}/temp"
    COMMENT "ImageLite编译后工作：删除 build 下的 temp 目录..."
)

# 定义一个名为run的target，它不产生新文件，只运行一个命令
add_custom_target(run # ALL # 加上 ALL , 任务会包含在每次"默认构建中"。
    COMMAND ImageLite blur ${SAMPLE_IMAGES_DIR}/input.jpg ${SAMPLE_IMAGES_DIR}/output.jpg 5
    DEPENDS ImageLite # 确保在运行之前构建 ImageLite 可执行文件
    WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY} # 命令执行的工作目录
    COMMENT "开始运行 ImageLite blur input.jpg output.jpg 5 命令..."
)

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
