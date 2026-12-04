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

### 使用FetchContent管理外部依赖
**工程见[05_01_cmake](./05_01_cmake)**

管理外部依赖是c++开发项目的最有挑战的环节之一，与内置包管理器的语言不同，c++传统上需要手动管理库文件，当前管理stb库的方式有若干缺陷
我们需要手动下载并且将库文件放置到项目中，更新库时需要手动替换文件，版本跟踪成为我们的责任，其他开发者需要准确遵循操作步骤。
cmake的FetchContent模块通过在配置时自动获取外部内容来解决这些问题

在core的`CMakeLists.txt`中添加使用`FetchContent`管理的相关代码
可以删除external目录了，现在只需要网络链接
```libs/core/CMakeLists.txt
# 用于自动从存储库中提取内容
include(FetchContent)

# 依赖集成会自动创建一下变量：
# - "stb_SOURCE_DIR" for code download
# - "stb_BINARY_DIR" for build output
# - "stb_POPULATED" bool flag for population status
FetchContent_Declare(
    stb # local identifier
    GIT_REPOSITORY https://github.com/nothings/stb.git # repo
    GIT_TAG 6b5799bae8a1fe3792691ef4b72ae26434c3e799 # 固定 commit（stb 无 tag），保证可复现
)
FetchContent_MakeAvailable(stb) # 下载并添加到构建中
# stb 没有自带 CMake 构建系统, 手动创建 stb_image 库并在下面链接给 ImageLite_core
add_library(stb_image INTERFACE)
target_include_directories(stb_image SYSTEM INTERFACE ${stb_SOURCE_DIR}) 


# 使用函数封装创建库，简化代码
add_ImageLite_module_func(ImageLite_core
    src/core.cpp
    src/image.cpp
)

# 必须将 stb_image 链接给 ImageLite_core，不然FetchContent抓取的 stb 库不会被正确链接。
target_link_libraries(ImageLite_core PRIVATE stb_image)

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
删除调用stb相关的function实现

```CMakeLists.txt
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.14) 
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
function(add_ImageLite_module_func name)
    # 创建库
    add_library(${name} STATIC
        ${ARGN}
    )

    # 链接头文件和依赖头文件
    target_include_directories(${name}
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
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

调整`add_ImageLite_module_func`·调用

```libs/filters/CMakeLists.txt
add_ImageLite_module_func(ImageLite_filters
    src/filters.cpp
)

target_link_libraries(ImageLite_filters
    PUBLIC ImageLite_core
)
```


#### FetchContent 下载到哪里

默认位置是 `${CMAKE_BINARY_DIR}/_deps`（本练习工程即 `build/_deps`）：

- `<name>-src`：下载下来的源码（git clone 后 checkout 到 `GIT_TAG`）
- `<name>-build`：该依赖的构建目录
- `<name>-subbuild`：CMake 内部执行下载/解压的临时工程

例如 stb：

```text
build/_deps/stb-src/stb_image.h
```

可以用 `-DFETCHCONTENT_BASE_DIR=...` 改变根目录，或用 `-DFETCHCONTENT_SOURCE_DIR_STB=/path/to/stb` 指向本地已有源码、跳过下载。删除 `build/` 后，下次配置会重新下载。


### 高级FetchContent选项
**工程见[05_02_cmake](./05_02_cmake)**
> 注意：从 CMake 3.30 开始，直接调用 `FetchContent_Populate()` 已被标记为废弃（策略 `CMP0169`），新项目应优先使用 `FetchContent_MakeAvailable()`。本节写法主要用于理解底层机制；在 `cmake_minimum_required(VERSION 3.14)` 下仍可运行，但配置时会出现 dev warning。


```libs/core/CMakeLists.txt
# 用于自动从存储库中提取内容
include(FetchContent)

# 依赖集成会自动创建一下变量：
# - "stb_SOURCE_DIR" for code download
# - "stb_BINARY_DIR" for build output
# - "stb_POPULATED" bool flag for population status
FetchContent_Declare(
    stb # local identifier
    GIT_REPOSITORY https://github.com/nothings/stb.git # repo
    GIT_TAG 6b5799bae8a1fe3792691ef4b72ae26434c3e799 # 固定 commit（stb 无 tag），保证可复现
)
# FetchContent_MakeAvailable(stb) # 下载并添加到构建中
FetchContent_GetProperties(stb)
if(NOT stb_POPULATED)
    FetchContent_Populate(stb)
    # stb 没有自带 CMake 构建系统, 手动创建 stb_image 库并在下面链接给 ImageLite_core
    add_library(stb_image INTERFACE)
    target_include_directories(stb_image SYSTEM INTERFACE ${stb_SOURCE_DIR})
endif()


# 使用函数封装创建库，简化代码
add_ImageLite_module_func(ImageLite_core
    src/core.cpp
    src/image.cpp
)

# 必须将 stb_image 链接给 ImageLite_core，不然FetchContent抓取的 stb 库不会被正确链接。
target_link_libraries(ImageLite_core PRIVATE stb_image)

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

### 平台特定集成
**工程见[05_03_cmake](./05_03_cmake)**
当构建像ImageLite这样的跨平台应用程序时，我们优势需要根据平台选择不同的库或者配置

- `WIN32`在Windows时为真
- `Apple`在macOs，iOS，TVOS，VisionOS，WatchOS时为真
- `Unix`在`Unix,Linux为真

在 `libs/core/include/imagelite/platform_info.h` 与 `libs/core/src/platform_info.cpp`文件中实现函数
使用了在CmakeLists.txt中设置的预处理定义

在main函数内添加include以及调用

```libs/core/CMakeLists.txt
# 用于自动从存储库中提取内容
include(FetchContent)

# 依赖集成会自动创建一下变量：
# - "stb_SOURCE_DIR" for code download
# - "stb_BINARY_DIR" for build output
# - "stb_POPULATED" bool flag for population status
FetchContent_Declare(
    stb # local identifier
    GIT_REPOSITORY https://github.com/nothings/stb.git # repo
    GIT_TAG 6b5799bae8a1fe3792691ef4b72ae26434c3e799 # 固定 commit（stb 无 tag），保证可复现
)
FetchContent_MakeAvailable(stb) # 下载并添加到构建中
# stb 没有自带 CMake 构建系统, 手动创建 stb_image 库并在下面链接给 ImageLite_core
add_library(stb_image INTERFACE)
target_include_directories(stb_image SYSTEM INTERFACE ${stb_SOURCE_DIR})


# 使用函数封装创建库，简化代码
add_ImageLite_module_func(ImageLite_core
    src/core.cpp
    src/image.cpp
    src/platform_info.cpp
)

# 必须将 stb_image 链接给 ImageLite_core，不然FetchContent抓取的 stb 库不会被正确链接。
target_link_libraries(ImageLite_core PRIVATE stb_image)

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

# 设置平台检测的宏定义
if(WIN32)
    target_compile_definitions(ImageLite_core PUBLIC IL_PLATFORM_WINDOWS=1)
    target_compile_definitions(ImageLite_core PUBLIC IL_PLATFORM_NAME="Windows")
elseif(APPLE)
    target_compile_definitions(ImageLite_core PUBLIC IL_PLATFORM_MACOS=1)
    target_compile_definitions(ImageLite_core PUBLIC IL_PLATFORM_NAME="macOS")
elseif(UNIX)
    target_compile_definitions(ImageLite_core PUBLIC IL_PLATFORM_LINUX=1)
    target_compile_definitions(ImageLite_core PUBLIC IL_PLATFORM_NAME="Linux")
else()
    target_compile_definitions(ImageLite_core PUBLIC IL_PLATFORM_UNKNOWN=1)
    target_compile_definitions(ImageLite_core PUBLIC IL_PLATFORM_NAME="Unknown")
endif()


```

### 查找库和包
开发跨平台应用程序时，我们经常会遇到这些情况：
- 库在不同的平台上安装路径各不相同
- 跨平台时名称或版本存在差异
- 某些库可能仅先windows或者unix系统使用，或者它们的api和行为因平台而异

cmake可以通过`find_library`和`find_package`命令处理这些事儿
当项目依赖通过FetchContent或者其他内置机制无法管理外部库时，这个命令很重要

总结一些最佳实践：
- 优先使用`find_package`而不是`find_library`来查找库，它能自动处理库的所有组件
- 将非必要的依赖设置为可选，允许用户在依赖不可用时禁用相关功能
- 提供清晰的反馈信息
- 为非常规路径提供提示，使用`package_root`或者其他提示参数帮助查找非标准路径的软件包
- 运用平台特定变量，根据不同平台设置不同的搜索路径或库名称
- 考虑捆绑小型依赖项，对于在某些平台上难以查找的库，可以考虑使用fetch_content
- 确保用户清楚需要安装哪些组件才能获得完整的功能


### 自动化构建任务
**工程见[06_01_cmake](./06_01_cmake)**
自动化代码生成`scripts/generate_formats.py`，该脚本会生成一个包含支持图像格式数组的c++头文件

`main.cpp`包含`imagelit/formats.h`

```
void print_supported_formats()
{
    std::cout << "ImageLite supports " << imagelite::FORMAT_COUNT << " formats:\n";
    for (const auto &format : imagelite::SUPPORTED_FORMATS)
    {
        std::cout << "- " << format.name << " (" << format.extension << "): "
                  << format.description << "\n";
    }
}

```

```CMakeLists.txt
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.14) 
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
function(add_ImageLite_module_func name)
    # 创建库
    add_library(${name} STATIC
        ${ARGN}
    )

    # 链接头文件和依赖头文件
    target_include_directories(${name}
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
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

# 链接 core 和 filter 库
target_link_libraries(ImageLite
    PRIVATE ImageLite_core
    PRIVATE ImageLite_filters
)

# 设置可执行文件输出目录，区分 Debug 和 Release 模式
set_target_properties(ImageLite PROPERTIES
   RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/debug"
   RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/release"
)

# 添加访问头文件的路径
target_include_directories(ImageLite PRIVATE
    libs/core/include
    libs/filters/include
    ${PROJECT_SOURCE_DIR}/libs/core/include
    ${CMAKE_BINARY_DIR}/include
)

# find_library: 用于在系统中查找未由 CMake 直接管理的库
# find_library(
# <variable>          # 必填：用于存储结果的变量名
# <library_name>      # 必填：要查找的库名称
# [PATHS paths..]     # 可选：指定搜索的特定路径
# [NO_DEFAULT_PATH]   # 可选：不使用系统默认搜索路径
# [REQUIRED]          # 可选：如果未找到则报错停止构建
# )

# find_package: 用于在系统中查找由 CMake 直接支持或配置的包（一组库）
# find_package(
# <PackageName>           # 必填：要查找的包名称 -> CMake 执行该命令后会设置相关的变量 (例: 包名为 PNG => 找到会带有定义变量 PNG_FOUND, PNG_INCLUDE_DIRS, PNG_LIBRARIES, PNG_VERSION)
# [version]               # 可选：要求的版本号
# [NO_DEFAULT_PATH]       # 可选：不使用系统默认搜索路径
# [REQUIRED]              # 可选：如果未找到则报错停止构建
# [COMPONENTS comp1...]   # 可选：指定要查找的具体组件
# )

# ----------------------------------------------------
# 自动化构建 (BUILD AUTOMATION)
# 使用 Python 脚本来生成一个头文件 (脚本位于 scripts/generate_formats.py)
# 查找 Python 解释器
find_package(Python REQUIRED COMPONENTS Interpreter)
message(STATUS "Python 解释器路径: ${Python_EXECUTABLE}")

# 为生成文件创建输出目录
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/include/imagelite)

# 生成 formats.h
add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/include/imagelite/formats.h
    COMMAND ${Python_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/generate_formats.py
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Generating supported image formats header..."
    VERBATIM
)

# 用target触发 formats.h 生成命令
add_custom_target(GenerateFormats ALL
    DEPENDS ${CMAKE_BINARY_DIR}/include/imagelite/formats.h 
)

# 确保 ImageLite 在编译前，formats.h 已经被生成
add_dependencies(ImageLite GenerateFormats)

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


```

### 管理构建配置

**工程见[06_02_cmake](./06_02_cmake)**

还有一些其他构建任务可以实现自动化：
- 资源编译
- 版本信息管理，根据git标签或其他版本信息生成版本头文件
- 文档生成，在构建过程中运行Doxygen等工具自动生成文档
- 静态分析，将代码检查工具或其他静态分析器集成到构建流程中

```CMakeLists.txt
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.14) 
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
function(add_ImageLite_module_func name)
    # 创建库
    add_library(${name} STATIC
        ${ARGN}
    )

    # 链接头文件和依赖头文件
    target_include_directories(${name}
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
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

# 链接 core 和 filter 库
target_link_libraries(ImageLite
    PRIVATE ImageLite_core
    PRIVATE ImageLite_filters
)

# 设置可执行文件输出目录，区分 Debug 和 Release 模式
set_target_properties(ImageLite PROPERTIES
   RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/debug"
   RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/release"
)

# 添加访问头文件的路径
target_include_directories(ImageLite PRIVATE
    libs/core/include
    libs/filters/include
    ${PROJECT_SOURCE_DIR}/libs/core/include
    ${CMAKE_BINARY_DIR}/include
)

# find_library: 用于在系统中查找未由 CMake 直接管理的库
# find_library(
# <variable>          # 必填：用于存储结果的变量名
# <library_name>      # 必填：要查找的库名称
# [PATHS paths..]     # 可选：指定搜索的特定路径
# [NO_DEFAULT_PATH]   # 可选：不使用系统默认搜索路径
# [REQUIRED]          # 可选：如果未找到则报错停止构建
# )

# find_package: 用于在系统中查找由 CMake 直接支持或配置的包（一组库）
# find_package(
# <PackageName>           # 必填：要查找的包名称 -> CMake 执行该命令后会设置相关的变量 (例: 包名为 PNG => 找到会带有定义变量 PNG_FOUND, PNG_INCLUDE_DIRS, PNG_LIBRARIES, PNG_VERSION)
# [version]               # 可选：要求的版本号
# [NO_DEFAULT_PATH]       # 可选：不使用系统默认搜索路径
# [REQUIRED]              # 可选：如果未找到则报错停止构建
# [COMPONENTS comp1...]   # 可选：指定要查找的具体组件
# )

# ----------------------------------------------------
# 自动化构建 (BUILD AUTOMATION)
# 使用 Python 脚本来生成一个头文件 (脚本位于 scripts/generate_formats.py)
# 查找 Python 解释器
find_package(Python REQUIRED COMPONENTS Interpreter)
message(STATUS "Python 解释器路径: ${Python_EXECUTABLE}")

# 为生成文件创建输出目录
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/include/imagelite)

# 生成 formats.h
add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/include/imagelite/formats.h
    COMMAND ${Python_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/generate_formats.py
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Generating supported image formats header..."
    VERBATIM
)

# 用target触发 formats.h 生成命令
add_custom_target(GenerateFormats ALL
    DEPENDS ${CMAKE_BINARY_DIR}/include/imagelite/formats.h 
)

# 确保 ImageLite 在编译前，formats.h 已经被生成
add_dependencies(ImageLite GenerateFormats)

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

# <--编译自动化-->
# cmake -B build 默认构建类型为空
# 下方设置如果没有指定构建类型，则使用 Release 模式
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose build type: Debug Release RelWithDebInfo MinSizeRel" FORCE)
endif()

# 打印当前的变异类型
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
```


### 自动化测试
**工程见[06_03_cmake](./06_03_cmake)**

将CTest集成

```CMakeLists.txt
# 声明所需要的cmake最低版本
cmake_minimum_required(VERSION 3.24) 
# 项目名称、版本和描述
project(
    ImageLite
    VERSION 1.0.2
    DESCRIPTION "Simple image processing library and tool built with C++ and CMake"
)


# 设置开启测试
# 可在 cmake -B build -DIMAGELITE_BUILD_TESTS=ON/OFF 来启用或禁用测试构建
option(IMAGELITE_BUILD_TESTS "Build the test suite" ON)

# 激活 CTest 支持
if(IMAGELITE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


# 设置CMake编译最终程序的输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
# 设置图片存放目录
set(SAMPLE_IMAGES_DIR ${PROJECT_SOURCE_DIR}/sample_images)


# 定义函数封装子模块代码
function(add_ImageLite_module_func name)
    # 创建库
    add_library(${name} STATIC
        ${ARGN}
    )

    # 链接头文件和依赖头文件
    target_include_directories(${name}
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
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

# 链接 core 和 filter 库
target_link_libraries(ImageLite
    PRIVATE ImageLite_core
    PRIVATE ImageLite_filters
)

# 设置可执行文件输出目录，区分 Debug 和 Release 模式
set_target_properties(ImageLite PROPERTIES
   RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/debug"
   RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/release"
)

# 添加访问头文件的路径
target_include_directories(ImageLite PRIVATE
    libs/core/include
    libs/filters/include
    ${PROJECT_SOURCE_DIR}/libs/core/include
    ${CMAKE_BINARY_DIR}/include
)

# find_library: 用于在系统中查找未由 CMake 直接管理的库
# find_library(
# <variable>          # 必填：用于存储结果的变量名
# <library_name>      # 必填：要查找的库名称
# [PATHS paths..]     # 可选：指定搜索的特定路径
# [NO_DEFAULT_PATH]   # 可选：不使用系统默认搜索路径
# [REQUIRED]          # 可选：如果未找到则报错停止构建
# )

# find_package: 用于在系统中查找由 CMake 直接支持或配置的包（一组库）
# find_package(
# <PackageName>           # 必填：要查找的包名称 -> CMake 执行该命令后会设置相关的变量 (例: 包名为 PNG => 找到会带有定义变量 PNG_FOUND, PNG_INCLUDE_DIRS, PNG_LIBRARIES, PNG_VERSION)
# [version]               # 可选：要求的版本号
# [NO_DEFAULT_PATH]       # 可选：不使用系统默认搜索路径
# [REQUIRED]              # 可选：如果未找到则报错停止构建
# [COMPONENTS comp1...]   # 可选：指定要查找的具体组件
# )

# ----------------------------------------------------
# 自动化构建 (BUILD AUTOMATION)
# 使用 Python 脚本来生成一个头文件 (脚本位于 scripts/generate_formats.py)
# 查找 Python 解释器
find_package(Python REQUIRED COMPONENTS Interpreter)
message(STATUS "Python 解释器路径: ${Python_EXECUTABLE}")

# 为生成文件创建输出目录
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/include/imagelite)

# 生成 formats.h
add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/include/imagelite/formats.h
    COMMAND ${Python_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/generate_formats.py
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Generating supported image formats header..."
    VERBATIM
)

# 用target触发 formats.h 生成命令
add_custom_target(GenerateFormats ALL
    DEPENDS ${CMAKE_BINARY_DIR}/include/imagelite/formats.h 
)

# 确保 ImageLite 在编译前，formats.h 已经被生成
add_dependencies(ImageLite GenerateFormats)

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

# <--编译自动化-->
# cmake -B build 默认构建类型为空
# 下方设置如果没有指定构建类型，则使用 Release 模式
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose build type: Debug Release RelWithDebInfo MinSizeRel" FORCE)
endif()

# 打印当前的构建类型
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
```

```tests/CMakeLists.txt
# ===================================================
# 测试运行指南 (使用 CTest 命令行)
# ===================================================
# 运行所有测试:                     ctest --test-dir build
# 运行所有测试并输出详细日志:         ctest --test-dir build -V
# 运行指定名称的测试 (包含 Core):    ctest --test-dir build -R Core
# 运行指定标签的测试 (如 fast 标签):  ctest --test-dir build -L fast

# ===================================================
# 1. 引入测试依赖 (Google Test)
# ===================================================
# 最佳实践：使用 FetchContent 自动下载并在项目中静态编译 GTest。
# 这样不需要手动安装，还能彻底解决 macOS 下烦人的 dyld 动态库找不到的问题！
include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# 配置 GTest
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# ===================================================
# 2. 定义测试目标：Core (核心模块) Tests
# ===================================================
add_executable(core_tests
    core_tests/test_image.cpp
    core_tests/test_core.cpp
)

# 链接核心库与 GTest
target_link_libraries(core_tests
    PRIVATE
        ImageLite_core
        gtest
        gtest_main
)

# ===================================================
# 3. 定义测试目标：Filters (滤镜模块) Tests
# ===================================================
add_executable(filters_tests
    filters_tests/test_filters.cpp
)

# 链接核心库、滤镜库与 GTest
target_link_libraries(filters_tests
    PRIVATE
    ImageLite_core
    ImageLite_filters
    gtest
    gtest_main
)

# ===================================================
# 4. 注册测试并设置属性
# ===================================================
# 向 CTest 注册这两个测试目标
add_test(NAME CoreTests COMMAND core_tests)
add_test(NAME FiltersTests COMMAND filters_tests)

# 设置测试超时时间
set_tests_properties(CoreTests PROPERTIES
    TIMEOUT 10 # 如果核心测试耗时超过 10 秒则视为失败
)

# 给测试分类打标签 (方便使用 ctest -L <label> 过滤执行)
set_tests_properties(CoreTests PROPERTIES
    LABELS "core;fast"
)

set_tests_properties(FiltersTests PROPERTIES
    LABELS "filters"
)
```
> 注意：本节 `tests/CMakeLists.txt` 使用了 `DOWNLOAD_EXTRACT_TIMESTAMP`（需要 CMake ≥ 3.24），所以 06_03 的 `cmake_minimum_required` 相应提升到了 3.24。


### 持续集成(CI)注意事项

**工程见[06_04_cmake](./06_04_cmake)**

添加`.github/workflows/cmake-ci.yml`文件能在github上的ci跑

#### 文件位置

GitHub 只会读取**仓库根目录** `.github/workflows/` 下的 YAML；放在子目录（比如 `06_04_cmake/.github/workflows/`）不会被执行。本工程里保留的那份是示例，实际使用时复制到仓库根目录。

#### YAML 内容说明

```yaml
name: Build and Test            # Actions 页面显示的工作流名称

on:
  push:
    branches: [ master ]        # 本仓库默认分支是 master；写 main 不会触发
    paths:                      # 只有这些路径变化时才触发
      - "学习笔记/工程构建/cmake/06_04_cmake/**"
      - ".github/workflows/cmake-ci.yml"
  pull_request:
    branches: [ master ]
    paths:
      - "学习笔记/工程构建/cmake/06_04_cmake/**"
      - ".github/workflows/cmake-ci.yml"
  workflow_dispatch:            # 支持在 Actions 页面手动运行

jobs:
  build:
    runs-on: ubuntu-latest      # 使用 GitHub 托管的 Ubuntu 环境

    defaults:
      run:
        working-directory: "学习笔记/工程构建/cmake/06_04_cmake"
        # 关键：工程不在仓库根目录，所有 run 步骤都在这个目录下执行

    steps:
      - name: Checkout
        uses: actions/checkout@v4       # 拉取仓库代码

      - name: Show toolchain versions
        run: |
          cmake --version
          c++ --version
          python3 --version
        # 打印环境版本，方便排查问题，不是必须

      - name: Configure
        run: cmake -B build -S . -DIMAGELITE_BUILD_TESTS=ON
        # 不指定 CMAKE_BUILD_TYPE 时，工程按 06_02 的逻辑默认 Release

      - name: Build
        run: cmake --build build

      - name: Run Tests
        run: ctest --test-dir build --output-on-failure
```

#### 注意事项

- `branches` 必须和仓库默认分支一致（当前是 `master`）。
- 必须设置 `working-directory`，否则 `cmake -B build` 会在仓库根目录找不到 `CMakeLists.txt`。
- 不需要 `apt install libgtest-dev`：测试里的 GoogleTest 由 `FetchContent` 下载。
- 不需要 `apt install cmake`：Runner 自带 CMake；apt 源里的版本可能低于 3.24，反而会让 `DOWNLOAD_EXTRACT_TIMESTAMP` 报错。
- `paths` 让 workflow 只在 06_04 或 workflow 本身变化时触发；`workflow_dispatch` 支持手动运行。
- 第一次跑 CI 时遇到过：`scripts/generate_formats.py` 没有被提交，报错
  `can't open file '.../scripts/generate_formats.py'`。原因是根 `.gitignore` 白名单没有放行 `*.py`；加上 `!*.py` 并提交脚本即可。
- 如果 workflow 里保留 `Run` 步骤，还需要提交 `sample_images/input.jpg`（`.gitignore` 加 `!*.jpg`），否则运行时找不到输入图片。
- 验证通过后，根目录的 workflow 已删除，工程目录下只保留示例文件。