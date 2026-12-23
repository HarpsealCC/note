// 移动语义实战：std::move 退化为拷贝、RVO/NRVO、std::exchange、exchange vs swap
#include <cstddef>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

// ---------- 观察构造/拷贝/移动次数 ----------
struct Tracked {
    std::string name;

    explicit Tracked(std::string n) : name(std::move(n)) {
        std::cout << "  [ctor]   " << name << '\n';
    }
    Tracked(const Tracked& other) : name(other.name) {
        std::cout << "  [copy]   " << name << '\n';
    }
    Tracked(Tracked&& other) noexcept : name(std::move(other.name)) {
        std::cout << "  [move]   " << name << '\n';
    }
    ~Tracked() { std::cout << "  [dtor]   " << name << '\n'; }
};

Tracked make_rvo() {
    return Tracked("rvo");  // RVO：直接构造在目标位置
}
Tracked make_nrvo() {
    Tracked t("nrvo");
    return t;  // NRVO：具名局部变量直接构造在目标位置
}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpessimizing-move"
Tracked make_bad_return() {
    Tracked t("bad_return");
    return std::move(t);  // 阻止 NRVO，强制移动（反面示例，故意触发 warning）
}
#pragma GCC diagnostic pop

// 只可拷贝（声明了拷贝构造，抑制了隐式移动）
struct CopyOnly {
    int v = 0;
    CopyOnly() = default;
    explicit CopyOnly(int x) : v(x) {}
    CopyOnly(const CopyOnly& other) : v(other.v) {
        std::cout << "  [CopyOnly copy]\n";
    }
};

// ---------- std::exchange 实现移动构造/赋值 ----------
class Buffer {
    int* data_ = nullptr;
    std::size_t size_ = 0;

public:
    explicit Buffer(std::size_t n) : data_(new int[n]{}), size_(n) {
        std::cout << "  [Buffer ctor] size=" << size_ << '\n';
    }

    Buffer(Buffer&& other) noexcept
        : data_(std::exchange(other.data_, nullptr)),
          size_(std::exchange(other.size_, 0)) {
        std::cout << "  [Buffer move ctor] size=" << size_ << '\n';
    }

    Buffer& operator=(Buffer&& other) noexcept {
        if (this != &other) {
            delete[] data_;
            data_ = std::exchange(other.data_, nullptr);
            size_ = std::exchange(other.size_, 0);
        }
        std::cout << "  [Buffer move assign] size=" << size_ << '\n';
        return *this;
    }

    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    ~Buffer() { delete[] data_; }

    void swap(Buffer& other) noexcept {
        std::swap(data_, other.data_);
        std::swap(size_, other.size_);
    }
    std::size_t size() const { return size_; }
    int* release() noexcept {
        size_ = 0;
        return std::exchange(data_, nullptr);
    }
};

int main() {
    std::cout << "===== 1. const 对象的 std::move 退化为拷贝 =====\n";
    {
        const std::string s = "hello";
        std::string t = std::move(s);  // const T&& 不能绑定 T&&，走拷贝
        std::cout << "  s = " << s << ", t = " << t << '\n';
        (void)t;
    }

    std::cout << "\n===== 2. 没有移动构造的类型：std::move 仍走拷贝 =====\n";
    {
        CopyOnly a(7);
        CopyOnly b = std::move(a);  // 只声明了拷贝构造 -> 拷贝
        std::cout << "  b.v = " << b.v << '\n';
    }

    std::cout << "\n===== 3. moved-from 状态 =====\n";
    {
        std::unique_ptr<int> p(new int(1));
        auto q = std::move(p);
        std::cout << "  after move: p == nullptr? " << (p == nullptr)
                  << ", *q = " << *q << '\n';
    }

    std::cout << "\n===== 4. RVO / NRVO / return std::move(local) =====\n";
    std::cout << "  -- make_rvo() --\n";
    {
        Tracked a = make_rvo();
        (void)a;
    }
    std::cout << "  -- make_nrvo() --\n";
    {
        Tracked b = make_nrvo();
        (void)b;
    }
    std::cout << "  -- make_bad_return() --\n";
    {
        Tracked c = make_bad_return();
        (void)c;
    }
    std::cout << "  (可加 -fno-elide-constructors 再运行对比)\n";

    std::cout << "\n===== 5. std::exchange 实现移动构造/赋值与 reset =====\n";
    {
        Buffer buf1(3);
        Buffer buf2 = std::move(buf1);
        std::cout << "  after move ctor: buf1.size()=" << buf1.size()
                  << ", buf2.size()=" << buf2.size() << '\n';

        Buffer buf3(5);
        buf3 = std::move(buf2);  // 移动赋值：先释放 buf3 旧资源，再偷 buf2
        std::cout << "  after move assign: buf2.size()=" << buf2.size()
                  << ", buf3.size()=" << buf3.size() << '\n';

        int* raw = buf3.release();  // exchange 出旧指针并置空
        std::cout << "  after release: buf3.size()=" << buf3.size()
                  << ", raw==nullptr? " << (raw == nullptr) << '\n';
        delete[] raw;
    }

    std::cout << "\n===== 6. exchange vs swap =====\n";
    {
        int x = 1, y = 2;
        std::swap(x, y);
        std::cout << "  after swap(x,y): x=" << x << ", y=" << y << '\n';

        int a = 1, b = 2;
        int old = std::exchange(a, b);
        std::cout << "  after old=exchange(a,b): a=" << a << ", old=" << old
                  << ", b=" << b << " (b 不变)\n";

        int arr1 = 10, arr2 = 20;
        int arr1_old = std::exchange(arr1, arr2);
        std::cout << "  exchange: arr1=" << arr1 << ", old=" << arr1_old
                  << ", arr2=" << arr2 << '\n';
    }

    return 0;
}
