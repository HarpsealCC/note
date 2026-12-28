# 网络编程

> 面向 C++ 后端 / 低延迟方向，对齐 `../学习计划.md` 第 7~8 周与里程碑 M5（mini 服务器）。  
> 前置：`../modern-C++/`（RAII、移动语义、lambda、`std::function`）+ `../并发/`（线程、`mutex`、线程池）。

## 路线图

| 章节 | 主题 | 核心内容 | 示例 | 状态 |
| --- | --- | --- | --- | --- |
| [01](01_socket基础/readme.md) | socket 基础 | TCP/UDP API、阻塞 echo、粘包、关闭语义 | `server.cpp` / `client.cpp` | ✅ 笔记 + 示例 |
| [02](02_io多路复用/readme.md) | I/O 多路复用 | select/poll/epoll、LT/ET、非阻塞读写 | `epoll_echo.cpp` | ⏳ 待补 |
| [03](03_非阻塞与协议处理/readme.md) | 非阻塞与协议处理 | 非阻塞 connect、读写缓冲、长度前缀协议、半包 | `framing_echo.cpp` | ⏳ 待补 |
| [04](04_Reactor单线程/readme.md) | 单线程 Reactor | EventLoop/Channel、eventfd 唤醒、定时器 | `reactor_echo.cpp` | ⏳ 待补 |
| [05](05_多线程Reactor/readme.md) | 多线程 Reactor | master-worker、跨线程投递、与线程池联动 | `multi_reactor.cpp` | ⏳ 待补 |
| [06](06_mini_server/readme.md) | mini server | muduo 风格封装 + 精简 HTTP + 压测验收 | 多文件项目 | ⏳ 待补 |

## 环境与构建

- 平台：Linux（epoll 绑定 Linux）
- 语言：C++17；只用标准库 + POSIX，**不引入第三方库**
- 构建：CMake ≥ 3.16

```bash
cd 学习笔记/c++/网络编程
cmake -S . -B build
cmake --build build -j
# 产物统一在 build/bin/

# 第 01 章示例：一个终端起 server，另一个终端跑 client
./build/bin/echo_server 12345
./build/bin/echo_client 127.0.0.1 12345 "hello"
```

新增章节示例时：在章节目录下加 `CMakeLists.txt`，再到根 `CMakeLists.txt` 里 `add_subdirectory(...)`。

## 章节约定

每章固定产出（沿用学习计划的三件套）：

1. `readme.md`：概念 / 关键 API / 坑点 / 自测题
2. 可运行示例：先看懂再手敲一遍
3. 自测作答：先不看答案

## 推荐资料

- **主线**：《Linux 高性能服务器编程》（游双）——中文、贴合本路线（epoll / Reactor / 线程池），跟 01~04 章配合看
- **API 参考**：《UNIX 网络编程 卷 1：套接字联网 API》（Stevens）——不要通读，按需查 socket 选项、阻塞/非阻塞语义
- **协议原理**：《TCP/IP 详解 卷 1》或《图解 TCP/IP》；小林 coding《图解网络》（免费，握手挥手 / 粘包 / TIME_WAIT 讲得通俗）
- **工程化（05~06 章再看）**：《Linux 多线程服务器编程》（陈硕，muduo）——`06_mini_server` 的参考设计，可对照源码看 EventLoop / Channel / TcpConnection
- **进阶了解**：`io_uring`（liburing 官方教程）、DPDK / 内核旁路概念——知悉即可，不投入大块时间
- **手册与工具**：`man 2 socket`、`man 7 tcp`、`man 7 epoll`；`strace`、`ss -tnp`、`tcpdump`；06 章压测用 `wrk` / `ab`

## 建议节奏

| 阶段 | 内容 | 产出 |
| --- | --- | --- |
| 01（1~2 天） | socket API、阻塞 echo、粘包与关闭语义 | 跑通 server/client，能讲清一次收发经过的 API |
| 02（2 天） | select/poll/epoll、LT/ET、非阻塞 | epoll echo，用 `nc`/`strace` 观察 |
| 03（2~3 天） | 非阻塞 connect、Buffer、长度前缀协议 | 支持半包/粘包的 echo |
| 04（3 天） | 单线程 Reactor + 定时器 + eventfd | 单线程 Reactor echo |
| 05（2~3 天） | 多线程 Reactor | one loop per thread 版本 |
| 06（3~4 天） | 封装 mini server + 精简 HTTP + 压测 | 对齐 M5，记录吞吐与 p99 延迟 |

> 建议每章学完在下方「进度」打勾。

## 进度

- [ ] 01 socket 基础
- [ ] 02 I/O 多路复用
- [ ] 03 非阻塞与协议处理
- [ ] 04 单线程 Reactor
- [ ] 05 多线程 Reactor
- [ ] 06 mini server（M5）
