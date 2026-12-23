// Rule of 5 示例：自己管理裸指针资源的 Buffer
#include <algorithm>
#include <cstddef>
#include <iostream>
#include <utility>
#include <vector>

class Buffer {
    int* data_ = nullptr;
    std::size_t size_ = 0;

public:
    explicit Buffer(std::size_t n) : data_(new int[n]{}), size_(n) {
        std::cout << "  [ctor] Buffer(" << size_ << ")\n";
    }

    // 1) 拷贝构造
    Buffer(const Buffer& other) : data_(new int[other.size_]), size_(other.size_) {
        std::copy(other.data_, other.data_ + size_, data_);
        std::cout << "  [copy ctor] size=" << size_ << '\n';
    }

    // 2) 拷贝赋值：copy-and-swap，自赋值安全、异常安全
    Buffer& operator=(const Buffer& other) {
        if (this != &other) {
            Buffer tmp(other);  // 可能抛异常，原对象保持不变
            swap(tmp);
        }
        std::cout << "  [copy assign] size=" << size_ << '\n';
        return *this;
    }

    // 3) 移动构造：偷指针并把源对象置空，必须 noexcept
    Buffer(Buffer&& other) noexcept
        : data_(std::exchange(other.data_, nullptr)), size_(std::exchange(other.size_, 0)) {
        std::cout << "  [move ctor] size=" << size_ << '\n';
    }

    // 4) 移动赋值：先释放自己，再接管对方资源，必须 noexcept
    Buffer& operator=(Buffer&& other) noexcept {
        if (this != &other) {
            delete[] data_;
            data_ = std::exchange(other.data_, nullptr);
            size_ = std::exchange(other.size_, 0);
        }
        std::cout << "  [move assign] size=" << size_ << '\n';
        return *this;
    }

    // 5) 析构
    ~Buffer() {
        if (data_ != nullptr) {
            std::cout << "  [dtor] Buffer(" << size_ << ")\n";
        }
        delete[] data_;
    }

    void swap(Buffer& other) noexcept {
        std::swap(data_, other.data_);
        std::swap(size_, other.size_);
    }
    std::size_t size() const noexcept { return size_; }
};

int main() {
    std::cout << "===== 1. 拷贝构造与拷贝赋值 =====\n";
    Buffer a(3);
    Buffer b = a;   // 拷贝构造
    b = a;          // 拷贝赋值（自赋值也安全）
    std::cout << "  a.size()=" << a.size() << ", b.size()=" << b.size() << '\n';

    std::cout << "\n===== 2. 移动构造与移动赋值 =====\n";
    Buffer c = std::move(a);  // 移动构造，a 被置空
    std::cout << "  after move ctor: a.size()=" << a.size() << ", c.size()=" << c.size() << '\n';
    c = std::move(b);         // 移动赋值，b 被置空，c 原资源被释放
    std::cout << "  after move assign: b.size()=" << b.size() << ", c.size()=" << c.size() << '\n';

    std::cout << "\n===== 3. vector 扩容时优先移动（因为移动是 noexcept）=====\n";
    std::vector<Buffer> vec;
    vec.reserve(1);
    vec.emplace_back(10);
    vec.emplace_back(20);
    vec.emplace_back(30);  // 触发扩容：已有元素被 move 到新内存，而不是拷贝
    std::cout << "  vec.size()=" << vec.size() << '\n';

    std::cout << "\n===== 4. 离开作用域，全部自动析构 =====\n";
    return 0;
}
