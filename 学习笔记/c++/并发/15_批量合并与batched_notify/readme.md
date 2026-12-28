# 15 批量合并 / batched notify

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 关联：[`../07_MPMC与任务队列/`](../07_MPMC与任务队列/readme.md)、[`../11_等待与唤醒延迟/`](../11_等待与唤醒延迟/readme.md)、[`../05_伪共享/`](../05_伪共享/readme.md)。

## 1. 核心思想

跨线程同步（加锁、原子 RMW、notify 系统调用、cache line 迁移）的单次成本远高于本地计算。把 N 次零散操作合并成 1 次，用一点延迟/内存换取吞吐和有更低的同步开销。

常见形态：

1. **批量入队 + 一次通知**：生产者攒 K 个任务，一次 push 并只 notify 一次/按需 notify。
2. **批量出队/交换队列**：worker 锁内把整个队列 `swap` 到本地（或一次 pop 多个），锁外逐个执行。
3. **批量计数**：每线程本地累加，周期一次 `fetch_add` 合并（per-thread counter / striped counter）。
4. **批量唤醒控制**：多个等待者用一次 `notify_all`，或按任务数 `notify_one` 多次。
5. **批量写/发送**：日志缓冲合并写、网络发送合并（writev）；与并发相关但不是本篇重点。
6. C++20 `atomic::notify_one/all` 同理（后置）。

## 2. 线程池中的批量通知实践

```cpp
// 生产者：批量提交
void submit_batch(std::vector<Task>& tasks) {
    size_t n;
    {
        std::lock_guard<std::mutex> lk(m_);
        for (auto& t : tasks) q_.push_back(std::move(t));
        n = tasks.size();
    }
    // 用户决定：一次 notify_all / 按任务唤醒 n 个 / 一次 notify_one
    cv_.notify_all();
}

// 消费者：一次取出全部（swap），锁外执行
void worker_loop() {
    for (;;) {
        std::deque<Task> local;
        {
            std::unique_lock<std::mutex> lk(m_);
            cv_.wait(lk, [&] { return stop_ || !q_.empty(); });
            if (stop_ && q_.empty()) return;
            local.swap(q_);          // O(1) 转移，减少抢锁次数
        }
        for (auto& t : local) run(t); // 锁外执行
    }
}
```

- `swap` 整个队列可以减少 worker 抢锁次数，但会让任务分配不均（一个 worker 拿走所有任务）→ 大批量任务时改为取固定上限（e.g. 一次 pop 一半或 16 个）。
- 批量入队的代价：批内首任务要等待整批攒完/提交（延迟增加）；低延迟交互路径应减小批大小或单独通道。

## 3. `notify_one` 次数怎么定

- 队列从空变为非空时，唤醒 **1 个** worker 通常就够（任务会驱动后续唤醒，或使用“唤醒链”：worker 取任务时若队列仍非空再 notify 一个）。
- 一次入队大量任务 → `notify_all()` 使并行度立刻拉满，或按任务数多次 `notify_one`。
- 每次入队都 `notify_all()` 的代价：
  - 惊群：N 个线程醒来争 1 个任务，N-1 个又睡 → 大量 futex 系统调用和上下文切换；
  - 反之只 `notify_one` 一次入队大量任务 → 只有 1 个 worker 干活，其他睡觉 → 并发度不足。
- 实验对比：逐条入队+逐条 notify_one、批量入队+一次 notify_all、只在空→非空转换时 notify。

## 4. 批量计数/统计

```cpp
// 每线程本地累加，最后/周期合并
thread_local long local_count = 0;           // 或每线程结构的槽位
void record() { ++local_count; }             // 热路径无原子操作
long flush() { long v = local_count; local_count = 0; return v; }
```

- 全局合并时机：线程退出、周期定时、每 N 次操作、批量提交时一并原子加。
- 也可以 striped atomic counter（按线程/哈希分片，`alignas(64)` 防伪共享）。
- 注意：
  - 统计非实时精确（最终一致）；
  - 每线程槽位不能用普通全局数组索引且不防伪共享；
  - 合并频率是延迟 vs 争用的权衡。

## 5. 权衡：吞吐 vs 延迟

| 做法 | 吞吐 | 单条延迟 | 适用 |
| --- | --- | --- | --- |
| 每条都 notify/原子操作 | 低 | 低 | 低负载、延迟敏感 |
| 批量 notify / swap 队列 / 本地累积 | 高 | 略高（批内等待） | 吞吐优先、可接受微秒级批延迟 |
| 自适应批大小（根据队列长度/到达率调整） | 较好 | 较好 | 通用高性能实现 |

- 尾延迟视角：批量可能让尾部任务等待更久；但如果批量显著降低了平均唤醒/锁开销，整体 p99 可能反而改善——用实验测量，别凭直觉。

## 6. 实验设计（待补 benchmark）

| 变量 | 取值 |
| --- | --- |
| 通知方式 | 每条 notify_one / 每条 notify_all / 批量一次 notify_all / 空→非空 notify_one |
| 消费方式 | pop 1 个 / pop 多个 / swap 整个队列 |
| 批量大小 | 1 / 4 / 16 / 64 / 256 |
| 生产/消费线程数 | 1P nC、nP nC；超订 |
| 任务负载 | 空任务 vs 100ns 计算 |
| 指标 | 吞吐 ops/s、首任务/尾任务延迟（p50/p99/p999）、context-switches/futex 次数、CPU 时间/op |

- 批量计数对比：全局 `fetch_add` 每次 vs 每线程 `thread_local` 累加后每秒 flush。
- 同一 benchmark 输出任务完成时间分布，观察批大小对延迟的影响。

## 7. 常见坑

1. 锁内执行任务（批量 `swap` 后必须在锁外执行）。
2. 批量入队后忘记 notify（或者只 notify 一次但 worker 不够）。
3. `swap` 取走全部任务造成负载不均/尾延迟；应限制单次取走数量。
4. `thread_local` 槽位在析构/线程退出时未合并（统计丢失）；线程池 worker 长期存在则定期 flush。
5. 每线程数组未按 cache line 对齐 → 伪共享；且 `thread_local` 访问本身有 TLS 开销（热路径需测）。
6. 批量无界 → 内存积压、延迟不可控；应有界并配合背压。
7. 用 `condition_variable` 时认为 notify 有记忆性（无等待者时丢失，依赖谓词状态）。

## 8. 自测

1. 批量通知解决了哪些具体的同步开销？
2. 批量入队后只调用一次 `notify_one` 和一次 `notify_all` 分别适合什么情况？
3. 为什么 worker 用 `swap` 取队列时必须锁外执行任务？如何避免任务分配不均？
4. 本地累积计数怎么合并？为什么最终统计不是一个精确值？
5. 批量方案在什么情况下会让尾延迟变差？如何自适应？
6. 说出你会在 benchmark 里记录哪几个指标来证明批量化有效。
