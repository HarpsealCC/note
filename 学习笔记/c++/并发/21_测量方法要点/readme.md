# 21 测量方法要点

> 本目录是并发模块所有 benchmark 的通用方法论，对应顶层 `readme.md` 第 4 节。
> 延迟分位数细节见 [`../12_延迟分布/`](../12_延迟分布/readme.md)。

## 1. 先明确目标与指标

| 测什么 | 指标 |
| --- | --- |
| 吞吐 | ops/s（或 Mops/s）、ns/op |
| 延迟 | p50 / p90 / p99 / p999 / max（ns 或 μs），**不只平均** |
| 代价 | CPU 时间/op（自旋 vs 阻塞的关键差异）、CPU 利用率 |
| 系统开销 | 上下文切换、cpu 迁移、futex 次数、cache miss |

- 同时看吞吐和延迟：自旋方案延迟最低但 CPU 100%；批量化吞吐高但单条延迟增加。
- 明确测的是“单线程服务时间”还是“并发端到端排队延迟”。

## 2. 环境控制与记录

- 在报告中固定记录：CPU 型号/核数/是否 SMT、频率 governor、内核版本、编译器版本与 `-O2` 等选项、线程绑定情况、后台负载。
- 固定线程亲和（`taskset -c` / `pthread_setaffinity_np`），避免迁移；低延迟实验尽量独占核（了解 `isolcpus`/`nohz_full`）。
- 关闭省电/频率缩放干扰（`performance` governor）；避免其他重负载进程。
- 明确线程数：4 核跑 4 线程 vs 8 线程（超订）结论完全不同，必须写清楚。

## 3. 基准测试实现要点

1. **预热（warmup）**：先运行一段进入稳态（缺页、缓存、分支预测、动态链接惰性绑定、CPU 频率升频）。
2. **同步起跑**：用 `std::atomic<bool>` 自旋 / barrier 让所有线程就绪后同时开始计时，否则先起的线程已经跑了很多。
3. **防止编译器优化**：
   - 计算结果必须被使用（累加后打印/返回全局 volatile/sink）；空任务会被优化掉。
   - `asm volatile("" ::: "memory")` 可作编译器屏障；注意它不是 CPU fence，不要用它代替内存序来“修复”错误代码。
4. **负载有代表性**：带 payload 的消息（16/64/128 字节）而不只是纯计数；模拟真实临界区长度/任务粒度。
5. **测量开销**：`steady_clock::now()` ~20ns；记录每条延迟要注意开销占比；hot path 上禁止 `cout`、`printf`、动态分配。
6. **结果存储**：预分配数组、按线程对齐（`alignas(64)`）防伪共享；大数据用直方图（HDR histogram 思路）。
7. **重复与统计**：多次运行（≥5 次）报告典型值/中位数与范围；样本量足够（p999 需要 ≥ 10 万样本）；不要只挑最好的一次。
8. **计时器**：用 `steady_clock`（单调）测耗时；`system_clock` 会被校时影响；`rdtsc` 需考虑乱序/频率变化并校准。

## 4. 性能分析工具

```bash
# 硬件计数器/系统事件
perf stat -e cycles,instructions,context-switches,cpu-migrations,cache-misses,L1-dcache-load-misses ./bench

# 热点与伪共享
perf record -g ./bench && perf report
perf c2c record ./bench && perf c2c report   # cache line 争用（HITM）

# 锁/futex/系统调用次数
strace -c ./bench
perf trace -e futex ./bench
```

- 正确性/内存工具：`-fsanitize=thread`（TSan 查 data race）、`-fsanitize=address,undefined`（UAF/越界/UB）；TSan 与 ASan 一般不能同开；TSan 不能验证无锁算法的内存序/ABA 正确性。
- 弱内存序模型检查：CDSChecker、relacy；litmus/herd7（了解）。
- 运行环境：`taskset`、`numactl --interleave=all|--localalloc`（NUMA）、`stress-ng` 做背景干扰对比。

## 5. 各实验统一约定（benchmark 待补）

- 每个主题目录后续放：`benchmark.cpp`（或 `example.cpp` + benchmark 输出）+ 结果记录（实际运行输出/环境）。
- 对比实验采用**单变量原则**：一次只改一个因素（布局、锁类型、线程数、batch 大小）。
- 结果输出模板：

```text
env: cpu=<...> cores=<n> smt=<y/n> gov=<...> compiler=<...>
config: threads=<n> pinned=<y/n> payload=<bytes> batch=<n>
throughput: <x> Mops/s   ns/op=<...>   cpu_time/op=<...>
latency(ns): p50=<...> p90=<...> p99=<...> p999=<...> max=<...>
```

## 6. 常见错误清单

1. 只报平均 ns/op，忽略分位数与抖动。
2. 只测空载/单线程，结论套用到并发负载。
3. 忽略测量开销/在热路径打印；结果数组未对齐造成伪共享。
4. 编译器把循环优化掉，或实验被常量折叠。
5. 线程未同步起跑、未预热、只跑一次、只报最好成绩。
6. 混淆“服务时间”与“排队+服务时间”。
7. 改变多个变量（布局+线程+payload）后归因错误。
8. 用 `system_clock`/未校准 `rdtsc`；用 `asm barrier` 当内存序修复竞争。
9. 用 TSan 跑通就宣称无锁算法正确（TSan 不检查 ABA/UAF 逻辑/弱内存序）。
10. 不报告环境与线程绑定：别人无法复现或对比。

## 7. 自测

1. 为什么并发实验必须同时报告吞吐、延迟分位数和 CPU 时间/op？
2. 怎样防止编译器优化掉 benchmark 循环？为什么 `asm volatile("" ::: "memory")` 不能当作内存序同步？
3. 同步起跑为什么重要？有哪些实现方式？
4. 线程数超订对自旋等待和阻塞等待的影响有何不同？
5. `perf stat` 里哪些指标能辅助判断锁竞争/缓存争用/伪共享？
6. TSan 能发现什么、不能发现什么？无锁算法还需要哪些验证手段？
7. 写出你会如何在报告里描述一次 benchmark 的环境与配置。
