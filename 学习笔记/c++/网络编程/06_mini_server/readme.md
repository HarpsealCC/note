# 06 mini server

> 状态：⏳ 待展开（多文件项目待补）  
> 目标：把 02~05 章组件沉淀成一个可运行的 mini 网络库 / 服务器，完成 `../学习计划.md` 里程碑 M5。

## 学习目标

- 独立完成一个 muduo 风格的小型网络服务器：Reactor + 线程池 + 协议解析
- 能对服务器做基本压测和性能度量（吞吐、p50/p99/p999 延迟）
- 能定位网络程序的常见问题（连接泄漏、内存增长、fd 耗尽）

## 项目结构（拟定）

```text
06_mini_server/
├── CMakeLists.txt
├── readme.md
├── include/ 或直接平铺：
│   ├── EventLoop.h/.cpp        # 事件循环（04 章）
│   ├── Channel.h/.cpp          # fd 事件封装
│   ├── Poller.h/.cpp           # epoll 封装
│   ├── Buffer.h/.cpp           # 读写缓冲区（03 章）
│   ├── EventLoopThread.h/.cpp  # IO 线程（05 章）
│   ├── EventLoopThreadPool.h/.cpp
│   ├── TcpConnection.h/.cpp    # 连接对象、shared_ptr 生命周期
│   ├── TcpServer.h/.cpp        # 管理 Acceptor + 连接表
│   ├── TimerQueue.h/.cpp       # 定时器
│   ├── HttpRequest/HttpResponse/HttpContext  # 精简 HTTP 解析（可选）
│   └── Logger.h/.cpp           # 轻量日志
├── echo_server.cpp             # 验收一：epoll + 线程池 echo
└── http_server.cpp             # 验收二：精简 HTTP（GET /hello -> 200 OK）
```

## 内容大纲 / TODO

- [ ] 合并 04/05 章单文件组件为独立头文件/源文件，理顺依赖
- [ ] `TcpServer` 对外接口：
  ```cpp
  TcpServer server(&loop, InetAddress("0.0.0.0", 8080), "mini");
  server.set_connection_callback(on_conn);
  server.set_message_callback(on_msg);
  server.set_thread_num(4);
  server.start();
  loop.loop();
  ```
- [ ] 连接生命周期：`shared_ptr<TcpConnection>` + `weak_ptr` 回调；连接断开后从管理表移除并安全析构
- [ ] 定时器：空闲连接超时踢出（用 TimerQueue 或 `timerfd`）
- [ ] 精简 HTTP：
  - 解析请求行 + headers + 可选 body（状态机处理半包）
  - 响应固定路由（如 `/hello` 返回 `200 OK`），支持 `Connection: keep-alive` / `close`
  - 非阻塞发送 + output buffer（03 章）
- [ ] 优雅退出：SIGINT/SIGTERM 后停止 loop、线程 join、关闭所有连接
- [ ] 与 `../并发/` 线程池联动：耗时业务处理投递到线程池，完成后 `queue_in_loop` 回 IO 线程发送响应
- [ ] 验收与压测：
  - [ ] `cmake --build build` 无警告（`-Wall -Wextra -Wpedantic -Wshadow`）
  - [ ] ASan 跑 echo 压测无报错：`-DCMAKE_CXX_FLAGS="-fsanitize=address -g"`
  - [ ] TSan 跑多线程版本无数据竞争：`-DCMAKE_CXX_FLAGS="-fsanitize=thread -g"`
  - [ ] `wrk -t4 -c200 -d10s http://127.0.0.1:8080/hello` 记录 QPS 与延迟
  - [ ] `ss -tan state time-wait | wc -l` 观察连接状态；`ls /proc/<pid>/fd | wc -l` 观察 fd 是否泄漏
  - [ ] 压测期间用 `perf top` / `strace -c` 看热点
- [ ] 写一份项目说明：架构图、关键设计决策（为什么线程模型这样选、Buffer 怎么设计）、压测结果

## 常见坑点（待补）

- 多文件工程中头文件互相包含导致编译慢/循环依赖（前向声明）
- 压测时出现 `EMFILE: Too many open files`（ulimit / 连接未及时关闭）
- 连接对象析构时仍有 pending 回调引用（shared_ptr 保活导致连接关闭延迟）
- HTTP 解析未处理 `\r\n\r\n` 跨包、超长请求头
- 退出时子线程未 join 或回调访问已析构对象

## 自测题（待填）

1. 画出 mini server 的整体架构（线程、EventLoop、连接对象所有权关系）。
2. 一条 HTTP 请求从 `recv` 到响应发送完整经过了哪些模块？
3. 压测中发现 CPU 打满但 QPS 低，你会用哪些工具、按什么顺序排查？
4. 如何保证连接被对端异常关闭（RST）时资源不泄漏？

## 参考

- muduo 源码（`TcpServer` / `TcpConnection` / `Buffer` / `HttpServer`）
- 游双《Linux 高性能服务器编程》第 11~13 章
- `../学习计划.md` 里程碑 M5
