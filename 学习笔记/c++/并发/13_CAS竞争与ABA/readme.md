# 13 无锁栈 / 队列：CAS 竞争与 ABA

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 前置：`../../modern-C++/c++11_14/14_std_atomic/`（CAS 基础）、`../03_内存模型深入/`。
> 更深入的回收方案与工程数据结构见 [`../19_无锁数据结构与内存回收/`](../19_无锁数据结构与内存回收/readme.md)。

## 1. CAS 基础复习

```cpp
T expected = ...;
while (!atom.compare_exchange_weak(expected, desired, std::memory_order_acq_rel)) {
    // 失败时 expected 被更新为当前值；weak 可能伪失败（expected 不变），所以必须循环
}
```

- `compare_exchange_weak` vs `strong`：weak 允许伪失败（LL/SC 架构常见），可放在循环里；strong 用于单次判断。
- 注意引用语义：失败时 `expected` 被改写为当前实际值；不要把 `expected` 当作输入常量和输出混用。
- 失败的内存序不能强于成功（成功 `acq_rel` 失败可用 `acquire`/`relaxed`；成功 `release` 失败只能 `relaxed`）。

## 2. Treiber 无锁栈

```cpp
struct Node { int value; Node* next; };
std::atomic<Node*> head{nullptr};

void push(Node* n) {
    n->next = head.load(std::memory_order_relaxed);
    while (!head.compare_exchange_weak(n->next, n,
             std::memory_order_release, std::memory_order_relaxed))
        ;  // 失败时 n->next 自动更新为最新 head
}

Node* pop() {
    Node* h = head.load(std::memory_order_acquire);
    while (h && !head.compare_exchange_weak(h, h->next,
             std::memory_order_acq_rel, std::memory_order_acquire))
        ;
    return h;
}
```

- 入栈：先写 `n->next`，再 release 发布 head，保证其他线程 acquire 看到 head 时节点内容完整。
- 出栈：acquire 读 head，然后读取 `h->next` 做 CAS。

## 3. ABA 问题

经典交错：

```text
初始栈: A -> B -> C
线程1 pop: 读到 h = A, next = B，准备 CAS(head, A, B) 前被挂起
线程2: pop A, pop B, push A（A 节点被复用，A->next 现在指向别的节点/已释放）
线程1 恢复: CAS(head, A, B) 成功（head 又变回 A），但 B 已不在栈顶/已被释放
          → 栈结构损坏、重复节点或 use-after-free
```

- ABA 的本质：CAS 只比较“值”，无法察觉该位置在期间经历过修改后回到原值。
- 常见后果：节点被复用/已释放 → 访问悬空指针；栈/链表出现环、丢节点。
- **ABA 与内存回收强耦合**：如果节点从不释放且不复用（从固定池取用且未回收），ABA 影响有限；一旦 pop 后释放/复用节点，问题和内存回收一起出现。

## 4. 解决方式

1. **不做回收**（节点池固定、标记状态）：简单场景（如“无锁栈只供一次性任务入栈，最后统一清空”）可暂避；工程上受限。
2. **带版本号的指针 / tagged pointer**：把指针和 32 位计数器打包进 64 位（或 128 位 `cmpxchg16b`），每次修改计数器递增；CAS 比较整个“指针+计数”，ABA 时计数不同导致失败。
   - 需要地址对齐和位宽假设（如 x86-64 48 位虚拟地址可用高 16 位打 tag）；可移植性一般。
   - 仅解决 ABA，不解决节点被并发释放的问题（仍需回收机制）。
3. **hazard pointer**：读路径在访问节点前把指针登记到本线程 hazard 槽；删除/回收线程检查所有 hazard 槽后再释放；可安全回收，配合 CAS 时同样防止 ABA（节点在登记期间不能被回收复用）。细节见 [`../19_无锁数据结构与内存回收/`](../19_无锁数据结构与内存回收/readme.md)。
4. **Epoch-based reclamation / RCU**：延迟到所有读者离开临界区再释放。
5. **引用计数**：每个节点原子引用计数；获取引用本身有竞争窗口，需要 split refcount / hazard pointer 配合。

## 5. 高竞争下的 CAS 重试

- CAS 失败意味着其他线程抢先修改了同一 cache line；大量线程 CAS 同一位置时，重试次数剧增、cache line 在核间抖动 → **负扩展**（线程越多越慢）。
- 缓解：
  - 退避（backoff）：失败后 `pause` 若干次、指数退避、`yield`；
  - 分散竞争：分段（sharded）结构、每线程本地栈/批量合并再入全局；
  - 用排他锁（MCS/CLH 排队锁）保证公平、减少无效重试；
  - 批量操作：一次 CAS 处理多个元素。
- 无锁 ≠ 更快：低/中竞争时无锁优秀；高竞争单点 CAS 时可能不如 mutex/排队锁。

## 6. 无锁队列简要

- **Michael-Scott 队列**：链表 + dummy 节点，`head`/`tail` 分别 CAS；入队先链接节点再 CAS tail；出队 CAS head 到 next 并把旧 head 作为新 dummy；需要回收与 ABA 防护。
- **Vyukov bounded MPMC ring**：预分配槽位数组，每槽 `seq` 原子序号；通过 CAS 位置 + 序号校验并发安全；不需要回收节点（固定槽位），但要注意序号位宽溢出与内存序。
- SPSC 队列不需要 CAS，见 [`../06_SPSC环形队列/`](../06_SPSC环形队列/readme.md)。

## 7. 验证工具

- **TSan**：能检测 data race，但对“无锁算法本身是否可线性化/ABA/内存回收”不能证明。
- **模型检查**：CDSChecker、relacy（模拟弱内存序穷举交错）；litmus/herd7 验证内存模型。
- **压力测试**：高并发计数/校验总和/不变量断言；长时间运行。
- **ABA 复现**：构造固定线程调度（或人为延迟）演示 A→B→A 交错导致错误。

## 8. 实验设计（待补 benchmark）

- 无锁栈 vs `mutex` 保护栈：吞吐随线程数 1/2/4/8/16 变化（观察 CAS 重试与负扩展）。
- 加重试计数（每次失败累加）暴露竞争程度。
- 有/无退避（pause、指数退避）对比。
- ABA 复现 demo（固定两线程交错，打印损坏结果），以及 tagged pointer/hazard pointer 修复版。
- 无锁 MPMC ring vs mutex 队列（可与 [`../07_MPMC与任务队列/`](../07_MPMC与任务队列/readme.md) 共用 benchmark）。

## 9. 自测

1. `compare_exchange_weak` 为什么必须放在循环里？失败时 `expected` 会怎样？
2. 用文字画出 Treiber 栈的 ABA 交错过程，说明后果。
3. 版本号/tagged pointer 如何解决 ABA？为什么它不解决内存回收？
4. 为什么高竞争下 CAS 循环会负扩展？有哪些缓解手段？
5. 无锁栈 push/pop 的内存序分别怎么选？为什么 release/acquire 成对出现？
6. 无锁算法验证为什么不能只靠 TSan？
7. “无锁一定比锁快”对吗？给出反例条件。
