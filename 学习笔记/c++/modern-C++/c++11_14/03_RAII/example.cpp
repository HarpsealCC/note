// RAII 示例：fd 封装、move-only 资源类、scope guard
#include <fcntl.h>
#include <unistd.h>

#include <iostream>
#include <stdexcept>
#include <utility>

// 1. RAII 封装文件描述符
class Fd {
    int fd_ = -1;

public:
    explicit Fd(int fd) : fd_(fd) {
        std::cout << "  [Fd] 接管 fd=" << fd_ << '\n';
    }
    ~Fd() {
        if (fd_ >= 0) {
            std::cout << "  [Fd] close fd=" << fd_ << '\n';
            ::close(fd_);
        }
    }
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;

    Fd(Fd&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {
        std::cout << "  [Fd] move ctor, fd=" << fd_ << '\n';
    }
    Fd& operator=(Fd&& other) noexcept {
        if (this != &other) {
            reset(std::exchange(other.fd_, -1));
        }
        return *this;
    }

    void reset(int nfd = -1) {
        if (fd_ >= 0) {
            std::cout << "  [Fd] close old fd=" << fd_ << '\n';
            ::close(fd_);
        }
        fd_ = nfd;
    }
    int get() const noexcept { return fd_; }
};

// 2. scope guard：离开作用域自动执行清理；dismiss() 可在成功路径取消
template <class F>
class ScopeExit {
    F f_;
    bool active_ = true;

public:
    explicit ScopeExit(F f) : f_(std::move(f)) {}
    ~ScopeExit() {
        if (active_) f_();
    }
    ScopeExit(const ScopeExit&) = delete;
    ScopeExit& operator=(const ScopeExit&) = delete;
    void dismiss() noexcept { active_ = false; }
};

struct Connection {
    bool open = false;
    void open_conn() {
        open = true;
        std::cout << "  [Conn] open\n";
    }
    void commit() { std::cout << "  [Conn] commit\n"; }
    void rollback() {
        open = false;
        std::cout << "  [Conn] rollback\n";
    }
    ~Connection() {
        if (open) std::cout << "  [Conn] close\n";
    }
};

void do_work(bool fail) {
    Connection conn;
    conn.open_conn();  // 先获取资源

    // 资源获取成功后再注册 guard：逆序析构保证失败时先 rollback 再关闭 conn
    ScopeExit rollback([&] { conn.rollback(); });

    if (fail) {
        std::cout << "  操作失败，即将抛出异常...\n";
        throw std::runtime_error("work failed");
    }
    std::cout << "  操作成功\n";
    conn.commit();
    rollback.dismiss();  // 成功路径取消回滚
}

int main() {
    std::cout << "===== 1. Fd RAII：离开作用域自动 close =====\n";
    {
        Fd fd(::open("/dev/null", O_RDONLY));
        std::cout << "  fd.get() = " << fd.get() << '\n';
    }  // 此处自动 close

    std::cout << "\n===== 2. 移动所有权（转移 fd，避免 double close）=====\n";
    {
        Fd a(::open("/dev/null", O_RDONLY));
        Fd b(std::move(a));  // a 置空，b 接管
        std::cout << "  after move: a.get()=" << a.get()
                  << ", b.get()=" << b.get() << '\n';
    }

    std::cout << "\n===== 3. 异常路径下 RAII 仍会释放资源 =====\n";
    try {
        do_work(true);  // 抛异常，Fd/Connection/ScopeExit 都会析构
    } catch (const std::exception& e) {
        std::cout << "  caught: " << e.what() << '\n';
    }

    std::cout << "\n===== 4. 正常路径 scope guard 不触发回滚 =====\n";
    do_work(false);

    return 0;
}
