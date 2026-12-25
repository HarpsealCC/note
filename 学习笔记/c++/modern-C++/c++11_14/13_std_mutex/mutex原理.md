# mutex 原理（用户态 CAS + 内核 futex）

`std::mutex` 在 Linux/libstdc++ 下通常走 `pthread_mutex`，核心是：**无竞争在用户态用原子 CAS 拿锁；有竞争才通过 futex 陷入内核睡眠等待**。

## 1. `lock()` 两段

### 快路径（无竞争）

- 锁空闲（锁字为 0）
- 用一条**原子 CAS** 把锁字从 `0` 改成 `1`
- 成功直接返回，全程用户态，不陷入内核

### 慢路径（有竞争）

- CAS 失败，说明锁已被占用
- 短暂自旋重试，仍拿不到就调用 **futex 系统调用**进入内核
- 内核再检查一次锁值（防止竞态丢失唤醒），确认还需等待才把线程挂入等待队列睡眠
- 解锁时唤醒等待线程，醒来后重试加锁

## 2. 调用栈（到快慢路径）

```text
std::mutex::lock()                     // libstdc++: bits/std_mutex.h:113
  └─ __gthread_mutex_lock(&_M_mutex)   // -> pthread_mutex_lock
      └─ pthread_mutex_lock            // glibc: nptl/pthread_mutex_lock.c:75  __pthread_mutex_lock
          └─ lll_mutex_lock_optimized  // nptl/pthread_mutex_lock.c:34-49（单线程优化；否则 lll_lock）
              └─ __lll_lock            // sysdeps/nptl/lowlevellock.h:94-108
                  ├─ 快路径：atomic CAS (lock: 0 -> 1) 成功，返回
                  └─ 慢路径：CAS 失败 -> __lll_lock_wait_private / __lll_lock_wait
                                      // nptl/lowlevellock.c:24-51 -> futex_wait(...)
```

> 注：`lll_mutex_lock_optimized` 在单线程且 lock 为 0 时直接写 `__lock = 1`（不执行 CAS）；有多个线程或已锁时走 `lll_lock` → `__lll_lock`。

## 3. 流程示意

```text
lock():
  CAS(lock_word: 0 -> 1)
    ├─ 成功 ──────────────► 返回（用户态快路径）
    └─ 失败（已占用）
         ├─ 短暂自旋重试
         └─ 仍失败 -> futex(FUTEX_WAIT, &lock_word, expected)
                      内核检查锁值：已释放则返回重试；仍占用则睡眠等待
unlock():
  原子释放锁（置 0）
  若有等待者 -> futex(FUTEX_WAKE, ...) 唤醒等待线程
```

## 4. glibc 2.35 源码大致位置

路径相对 `/home/harpseal/src/glibc-2.35/`：

- **快路径入口（CAS）**：`sysdeps/nptl/lowlevellock.h:94-108` `__lll_lock`，第 99 行 `atomic_compare_and_exchange_bool_acq(__futex, 1, 0)`
- **慢路径入口（有竞争等待）**：`nptl/lowlevellock.c:24-51` `__lll_lock_wait_private` / `__lll_lock_wait`，`atomic_exchange_acquire(futex, 2)` 后调用 `futex_wait(futex, 2, ...)`
- **futex 系统调用封装**：`sysdeps/nptl/lowlevellock-futex.h:57-89`（`INTERNAL_SYSCALL(futex, ...)`、`lll_futex_wait`、`lll_futex_wake`；`FUTEX_WAIT`/`FUTEX_WAKE` 定义在 28-29 行）
- **解锁（释放锁字 + 唤醒）**：`sysdeps/nptl/lowlevellock.h:145-158`、`nptl/lowlevellock.c:54-65`
- **上层入口**：`nptl/pthread_mutex_lock.c:75-95`（普通 mutex 走 `lll_lock`）、`nptl/pthread_mutex_unlock.c:31-72`

> 注：glibc 2.35 普通 mutex 的慢路径代码里只有一次 `atomic_exchange_acquire` 检查就进入 `futex_wait`，没有显式用户态自旋；短暂自旋/自适应策略更多见于 adaptive mutex 或其他锁实现。
