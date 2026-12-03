# CMake target（目标）详解

> 一句话：target 是 CMake 构建依赖图中的一个"节点"，描述**要构建/执行什么**，以及**别人如何使用它**。现代 CMake 的核心思想就是 target-based（以目标为中心）。

## 1. target 是什么

一个 target 通常包含：

- **名字**：同一构建树中必须唯一，例如 `mylib`、`app`；区分大小写
- **类型**：可执行文件、静态库、动态库、接口库、自定义目标等
- **属性**：源文件、输出名、编译标准、包含目录、编译定义、链接库等
- **依赖关系**：通过 `target_link_libraries()`、`add_dependencies()` 等形成构建图
- **使用要求**：通过 `PUBLIC` / `INTERFACE` 属性传递给依赖它的 target

target 不一定对应一个真实文件。接口库、别名目标、导入目标、自定义目标都可能没有自己的构建产物。

现代 CMake 的核心思想是**围绕 target 声明**源文件、编译选项、包含目录、链接依赖和使用要求，而不是用全局的 `include_directories()`、`link_libraries()` 去影响整个目录。

## 2. 常见 target 类型

| 创建方式 | 含义 |
|---|---|
| `add_executable(app main.cpp)` | 可执行文件目标 |
| `add_library(mylib STATIC ...)` | 静态库目标 |
| `add_library(mylib SHARED ...)` | 动态库目标 |
| `add_library(mylib OBJECT ...)` | 对象库，只编译不归档/链接 |
| `add_library(mylib INTERFACE)` | 接口库，通常用于 header-only 库或纯使用要求 |
| `add_custom_target(...)` | 自定义目标，执行命令，不一定产生文件 |
| `add_library(ns::mylib ALIAS mylib)` | 别名目标，只提供另一个名字 |
| IMPORTED target | 导入目标，表示外部已存在的库/可执行文件，不由当前项目构建 |

例如 `find_package(Threads)` 得到的 `Threads::Threads` 通常就是一个导入目标。

## 3. target 的两类属性：构建自己 vs 传给消费者

这是理解现代 CMake 的关键。一个库 target 既需要描述：

1. **我自己怎么构建**：源文件、私有包含目录、私有编译选项等；
2. **别人链接我时需要知道什么**：公开头文件目录、公开编译定义、公开依赖库等。

对应到 `target_include_directories()`、`target_compile_definitions()`、`target_link_libraries()` 等命令，有三种传播方式：

| 关键字 | 自己构建时生效 | 传给消费者 |
|---|---|---|
| `PRIVATE` | ✅ | ❌ |
| `PUBLIC` | ✅ | ✅ |
| `INTERFACE` | ❌ | ✅ |

```cmake
add_library(math STATIC math.cpp)
target_include_directories(math PUBLIC include)
target_compile_features(math PUBLIC cxx_std_17)

add_executable(app main.cpp)
target_link_libraries(app PRIVATE math)
```

这里：

- `math` 是一个库 target；
- `app` 是一个可执行 target；
- `app` 链接 `math` 后，会自动获得 `math` 的 PUBLIC 包含目录和 C++17 要求；
- 构建图中存在依赖：`app -> math`。

## 4. target 是构建图节点

CMake 配置阶段会把 target 之间的依赖关系整理成图，生成器再把它转成 Makefile、Ninja、Visual Studio 工程等。

```cmake
add_library(a ...)
add_library(b ...)
target_link_libraries(b PRIVATE a)

add_executable(app ...)
target_link_libraries(app PRIVATE b)
```

形成的依赖大致是：

```text
app -> b -> a
```

构建顺序、链接关系、使用要求传播都围绕这些 target 展开。

> 注意：这里用 `PRIVATE` 只是因为这个抽象例子里 `a` 没有出现在 `b` 的公开头文件中。如果 `b` 的公开头文件包含了 `a` 的头文件、或暴露了 `a` 的类型，就必须改成 `PUBLIC`（见第 3 节），否则只链接 `b` 的使用者在编译时会找不到 `a` 的头文件。ImageLite 的 `filters -> core` 正是后一种情况，所以它用的是 `PUBLIC`。
>
> 另外，`PRIVATE` 只是不传播"编译期使用要求"，并不会阻止最终链接：静态库的私有依赖仍会参与最终链接，所以 `app -> b -> a` 的构建图和构建顺序依然成立。

## 5. 几个容易混淆的点

- **target 不是变量**：它是 CMake 管理的构建实体，有名字和属性。
- **target 不是目录**：目录作用域会影响某些命令，但 target 名字在同一构建树中唯一。
- **target 不一定有输出文件**：`INTERFACE`、`ALIAS`、`IMPORTED`、`add_custom_target` 都可能没有当前项目生成的文件。
- **`add_custom_command()` 不是 target**：它是生成规则；`add_custom_target()` 才是 target。
- **别名目标不能修改**：`ALIAS` 只是只读别名，常用于形成 `命名空间::名字` 的命名风格。
- **导入目标不参与构建**：它只描述外部已有产物，供本项目链接和使用。

## 6. 在 ImageLite 中的对照

```text
ImageLite (可执行)
├── ImageLite_filters (静态库)
│    └── ImageLite_core (静态库)      ← link PUBLIC
│         └── stb_image (INTERFACE)  ← link PRIVATE
└── ImageLite_core
```

- `ImageLite_core`、`ImageLite_filters`：`add_library(... STATIC)` 创建的库 target
- `stb_image`：`add_library(stb_image INTERFACE)`，没有源码，只携带 include 路径
- `ImageLite`：`add_executable` 创建的可执行 target，是最终消费者
- `GenerateFormats`：`add_custom_target` 创建的自定义 target，负责生成 `formats.h`
- core 的公开头文件（`image.h`）被 filters 的公开头文件包含，所以 filters 链接 core 用 `PUBLIC`
- stb 只在 core 的 `.cpp` 中使用，不暴露给下游，所以用 `PRIVATE`

## 7. 速查

| 场景 | include / link 用哪个 |
|---|---|
| 可执行文件（没有下游） | `PRIVATE` |
| 库的公开头文件目录 | `PUBLIC` |
| 库的内部实现目录/依赖 | `PRIVATE` |
| 纯头文件库 | `INTERFACE` |

> 判断标准：**这个设置是"只有我自己编译需要"，还是"用我的人也需要"？** 只有自己 → `PRIVATE`；只有别人 → `INTERFACE`；两者都要 → `PUBLIC`。
