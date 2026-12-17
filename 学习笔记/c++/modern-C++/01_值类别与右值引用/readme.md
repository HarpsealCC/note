# 01 值类别与右值引用

## 1. 值类别（value category）

C++ 的每个表达式都有一个值类别，决定它能怎么被使用、能绑定到什么引用上。

C++11 之后分为三种：

| 类别 | 说明 | 例子 |
| --- | --- | --- |
| lvalue（左值） | 有名字、有确定地址，可以取地址 | 变量 `x`、`*p`、`a[0]`、`++x`、返回左值引用的函数调用 |
| xvalue（将亡值） | 有地址但资源即将被"搬走"，是"右值"的一种 | `std::move(x)`、返回右值引用的函数调用、`static_cast<T&&>(x)` |
| prvalue（纯右值） | 字面量、临时对象，没有确定地址 | `42`、`x + 1`、`std::string("hi")`、返回非引用的函数调用 |

记忆方式：**lvalue + xvalue = glvalue（有地址）**，**xvalue + prvalue = rvalue（可以移动）**。

### 关键规则

1. **有名字的变量永远是 lvalue**，哪怕它的类型是右值引用 `T&&`。
   ```cpp
   int&& r = 1;
   // r 本身是 lvalue，取地址 &r 合法
   ```
2. `std::move` **不移动任何东西**，它只是一个 `static_cast<T&&>`，把表达式转成 xvalue。
3. 右值引用能绑定到右值，不能绑定到左值：
   ```cpp
   int&& a = 1;   // ok
   int x = 1;
   int&& b = x;   // 编译错误
   ```
4. **const 左值引用是"万能接收者"**：`const T&` 可以绑定到左值和右值，但它不能修改，也无法触发移动语义。
5. 取名/带括号对值类别的影响：
   - `decltype(x)` → `int`（变量声明的类型）
   - `decltype((x))` → `int&`（带括号的表达式是 lvalue）
   - `auto&&` / 模板 `T&&` 是"万能引用"（forwarding reference），推导规则留到 02。

## 2. `std::move` 与 `std::forward` 的初步认识

```cpp
std::move(x)   ≈ static_cast<std::remove_reference_t<T>&&>(x)
```

它本身零开销，真正的"搬资源"发生在随后调用的**移动构造/移动赋值**里。

## 3. 为什么需要右值引用

- 减少拷贝：临时对象/即将销毁的对象可以把资源（堆内存、文件句柄）直接"偷"过来
- 支撑移动构造/移动赋值、完美转发、unique_ptr 的转移语义

## 4. 编译运行

```bash
g++ -std=c++20 -Wall -Wextra -g example.cpp -o example && ./example
```

## 5. 自测

1. `int x = 0;` 中 `x`、`x + 0`、`std::move(x)`、`++x`、`x++` 分别是什么值类别？
2. `void f(std::string&& s)` 里直接写 `use(s);` 会调用哪个重载？为什么？怎么修正？
3. `std::move(x)` 执行后 `x` 一定能用吗？为什么？
4. 为什么 `const T&` 能绑定右值，但它不是万能方案？
