# 06 SPSC 环形队列

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 前置：`../03_内存模型深入/`、`../05_伪共享/`。工程封装见 [`../18_有界阻塞队列与无锁环形队列/`](../18_有界阻塞队列与无锁环形队列/readme.md)。

## 1. 适用场景与核心思路

- **SPSC** = Single Producer, Single Consumer：严格一个线程写、一个线程读。
- 无锁：不需要 CAS 循环，只靠 **release/acquire + 索引** 保证可见性与顺序；开销远小于 mutex + condition_variable。
- 典型用途：日志线程、网络收发线程、低延迟行情的线程间管道。
- 容量固定、有界；空队列等待用自旋或阻塞（混合策略）。

## 2. 数据结构

```cpp
template <class T, size_t N>   // N 必须是 2 的幂
class SpscRing {
    struct alignas(64) { std::atomic<uint64_t> head{0}; };  // 消费者写：已取走位置
    struct alignas(64) { std::atomic<uint64_t> tail{0}; };  // 生产者写：已发布位置
    struct alignas(64) { T buf[N]; };                       // 数据区
    // 生产者本地缓存 head，消费者本地缓存 tail，减少对端 cache line 读取
};
```

- 用**单调递增 uint64_t 索引** + `idx & (N-1)` 取槽位，天然处理回绕，不需要“留一个空位”浪费容量：
  - 空：`head == tail`（且是真实值）
  - 满：`tail - head == N`（uint64 无符号减法，无溢出问题直到 2^64）
- `head`/`tail`/数据区分别占独立 cache line，避免生产者写 tail 与消费者写 head 伪共享。

## 3. 内存序（关键）

```cpp
// 生产者 push
size_t t = tail_.load(std::memory_order_relaxed);
if (t - head_cache_ == N) {
    head_cache_ = head_.load(std::memory_order_acquire);  // 只有可能满时才刷新
    if (t - head_cache_ == N) return false;
}
buf_[t & (N - 1)] = std::move(x);
tail_.store(t + 1, std::memory_order_release);   // 数据先写完，再发布 tail

// 消费者 pop
size_t h = head_.load(std::memory_order_relaxed);
if (h == tail_cache_) {
    tail_cache_ = tail_.load(std::memory_order_acquire);  // 只有可能空时才刷新
    if (h == tail_cache_) return false;
}
out = std::move(buf_[h & (N - 1)]);
head_.store(h + 1, std::memory_order_release);   // 告诉生产者槽位可复用
```

- 为什么必须 release/acquire：
  - 生产者对槽位的写必须在 `tail` 发布前完成，消费者读到新 tail 后必须看到完整数据（否则读到半写数据，UB）。
  - 消费者取走数据后释放 `head`，生产者才能决定是否复用该槽位，防止覆盖未读完的数据。
- `relaxed` 读本地缓存的对端索引只是优化（可能读到旧的满/空判断，再 acquire 刷新一次）。
- 也可以把 store 用 `relaxed` + 对应 offset 的 release fence；初学直接用带序操作更不易错。

## 4. 批量 push / pop（低延迟/高吞吐关键）

- 逐条 push 每条都要写一次 tail（原子写 + cache line 独占获取 + 可能唤醒）。
- 批量：
  1. 一次 `acquire` 检查空间，计算本批可写数量 k = min(batch, N - (t - head))；
  2. 连续写 k 个槽位；
  3. 一次 `tail.store(t + k, release)` 发布整批。
- 消费者同理：一次拿一批、一次发布 head。
- 代价：批内首条要等整批写完后才能被看到（增加单条延迟），交互式低延迟场景用小 batch 或批大小自适应。
- 可以在 `pop` 前用 `__builtin_prefetch` 预取下一槽位（收益依赖硬件）。

## 5. 空队列等待策略

| 策略 | 延迟 | CPU | 适用 |
| --- | --- | --- | --- |
| 纯自旋（`load(acquire)` + `pause`） | 最低（几十~百 ns 级） | 占满核 | 独占核、超低延迟交易 |
| 先自旋 N 次/几微秒再阻塞（cv / futex / eventfd） | 通常低，空闲时省 CPU | 自适应 | 通用高性能服务 |
| 直接阻塞等待（condition_variable + mutex） | 唤醒延迟高（μs~几十 μs） | 低 | 吞吐优先、不敏感延迟 |

- 自旋循环里用 `std::atomic::load(acquire)` / `std::atomic_thread_fence` 或 `_mm_pause()`（x86），避免空转指令惩罚与编译器优化掉。见 [`../11_等待与唤醒延迟/`](../11_等待与唤醒延迟/readme.md)。
- 注意：`T` 的拷贝/移动语义；如果 `T` 是 `std::string`/指针等，小心异常（构造失败时索引不要推进）和析构（uninitialized 槽位不能析构，可用 `std::aligned_storage`/`union`+placement new，C++11/14 写法较繁琐）。

## 6. 与 mutex + condition_variable 队列对比

| 维度 | 无锁 SPSC | mutex + cv |
| --- | --- | --- |
| 线程数限制 | 必须 1 生产者 1 消费者 | 任意 |
| 无竞争/低竞争 | 极快（几条原子指令） | 有加锁开销但通常也不高（快速路径用户态） |
| 跨线程唤醒延迟 | 自旋时极低；阻塞时同 cv | 唤醒延迟高 |
| 空队列/满队列行为 | 需要自己实现等待策略 | 天然阻塞等待 |
| 实现难度 | 中，内存序易错 | 低 |
| 工程稳定性 | 需要严格验证 | 成熟标准库 |

## 7. 实验设计（待补 benchmark）

- 对比：SPSC 环形队列（逐条 / batch 1、16、32、128；自旋 vs 阻塞）vs `mutex + condition_variable` 队列。
- payload：纯 `int` vs 带 16/64/128 字节结构体（验证拷贝成本、cache line 效应）。
- 指标：吞吐（ops/s、ns/op）+ 单条延迟分位数（p50/p99/p999/max）；测“空队列往返延迟（ping-pong）”。
- 线程绑定：生产者/消费者绑不同核（`pthread_setaffinity_np` / `taskset`），记录核拓扑。
- 正确性：单独跑 `-fsanitize=thread` 简单验证 + 大量并发吞吐结果计数校验（总和是否正确、无丢失/重复）。

## 8. 常见坑

1. 索引类型用 `size_t` 回绕后满/空判断出错（除非容量整除或另加处理）→ 用单调 `uint64_t` + mask 最稳。
2. 忘记 release/acquire 或方向用反（数据写用了 release，索引用了 relaxed）。
3. 满/空判断只用 `load(relaxed)` 且不刷新对端索引 → 永远以为满/空。
4. head 和 tail 放同一 cache line → 伪共享，性能大打折扣。
5. 把 SPSC 用于多生产者/多消费者 → 原子性被破坏（tail 的读-改-写竞争）。
6. 槽位复用前没有保证消费者已读走（覆盖未消费数据）。
7. 非平凡类型 T 的构造/析构与异常安全处理不当。

## 9. 自测

1. SPSC 为什么不需要 CAS？多个生产者时缺了什么？
2. 写一个 push/pop 的完整内存序说明，指出每条原子操作与数据访问的 happens-before 关系。
3. 为什么用 `uint64_t` 单调索引而不是 `head % N`？回绕时怎么取槽位？
4. 批量 push 的收益和代价分别是什么？
5. head/tail 为什么各占一个 cache line？如果放一起会怎样？
6. 空队列纯自旋 vs condition_variable 在延迟和 CPU 占用上如何权衡？
7. 队列里 T 为非平凡类型时，如何避免对未构造槽位调用析构函数？
