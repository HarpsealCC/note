# 11 等待与唤醒延迟

> 类型：经典并发场景 / 性能实验（benchmark 待补）。
> 前置：`../../modern-C++/c++11_14/13_std_mutex/`（condition_variable）、`../03_内存模型深入/`。

## 1. 对比的等待机制

| 机制 | 唤醒延迟量级（参考） | CPU 占用 | 说明 |
| --- | --- | --- | --- |
| `condition_variable::wait/notify` | 几 μs ~ 几十 μs（空闲时几 μs；高负载/重调度时更高） | 阻塞期间 0 | 底层 futex，涉及系统调用 + 调度器 |
| 自旋忙等（atomic load + pause） | 几十 ~ 几百 ns | 100% 单核 | 无系统调用、无调度，但独占 CPU |
| 先自旋一段时间再阻塞（混合/自适应） | 空闲时接近自旋，长等时省 CPU | 部分 | eventcount 思路；moodycamel 等库常用 |
| `sleep_for` 轮询 | 取决于轮询间隔，通常最差 | 低 | 不用于延迟敏感 |

- `condition_variable` 的延迟主要来自：`futex(FUTEX_WAIT)` 进入内核/睡眠、`notify` 时的 `FUTEX_WAKE` 与调度唤醒（唤醒哪个核、cache 冷、频率/省电状态）。
- 自旋延迟主要来自：跨核 cache line 传播（store 到对端 load 可见，几十 ns）+ 轮询间隔。
- 结论：低延迟场景（交易系统、网络收包）用自旋或混合等待，并配合独占核；吞吐/通用服务用阻塞等待，别浪费 CPU。

## 2. 混合等待模式

```cpp
// 伪代码：等待一个 atomic 标志/序列号
void wait_ready(std::atomic<int>& seq, int want) {
    // 1) 自旋阶段
    for (int i = 0; i < kSpinCount; ++i) {
        if (seq.load(std::memory_order_acquire) == want) return;
        cpu_relax();  // x86: _mm_pause()
    }
    // 2) 阻塞阶段：eventcount / condition_variable，注意“检查-等待”不能有窗口丢唤醒
    std::unique_lock<std::mutex> lk(m);
    cv.wait(lk, [&] { return seq.load(std::memory_order_acquire) == want; });
}
```

- **关键**：从自旋切换到阻塞的检查与注册等待必须原子化，否则 notify 发生在“自旋结束、还没 wait 入队”的窗口 → 丢失唤醒（lost wakeup）。常见做法是用同一把 mutex 保护 seq/谓词与 cv 等待，或使用现成的 eventcount 实现。
- 自旋次数选择：几十到几千次 `pause`，或按时间（如 1~5 μs）；过长等于一直烧 CPU，过短等于没用。

## 3. 低延迟的硬件/系统因素

- **CPU 频率与 C-state**：空闲进入深 C-state 唤醒延迟大增；低延迟机器常配 `performance` governor、禁用深 C-state、甚至 `nohz_full` + `isolcpus`。
- **SMT（超线程）**：自旋线程与业务线程共享物理核 → 互相拖慢；绑定物理核。
- **NUMA/核间距**：跨 socket cache line 传递延迟更高；尽量让 ping-pong 两线程在同一 socket 不同核。
- **线程亲和**：`pthread_setaffinity_np` / `sched_setaffinity` / `taskset`，避免线程迁移导致 cache 失效。
- **超订**：等待方和通知方抢同一个核，唤醒延迟从 ns 变 μs~ms。

## 4. 实验设计（待补 benchmark）

- **Ping-pong 延迟**：线程 A 设置标志/发消息，线程 B 自旋等待后回包，往返 N 次；记录单次往返延迟分布（p50/p99/p999/max）。
- 对比同一框架下 `condition_variable`（阻塞）vs 纯自旋 vs 混合（不同自旋次数）。
- 变量：线程绑定 vs 不绑定；2 线程 vs 超订 8 线程；负载（空闲 vs 背景 CPU 压力）；SMT 邻居空/忙。
- 指标：除了延迟分位数，同时报告 **CPU 时间/op**（自旋方案 CPU 时间高、延迟低，要如实报告权衡）。
- 注意：用 `steady_clock`/`rdtsc`（校准频率）测量；避免在测量关键路径上做 `cout`/分配；两线程用 barrier 对齐起跑。

## 5. 常见坑

1. **丢失唤醒**：谓词修改与 `wait` 未在同一锁下，或混合自旋到阻塞的切换有窗口。
2. 虚假唤醒：`wait` 后必须重新检查条件（用带谓词的 `wait`）。
3. `notify` 的“无记忆性”：没有等待者时 notify 丢失，等待者事后仍然阻塞 → 谓词状态要在锁内可见。
4. 只测自旋方案说“快”，忽略 100% CPU 占用、功耗、超订时的灾难。
5. `cpu_relax`/`pause` 缺失导致自旋功耗高、x86 流水线惩罚/超线程资源被空转占满。
6. 编译器优化掉空自旋循环（用 atomic load / `volatile` / asm barrier）。
7. 只测平均延迟，看不到唤醒调度造成的长尾。

## 6. 自测

1. `condition_variable` 唤醒延迟主要花费在哪里？为什么空闲时和负载下差别大？
2. 自旋等待的延迟下限由什么决定？CPU 占用如何报告才诚实？
3. 混合等待从自旋切到阻塞时如何避免 lost wakeup？
4. 为什么线程绑核、禁用深 C-state 对尾延迟影响很大？
5. 什么场景应选阻塞等待而不是自旋？什么场景必须自旋？
6. 如何用 ping-pong 实验测量并报告等待延迟分布？
