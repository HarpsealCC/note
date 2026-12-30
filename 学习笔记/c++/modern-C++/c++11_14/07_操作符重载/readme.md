# 07 操作符重载（C++11 / C++14）

> TODO(impl): 理解成员/非成员运算符的脱糖与重载决议、`operator->`/`operator[]` 特殊规则、转换运算符参与重载的实现

> 操作符重载让用户自定义类型也能用 `+`、`==`、`[]`、`<<` 等写法，本质是函数调用 `operator+(a, b)` 的语法糖。重点记住：**哪些操作符必须写成成员函数、哪些必须/推荐写成非成员函数**。

## 1. 基本规则

- 不能重载的操作符：`::`、`.`、`.*`、`?:`、`sizeof`、`typeid`、`alignof`、`typeid` 等
- 不能改变操作符的优先级、结合性、操作数个数
- 至少有一个操作数是用户自定义类型（不能全是内置类型）
- 不能发明新的操作符（比如不能写 `**`）
- 可重载的部分：

| 类别 | 操作符 |
| --- | --- |
| 算术 | `+ - * / % ^ & \| ~ << >>` |
| 比较 | `== != < > <= >=` |
| 逻辑 | `! && \|\|`（不建议重载 `&&`/`\|\|`，见坑点） |
| 赋值/复合赋值 | `= += -= *= /= %= ^= &= \|= <<= >>=` |
| 自增自减 | `++ --` |
| 下标/调用/访问 | `[] () -> ->*` |
| 流 | `<< >>` |
| 内存 | `new delete new[] delete[]`（放到 `内存/` 模块讲） |
| 其他 | `,`、一元 `+`/`-`、`*` 解引用、`&` 取地址 |

## 2. 成员函数 vs 非成员函数（重点）

| 操作符 | 成员函数 | 非成员函数 | 说明 |
| --- | --- | --- | --- |
| `=` | **必须** | ✗ | 只能是 non-static 成员；与拷贝/移动赋值（特殊成员）关联 |
| `[]` | **必须** | ✗ | 只能是成员；通常写 const / 非 const 两个重载 |
| `()` | **必须** | ✗ | 只能是成员；仿函数 `operator()` |
| `->`、`->*` | **必须** | ✗ | 只能是成员；指针类/智能指针常用 |
| 类型转换 `operator T()` | **必须** | ✗ | 转换函数只能是成员，不能是 static 或 friend |
| `<<`、`>>`（流操作） | ✗（不推荐） | **必须/推荐非成员** | 左操作数是 `std::ostream`/`istream`，不能给标准库类加成员，所以必须非成员（通常 `friend` 访问私有成员） |
| 对称二元运算 `+ - * / == != < > <= >=` | 可 | **推荐非成员** | 非成员让左右操作数都能参与隐式转换，如 `1 + Vec2` 和 `Vec2 + 1` 都可用 |
| 复合赋值 `+= -= *= /= ...` | **推荐成员** | 可 | 修改左操作数自身，返回 `T&` |
| 一元 `- ! ~ ++ --` | **推荐成员** | 可 | `++`/`--` 前置和后置都用成员更自然 |
| 解引用 `*`、下标以外的访问 | 推荐成员 | 可 | 智能指针/迭代器常用成员 |
| `,`、`&&`、`||`、`&` 取地址 | 可 | 可 | **一般不要重载**：会破坏短路、求值顺序、取地址语义 |

### 为什么对称运算符推荐非成员？

```cpp
class Vec2 {
public:
    Vec2(double x = 0, double y = 0);   // 允许 double 隐式转换为 Vec2
    // 非成员（friend）：也可以直接访问私有成员
    friend Vec2 operator+(Vec2 lhs, const Vec2& rhs);
};
```

写成非成员 `operator+(Vec2 lhs, const Vec2& rhs)` 后：

```cpp
Vec2 a(1, 2);
Vec2 b = a + 1.0;   // 右边 double 隐式转换 -> Vec2(1,0)
Vec2 c = 1.0 + a;   // 左边 double 隐式转换 -> Vec2(1,0)（成员版本做不到！）
```

如果 `operator+` 写成成员函数 `Vec2 Vec2::operator+(const Vec2&) const`，左操作数必须是 `Vec2`，`1.0 + a` 就找不到可用重载。这也是为什么 `std::string` 的拼接提供了非成员版本。

### 非成员运算符与 `explicit` 构造函数

注意：**非成员运算符能让左右操作数都参与隐式转换，但前提是转换构造函数不是 `explicit`**。

```cpp
class Vec2 {
public:
    Vec2(double x = 0.0, double y = 0.0);          // 非 explicit：double 可隐式转 Vec2
    friend Vec2 operator+(Vec2 lhs, const Vec2& rhs);
};
```

- 非 explicit + 非成员 `operator+`：`1.0 + a`、`a + 1.0` 都可行
- 如果构造函数改成 `explicit Vec2(double x = 0.0, double y = 0.0);`：`1.0 + a` 和 `a + 1.0` **都会编译失败**（`double` 不能隐式转 `Vec2`），只能写 `Vec2(1.0) + a`
- 成员 `operator+` 即使构造函数不是 explicit：`a + 1.0` 可行（右操作数可隐式转换），但 `1.0 + a` 不行（成员函数的左操作数必须是 `Vec2` 对象，不能从 `double` 转换）

`friend` 只影响访问权限，不影响隐式转换规则；非成员运算符也可以是普通自由函数。

| 设计 | 效果 |
| --- | --- |
| 非成员运算符 + 非 explicit 构造 | 支持混合类型运算（如 `1.0 + vec`、`"abc" + str`） |
| 构造函数加 `explicit` | 禁止意外的隐式转换（如 `Vec2 v = 3.0;`、`vec + 1`），混合运算需显式构造或额外重载 |
| 运算符成员 vs 非成员 | 决定左操作数能否参与隐式转换；`friend` 只是访问控制 |

## 3. 常见操作符写法约定

### 返回类型

- 算术/比较/逻辑：返回**值**（或 `bool`），不要返回引用
- 复合赋值 `+=`：返回 `T&`（`*this`），支持 `a += b += c`
- 前置 `++`/`--`：返回 `T&`（修改后的自身）
- 后置 `++`/`--`：返回修改前的**值** `T`；用 `operator++(int)` 的哑参数区分
- 流 `<<`/`>>`：返回 `std::ostream&` / `std::istream&`，支持链式 `cout << a << b`

```cpp
Vec2& operator+=(const Vec2& rhs) { x_ += rhs.x_; y_ += rhs.y_; return *this; }

Vec2& operator++()    { ++x_; ++y_; return *this; }       // 前置
Vec2  operator++(int) { Vec2 old(*this); ++(*this); return old; }  // 后置
```

### `operator[]`

- 必须成员；一般返回引用以便读写
- 成对提供 `const` 与非 `const` 版本：

```cpp
int& operator[](std::size_t i) { return data_[i]; }
const int& operator[](std::size_t i) const { return data_[i]; }
```

const 对象调用 const 版本只能读，非 const 对象调用非 const 版本可写。越界检查需要自己加。

### `operator<<` / `operator>>`

- 必须写成非成员（接收 `std::ostream&` 在左边），通常声明为 `friend` 访问私有成员：

```cpp
friend std::ostream& operator<<(std::ostream& os, const Vec2& v) {
    return os << '(' << v.x_ << ", " << v.y_ << ')';
}
```

### 类型转换运算符 `operator T()`

- 必须成员；可以 `explicit` 防止隐式转换出问题：

```cpp
explicit operator bool() const { return x_ != 0 || y_ != 0; }
```

- 加 `explicit` 后可以用于 `if (v)`、`!v`、`v && ...` 等语境，但不会隐式转成 int/bool 参与算术/比较（避免 `v + 1` 这种奇怪代码）
- 一般**不要写非 explicit 的 `operator int()`/`operator double()`**，容易引起重载歧义和意外转换；需要转换时提供具名函数如 `to_int()` 或 explicit 转换

### `operator->`

`p->member` 会递归调用 `operator->()` 直到得到裸指针：

```cpp
struct Holder {
    Box b;
    Box* operator->() { return &b; }
};
Holder h;
h->get();  // 等价于 (h.operator->())->get()
```

智能指针/迭代器就是靠它实现“像指针一样访问对象”。

## 4. 不推荐重载 / 要注意的操作符

1. **`&&`、`||`**：重载后失去**短路求值**，两边都会求值，行为可能出乎意料
2. **`,`（逗号）**：重载后失去求值顺序保证，几乎不这样用
3. **`&`（取地址）**：重载后 `&obj` 不再返回地址，容易破坏泛型/库代码
4. 比较操作符要**语义一致**：`a == b` 为 true 通常要求 `a != b` 为 false；用于 `std::set`/`std::sort` 的 `<` 必须满足 strict weak ordering（见 04 章）
5. 重载 `==` 后注意与 hash/容器一致性（自定义 `std::unordered_map` 时 `KeyEqual` 要和 `==` 一致）
6. `operator=`、`operator[]`、`operator()`、`operator->` 必须是**非 static 成员函数**
7. 不要随便让运算符返回引用（除赋值类/流/自增前缀等需要修改左操作数的场景）

## 5. 示例

- `example_basic.cpp`：`Vec2`
  - 非成员对称 `+`、`-`、`==`、`!=`、流输出 `<<`
  - 成员 `+=`、`-=`、前置/后置 `++`
  - `explicit operator bool()`
  - 验证 `1.0 + a`（非成员带来的隐式转换对称性）
- `example_special_ops.cpp`：
  - `IntArray` 的 const / 非 const `operator[]`
  - `Holder` 的 `operator->` 链式访问
  - 仿函数 `operator()`（衔接 04 函数指针与仿函数）
  - 一元 `-` / `!` 等成员形式

## 6. 编译运行

```bash
g++ -std=c++14 -Wall -Wextra -g example_basic.cpp -o example_basic && ./example_basic
g++ -std=c++14 -Wall -Wextra -g example_special_ops.cpp -o example_special_ops && ./example_special_ops
```

## 7. 自测

1. 哪些操作符必须是成员函数？哪些必须/推荐是非成员函数？为什么 `<<` 不能写成成员？
2. 为什么对称的 `+`、`==` 推荐非成员（friend）实现？签名为 `operator+(Vec2, const Vec2&)` 时 `1.0 + v` 怎么工作？
3. 前置 `++` 和后置 `++` 的签名、返回类型分别是什么？
4. `operator[]` 为什么通常要写 const 和非 const 两个版本？
5. `explicit operator bool()` 和普通 `operator bool()` 有什么区别？为什么加 `explicit`？
6. 为什么不要重载 `&&`、`||`、`,`、取地址 `&`？
7. `operator+=` 和 `operator+` 的返回类型分别是什么？为什么？
8. `operator->` 的递归调用规则是怎样的？
