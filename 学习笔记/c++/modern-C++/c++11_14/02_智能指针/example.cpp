// 02 智能指针 —— 手敲一遍，观察构造/析构顺序与引用计数
#include <cstdio>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct Resource {
    std::string name;
    explicit Resource(std::string n) : name(std::move(n)) {
        std::cout << "  + Resource(" << name << ")\n";
    }
    ~Resource() { std::cout << "  - Resource(" << name << ")\n"; }
};

void take_ownership(std::unique_ptr<Resource> p) {
    std::cout << "  [take_ownership] 收到 " << p->name << '\n';
}  // 离开作用域，p 析构

struct FileCloser {
    void operator()(std::FILE* fp) const {
        if (fp) {
            std::fclose(fp);
            std::cout << "  [FileCloser] fclose\n";
        }
    }
};

// 循环引用演示：prev 用 weak_ptr 打破环
struct Node {
    std::string name;
    std::shared_ptr<Node> next;
    std::weak_ptr<Node> prev;
    explicit Node(std::string n) : name(std::move(n)) {
        std::cout << "  + Node(" << name << ")\n";
    }
    ~Node() { std::cout << "  - Node(" << name << ")\n"; }
};

// enable_shared_from_this：异步回调期间保活自己
class Session : public std::enable_shared_from_this<Session> {
public:
    explicit Session(std::string id) : id_(std::move(id)) {
        std::cout << "  + Session(" << id_ << ")\n";
    }
    ~Session() { std::cout << "  - Session(" << id_ << ")\n"; }

    void start() {
        auto self = shared_from_this();  // weak_this_.lock()
        std::cout << "  [start] shared_from_this ok, use_count=" << self.use_count() << '\n';
        callback_ = [self] { self->on_timeout(); };  // 捕获 self，回调期间对象不会销毁
    }
    void run_callback() {
        if (callback_) callback_();
    }
    std::function<void()> callback() const { return callback_; }
    void on_timeout() { std::cout << "  [on_timeout] " << id_ << '\n'; }

private:
    std::string id_;
    std::function<void()> callback_;
};

int main() {
    std::cout << "===== 1. unique_ptr 独占所有权与移动 =====\n";
    {
        auto p = std::make_unique<Resource>("first");
        std::cout << "  p.get() = " << p.get() << ", sizeof(unique_ptr)=" << sizeof(p) << '\n';
        std::cout << "  -- move to function --\n";
        take_ownership(std::move(p));  // 转移所有权
        std::cout << "  after move, p == nullptr? " << (p == nullptr) << '\n';

        auto q = std::make_unique<Resource>("second");
        std::cout << "  -- reset q --\n";
        q.reset();  // 立刻析构旧对象
        std::cout << "  q == nullptr? " << (q == nullptr) << '\n';
    }
    std::cout << "  -- scope end --\n";

    std::cout << "\n===== 2. unique_ptr 数组与自定义 deleter =====\n";
    {
        auto arr = std::make_unique<int[]>(5);
        arr[0] = 42;
        std::cout << "  arr[0] = " << arr[0] << '\n';

        std::unique_ptr<std::FILE, FileCloser> fp(std::fopen("/dev/null", "r"));
        std::cout << "  fp opened? " << (fp != nullptr) << '\n';
    }  // fp 离开作用域自动 fclose
    std::cout << "  -- scope end --\n";

    std::cout << "\n===== 3. shared_ptr 引用计数 =====\n";
    {
        auto a = std::make_shared<Resource>("shared");
        std::cout << "  a.use_count() = " << a.use_count() << '\n';
        {
            auto b = a;
            std::cout << "  after copy b, use_count = " << a.use_count()
                      << ", sizeof(shared_ptr)=" << sizeof(a) << '\n';
        }
        std::cout << "  b destroyed, use_count = " << a.use_count() << '\n';
    }  // 归零时析构对象
    std::cout << "  -- scope end --\n";

    std::cout << "\n===== 4. weak_ptr 观察对象 =====\n";
    std::weak_ptr<Resource> observer;
    {
        auto sp = std::make_shared<Resource>("observed");
        observer = sp;
        std::cout << "  use_count with weak = " << sp.use_count()
                  << ", expired = " << observer.expired() << '\n';
        if (auto locked = observer.lock()) {
            std::cout << "  locked -> " << locked->name
                      << ", use_count = " << locked.use_count() << '\n';
        }
    }  // sp 析构，对象销毁
    std::cout << "  after scope: expired = " << observer.expired()
              << ", lock() == nullptr? " << (observer.lock() == nullptr) << '\n';

    std::cout << "\n===== 5. 循环引用（weak_ptr 打破）=====\n";
    {
        auto n1 = std::make_shared<Node>("A");
        auto n2 = std::make_shared<Node>("B");
        n1->next = n2;
        n2->prev = n1;  // weak_ptr，不增加 A 的强引用计数
        std::cout << "  n1.use_count=" << n1.use_count()
                  << ", n2.use_count=" << n2.use_count() << '\n';
    }  // 两个 Node 都能正常析构

    std::cout << "\n===== 6. enable_shared_from_this =====\n";
    std::function<void()> saved_callback;
    {
        auto s = std::make_shared<Session>("S1");
        s->start();
        std::cout << "  before reset, use_count = " << s.use_count() << '\n';
        saved_callback = s->callback();  // 回调里捕获了 self
        s.reset();                       // 外部释放，但回调仍持有一份
        std::cout << "  after reset, object still alive via callback\n";
        saved_callback();  // 对象还活着，可以安全调用
    }
    std::cout << "  callback destroyed -> Session destroyed now\n";

    std::cout << "\n===== 7. aliasing constructor =====\n";
    {
        auto owner = std::make_shared<std::vector<int>>(std::vector<int>{10, 20, 30});
        std::shared_ptr<int> first(owner, &(*owner)[0]);  // 指向首元素，保活 owner
        std::cout << "  *first = " << *first
                  << ", owner.use_count = " << owner.use_count() << '\n';
    }
    std::cout << "  -- scope end --\n";

    std::cout << "\n===== 8. shared_ptr 自定义 deleter =====\n";
    {
        std::shared_ptr<std::FILE> sp(std::fopen("/dev/null", "r"),
                                      [](std::FILE* fp) {
                                          if (fp) std::fclose(fp);
                                          std::cout << "  [shared deleter] fclose\n";
                                      });
        std::cout << "  sp opened? " << (sp != nullptr) << '\n';
    }
    std::cout << "  -- scope end --\n";

    return 0;
}
