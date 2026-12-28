# 03 非阻塞与协议处理

> 状态：⏳ 待展开（示例 `framing_echo.cpp` 待补）  
> 目标：在非阻塞事件驱动模型下正确处理"发不完/收不全"和 TCP 粘包/半包，设计一个带消息边界的应用层协议。

## 学习目标

- 掌握非阻塞 `connect` 的流程和结果判断
- 理解每个连接需要独立的读/写缓冲区，以及 `EPOLLOUT` 如何驱动发送
- 能设计并实现长度前缀帧协议，处理半包、粘包
- 掌握优雅关闭的常见写法

## 内容大纲

- [ ] 非阻塞 connect：
  - `connect` 返回 -1 且 `errno == EINPROGRESS` 是正常现象
  - 监听 `EPOLLOUT` 事件后检查 `SO_ERROR` 判断连接是否真正成功
  - 区分"连接超时"（定时器，见 04 章）与连接失败
- [ ] 发送缓冲区（output buffer）：
  - 应用调用 `send` 可能触发 `EAGAIN` → 把剩余数据放进连接自己的 output buffer
  - 开启 `EPOLLOUT`，可写时继续 flush，发完关闭 `EPOLLOUT`
  - 背压：output buffer 超过阈值时暂停读取输入（`EPOLLIN`），避免内存无限增长
- [ ] 接收缓冲区（input buffer）与分帧：
  - 应用层协议三选一：长度前缀（TLV）/ 分隔符（行协议 `\n`）/ 定长
  - 示例协议：4 字节网络字节序长度 + payload
  - 状态：收齐 header → 解析长度 → 等待完整 payload → 交出完整一帧 → 剩余字节留在 buffer 处理下一帧
  - buffer 设计要点：`readable`/`writable` 偏移、`retrieve` 移动指针，必要时 `compact`，避免反复 `erase` 首部
- [ ] 半关闭与优雅关闭：
  - 读到 EOF 只代表对端不再发数据，本端可能还有数据要发完
  - `shutdown(SHUT_WR)` 通知对端发送完成
  - `SO_LINGER` / `RST` 场景（了解）
- [ ] `SIGPIPE`：`MSG_NOSIGNAL` 或全局忽略（01 章已见，这里强调库代码写法）
- [ ] 示例：`framing_echo.cpp`
  - server 按长度前缀解析消息并原样回显
  - client 用 `send` 拆开发送/故意合并多条消息，验证粘包、半包处理正确
  - 提供一个小工具函数或 `--split` 参数模拟分片发送
- [ ] 小实验：用 `recv` 的小 buffer 制造半包，验证解析状态机

## 常见坑点（待补）

- 长度前缀忘了 `htonl`/`ntohl`
- 长度字段恶意超大（未校验上限）→ 内存爆炸，协议必须限制最大帧长
- 每次解析都从 buffer 头部 `erase` → O(n²) 拷贝
- 写完数据后才检查 `EPOLLOUT`，导致多余的系统调用
- `connect` 失败时直接当 `EINPROGRESS` 处理

## 自测题（待填）

1. 非阻塞 `connect` 返回 -1 时，哪些 errno 是正常的？之后怎么确认连接成功？
2. 什么是粘包/半包？为什么必须在应用层定界？列举三种定界方式。
3. 为什么不能用"循环 `send` 直到全部写完"处理非阻塞 socket 的发送？
4. 收到 EOF 后连接应该立刻 `close` 吗？什么情况下要先发完 output buffer？

## 参考

- 游双《Linux 高性能服务器编程》第 8 章 I/O 复用相关小节；muduo 源码 `Buffer.cpp`
