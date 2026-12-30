# 13 std::mutex（C++11 / C++14）

> TODO(impl): 理解 glibc/libstdc++ `pthread_mutex` 与 futex 实现细节（normal/adaptive/elision/robust、等待队列与唤醒；已有 `mutex原理.md` 可继续深入）

> 互斥量用于保护共享数据、避免 data race。本章讲互斥量家族、RAII 锁管理（`lock_guard`/`unique_lock`）、死锁避免、`condition_variable` 条件变量、`call_once` 和读写锁；`future`/`promise`/`async` 放到后续 `并发/` 模块。

## 1. 为什么需要互斥量

```cpp
long counter = 0;
// 多个线程同时执行 ++counter：load -> add -> store 三步交错，结果不确定
```

- **data race（数据竞争）**：多个线程并发访问同一内存位置，至少一个写且无同步 → C++ 标准规定是**未定义行为**（不只是结果错）
- **race condition（竞态条件）**：程序结果依赖线程执行时序（即使没有 data race）
- mutex 保证同一时刻只有一个线程进入临界区（critical section），保护**共享数据**（不是“保护代码”）
- 加锁/解锁必须正确配对；即使临界区抛异常也要解锁 → 用 RAII 锁对象

## 2. 互斥量类型

| 类型 | 说明 |
| --- | --- |
| `std::mutex` | 独占互斥量，最常用；同一线程不能重复 lock（会死锁/UB） |
| `std::recursive_mutex` | 同一线程可重复加锁/解锁（用于递归调用），一般尽量不用 |
| `std::timed_mutex` | 支持 `try_lock_for` / `try_lock_until` 超时加锁 |
| `std::recursive_timed_mutex` | 递归 + 超时 |
| `std::shared_timed_mutex`（C++14） | 读写锁：多个读（`shared_lock`）或一个写（`unique_lock`） |
| `std::shared_mutex`（C++17） | 读写锁，C++14 用 `shared_timed_mutex` 即可 |

所有 mutex 都不可拷贝/移动。

## 3. RAII 锁管理

### `std::lock_guard`（C++11）

最轻量的 RAII 锁：构造时加锁（或 `adopt_lock` 接管已加锁的 mutex），析构时解锁。

```cpp
std::mutex m;
{
    std::lock_guard<std::mutex> lk(m);  // 加锁
    // 临界区
}  // 析构自动解锁（包括异常栈展开）
```

- 不可拷贝/移动；不能中途 unlock/relock
- 构造参数可带 `std::adopt_lock`：假设 mutex 已经被当前线程锁住，只负责解锁（常配合 `std::lock`）

### `std::unique_lock`（C++11）

更灵活的 RAII 锁（可移动、可延迟锁、可中途解锁、可超时）：

```cpp
std::mutex m;

std::unique_lock<std::mutex> lk1(m);                    // 构造即 lock
std::unique_lock<std::mutex> lk2(m, std::defer_lock);   // 暂不加锁，之后可 lk2.lock()
std::unique_lock<std::mutex> lk3(m, std::try_to_lock);  // 尝试 lock，看 lk3.owns_lock()
std::unique_lock<std::mutex> lk4(m, std::adopt_lock);   // 接管已锁的 mutex

lk2.lock();
lk2.unlock();
```

- 可移动不可拷贝：`std::unique_lock<std::mutex> lk5(std::move(lk2));`
- `owns_lock()` 判断当前是否持锁
- `std::condition_variable::wait` 需要 `unique_lock`（后置并发内容）
- 比 `lock_guard` 多一点状态开销；简单场景用 `lock_guard` 即可

### `std::shared_lock`（C++14）

配合 `std::shared_timed_mutex` 做共享读锁：多个 `shared_lock` 可同时持有；写锁用 `unique_lock` 独占。

## 4. 多把锁与死锁避免

### 死锁原因

- 线程 A 锁 m1 后等 m2，线程 B 锁 m2 后等 m1 → 互相等待
- 同一线程重复锁同一个非递归 mutex
- 持锁时调用可能再次加锁的函数/未知外部回调

避免方法：规定统一锁顺序；或使用 `std::lock` 一次锁定多个 mutex（内部避免死锁）：

```cpp
std::mutex m1, m2;
std::lock(m1, m2);                                      // 同时锁住，内部避免死锁
std::lock_guard<std::mutex> lk1(m1, std::adopt_lock);   // 接管已有锁
std::lock_guard<std::mutex> lk2(m2, std::adopt_lock);
```

- `std::try_lock(m1, m2)`：依次尝试加锁，全部成功返回 -1，否则返回失败下标并释放已锁的
- `std::lock` 之后必须用 `adopt_lock` 的 RAII 对象接管，异常/提前返回时才能解锁

## 5. `std::condition_variable` 条件变量（等待 / 通知）

互斥量只保证互斥，不解决“条件还没满足时如何等待”。例如消费者等队列非空、线程等某个任务到达：如果循环加锁检查就会忙等浪费 CPU。`std::condition_variable`（`<condition_variable>`）配合互斥量实现**阻塞等待 + 通知唤醒**。

### 基本接口

```cpp
std::mutex m;
std::condition_variable cv;
bool ready = false;

// 等待方：必须持有一个 unique_lock<mutex>，wait 会原子地解锁并休眠，唤醒后重新加锁再返回
std::unique_lock<std::mutex> lk(m);
cv.wait(lk, [&] { return ready; });   // 带谓词的 wait：等价于 while (!ready) cv.wait(lk);

// 通知方：修改共享状态（持锁），然后 notify
{
    std::lock_guard<std::mutex> lk2(m);
    ready = true;
}
cv.notify_one();   // 或 cv.notify_all();
```

- `wait(lock)`：无条件阻塞；`wait(lock, pred)`：等价于 `while (!pred()) wait(lock);`，**推荐总用带谓词版本**
- `wait_for(lock, duration, pred)` / `wait_until(lock, time_point, pred)`：带超时，返回是否满足条件
- `notify_one()` 唤醒一个等待线程；`notify_all()` 唤醒全部
- `condition_variable` 只能配 `std::unique_lock<std::mutex>`；需要配其他锁类型用 `condition_variable_any`
- 不能配 `lock_guard`（它不能中途解锁/重新加锁）

### 为什么必须用谓词：虚假唤醒与丢失唤醒

1. **虚假唤醒（spurious wakeup）**：`wait` 可能在没有 `notify` 的情况下自己返回；`while (!pred) wait` / `wait(lk, pred)` 会重新检查条件
2. **丢失唤醒（lost wakeup）**：通知方在等待方进入 wait 之前就 `notify`，之后等待方会永远睡下去——因此“修改共享状态 + 检查条件”必须在**同一个 mutex 保护下**完成，谓词依赖的变量由 mutex 保护
3. **notify 时是否持锁**：`notify_one/all` 可以在持锁或不持锁时调用（都合法）；常见优化是修改完状态后先 `unlock()` 再 `notify`，减少被唤醒线程立刻阻塞在锁上的竞争

### 典型模式：有界生产者-消费者队列

```cpp
class BoundedQueue {
    std::mutex m_;
    std::condition_variable not_empty_, not_full_;
    std::deque<int> q_;
    std::size_t cap_;

public:
    explicit BoundedQueue(std::size_t cap) : cap_(cap) {}

    void push(int v) {
        std::unique_lock<std::mutex> lk(m_);
        not_full_.wait(lk, [&] { return q_.size() < cap_; });  // 队满等待
        q_.push_back(v);
        lk.unlock();
        not_empty_.notify_one();                              // 通知消费者
    }

    int pop() {
        std::unique_lock<std::mutex> lk(m_);
        not_empty_.wait(lk, [&] { return !q_.empty(); });     // 队空等待
        int v = q_.front();
        q_.pop_front();
        lk.unlock();
        not_full_.notify_one();                               // 通知生产者
        return v;
    }
};
```

- 队列本身由 `m_` 保护；两个条件变量分别表示“非空”和“未满”
- 多个消费者/生产者共享一个条件变量时，`notify_one` 可能唤醒一个条件不满足的线程；谓词会再检查，必要时用 `notify_all`
- `condition_variable` 对象生命周期必须长于所有等待它的线程；不要销毁仍在等待的 cv

### 常见坑

- 在未持有锁的情况下调用 `wait`（UB/未定义行为）；必须传已加锁的 `unique_lock`
- 用 `lock_guard` 调 `wait`（编译失败/不支持）
- 不写谓词：虚假唤醒导致继续执行时条件不成立
- 谓词读写的数据没有被同一把 mutex 保护 → data race
- 在谓词里再次锁同一把 mutex（死锁）；谓词应简单、无副作用
- 销毁条件变量时还有线程在等待 → UB
- 多个不同条件共用一个 cv：可能唤醒“错的”线程；分离 cv 或用谓词 + notify_all

## 6. 线程安全的一次性初始化：`std::call_once`

```cpp
std::once_flag flag;
int resource = 0;

auto init = [&] {
    resource = 42;
    std::cout << "init once\n";
};

std::thread t1([&] { std::call_once(flag, init); });
std::thread t2([&] { std::call_once(flag, init); });
t1.join(); t2.join();
```

- `call_once(flag, callable)`：多个线程并发调用时只执行一次；其他线程等待完成
- 如果初始化抛异常，下一次调用会重试
- C++11 的局部静态变量初始化也是线程安全的（magic static），也可以用于单例

## 7. 常见设计要点与坑

1. **mutex 保护数据而不是“代码块”**：所有访问共享数据的地方都要用同一把锁（读和写都要）
2. **临界区尽量小**：不要在持锁期间做 IO、sleep、长时间计算、调用未知回调
3. **锁粒度**：锁太大并发差；锁太小可能多次加锁/不一致；按数据边界设计
4. **`const` 成员函数里加锁**：mutex 成员声明为 `mutable std::mutex m_;`
5. **递归锁慎用**：`recursive_mutex` 掩盖设计问题，且计数出错容易导致未解锁；优先重构不加锁的私有实现
6. **不要拷贝/移动 mutex**；mutex 的生命周期必须长于所有使用它的线程（通常作为类成员或静态对象）
7. **`lock_guard`/`unique_lock` 生命周期**：RAII 对象离开作用域即解锁；不要把锁对象误返回或存起来导致锁一直持有
8. **同一线程重复 lock 普通 `std::mutex`**：UB/死锁
9. **死锁排查**：保持锁顺序一致；用 `std::lock` 同时锁多把；必要时 `try_lock` + 退避

## 8. 编译运行

```bash
g++ -std=c++14 -pthread -Wall -Wextra -g example.cpp -o example && ./example
```

`example.cpp` 覆盖：`mutex` + `lock_guard` 保护共享计数器、`unique_lock` 的 `defer_lock`/`try_to_lock`/移动、`std::lock` + `adopt_lock` 同时锁两把锁、`call_once` 一次性初始化、`recursive_mutex`、`timed_mutex` 超时锁、`shared_timed_mutex` 读写锁、`mutable mutex` 的 const 成员函数、`condition_variable` 有界生产者-消费者队列。

## 9. 自测

1. data race 和 race condition 有什么区别？mutex 解决的是哪一个？
2. `lock_guard` 和 `unique_lock` 有什么区别？什么时候用 `unique_lock`？
3. `std::lock` 如何避免死锁？之后为什么用 `adopt_lock` 的 `lock_guard` 接管？
4. `unique_lock` 的 `defer_lock`、`try_to_lock`、`adopt_lock` 分别什么含义？
5. `condition_variable` 的 `wait` 为什么要配 `unique_lock`？`wait(lk, pred)` 里的谓词解决了什么问题？
6. 什么是虚假唤醒和丢失唤醒？怎么避免？
7. `std::call_once` 怎么用？它和局部静态变量初始化有什么关系？
8. 为什么 `recursive_mutex` 要慎用？
9. 在 `const` 成员函数里要用 mutex 怎么办？
10. 写出 `std::shared_timed_mutex` 下读锁和写锁的用法。
