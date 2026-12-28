# 19 无锁数据结构与内存回收

> 类型：工程组件 / 深入专题（后续手写实现）。
> 前置：[`../13_CAS竞争与ABA/`](../13_CAS竞争与ABA/readme.md)、[`../03_内存模型深入/`](../03_内存模型深入/readme.md)。
> 13 偏算法与 ABA 入门；本篇偏**如何做出工程上可安全使用的无锁结构**。

## 1. 核心难题

无锁数据结构的两个硬问题：

1. **ABA / 并发修改**（见 13）。
2. **安全内存回收（safe memory reclamation）**：线程 A 拿到节点指针后还没使用，线程 B 把节点从结构摘除并 `delete` → A 访问已释放内存（use-after-free，UB）。锁天然解决这个问题（持锁时不会释放），无锁必须自己解决。

另外还有：可线性化（linearizability）、弱内存模型下的正确性、维护与调试难度。

## 2. 内存回收方案对比

| 方案 | 读侧开销 | 写侧/回收开销 | 特点/适用 |
| --- | --- | --- | --- |
| 不回收（节点池固定、永不释放） | 0 | 0 | 最简单；内存有界、节点数固定场景（如固定容量轮子） |
| Hazard pointer | 每次访问前写线程局部 hazard 槽（store release + fence），退出清空 | 删除时扫描所有 hazard 槽，延迟回收 | 读多写少、节点动态增长的链表/队列；实现相对可控 |
| Epoch-based reclamation (EBR) | 进入/退出临界区更新 epoch/计数器 | 按 epoch 延迟释放旧节点 | 读侧高频、临界区短；长临界区会阻塞回收导致内存堆积 |
| RCU | 极低（读侧几乎零开销，取决于实现） | 等待 grace period，写侧较重 | 读多写少；Linux 内核/liburcu |
| 引用计数 | 每次获取/释放引用原子操作 | 归零释放 | 需解决“获取引用时节点可能已被释放”的竞争（split refcount/hazard 辅助）；intrusive |
| Tagged pointer / 128-bit CAS | 无 | 无（仅防 ABA，不防 UAF） | 配合其他回收方案，或节点不释放时用 |

### 2.1 Hazard pointer 要点

- 每线程拥有固定数量 hazard 槽（例如 2 个），声明“我正在读这个指针”。
- 读流程：load 指针 → 写入 hazard 槽（release）→ 重新校验指针仍然有效（可能被改）→ 使用；用完清除。
- 回收流程：节点摘除后放入 retired 列表；扫描所有线程 hazard 槽，若某节点不在任何 hazard 中且足够安全（多轮扫描 / 配合所有线程进度），释放它。
- 复用节点前也必须确认没人 hazard 它（防 ABA）。考虑从 retired 列表复用（有界内存）还是释放（可能 `delete`）。
- 难点：多轮扫描、内存序（hazard 写与摘除的可见性需 seq_cst 或加 fence）、线程退出时 hazard 清理、线程注册同步。

### 2.2 EBR 要点

- 全局 epoch 计数；每线程记录本地 epoch 及活跃临界区深度（或全局读者计数）。
- 删除节点时记下当前 epoch 放入 retired[epoch % 3]；当所有线程本地 epoch 都推进到当前 epoch 之后（全局最小 epoch 前移），释放旧 epoch 桶。
- 读侧：进入前 `local = global.load(acquire)`，退出时清空；几乎无原子写（每线程本地）。
- 长临界区/线程停滞会阻止旧桶回收 → 内存增长（需要有界/驱逐策略或周期性强制推进）。

## 3. 常见无锁结构要点

### 3.1 无锁栈（Treiber） + 回收

- 见 13；加 hazard pointer 后 pop 流程需要在 hazard 保护下重读 `next` 再 CAS，彻底避免访问已释放节点。
- 节点可从 retired 列表复用而非 delete，避免无限增长，但要保证复用节点不违反 hazard。

### 3.2 Michael-Scott 队列

- 链表 + dummy 节点；`head` 指向 dummy（已出队节点），`tail` 指向最后一个节点。
- enqueue：`node->next = nullptr`；循环读 tail → CAS `tail->next`（为空则链接成功）→ 成功后再 CAS `tail` 推进（失败无妨，别人推进）。
- dequeue：读 head / next；若 next 为空则空队列（需要处理并发入队重试）；CAS head 到 next；返回旧 head 的值，旧 head 成为新的 dummy（其内存需回收/hazard）。
- 线性化点、ABA、并发释放节点的回收都是难点。
- 更优实现可参考 Michael-Scott、LCRQ、moodycamel（块队列，性能好但复杂）。

### 3.3 有界无锁环形队列（Vyukov bounded MPMC）

- 固定槽位数组 + 每个槽一个 `seq` 原子变量；`enqueue_pos`/`dequeue_pos` 用 CAS 推进。
- 推入：读取 pos（relaxed）→ 读 slot.seq 判断是否可写（seq == pos）→ 写数据 → `slot.seq.store(pos + 1, release)` → CAS 推进 enqueue_pos（失败重试）。
- 弹出：对称，`slot.seq` 判断可用 → 读数据 → `slot.seq.store(pos + capacity, release)`。
- 不需要动态内存回收（槽位固定）是其最大优势；注意 seq 位宽、悬空/未初始化槽位、回绕、内存序细节。
- 与 SPSC 相比多了位置 CAS 的竞争；与 mutex 相比高竞争下未必更快——必须压测。

### 3.4 其他

- 无锁哈希表（分段/桶级 CAS）、无锁双缓冲、seqlock（读写锁替代，读侧重试，需原子数据/内存序）、RCU 保护的读写数据。
- 无锁优先考虑现成库：`boost::lockfree`、`folly::ProducerConsumerQueue`、`moodycamel::ConcurrentQueue`、`liburcu`。

## 4. 正确性验证

1. **模型检查**：CDSChecker/relacy 枚举弱内存序交错；herd7/litmus 验证 litmus 模式。
2. **TSan**：查 data race，但不能证明无锁算法没有 ABA/回收问题；配合压力测试与不变量断言。
3. **ASan/UBSan**：抓 UAF/越界（如果恰好触发）；Helgrind 可选。
4. **压力测试**：多线程随机操作 + 最后一致性校验（如栈中元素集合等于预期）；长时间运行。
5. **线性化点说明**：注释/文档写清每个操作在哪里线性化（CAS 成功点），面试常问。

## 5. 实验设计（待补 benchmark / 示例）

- 实现并测试：带 hazard pointer 的无锁栈（与 mutex 栈对比）、Vyukov bounded MPMC 队列（与 mutex 队列对比）。
- 两个回收方案对比：hazard pointer vs EBR 在读多写少链表上的吞吐和回收延迟。
- 内存增长实验：删除速度高于回收速度时 retired 列表大小。
- 高竞争退避：CAS 重试计数、吞吐随线程数变化、负扩展。
- 工具：TSan、ASan、perf；报告并发正确性（TSan 无告警）与性能数据。

## 6. 常见坑

1. **只做到“看起来能跑”**：未验证 ABA/回收，低概率崩溃极难复现。
2. hazard pointer 写槽后未重新校验指针仍有效；缺 release/seq_cst 导致回收线程看不到。
3. EBR 中长临界区/线程退出未清理导致内存永远不回收。
4. 节点复用（retired 列表复用）绕过了 hazard 检查 → ABA/uaf。
5. 忘记 `parking lot`/退避导致高竞争下空转。
6. 在无锁结构里调用可能抛异常/分配内存的操作（失败回滚破坏线性化）。
7. 认为 TSan 通过就正确；忽略弱内存模型（在 x86 上试不出 ARM 上的问题）。
8. 过早优化：能先用锁 + 有界队列满足性能时不要上无锁；无锁的维护成本和风险极高。

## 7. 自测

1. 无锁数据结构的两个核心难题是什么？为什么锁没有这些问题？
2. Hazard pointer 读侧和回收侧分别怎么做？为什么写 hazard 后要重新验证？
3. EBR 的 epoch 桶与管理流程？长临界区会有什么影响？
4. Vyukov bounded ring 如何避免动态内存回收问题？它的 seq 字段起什么作用？
5. Michael-Scott 队列的 enqueue/dequeue 步骤与线性化点？
6. 为什么 TSan + 跑通不能证明无锁算法正确？还需要哪些验证？
7. 什么情况下应该直接用成熟库而不是自己写无锁结构？
