// 04 函数指针与成员函数指针示例（C++11/14）
#include <algorithm>
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

// ---------- 普通函数 ----------
int add(int a, int b) { return a + b; }
int sub(int a, int b) { return a - b; }
bool greater_int(int a, int b) { return a > b; }

// 函数指针作为参数：回调
using BinOp = int (*)(int, int);
int compute(int a, int b, BinOp op) { return op(a, b); }

// C 风格带上下文的回调
using EventCallback = void (*)(int, void*);
struct Context {
    int calls = 0;
};
void on_event(int value, void* ctx) {
    Context* c = static_cast<Context*>(ctx);
    ++c->calls;
    std::cout << "  on_event(" << value << "), calls = " << c->calls << '\n';
}
void fire(EventCallback cb, void* ctx) { cb(42, ctx); }

// 分发表
struct OpEntry {
    const char* name;
    int (*fn)(int, int);
};

// ---------- 成员函数指针 ----------
struct Greeter {
    std::string prefix;

    explicit Greeter(std::string p) : prefix(std::move(p)) {}

    void greet(const std::string& name) const { std::cout << "  " << prefix << name << '\n'; }
    int inc(int x) const { return x + 1; }
    virtual ~Greeter() = default;
};

int main() {
    std::cout << "===== 1. 函数指针声明与调用 =====\n";
    int (*fp)(int, int) = &add;  // 也可以写 = add
    std::cout << "  fp(2, 3) = " << fp(2, 3) << ", (*fp)(4, 5) = " << (*fp)(4, 5) << '\n';
    fp = sub;
    std::cout << "  fp = sub, fp(10, 3) = " << fp(10, 3) << '\n';

    std::cout << "\n===== 2. 作为函数参数（回调）=====\n";
    std::cout << "  compute(10, 3, add) = " << compute(10, 3, add) << '\n';
    std::cout << "  compute(10, 3, sub) = " << compute(10, 3, sub) << '\n';

    std::cout << "\n===== 3. 分发表 =====\n";
    OpEntry table[] = {{"add", add}, {"sub", sub}};
    for (const auto& e : table) {
        std::cout << "  " << e.name << "(10, 3) = " << e.fn(10, 3) << '\n';
    }

    std::cout << "\n===== 4. 带上下文的回调 =====\n";
    Context ctx;
    fire(on_event, &ctx);
    fire(on_event, &ctx);

    std::cout << "\n===== 5. 函数指针传给 std::sort =====\n";
    std::vector<int> v = {3, 1, 4, 1, 5};
    std::sort(v.begin(), v.end(), greater_int);  // 传函数指针作为比较器
    std::cout << "  sorted desc:";
    for (int x : v) std::cout << ' ' << x;
    std::cout << '\n';

    std::cout << "\n===== 6. 成员函数指针 =====\n";
    void (Greeter::*pmf)(const std::string&) const = &Greeter::greet;
    int (Greeter::*pinc)(int) const = &Greeter::inc;

    Greeter g{"hello "};
    (g.*pmf)("world");           // 对象调用
    std::cout << "  (g.*pinc)(41) = " << (g.*pinc)(41) << '\n';

    Greeter* pg = &g;
    (pg->*pmf)("via pointer");   // 指针调用

    // std::mem_fn 简化调用（C++11）
    auto greet_fn = std::mem_fn(&Greeter::greet);
    greet_fn(g, "via mem_fn");

    // 指向数据成员
    std::string Greeter::*pdata = &Greeter::prefix;
    std::cout << "  data member via .* -> " << g.*pdata << '\n';

    return 0;
}
