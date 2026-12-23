// 特殊用法：限制对象创建位置（仅堆上 / 仅栈上）
#include <cstddef>
#include <iostream>
#include <memory>

// 1) 只能堆上创建（经典写法：析构函数私有 + 静态工厂 + 显式 destroy/自定义 deleter）
class HeapOnly {
public:
    static int alive_count;

    static HeapOnly* create() {
        ++alive_count;
        return new HeapOnly();
    }

    void destroy() {
        --alive_count;
        delete this;  // 成员函数内可以访问私有析构
    }

    // 返回带自定义 deleter 的 unique_ptr，RAII 一样可用
    static std::unique_ptr<HeapOnly, void (*)(HeapOnly*)> create_unique() {
        ++alive_count;
        void (*deleter)(HeapOnly*) = [](HeapOnly* p) {
            --alive_count;
            delete p;
        };
        return std::unique_ptr<HeapOnly, void (*)(HeapOnly*)>(new HeapOnly(), deleter);
    }

private:
    HeapOnly() = default;
    ~HeapOnly() = default;  // 私有：栈对象在作用域结束无法调用析构 -> 编译失败
};
int HeapOnly::alive_count = 0;

// 2) 删除析构函数：也能阻止栈对象，但连 delete/正常析构也一起禁用了
struct DeletedDtor {
    DeletedDtor() = default;
    ~DeletedDtor() = delete;
    // DeletedDtor d;             // 编译错误：使用被删除的析构函数
    // DeletedDtor* p = new DeletedDtor();
    // delete p;                  // 编译错误：析构函数被删除，无法正常 delete
};

// 3) 只能栈上创建（禁止 new）：删除类专属 operator new / new[]
struct StackOnly {
    StackOnly() = default;

    static void* operator new(std::size_t) = delete;
    static void* operator new[](std::size_t) = delete;
    // StackOnly* p = new StackOnly();  // 编译错误：operator new 被删除
};

int main() {
    std::cout << "===== 1. HeapOnly：私有析构 + 静态工厂 =====\n";
    // HeapOnly h;                  // 编译错误：析构函数私有，不能创建栈对象
    HeapOnly* p = HeapOnly::create();
    std::cout << "  create() -> alive_count = " << HeapOnly::alive_count << '\n';
    // delete p;                    // 编译错误：析构函数私有，必须在类内 destroy
    p->destroy();
    std::cout << "  destroy() -> alive_count = " << HeapOnly::alive_count << '\n';

    {
        auto up = HeapOnly::create_unique();  // unique_ptr + 自定义 deleter
        std::cout << "  create_unique() -> alive_count = " << HeapOnly::alive_count << '\n';
    }
    std::cout << "  unique_ptr destroyed -> alive_count = " << HeapOnly::alive_count << '\n';

    std::cout << "\n===== 2. ~T() = delete：不能栈对象，也不能 delete =====\n";
    // DeletedDtor* dp = new DeletedDtor();  // 可以 new，但无法 delete（析构已删除）
    // 仅演示概念，不实际泄漏内存；正常项目不建议用 ~T() = delete 做 HeapOnly
    std::cout << "  DeletedDtor：可 new 但无法 delete，不适合有资源的 HeapOnly\n";

    std::cout << "\n===== 3. StackOnly：删除 operator new，只能栈上创建 =====\n";
    StackOnly s;  // OK
    (void)s;
    // StackOnly* sp = new StackOnly();  // 编译错误：operator new 被删除
    std::cout << "  StackOnly s; 栈对象创建成功\n";

    return 0;
}
