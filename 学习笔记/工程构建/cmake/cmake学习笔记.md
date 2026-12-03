# cmake学习笔记

## 安装

### 从源代码编译安装 CMake

- 下载 CMake 源代码：
```
wget https://cmake.org/files/v3.31/cmake-3.31.0.tar.gz
tar -zxvf cmake-3.31.0.tar.gz
cd cmake-3.31.0
```

- 编译并安装：

```
./bootstrap
make -j$(nproc)
sudo make install
```


### 使用 --classic 参数进行安装

```
sudo snap install cmake --classic
```


### 使用 PPA 安装 CMake

- 添加 PPA 仓库：
```
sudo apt update
sudo apt install -y software-properties-common
sudo add-apt-repository -y ppa:kitware/ppa
sudo apt update
```

- 安装 CMake：
```
sudo apt install cmake
```

## 课程使用CMake构建高级C++项目
参考B站的Cmake课程[<<使用CMake构建高级C++项目（中文语音）>>](https://www.bilibili.com/video/BV1E52bBbEFp?t=1.6)进行学习
有大佬整理的[git仓库](https://github.com/yzm-dev/ImageLite-CMake)可以进行模拟实践


###  为什么使用构建系统
#### 为什么c++ 工程难以构建
- 头文件依赖会形成不直观的复杂依赖链
- 编译器，库和系统调用的平台差异需要不同的构建方法
- 不同系统上的链接库差异显著
- 预处理指令会改变实际被编译的代码
- 而配置选项会城北增加可能的构建组合数量

#### 构建系统的局限性会直接影响开发
- 构建速度慢会严重影响效率
- 特定于平台的系统会降低可移植性
- 依赖跟踪不佳会导致构建不一致和难以排查的故障

### 为什么使用cmake
- 与直接调用编译器的传统构建系统不同，cmake生成的是平台原生的构建文件。
- 在linux上它创建makefile 在windows上它生成visual studio项目，在macos上则可以产生xcode项目，提供了真正的跨平台性，你只需编写一次构建配置，cmake会处理平台相关的细节，同一个cmakelist.txt 文件可以在各个平台使用
- 越来越多的ide开始提供原生的cmake支持。
- cmake为各种规模的项目提供灵活性，小的项目写几行就行，大的项目也可以进行支持

### 设置cmake
见 `安装`


### 熟悉cmake
**工程见[01_cmake](./01_cmake)**

cmake不是编译器，它是接收一个名为`CMakeLists.txt`的特殊文件编写的高级项目描述，然后根据你的平台生成相应的构建文件，它是一个构建文件生成器
下面是一个最简单的cmake工程的实际操作
- 看01_cmake，只有一个main.cpp 与一个CMakeList.txt
- mkdir build & cd build
- cmake .. // 这会运行cmake，并指向包含我们CMakeLists.txt的目录
- cmake --build .  // 使用生成的makefile来构建项目
- ./hello

### 本课程讲构建什么内容

使用一个ImageLite工程作为例子，它是一个简单的图像处理库和命令行工具，它展示了CMake在管理实际C++项目中的强大能力
此项目包含了一个用于基本图像操作的核心库，一个基于核心功能构建的滤镜库，一个用户操作的命令行应用程序，以及一个用于验证代码的测试套件，
其结构模拟了在许多生产级c++项目中会看到的情况：具有清晰依赖关系的独立库，以及一个面向用户的应用程序。

```text
ImageLite/
├── CMakeLists.txt                 # 顶层构建逻辑
├── apps/
│   └── cli/src/main.cpp           # 命令行入口
├── libs/
│   ├── core/                      # 核心模块
│   └── filters/                   # 过滤模块
├── tests/                         # 单元测试模块
│   ├── core_tests/
│   └── filters_tests/
├── scripts/
│   └── generate_formats.py        # 脚本自动化
└── sample_images/
	└── input.jpg                  # 示例输入图片
```

### 在cmake中创建自定义命令
**工程见[02_01_cmake](./02_01_cmake)**

从头开始编辑cmake配置，下面介绍一些基本的指令
```
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.10) 
# 项目名称、版本和描述
project(ImageLite)

# 添加可执行文件
add_executable(ImageLite apps/cli/src/main.cpp)
```

#### project的ImageLite项目名称的作用：
设置一组变量

| 变量                                        | 值                  |
|---------------------------------------------|---------------------|
| PROJECT_NAME / CMAKE_PROJECT_NAME           | ImageLite           |
| ImageLite_SOURCE_DIR / ImageLite_BINARY_DIR | 对应的源码/构建目录 |
| PROJECT_SOURCE_DIR / PROJECT_BINARY_DIR     | 同上（顶层）        |

1. 这个工程里就有实际用到：顶层 CMakeLists.txt 写 build_info.txt 时用了 ${PROJECT_VERSION}、${PROJECT_DESCRIPTION}，这些值都来自 project()。
2. 触发编译器检测：project() 不带 LANGUAGES 时默认启用 C 和 CXX；如果写了 LANGUAGES CXX 就只检测 C++。
3. 给 IDE / 打包工具提供名字：VS 解决方案名、CPack 默认包名、configure_file 里用的 @PROJECT_NAME@ 等会读取它。

#### 使用cmake内置的目录处理选项

不用频繁创建/进入 build 目录来执行指令了。`-B` 指定构建目录，`-S` 指定源码目录（可以在任意目录下执行）：

- `cmake -B build -S .`：**配置阶段**。`-B build` 指定构建目录（不存在会自动创建），`-S .` 指定源码目录（含顶层 `CMakeLists.txt` 的目录，`.` 表示当前目录；省略 `-S` 时默认也是当前目录）。等价于旧写法 `mkdir build && cd build && cmake ..`。首次运行生成 Makefile/Ninja 等构建文件；之后只要 `CMakeLists.txt` 有改动，再执行会重新配置（增量，不会删缓存）。
- `cmake --build build`：**构建阶段**。调用 `build/` 里生成的构建工具真正编译、链接，等价于 `cd build && make`。常用附加参数：
  - `-j$(nproc)` / `--parallel`：并行构建
  - `--target <目标名>`：只构建指定目标，如 `--target core_tests`
  - `--config Debug`：多配置生成器（VS/Xcode）下选择构建类型
  - `--clean-first`：构建前先清理
- `cmake --fresh -B build -S .`：**配置阶段**。删除 `CMakeCache.txt`、`CMakeFiles/` 等缓存后重新配置（CMake ≥ 3.24），适合缓存混乱、想从零配置的场景。构建阶段想"先清理再构建"用 `cmake --build build --clean-first`。


### 集成核心库和过滤器库
**工程见[02_02_cmake](./02_02_cmake)**

cli工具(也就是main) 文件包含了 libs/core与libs/filters下面的文件，需要在这俩文件夹下进行CMakeLists.txt构建
```libs/core/CMakeLists.txt
add_library(ImageLite_core STATIC
    src/core.cpp
    src/image.cpp
)

target_include_directories(ImageLite_core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)
```

```libs/filters/CMakeLists.txt
add_library(ImageLite_filters STATIC
    src/filters.cpp
)

target_include_directories(ImageLite_filters
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(ImageLite_filters
    PUBLIC ImageLite_core
)
```

```CMakeLists.txt
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.10) 
# 项目名称、版本和描述
project(ImageLite)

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

```
对于target的一些理解可以看文档[cmake-target.md](./cmake-target.md)

### 添加外部依赖项

**工程见[02_03_cmake](./02_03_cmake)**

想要构建成功，还需要添加外部的stb库，在`libs/core/src/image.cpp` 文件中我们依赖了`stb_image.h` 与 `stb_image_write.h`头文件，它们位于`external/stb`路径下，由于这些头文件是在`core/stc/image.cpp`内部使用的，所以在这个`CmakeLists.txt`文件进行修改，可以添加为PRIVATE，因为它仅仅呗这个库自身的cpp文件在内部使用


```libs/core/CMakeLists.txt
add_library(ImageLite_core STATIC
    src/core.cpp
    src/image.cpp
)

target_include_directories(ImageLite_core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${PROJECT_SOURCE_DIR}/external/stb
)
```

目前应该能够正常编译了，但是生成的可执行文件应该还是在`build`目录下，我们可以把生成的可执行文件放在`build/bin`目录下，就需要修改顶层`CmakeLists.txt`文件

```CMakeLists.txt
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

```

### 创建自定义目标

**工程见[03_01_cmake](./03_01_cmake)**

将使用一个自定义目标来创建一个见到那的自动化步骤，让我们能够通过一个友好的标签，比如run 从构建系统内部运行我们的CLI。
自定义目标是一个快捷方式，用于执行与构建关联的命令，比如运行工具，复制文件或生成代码。
希望能够通过`cmake --build build --target run`进行编译和执行
修改顶层`CmakeLists.txt`文件

```CMakeLists.txt
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.10) 
# 项目名称、版本和描述
project(ImageLite)

# 设置CMake编译最终程序的输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
# 设置图片存放目录
set(SAMPLE_IMAGES_DIR ${PROJECT_SOURCE_DIR}/sample_images)

# 添加子模块，每个子模块有单独的 CMakeLists.txt
# add_subdirectory() 必须在 target_link_libraries() 之前，否则目标还不存在
add_subdirectory(libs/core)
add_subdirectory(libs/filters)

# 添加可执行文件
add_executable(ImageLite apps/cli/src/main.cpp)
# 定义一个名为run的target，它不产生新文件，只运行一个命令
add_custom_target(run # ALL # 加上 ALL , 任务会包含在每次”默认构建中“。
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

```

### 自定义命令

**工程见[03_02_cmake](./03_02_cmake)**

自定义命令以生成包含实际项目和构建信息的文本文件，使用`add_custom_command` 来创建一个自定义命令
希望能够通过`cmake --build build --target build_info`进行编译和执行
执行成功，会在`build`文件夹下生成`build_info.txt`文件

```CMakeLists.txt
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.10) 
# 项目名称、版本和描述
project(
    ImageLite
    VERSION 1.0.2
    DESCRIPTION "Simple image processing library and tool built with C++ and CMake"
)

# 设置CMake编译最终程序的输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
# 设置图片存放目录
set(SAMPLE_IMAGES_DIR ${PROJECT_SOURCE_DIR}/sample_images)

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

# 定义一个名为run的target，它不产生新文件，只运行一个命令
add_custom_target(run # ALL # 加上 ALL , 任务会包含在每次”默认构建中“。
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

```
### 构建前与构建后的命令

**工程见[03_03_cmake](./03_03_cmake)**

除了生成文件，自定义命令还可以用于在构建目标之前或之后执行操作
与之前看到的生成文件的自定义命令不同，构建事件命令是使用`TARGET`关键字直接附加到目标上的，因此不需要`add_custom_target`，也不需要
指定输出文件，但是必须指定何时运行（构建前还是构建后）。
```CMakeLists.txt
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.10) 
# 项目名称、版本和描述
project(
    ImageLite
    VERSION 1.0.2
    DESCRIPTION "Simple image processing library and tool built with C++ and CMake"
)

# 设置CMake编译最终程序的输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
# 设置图片存放目录
set(SAMPLE_IMAGES_DIR ${PROJECT_SOURCE_DIR}/sample_images)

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
add_custom_target(run # ALL # 加上 ALL , 任务会包含在每次”默认构建中“。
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

```

### 使用函数和宏进行重构
**工程见[03_04_cmake](./03_04_cmake)**

使用函数和宏可以将重复的功能封装，消除重复代码
函数需要在`add_subdirectory`之前声明，不然子目录看不到
用宏`macro`也可以，但是不建议，容易有变量作用域的问题


```CMakeLists.txt
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.10) 
# 项目名称、版本和描述
project(
    ImageLite
    VERSION 1.0.2
    DESCRIPTION "Simple image processing library and tool built with C++ and CMake"
)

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
add_custom_target(run # ALL # 加上 ALL , 任务会包含在每次”默认构建中“。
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

```

```libs/core/CMakeLists.txt
# 使用函数封装创建库，简化代码
add_ImageLite_module_func(ImageLite_core TRUE
    src/core.cpp
    src/image.cpp
)

```

```libs/filters/CMakeLists.txt
add_ImageLite_module_func(ImageLite_filters FALSE
    src/filters.cpp
)

target_link_libraries(ImageLite_filters
    PUBLIC ImageLite_core
)
```

### 目标以及目录级属性

**工程见[03_05_cmake](./03_05_cmake)**

属性是CMake用来存储构建目标，目录，源文件等额外信息的机制
假设我们希望libs下所有库在开发构建是使用特定编译选项，例如额外警告提示

```CMakeLists.txt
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
add_custom_target(run # ALL # 加上 ALL , 任务会包含在每次”默认构建中“。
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

```
使用`set_target_properties`指令，指定core的一些属性

```libs/core/CMakeLists.txt
# 使用函数封装创建库，简化代码
add_ImageLite_module_func(ImageLite_core TRUE
    src/core.cpp
    src/image.cpp
)

# 开启位置无关代码、隐藏内部实现符号
set_target_properties(ImageLite_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON # 相当于 GCC/Clang 中的 -fPIC 。作用：告诉编译器生成的机器码不使用绝对内存地址，而是使用相对地址。
    CXX_VISIBILITY_PRESET hidden # 相当于 GCC/Clang 中的 -fvisibility=hidden。作用：默认将库里面的所有函数、类（统称“符号”）都“藏”起来，不暴露给外部。
)

# 获取并打印 ImageLite_core 的符号可见性设置，验证是否正确应用了 CXX_VISIBILITY_PRESET
get_target_property(VISIBILITY ImageLite_core CXX_VISIBILITY_PRESET)
message("Visibility for ImageLite_core: ${VISIBILITY}")
```

### 使用生成器表达式
**工程见[03_06_cmake](./03_06_cmake)**

在之前使用了设置目录级别的属性添加了编译器警告，这种适用于简单场景，但是难以跨编译器或者平台扩展，让我们通过**生成器表达式**使项目
更智能，这是CMake中能向构建系统注入条件逻辑的强大功能。

生成器表达式格式为`$<Expression>`，它们会在配置阶段之后，构建开始之前的生成阶段进行求值，这是我们可以创建能根据构建环境自适应调整的条件逻辑
现修改目录属性来使用生成器表达式



```CMakeLists.txt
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
    # ===================================================
    # [高级用法：生成器表达式]
    # 相比全局指令 (如 set_directory_properties, add_compile_options) 更好，因为它的作用域被严格限制在当前的 target (${name})，不会污染其他目标。

    # 1. 设置编译器特定的基础警告级别
    # 语法说明：$<TARGET:RESULT>，如果 TARGET 的条件为真，则应用 RESULT
    target_compile_options(${name} PRIVATE
        $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra> # 如果编译器是 GCC，则添加 -Wall -Wextra
        $<$<CXX_COMPILER_ID:Clang>:-Wall -Wextra> # 如果编译器是 Clang，则添加 -Wall -Wextra
        $<$<CXX_COMPILER_ID:MSVC>:/W4> # 如果编译器是 MSVC，则添加 /W4 (警告级别4)
    )
    # 2. 设置不同操作系统的预编译宏定义 (Macros)
    target_compile_definitions(${name} PRIVATE
        $<$<PLATFORM_ID:Windows>:IMAGELITE_WINDOWS> # Windows 平台下定义宏 IMAGELITE_WINDOWS
        $<$<PLATFORM_ID:Linux>:IMAGELITE_LINUX> # Linux 平台下定义宏 IMAGELITE_LINUX
        $<$<PLATFORM_ID:Darwin>:IMAGELITE_MACOS> # macOS 平台下定义宏 IMAGELITE_MACOS
    )
    # ===================================================
endfunction()

# 目录有点范围大，改用目标特定设置，使用目标编译选项功能
#set_directory_properties(PROPERTIES
#    COMPILE_OPTIONS "$<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>:-Wall;-Wextra>;
#    $<$<CXX_COMPILER_ID:MSVC>:/W4>"
#)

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
add_custom_target(run # ALL # 加上 ALL , 任务会包含在每次”默认构建中“。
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

# ===================================================
# [高级用法：生成器表达式]
# CLI（命令行程序）专属的编译选项 - 仅限制并影响 ImageLite 这个可执行文件
# 即使我们的可执行文件链接了其他库，标记为私有编译选项也不会双向传递
target_compile_options(ImageLite PRIVATE

   # 为我们的应用程序代码启用额外的严格警告检查
   $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow> # GCC：开启各类安全预警检查 (如类型隐式转换、变量覆盖等)
   $<$<CXX_COMPILER_ID:Clang>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow> # Clang：同GCC
   $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX> # MSVC：开启/W4高级别警告，并且将所有警告视为错误(/WX)
)
# ===================================================

# 添加访问头文件的路径
target_include_directories(ImageLite PRIVATE
    PRIVATE libs/core/include
    PRIVATE libs/filters/include
)

```

### 处理构建配置特定行为
**工程见[04_01_cmake](./04_01_cmake)**
更进一步，根据编译模式是调试版还是发布版来调整构建配置，这很实用，可能根据构建类型采用不同的编译器标志，日志级别甚至依赖项
- Release模式为性能优化，进行最大程度优化且不包含调试信息
- Debug模式为调试优化，采用最小化优化并包含调试符号
- RelWithDebInfo是带调试信息的发布构建
- MiniSizeRel则是针对最小体积优化

使用debug模式进行编译
`cmake -DCMAKE_BUILD_TYPE=Debug -B build`
`cmake --build build`

```CMakeLists.txt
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
    # ===================================================
    # [高级用法：生成器表达式]
    # 相比全局指令 (如 set_directory_properties, add_compile_options) 更好，因为它的作用域被严格限制在当前的 target (${name})，不会污染其他目标。

    # 1. 设置编译器特定的基础警告级别
    # 语法说明：$<TARGET:RESULT>，如果 TARGET 的条件为真，则应用 RESULT
    target_compile_options(${name} PRIVATE
        $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra> # 如果编译器是 GCC，则添加 -Wall -Wextra
        $<$<CXX_COMPILER_ID:Clang>:-Wall -Wextra> # 如果编译器是 Clang，则添加 -Wall -Wextra
        $<$<CXX_COMPILER_ID:MSVC>:/W4> # 如果编译器是 MSVC，则添加 /W4 (警告级别4)
    )
    # 2. 设置不同操作系统的预编译宏定义 (Macros)
    target_compile_definitions(${name} PRIVATE
        $<$<PLATFORM_ID:Windows>:IMAGELITE_WINDOWS> # Windows 平台下定义宏 IMAGELITE_WINDOWS
        $<$<PLATFORM_ID:Linux>:IMAGELITE_LINUX> # Linux 平台下定义宏 IMAGELITE_LINUX
        $<$<PLATFORM_ID:Darwin>:IMAGELITE_MACOS> # macOS 平台下定义宏 IMAGELITE_MACOS
    )
    # 3. 设置 Debug (调试) 模式专属的编译选项
    # 语法说明：$<AND:条件1,条件2> 只有当两个条件都满足时，再应用后面的选项
    target_compile_options(${name} PRIVATE
        $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:GNU>>:-Wpedantic -g> # GCC且为Debug模式：开启严格语法检查并生成调试信息(-g)
        $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:Clang>>:-Wpedantic -g> # Clang且为Debug模式：开启严格语法检查并生成调试信息(-g)
        $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:MSVC>>:/Zi /Od> # MSVC且为Debug模式：生成完整调试信息(/Zi)并禁用优化(/Od)·
    )
    # 4. 设置 Release (发布) 模式专属的编译优化选项
    # 语法说明：$<OR:条件1,条件2> 满足任意一个条件即可
    target_compile_options(${name} PRIVATE

        # (GCC 或 Clang) 且为Release模式：开启 -O3 最大优化
        $<$<AND:$<CONFIG:Release>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-O3>

        # MSVC且为Release模式：开启 /O2 速度优化
        $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:MSVC>>:/O2>
    )

    # ===================================================
endfunction()

# 目录有点范围大，改用目标特定设置，使用目标编译选项功能
#set_directory_properties(PROPERTIES
#    COMPILE_OPTIONS "$<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>:-Wall;-Wextra>;
#    $<$<CXX_COMPILER_ID:MSVC>:/W4>"
#)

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
add_custom_target(run # ALL # 加上 ALL , 任务会包含在每次”默认构建中“。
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

# ===================================================
# [高级用法：生成器表达式]
# CLI（命令行程序）专属的编译选项 - 仅限制并影响 ImageLite 这个可执行文件
# 即使我们的可执行文件链接了其他库，标记为私有编译选项也不会双向传递
target_compile_options(ImageLite PRIVATE

   # 为我们的应用程序代码启用额外的严格警告检查
   $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow> # GCC：开启各类安全预警检查 (如类型隐式转换、变量覆盖等)
   $<$<CXX_COMPILER_ID:Clang>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow> # Clang：同GCC
   $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX> # MSVC：开启/W4高级别警告，并且将所有警告视为错误(/WX)
)

# 添加 Debug (调试) 模式专属的编译选项
target_compile_options(ImageLite PRIVATE

    # GCC 或 Clang，且为 Debug 模式：生成调试信息 (-g) 并彻底关闭编译器优化 (-O0)，方便单步调试
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-g -O0>

    # MSVC 且为 Debug 模式：生成完整调试信息 (/Zi)，关闭优化 (/Od)，并开启基本运行时检查发现越界等异常 (/RTC1)
    $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:MSVC>>:/Zi /Od /RTC1>
)

# 添加 Release (发布) 模式专属的编译优化选项
target_compile_options(ImageLite PRIVATE

    # GCC 或 Clang，且为 Release 模式：开启 -O3 最高级别性能优化
    $<$<AND:$<CONFIG:Release>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-O3>

    # MSVC 且为 Release 模式：开启 /O2 速度优化，使生成的程序运行更快
    $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:MSVC>>:/O2>
)
# ===================================================

# 添加访问头文件的路径
target_include_directories(ImageLite PRIVATE
    PRIVATE libs/core/include
    PRIVATE libs/filters/include
)

```


```libs/core/CMakeLists.txt
# 使用函数封装创建库，简化代码
add_ImageLite_module_func(ImageLite_core TRUE
    src/core.cpp
    src/image.cpp
)

# 开启位置无关代码、隐藏内部实现符号
set_target_properties(ImageLite_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON # 相当于 GCC/Clang 中的 -fPIC 。作用：告诉编译器生成的机器码不使用绝对内存地址，而是使用相对地址。
    CXX_VISIBILITY_PRESET hidden # 相当于 GCC/Clang 中的 -fvisibility=hidden。作用：默认将库里面的所有函数、类（统称“符号”）都“藏”起来，不暴露给外部。
)

# 获取并打印 ImageLite_core 的符号可见性设置，验证是否正确应用了 CXX_VISIBILITY_PRESET
get_target_property(VISIBILITY ImageLite_core CXX_VISIBILITY_PRESET)
message("Visibility for ImageLite_core: ${VISIBILITY}")

# 根据构建类型（Debug 或 Release）动态设置 C++ 预编译宏：
# - Debug 模式：定义 IMAGELITE_DEBUG（用于开启调试代码）
# - Release 模式：定义 IMAGELITE_RELEASE（用于禁用调试特性，提升性能）
target_compile_definitions(ImageLite_core PRIVATE
    $<$<CONFIG:Debug>:IMAGELITE_DEBUG>
    $<$<CONFIG:Release>:IMAGELITE_RELEASE>
)

```

### 实践一个调试专用日志系统
**工程见[04_02_cmake](./04_02_cmake)**


```libs/core/CMakeLists.txt
# 使用函数封装创建库，简化代码
add_ImageLite_module_func(ImageLite_core TRUE
    src/core.cpp
    src/image.cpp
)

# 开启位置无关代码、隐藏内部实现符号
set_target_properties(ImageLite_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON # 相当于 GCC/Clang 中的 -fPIC 。作用：告诉编译器生成的机器码不使用绝对内存地址，而是使用相对地址。
    CXX_VISIBILITY_PRESET hidden # 相当于 GCC/Clang 中的 -fvisibility=hidden。作用：默认将库里面的所有函数、类（统称“符号”）都“藏”起来，不暴露给外部。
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


为调试版和发布版分离，设置不同的输出目录

```CMakeLists.txt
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
    # ===================================================
    # [高级用法：生成器表达式]
    # 相比全局指令 (如 set_directory_properties, add_compile_options) 更好，因为它的作用域被严格限制在当前的 target (${name})，不会污染其他目标。

    # 1. 设置编译器特定的基础警告级别
    # 语法说明：$<TARGET:RESULT>，如果 TARGET 的条件为真，则应用 RESULT
    target_compile_options(${name} PRIVATE
        $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra> # 如果编译器是 GCC，则添加 -Wall -Wextra
        $<$<CXX_COMPILER_ID:Clang>:-Wall -Wextra> # 如果编译器是 Clang，则添加 -Wall -Wextra
        $<$<CXX_COMPILER_ID:MSVC>:/W4> # 如果编译器是 MSVC，则添加 /W4 (警告级别4)
    )
    # 2. 设置不同操作系统的预编译宏定义 (Macros)
    target_compile_definitions(${name} PRIVATE
        $<$<PLATFORM_ID:Windows>:IMAGELITE_WINDOWS> # Windows 平台下定义宏 IMAGELITE_WINDOWS
        $<$<PLATFORM_ID:Linux>:IMAGELITE_LINUX> # Linux 平台下定义宏 IMAGELITE_LINUX
        $<$<PLATFORM_ID:Darwin>:IMAGELITE_MACOS> # macOS 平台下定义宏 IMAGELITE_MACOS
    )
    # 3. 设置 Debug (调试) 模式专属的编译选项
    # 语法说明：$<AND:条件1,条件2> 只有当两个条件都满足时，再应用后面的选项
    target_compile_options(${name} PRIVATE
        $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:GNU>>:-Wpedantic -g> # GCC且为Debug模式：开启严格语法检查并生成调试信息(-g)
        $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:Clang>>:-Wpedantic -g> # Clang且为Debug模式：开启严格语法检查并生成调试信息(-g)
        $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:MSVC>>:/Zi /Od> # MSVC且为Debug模式：生成完整调试信息(/Zi)并禁用优化(/Od)·
    )
    # 4. 设置 Release (发布) 模式专属的编译优化选项
    # 语法说明：$<OR:条件1,条件2> 满足任意一个条件即可
    target_compile_options(${name} PRIVATE

        # (GCC 或 Clang) 且为Release模式：开启 -O3 最大优化
        $<$<AND:$<CONFIG:Release>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-O3>

        # MSVC且为Release模式：开启 /O2 速度优化
        $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:MSVC>>:/O2>
    )

    # ===================================================
endfunction()

# 目录有点范围大，改用目标特定设置，使用目标编译选项功能
#set_directory_properties(PROPERTIES
#    COMPILE_OPTIONS "$<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>:-Wall;-Wextra>;
#    $<$<CXX_COMPILER_ID:MSVC>:/W4>"
#)

# 添加子模块，每个子模块有单独的 CMakeLists.txt
# add_subdirectory() 必须在 target_link_libraries() 之前，否则目标还不存在
add_subdirectory(libs/core)
add_subdirectory(libs/filters)

# 添加可执行文件
add_executable(ImageLite apps/cli/src/main.cpp)

# 设置可执行文件输出目录，区分 Debug 和 Release 模式
set_target_properties(ImageLite PROPERTIES
   RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/debug"
   RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/release"
)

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
add_custom_target(run # ALL # 加上 ALL , 任务会包含在每次”默认构建中“。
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

# ===================================================
# [高级用法：生成器表达式]
# CLI（命令行程序）专属的编译选项 - 仅限制并影响 ImageLite 这个可执行文件
# 即使我们的可执行文件链接了其他库，标记为私有编译选项也不会双向传递
target_compile_options(ImageLite PRIVATE

   # 为我们的应用程序代码启用额外的严格警告检查
   $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow> # GCC：开启各类安全预警检查 (如类型隐式转换、变量覆盖等)
   $<$<CXX_COMPILER_ID:Clang>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow> # Clang：同GCC
   $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX> # MSVC：开启/W4高级别警告，并且将所有警告视为错误(/WX)
)

# 添加 Debug (调试) 模式专属的编译选项
target_compile_options(ImageLite PRIVATE

    # GCC 或 Clang，且为 Debug 模式：生成调试信息 (-g) 并彻底关闭编译器优化 (-O0)，方便单步调试
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-g -O0>

    # MSVC 且为 Debug 模式：生成完整调试信息 (/Zi)，关闭优化 (/Od)，并开启基本运行时检查发现越界等异常 (/RTC1)
    $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:MSVC>>:/Zi /Od /RTC1>
)

# 添加 Release (发布) 模式专属的编译优化选项
target_compile_options(ImageLite PRIVATE

    # GCC 或 Clang，且为 Release 模式：开启 -O3 最高级别性能优化
    $<$<AND:$<CONFIG:Release>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-O3>

    # MSVC 且为 Release 模式：开启 /O2 速度优化，使生成的程序运行更快
    $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:MSVC>>:/O2>
)
# ===================================================

# 添加访问头文件的路径
target_include_directories(ImageLite PRIVATE
    PRIVATE libs/core/include
    PRIVATE libs/filters/include
)

```