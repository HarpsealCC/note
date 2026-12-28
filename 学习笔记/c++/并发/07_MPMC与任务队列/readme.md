# 07 MPMC / 线程池任务队列

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 本篇侧重**任务队列的实现选型与唤醒策略对比**；完整线程池实现见 [`../16_线程池/`](../16_线程池/readme.md)，唤醒延迟见 [`../11_等待与唤醒延迟/`](../11_等待与唤醒延迟/readme.md)。

## 1. 问题

线程池的核心是一个多生产者多消费者（MPMC）任务队列：

```text
submit 线程(们) ──push──> [ 任务队列 ] ──pop──> worker 线程(们)
```

选型决定吞吐与尾延迟：锁 + 条件变量、无锁 MPMC 队列、还是自旋等待。

## 2. 三种实现路线

### 2.1 `mutex` + `condition_variable`（最常用）

```cpp
class TaskQueue {
    std::mutex m_;
    std::condition_variable cv_;
    std::deque<Task> q_;
    bool stop_ = false;
public:
    void push(Task t) {
        { std::lock_guard<std::mutex> lk(m_); q_.push_back(std::move(t)); }
        cv_.notify_one();
    }
    bool pop(Task& out) {
        std::unique_lock<std::mutex> lk(m_);
        cv_.wait(lk, [&] { return stop_ || !q_.empty(); });
        if (stop_ && q_.empty()) return false;
        out = std::move(q_.front());
        q_.pop_front();
        return true;
    }
    void stop() {
        { std::lock_guard<std::mutex> lk(m_); stop_ = true; }
        cv_.notify_all();
    }
};
```

要点：
- **锁内 pop，锁外执行任务**：临界区只做队列操作，不要在持锁时跑任务。
- `notify` 在解锁后调用避免唤醒的线程立刻阻塞在锁上（“hurry up and wait”）；也有实现持锁 notify，语义都正确，吞吐/延迟可实验对比。
- 有界队列需加 `not_full_` 条件变量，push 等待空间。
- `wait` 必须带谓词（防虚假唤醒、丢失唤醒）。
- worker 需要 shutdown 语义：`stop_` 在锁内判断与设置。

### 2.2 CAS 无锁 MPMC 队列

- **Michael-Scott 队列**（基于链表 + dummy node）：入队 CAS tail、出队 CAS head；需要解决 **ABA** 与**内存回收（hazard pointer/EBR）**，见 [`../13_CAS竞争与ABA/`](../13_CAS竞争与ABA/readme.md)、[`../19_无锁数据结构与内存回收/`](../19_无锁数据结构与内存回收/readme.md)。
- **有界数组队列（Vyukov bounded MPMC ring）**：每个槽位带自己的 `seq` 序号原子变量：
  - enqueue：读取 `enqueue_pos`（relaxed）→ 比较槽位 seq 判断可用 → 写数据 → 发布槽位 seq（release）/CAS 推进 enqueue_pos；高竞争下 enqueue_pos 的 CAS 仍可能重试。
  - dequeue 对称。
  - 不需要节点回收（槽位固定），但仍有 ABA/序号回绕（seq 位宽足够大）与内存序细节。
- 优点：理论上无系统调用、无阻塞、cache 行为可预测；缺点：竞争激烈时 CAS 重试与 cache line 争用可能比锁更慢（无锁 != 更快），代码难验证。

### 2.3 自旋等待 / 退避

- 空队列时 worker 忙等（`while (empty) spin`），延迟最低但烧 CPU；CPU 超订时极差（自旋线程抢走持锁/生产者线程的时间片）。
- 折中：自旋一小段后再阻塞；指数退避；TTAS；`_mm_pause` / `yield`。
- 低延迟场景（交易、网络收包）常见“自旋 + 独占核”；通用服务用阻塞 + 线程数控制。

## 3. `notify_one` vs 批量 `notify_all`

- `notify_one`：只唤醒一个 worker，适合每个任务只消耗一个唤醒、任务粒度正常时；避免惊群。
- `notify_all`：一次入队很多任务、或队列关闭、或所有 worker 都有并行任务可做时使用；否则可能唤醒 N 个线程争 1 个任务，N-1 个又睡回去（thundering herd）。
- 批量任务技巧（详见 [`../15_批量合并与batched_notify/`](../15_批量合并与batched_notify/readme.md)）：
  - 生产者一次 push 一批，仅 notify 一次/按任务数唤醒；
  - worker 一次锁内把整个队列 `swap` 到本地再执行，减少锁次数和唤醒次数；
  - 一个 worker 一次取多个任务减少争用。
- 注意 `notify_one` 的唤醒对象无保证：被唤醒线程重新检查谓词失败会继续睡（正常现象），不能假设“唤醒 = 拿到任务”。

## 4. 有界 vs 无界

| | 无界 | 有界 |
| --- | --- | --- |
| 内存 | 任务积压可能 OOM | 内存可控 |
| 背压 | 无，生产者不受限 | 生产者阻塞/拒绝，天然背压 |
| 延迟 | 积压导致排队延迟增长 | 受控 |
| 实现 | 简单 | 需要 not_full 条件变量/拒绝策略 |

- 线程池默认建议有界队列 + 明确拒绝策略（阻塞提交 / 抛异常 / 丢弃并计数）。
- 评测延迟时注意区分“服务时间”与“排队等待时间”，无界队列会让尾延迟飙升。

## 5. 实验设计（待补 benchmark）

| 变量 | 取值 |
| --- | --- |
| 队列实现 | mutex+cv / Vyukov bounded MPMC / 自旋 mutex 队列 |
| 通知策略 | notify_one 每次 / 批量 notify / notify_all 批量 |
| 生产/消费 | 1P1C、1PnC、nP1C、nPnC；线程数扫描到超订 |
| 任务负载 | 空任务（纯队列开销）vs 固定 100ns 计算 vs 带 payload |
| 等待策略 | 阻塞 / 纯自旋 / 自适应自旋 |
| 指标 | ops/s、ns/op、p50/p99/p999 延迟、perf context-switches / futex 次数（`perf trace`/`strace -c`） |

## 6. 常见坑

1. **数据竞争/丢唤醒**：谓词检查与 wait 必须由锁保护；stop 标志也在锁内。
2. **持锁执行任务**：临界区变长、其他 worker 阻塞。
3. **worker 里再提交并等待**：单池所有 worker 都在等 → 死锁（见 [`../02_thread进阶/`](../02_thread进阶/readme.md)）。
4. **无界队列 + 慢消费者**：内存涨、尾延迟爆炸。
5. **自旋 + 超订**：线程数 > 核数时自旋空转抢占，性能雪崩。
6. **`notify_one` 只调一次但一次入队多个任务**：并发度不足，worker 睡大觉。
7. **无锁队列的 ABA、内存回收、伪共享**（head/tail/seq 同一条 cache line）。
8. `std::deque` 与环形数组的选择：`deque` 有指针跳转/分配开销，低延迟实现用预分配环形数组。

## 7. 自测

1. 写出 mutex + cv 任务队列的 push/pop/stop，并说明为什么锁内 pop、锁外执行任务。
2. `notify_one` 每次入队调用一次，会有什么问题？如何配合批量通知？
3. 无锁 MPMC 队列为什么需要 CAS？重试失败说明什么？为什么高竞争下可能输给 mutex？
4. 自旋等待在什么条件下是合理的？超订时为什么危险？
5. 有界队列的背压如何实现？三种拒绝策略的适用场景？
6. 为什么“无锁”不等于“更快”？
