// 简易 shared_ptr 实现：理解控制块、引用计数、拷贝/移动/析构
#include <atomic>
#include <iostream>
#include <string>
#include <utility>

template <typename T> class SimpleSharedPtr {
    // 控制块：所有指向同一对象的 SimpleSharedPtr 共享一个 ControlBlock
    struct ControlBlock {
        T* ptr;
        std::atomic<long> strong{1}; // 强引用计数，初始为 1

        explicit ControlBlock(T* p) : ptr(p) {}
    };

    ControlBlock* cb_ = nullptr;

    void release() noexcept {
        if (cb_ == nullptr)
            return;
        // 计数减 1；如果减之前是 1，说明我是最后一个持有者，负责销毁对象和控制块
        if (cb_->strong.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            delete cb_->ptr;
            delete cb_;
        }
        cb_ = nullptr;
    }

public:
    SimpleSharedPtr() noexcept = default;

    // 接管一个裸指针；用 explicit 防止隐式转换
    explicit SimpleSharedPtr(T* p) : cb_(p ? new ControlBlock(p) : nullptr) {}

    // 拷贝构造：共享控制块，计数 +1（不抛异常）
    SimpleSharedPtr(const SimpleSharedPtr& other) noexcept : cb_(other.cb_) {
        if (cb_)
            cb_->strong.fetch_add(1, std::memory_order_relaxed);
    }

    // 移动构造：直接偷走控制块，计数不变
    SimpleSharedPtr(SimpleSharedPtr&& other) noexcept : cb_(other.cb_) {
        other.cb_ = nullptr;
    }

    // 拷贝赋值：先释放自己原有对象，再共享 other
    SimpleSharedPtr& operator=(const SimpleSharedPtr& other) noexcept {
        if (this != &other) { // 防止自赋值
            release();
            cb_ = other.cb_;
            if (cb_)
                cb_->strong.fetch_add(1, std::memory_order_relaxed);
        }
        return *this;
    }

    // 移动赋值：先释放自己，再偷走 other 的控制块
    SimpleSharedPtr& operator=(SimpleSharedPtr&& other) noexcept {
        if (this != &other) {
            release();
            cb_ = other.cb_;
            other.cb_ = nullptr;
        }
        return *this;
    }

    ~SimpleSharedPtr() {
        release();
    }

    // reset：释放当前对象，接管新指针（默认置空）
    void reset(T* p = nullptr) noexcept {
        SimpleSharedPtr tmp(p);
        swap(tmp);
    } // tmp 析构时释放旧对象

    void swap(SimpleSharedPtr& other) noexcept {
        std::swap(cb_, other.cb_);
    }

    T* get() const noexcept {
        return cb_ ? cb_->ptr : nullptr;
    }
    T& operator*() const noexcept {
        return *get();
    }
    T* operator->() const noexcept {
        return get();
    }
    explicit operator bool() const noexcept {
        return get() != nullptr;
    }

    long use_count() const noexcept {
        return cb_ ? cb_->strong.load(std::memory_order_relaxed) : 0;
    }
};

// 类似 make_shared 的辅助函数（简化版：未做单块内存优化，也未处理 ControlBlock 分配失败时裸指针 p 的泄漏）
template <typename T, typename... Args> SimpleSharedPtr<T> make_simple_shared(Args&&... args) {
    return SimpleSharedPtr<T>(new T(std::forward<Args>(args)...));
}

struct Resource {
    std::string name;
    explicit Resource(std::string n) : name(std::move(n)) {
        std::cout << "  + Resource(" << name << ")\n";
    }
    ~Resource() {
        std::cout << "  - Resource(" << name << ")\n";
    }
    void hello() const {
        std::cout << "  hello from " << name << '\n';
    }
};

int main() {
    std::cout << "===== 1. 创建与拷贝 =====\n";
    {
        auto a = make_simple_shared<Resource>("A");
        std::cout << "  a.use_count() = " << a.use_count() << '\n';
        {
            auto b = a; // 拷贝构造：计数 +1
            std::cout << "  after copy b, use_count = " << a.use_count() << '\n';
            b->hello(); // operator->
            std::cout << "  (*b).name = " << (*b).name << '\n';
        } // b 析构，计数 -1
        std::cout << "  b destroyed, use_count = " << a.use_count() << '\n';
    } // a 析构，计数归零，对象销毁
    std::cout << "  -- scope end --\n";

    std::cout << "\n===== 2. 拷贝赋值与自赋值 =====\n";
    {
        auto a = make_simple_shared<Resource>("A2");
        auto b = make_simple_shared<Resource>("B2");
        std::cout << "  before assign: a=" << a.use_count() << ", b=" << b.use_count() << '\n';
        b = a; // B2 被释放，b 改指向 A2，A2 计数变 2
        std::cout << "  after b = a: a=" << a.use_count() << ", b=" << b.use_count() << '\n';
        b = b; // 自赋值不应出问题
        std::cout << "  after b = b: b=" << b.use_count() << '\n';
    }
    std::cout << "  -- scope end --\n";

    std::cout << "\n===== 3. 移动 =====\n";
    {
        auto a = make_simple_shared<Resource>("Moved");
        std::cout << "  before move: a.use_count()=" << a.use_count() << '\n';
        auto b = std::move(a); // 移动构造：计数不变，a 置空
        std::cout << "  after move: a.use_count()=" << a.use_count()
                  << ", b.use_count()=" << b.use_count() << ", a.get()==nullptr? "
                  << (a.get() == nullptr) << '\n';
    }
    std::cout << "  -- scope end --\n";

    std::cout << "\n===== 4. reset 与 use_count 归零 =====\n";
    {
        auto a = make_simple_shared<Resource>("Reset");
        a.reset(); // 释放对象
        std::cout << "  after reset: a.use_count()=" << a.use_count()
                  << ", bool(a)=" << static_cast<bool>(a) << '\n';
    }
    std::cout << "  -- scope end --\n";

    return 0;
}
