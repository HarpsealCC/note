// weak_ptr 常用 API 示例
#include <iostream>
#include <memory>
#include <string>
#include <utility>

struct Resource {
    std::string name;
    explicit Resource(std::string n) : name(std::move(n)) {
        std::cout << "  + Resource(" << name << ")\n";
    }
    ~Resource() { std::cout << "  - Resource(" << name << ")\n"; }
    void hello() const { std::cout << "  hello from " << name << '\n'; }
};

struct Base {
    virtual ~Base() = default;
};
struct Derived : Base {};

// 模拟一个只观察、不拥有对象的缓存/注册表
class Registry {
public:
    void observe(const std::shared_ptr<Resource>& sp) {
        weak_ = sp;
        std::cout << "  [Registry] observe " << sp->name
                  << ", strong count = " << sp.use_count() << '\n';
    }

    void use() {
        if (auto sp = weak_.lock()) {
            sp->hello();
            std::cout << "  [Registry] strong count while locked = " << sp.use_count()
                      << '\n';
        } else {
            std::cout << "  [Registry] 对象已销毁，跳过\n";
        }
    }

    bool has_object() const { return !weak_.expired(); }
    long strong_count() const { return weak_.use_count(); }
    void clear() { weak_.reset(); }

private:
    std::weak_ptr<Resource> weak_;
};

int main() {
    std::cout << "===== 1. 空 weak_ptr =====\n";
    {
        std::weak_ptr<Resource> wp;
        std::cout << "  expired = " << wp.expired()
                  << ", use_count = " << wp.use_count()
                  << ", lock() == nullptr ? " << (wp.lock() == nullptr) << '\n';
    }

    std::cout << "\n===== 2. 从 shared_ptr 构造 / lock / expired / reset =====\n";
    std::weak_ptr<Resource> wp;
    {
        auto sp = std::make_shared<Resource>("A");
        wp = sp;  // 不增加强引用计数
        std::cout << "  after wp = sp: use_count = " << wp.use_count()
                  << ", expired = " << wp.expired() << '\n';

        if (auto locked = wp.lock()) {  // 提升为 shared_ptr，期间保活
            std::cout << "  lock ok: use_count = " << locked.use_count()
                      << ", name = " << locked->name << '\n';
            locked->hello();
        }
        std::cout << "  locked destroyed: use_count = " << wp.use_count() << '\n';
    }  // sp 析构，Resource 销毁
    std::cout << "  after sp destroyed: expired = " << wp.expired()
              << ", use_count = " << wp.use_count()
              << ", lock() == nullptr ? " << (wp.lock() == nullptr) << '\n';
    wp.reset();
    std::cout << "  after wp.reset(): expired = " << wp.expired() << '\n';

    std::cout << "\n===== 3. 观察者/缓存：不延长对象寿命 =====\n";
    Registry registry;
    {
        auto owner = std::make_shared<Resource>("Cached");
        registry.observe(owner);
        registry.use();
        std::cout << "  owner still alive? " << registry.has_object()
                  << ", strong_count = " << registry.strong_count() << '\n';
    }  // owner 析构，Registry 里的 weak_ptr 不会保活
    std::cout << "  after owner destroyed: has_object = " << registry.has_object()
              << ", strong_count = " << registry.strong_count() << '\n';
    registry.use();  // lock() 失败，跳过
    registry.clear();

    std::cout << "\n===== 4. weak_ptr 拷贝与派生类转换 =====\n";
    {
        auto sp = std::make_shared<Derived>();
        std::weak_ptr<Derived> wd = sp;
        std::weak_ptr<Base> wb = wd;  // 派生类 weak_ptr -> 基类 weak_ptr
        std::weak_ptr<Derived> wd2 = wd;

        std::cout << "  wd.use_count = " << wd.use_count()
                  << ", wd2.use_count = " << wd2.use_count()
                  << ", wb.use_count = " << wb.use_count() << '\n';
        std::cout << "  wd.lock() valid? " << (wd.lock() != nullptr)
                  << ", wb.lock() valid? " << (wb.lock() != nullptr) << '\n';
        wd2.reset();  // 只释放 wd2 的弱引用，不影响对象
        std::cout << "  after wd2.reset(): wd.expired = " << wd.expired()
                  << ", wb.lock() valid? " << (wb.lock() != nullptr) << '\n';
    }
    std::cout << "  -- scope end --\n";

    std::cout << "\n===== 5. swap =====\n";
    {
        auto a = std::make_shared<Resource>("SwapA");
        auto b = std::make_shared<Resource>("SwapB");
        std::weak_ptr<Resource> wa = a;
        std::weak_ptr<Resource> wb = b;
        wa.swap(wb);
        std::cout << "  after swap: wa -> " << wa.lock()->name
                  << ", wb -> " << wb.lock()->name << '\n';
    }

    return 0;
}
