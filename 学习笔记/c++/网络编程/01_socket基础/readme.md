# 01 Socket 基础

> 目标：用最朴素的阻塞式 API 跑通一次完整的 TCP 通信，理解 socket 编程的基本步骤、字节流特性与关闭语义。  
> 示例：`server.cpp`（阻塞 echo server）+ `client.cpp`（阻塞 echo client）。

## 1. 核心模型

TCP 服务端固定流程：

```text
server: socket() -> bind() -> listen() -> accept() -> recv()/send() ... -> close()
                         │                    │
                         └ 监听 fd            └ 每个连接一个新的 conn_fd
client: socket() -> connect() ──────────────> 三次握手机制由内核完成 -> send()/recv() ... -> close()
```

两个容易混淆的点：

- `listen_fd` 只负责"接新连接"，整个进程生命周期有效；`accept` 返回的 `conn_fd` 才代表某条具体连接，连接关闭时 `close(conn_fd)`，`listen_fd` 继续监听
- 三次握手由**内核**完成：客户端 `connect()` 发出 SYN，收到 SYN-ACK 后返回；服务端握手完成后连接进入 accept 队列，`accept()` 只是把队头连接取出来

## 2. 关键 API

| API | 作用 | 要点 |
| --- | --- | --- |
| `socket(AF_INET, SOCK_STREAM, 0)` | 创建 TCP socket | 返回 fd；`SOCK_DGRAM` 是 UDP |
| `bind(fd, addr, len)` | 绑定本机 IP + 端口 | 服务端必需；`INADDR_ANY`（0.0.0.0）表示所有网卡 |
| `listen(fd, backlog)` | 进入监听状态 | backlog 是已完成连接队列上限，一般用 `SOMAXCONN` |
| `accept(fd, &addr, &len)` | 取出一个已建立连接 | 返回新 fd；后两个参数可以传 `nullptr` 不关心对端地址 |
| `connect(fd, addr, len)` | 主动发起连接 | 阻塞到握手完成（或失败） |
| `send(fd, buf, n, flags)` | 发送字节 | **可能只发出去一部分**，返回实际发送字节数 |
| `recv(fd, buf, n, flags)` | 接收字节 | 返回 0 表示对端关闭写端（EOF），不是错误 |
| `shutdown(fd, SHUT_WR)` | 半关闭 | 只关闭写方向（发 FIN），仍可读 |
| `close(fd)` | 关闭 fd | 释放本端引用，对端收到 EOF / RST |

地址与字节序：

- `sockaddr_in`：`sin_family = AF_INET`；IP 用 `inet_pton` 转成网络字节序；端口用 `htons`
- 网络字节序是大端，本机（x86）是小端，端口/IP 必须用 `htons` / `htonl` / `ntohs` / `ntohl` 转换
- `inet_ntop` 把收到的二进制 IP 转成可读字符串（打印对端地址用）
- 示例只支持 IPv4 字面量地址；需要域名解析时用 `getaddrinfo`（后续章节按需补）

## 3. 示例运行

```bash
cd 学习笔记/c++/网络编程
cmake -S . -B build && cmake --build build -j

# 终端 1：启动服务端（默认端口 12345）
./build/bin/echo_server 12345

# 终端 2：启动客户端，发一句话，打印服务端回显
./build/bin/echo_client 127.0.0.1 12345 "hello, network!"
# 输出：hello, network!

# 也可以用 nc 直接当客户端交互（Ctrl-D 关闭写端）
nc 127.0.0.1 12345
```

观察工具：

```bash
strace -f -e trace=network ./build/bin/echo_server 12345   # 看 socket/bind/listen/accept/recv 调用
ss -tnp | grep 12345                                       # 看连接状态（ESTABLISHED / TIME_WAIT）
tcpdump -i lo port 12345 -nn                               # 看真实报文（需 root）
```

## 4. 字节流：粘包与半包

TCP 提供的是**有序字节流**，没有消息边界：

- 一次 `send(100)` 可能对应对端两次 `recv`（半包），也可能和后面几次 `send` 合并成一次 `recv` 收到（粘包）
- 示例是原始回显协议，回显按字节原样返回，所以不涉及拆包；**业务协议必须自己在应用层定界**：长度前缀 / 分隔符（如 `\r\n`）/ 定长
- 发送侧：`send` 返回值可能小于请求长度（内核发送缓冲区满），必须循环发完（见 `send_all`），并处理 `EINTR`
- 接收侧：在示例里不用拼包（直接回显），但真实服务端要维护每个连接的接收缓冲区

## 5. 关闭语义与常见坑

- **`recv` 返回 0**：对端调用了 `close` / `shutdown(SHUT_WR)`，表示没有更多数据；不是错误，不要重试
- **`close` vs `shutdown`**：`close` 关闭整个 fd（读写都关闭，引用计数归零时发 FIN，若接收缓冲区还有未读数据则可能发 RST）；`shutdown(SHUT_WR)` 只发 FIN 并允许继续读——客户端"发完再收"就靠它
- **TIME_WAIT**：主动关闭方进入 `TIME_WAIT`，持续 2MSL，期间四元组不可重用且端口被占用；`SO_REUSEADDR` 允许服务端重启时立即 `bind` 处于 `TIME_WAIT` 的端口
- **SIGPIPE**：向已被对端关闭的连接 `send`，默认会触发 `SIGPIPE` 直接杀掉进程。处理方式：`signal(SIGPIPE, SIG_IGN)` 全局忽略，或 `send` 时带 `MSG_NOSIGNAL` 只影响本次调用（库代码常用后者）
- **`EINTR`**：`accept`/`recv`/`send` 被信号打断会返回 -1 且 `errno == EINTR`，必须重试
- **端口忘记 `htons`**：小端机上不转换会 bind 到错误端口，表现为客户端连不上
- **示例的局限**：单线程阻塞模型，`echo_loop` 处理一个连接时无法 `accept` 下一个。第二个客户端 `connect` 仍可能成功（内核 backlog 排队），但收不到回显，直到第一个连接关闭——这正是 02 章 epoll 要解决的问题
- 示例用裸 fd + `close`，后续章节会按 `../modern-C++/` 的 RAII 风格封装 fd

## 6. 自测题

1. 为什么 `listen_fd` 和 `accept` 返回的 `conn_fd` 要分开？`close(conn_fd)` 会影响其他连接吗？
2. `send` 返回成功但返回值小于请求长度，说明什么？应该怎么处理？
3. `recv` 返回 0 和返回 -1 分别代表什么？
4. `close(fd)` 和 `shutdown(fd, SHUT_WR)` 有什么区别？客户端发完数据后想继续读回显，应该用哪个？
5. 故意不加 `SO_REUSEADDR`，先 Ctrl-C 杀掉 server 再立刻重启，可能遇到什么错误？为什么？
6. 服务端 `send` 到一个已经被客户端关闭的连接，会发生什么？有哪两种处理方式？
7. 启动 `echo_server` 后开两个终端分别 `nc 127.0.0.1 12345`，第二个终端能连上但不回显，为什么？

### 参考答案

1. 监听 fd 标识"监听套接字"，只用于 `accept` 新连接，贯穿进程生命周期；`conn_fd` 标识一条具体连接，由 `accept` 为每条连接单独创建，`close(conn_fd)` 只关闭该连接，监听 fd 不受影响。
2. 内核发送缓冲区空间不足，这次只写入了一部分；要把剩余的字节循环发送直到发完，每次处理 `EINTR` 和出错/返回 0 的情况。
3. 返回 0 表示对端关闭了写端（EOF），本端读方向没有更多数据，属于正常结束；返回 -1 是错误（`EINTR` 应重试，其他 errno 如 `ECONNRESET` 表示连接异常）。
4. `close` 关闭整个 fd（读、写都关闭），引用计数归零后发 FIN；`shutdown(SHUT_WR)` 只发 FIN 关闭写方向，读方向仍可接收数据；客户端"发完再收"用 `shutdown(SHUT_WR)`。
5. 报 `bind: Address already in use`。例子：有连接时 Ctrl-C 杀掉 server，server 作为主动关闭方，该连接在服务端侧进入 `TIME_WAIT`（持续 2MSL），端口仍被占用；不设 `SO_REUSEADDR` 时 `bind` 失败，设置后允许绑定该端口。
6. 第一次 `send` 可能写入成功（TCP 异步发送），随后对端回 RST，后续再 `send` 返回 -1 `EPIPE` 并给进程发 `SIGPIPE`；默认 `SIGPIPE` 终止进程。处理方式：全局 `signal(SIGPIPE, SIG_IGN)`，或 `send` 用 `MSG_NOSIGNAL`，并检查 send 返回值处理 `EPIPE`。
7. 服务端是单线程阻塞模型，阻塞在第一个连接的 `recv` 上，没有调用 `accept`。第二个客户端的握手由内核完成并排在 accept 队列里（backlog 足够时 `connect` 成功），但服务端要等第一个连接关闭、`echo_loop` 返回并 `close(conn_fd)` 后才会 `accept` 它。

## 参考

- `../readme.md` 推荐资料：游双《Linux 高性能服务器编程》第 1~2 章；`man 2 socket`、`man 2 accept`、`man 7 tcp`
