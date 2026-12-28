# 18 有界阻塞队列与无锁环形队列（工程封装）

> 类型：工程组件（后续手写实现）。
> 数据结构与实验对照：[`../06_SPSC环形队列/`](../06_SPSC环形队列/readme.md)、[`../07_MPMC与任务队列/`](../07_MPMC与任务队列/readme.md)。

## 1. 目标

把前面验证过的队列思想封装成接口清晰、有边界语义、可关闭、可测试的通用组件：

- `BoundedBlockingQueue<T>`：mutex + condition_variable（MPMC，阻塞/超时/非阻塞）。
- `SpscRingQueue<T, N>`：无锁 SPSC 环形队列（自旋/阻塞等待策略可配或由调用方轮询）。
- 统一接口风格，便于线程池/网络模块复用。

## 2. `BoundedBlockingQueue<T>` 设计

### 2.1 接口

```cpp
template <class T>
class BoundedBlockingQueue {
public:
    explicit BoundedBlockingQueue(size_t capacity);

    // 返回 false 表示队列已关闭/失败
    bool push(T v);                        // 队满阻塞等待
    bool try_push(T v);                    // 队满立即返回 false
    bool push_for(T v, std::chrono::microseconds timeout);  // C++11/14 可用 steady_clock::time_point

    bool pop(T& out);                      // 队空阻塞等待
    bool try_pop(T& out);
    bool pop_for(T& out, duration timeout);

    void close();                          // 唤醒所有等待者；后续 push 失败
    bool closed() const;
    size_t size() const;
    size_t capacity() const;
};
```

- 语义明确：`close()` 后 push 返回 false；pop 先取完剩余元素再返回 false（或按约定立即失败，写清楚并测）。
- 用 `std::condition_variable` 两个：`not_empty_`（消费者等）和 `not_full_`（生产者等）。
- 谓词：`not_empty: closed_ || !q_.empty()`；`not_full: closed_ || q_.size() < cap_`。
- `try_push`/`try_pop` 在同一把锁下判断，不等待。
- `push_for` 用 `wait_until(lk, deadline, pred)`，注意 steady_clock 单调。

### 2.2 存储实现

- 简单：`std::deque<T>`（C++11/14 支持 move-only 类型 push/pop 较友好）。
- 低延迟/缓存友好：预分配环形数组 `std::unique_ptr<T[]>` + `std::atomic<size_t>` 索引（锁保护下用普通 head/tail 即可）+ placement new/显式析构；`T` 可以非默认构造/非平凡类型。
- 大对象：队列存 `shared_ptr<T>` / `unique_ptr<T>` 或 move 进去；避免在锁内拷贝大 payload（锁内拷贝拉长临界区）。

### 2.3 关闭与析构

- `close()`：锁内置 `closed_ = true` → `not_empty_.notify_all()` + `not_full_.notify_all()`。
- 析构时若还有未消费元素：`deque` 自动析构（可能耗时，考虑在锁外移动出来后销毁）。
- 避免回调/析构函数里重入队列造成死锁。

## 3. `SpscRingQueue<T, N>` 设计

- 复用 [`../06_SPSC环形队列/`](../06_SPSC环形队列/readme.md) 的单调索引 + release/acquire 设计；容量 N 为 2 的幂（`static_assert`）。
- 提供 `try_push(T&&) / try_pop(T&)` 非阻塞接口；等待策略留给调用方（自旋/混合/外部 eventfd 唤醒）或提供 `wait_pop` 模板策略。
- 非平凡 T：槽位用 `std::aligned_storage` + placement new，管理元素构造/析构状态；异常安全（构造/移动抛异常时索引不推进）。
- 缓存对端索引本地变量（不是最新值也没关系，满/空时 acquire 刷新）。
- `head`/`tail`/数据区各自 `alignas(64)`；考虑元素大小与 cache line 布局。

## 4. 选型建议

| 场景 | 推荐 |
| --- | --- |
| 未知线程数/多生产者多消费者、需要阻塞与背压 | `BoundedBlockingQueue<T>`（mutex + cv） |
| 严格 1P1C、极低延迟、能控制等待策略 | `SpscRingQueue<T, N>` |
| 多生产者多消费者、超高吞吐且团队有能力维护 | Vyukov bounded MPMC / moodycamel 等成熟实现（慎自己写） |
| 线程池任务队列 | 默认先 `BoundedBlockingQueue<std::function<void()>>`，压测后再考虑优化 |

## 5. 测试清单

- 边界：容量 1/2/小容量；满时 push 阻塞、空时 pop 阻塞；回绕多轮（> N 次 push/pop）数据正确。
- 超时：`push_for`/`pop_for` 超时返回与谓词；虚假唤醒不误返回。
- 关闭：等待中的 push/pop 被唤醒并返回 false；关闭后剩余数据行为。
- 并发：1P1C、1PnC、nPnC 多轮随机 sleep 压测；TSan + ASan。
- 异常/非平凡类型：move-only 类型（`unique_ptr`）、抛异常构造、带计数器的析构校验无泄漏/无重复析构。
- 性能：吞吐、延迟分位数（大 payload vs 小 payload；move vs 拷贝）。

## 6. 常见坑

1. 有界队列忘记 `not_full_` 唤醒或关闭时没同时唤醒两个条件变量。
2. `close()` 后 `pop` 立即失败导致生产者已放入的元素丢失——语义要显式定义（排空 vs 丢弃）。
3. 环形数组 `T` 的默认构造要求（`T[N]` 会默认构造所有元素，move-only/无默认构造类型不满足）→ 用 aligned storage。
4. 容量不是 2 的幂却用 `& (N-1)`。
5. 无锁队列 `T` 构造异常后索引已经推进 → 后续读到未构造对象。
6. 锁内拷贝/移动大对象导致临界区长。
7. `condition_variable::wait_for` 的时钟与系统时间问题（使用 `steady_clock` 版本的 `wait_until`）。

## 7. 自测

1. 写出 `BoundedBlockingQueue` 的 `push/pop/close` 伪代码，说明每个条件变量的谓词。
2. `close()` 时为什么两个条件变量都要 `notify_all`？
3. 有界阻塞队列如何支持 `try_push` 与超时？用哪种时钟？
4. 环形数组存非平凡/非默认构造类型的 `T` 怎么实现？
5. SPSC 队列和 BoundedBlockingQueue 的接口与使用场景差异？
6. 测试一个并发队列需要覆盖哪些边界和并发场景？
