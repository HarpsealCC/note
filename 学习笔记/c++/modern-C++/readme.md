# Modern C++ 学习笔记

目标：系统掌握 C++11/14/17/20/23 中面试与工程中最常用的现代特性，重点理解 **值类别与移动语义、RAII 与智能指针、lambda 与函数式风格、模板进阶（concepts/ranges）**。

环境：`g++ 11.4`，统一用 `-std=c++20 -Wall -Wextra -g` 编译。每章一个目录，包含：
- `readme.md`：概念笔记、要点、坑点、自测
- `example.cpp`：可编译运行的最小示例（建议手敲一遍）

## 学习路线

> 目标岗位：C++ 后端。`★` = 面试/工程必学，`☆` = 进阶选学，`△` = 了解即可。
> 函数式范式（lambda 高阶用法、函数组合、不可变风格等）独立在 [`../函数式编程/`](../函数式编程/readme.md)，这里只学语言特性本身。

- [ ] **01 值类别与右值引用** ★：lvalue/xvalue/prvalue、绑定规则、`std::move` 的本质（预备知识）
- [ ] **02 智能指针** ★（课程第一讲）：`unique_ptr`/`shared_ptr`/`weak_ptr`、控制块、`make_*`、循环引用、自定义删除器、`enable_shared_from_this`
- [ ] **RAII（独立模块）** ★：[`../RAII/readme.md`](../RAII/readme.md)——资源获取即初始化、RAII 封装 fd、scope guard、异常安全
- [ ] **03 移动语义与完美转发** ★：移动构造/移动赋值、`noexcept`、`std::forward`、万能引用与引用折叠
- [ ] **04 特殊成员函数** ★：Rule of 0/3/5、拷贝省略（RVO/NRVO）、`= default`/`= delete`
- [ ] **05 lambda 与 std::function** ★：捕获方式与生命周期陷阱、泛型 lambda、`std::function` 开销
- [ ] **06 constexpr 与编译期计算** ☆：`constexpr`/`consteval`/`if constexpr`、type traits（衔接 `../../c++_template/`）
- [ ] **07 模板进阶与 concepts** ☆：可变参数模板、SFINAE 到 concepts/requires 的演进
- [ ] **08 ranges 与算法** ☆：ranges 管道、views、算法与容器配合
- [ ] **09 常用新特性速查** ★：结构化绑定、`std::optional`/`variant`/`any`、`string_view`、`span`、`auto` 细则

> 学习顺序说明：虽然 `内存/` 和 `并发/` 是后续两块，但它们的很多实现依赖这里的移动语义、RAII、智能指针，先把这里吃透（RAII 已单独成为 `../RAII/` 模块）。
