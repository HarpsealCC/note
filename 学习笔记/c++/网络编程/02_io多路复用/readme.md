# 02 I/O 多路复用（select / poll / epoll）

> 状态：⏳ 待展开（示例 `epoll_echo.cpp` 待补）  
> 目标：让单线程同时管理多个连接，解决 01 章阻塞单连接的瓶颈。

## 学习目标

- 理解 I/O 多路复用解决什么问题：一个线程等待多个 fd 上的就绪事件
- 掌握 `epoll_create1` / `epoll_ctl` / `epoll_wait` 和 `epoll_event`
- 说清水平触发（LT）与边缘触发（ET）的区别，以及 ET 的硬性要求
- 会用非阻塞 fd（`fcntl O_NONBLOCK`）并正确处理 `EAGAIN`/`EINTR`

## 内容大纲

- [ ] select / poll / epoll 对比：fd 数量上限、每次调用是否重复拷贝/遍历、就绪通知方式
- [ ] epoll API：`epoll_create1`、`epoll_ctl`（ADD/MOD/DEL）、`epoll_wait`、`EPOLLIN`/`EPOLLOUT`/`EPOLLERR`/`EPOLLHUP`、`epoll_data.ptr`
- [ ] LT vs ET：
  - LT：只要缓冲区里还有数据，每次 `epoll_wait` 都会通知，编程简单
  - ET：只在新事件到来/状态变化时通知一次，必须循环读到 `EAGAIN`，否则可能永远收不到通知
  - ET 必须配合非阻塞 fd，否则循环读会阻塞在 `recv`
- [ ] 非阻塞读写：`EAGAIN`/`EWOULDBLOCK` 表示"暂时没数据/暂时发不出去"，不是错误
- [ ] `EPOLLOUT` 使用原则：默认只监听 `EPOLLIN`；只有在有数据待发送且上次没发完时才临时 `MOD` 加上 `EPOLLOUT`，发完立刻去掉，否则会 busy loop
- [ ] 示例：`epoll_echo.cpp` —— 单线程 epoll echo server，支持 LT / ET 两种模式切换（对比实验：`nc` 并发连接 + `strace` / `perf` 观察）
- [ ] 用 `accept` 新连接的 `conn_fd` 也要设为非阻塞（ET 模式下接新连接要循环 `accept` 到 `EAGAIN`）

## 常见坑点（待补）

- ET 模式忘记设 `O_NONBLOCK` → 循环读卡死
- 关闭连接后忘记 `epoll_ctl(DEL)`（关闭 fd 会自动从 epoll 移除，但引用计数/多线程下有坑，见 04 章）
- 对端关闭时事件可能带 `EPOLLIN`，`recv` 返回 0 要主动清理连接
- `accept` 返回 `EMFILE`/`ENFILE`（fd 耗尽）时不要直接退出或空转
- `epoll_wait` 返回 -1 时处理 `EINTR`

## 自测题（待填）

1. LT 和 ET 的核心区别是什么？ET 的"循环读到 EAGAIN"为什么是必须的？
2. 为什么 EPOLLOUT 不能一直注册在 `epoll_ctl` 里？
3. 非阻塞 `recv` 返回 -1 且 `errno == EAGAIN` 说明什么？
4. `epoll_data` 用 `fd` 字段还是 `ptr` 字段保存连接对象？各自的限制是什么？

## 参考

- 游双《Linux 高性能服务器编程》第 8、9 章；`man 7 epoll`
