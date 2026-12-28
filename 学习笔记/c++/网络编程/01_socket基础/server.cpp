// 01 Socket 基础：阻塞式 TCP echo server
// 一次只服务一个连接：accept -> recv/send 循环 -> close -> 再 accept
// 编译/运行见 readme.md
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

void die(const char* what) {
    std::fprintf(stderr, "%s: %s\n", what, std::strerror(errno));
    std::exit(EXIT_FAILURE);
}

// 阻塞地把 n 字节全部发出去：send 可能只写入一部分，必须循环
bool send_all(int fd, const char* data, std::size_t n) {
    std::size_t sent = 0;
    while (sent < n) {
        ssize_t r = ::send(fd, data + sent, n - sent, MSG_NOSIGNAL);
        if (r < 0) {
            if (errno == EINTR) continue;  // 被信号打断，重试
            return false;
        }
        if (r == 0) return false;
        sent += static_cast<std::size_t>(r);
    }
    return true;
}

// 把对端发来的数据原样写回，直到对端关闭（recv 返回 0）或出错
void echo_loop(int conn_fd) {
    char buf[4096];
    for (;;) {
        ssize_t n = ::recv(conn_fd, buf, sizeof(buf), 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            std::perror("recv");
            break;
        }
        if (n == 0) {
            std::printf("peer closed write side (EOF)\n");
            break;
        }
        if (!send_all(conn_fd, buf, static_cast<std::size_t>(n))) {
            std::perror("send");
            break;
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    // 对端已关闭时继续写会触发 SIGPIPE，默认动作是终止进程；
    // 这里全局忽略（示例同时在 send 里用了 MSG_NOSIGNAL，二选一即可）
    std::signal(SIGPIPE, SIG_IGN);

    uint16_t port = 12345;
    if (argc > 1) {
        port = static_cast<uint16_t>(std::atoi(argv[1]));
    }

    // 1. 创建监听 socket
    int listen_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) die("socket");

    // 允许服务端重启时立即 bind 处于 TIME_WAIT 的端口
    int yes = 1;
    if (::setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0) {
        die("setsockopt");
    }

    // 2. bind：指定监听地址和端口（port 需要转成网络字节序）
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);  // 0.0.0.0，监听本机所有网卡
    addr.sin_port = htons(port);
    if (::bind(listen_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        die("bind");
    }

    // 3. listen：进入监听状态，backlog 为已完成连接队列上限
    if (::listen(listen_fd, SOMAXCONN) < 0) {
        die("listen");
    }

    std::printf("echo server listening on 0.0.0.0:%u\n", static_cast<unsigned>(port));

    // 4. 循环 accept 新连接；每个 accept 返回一个独立的 conn_fd
    for (;;) {
        sockaddr_in peer{};
        socklen_t peer_len = sizeof(peer);
        int conn_fd = ::accept(listen_fd, reinterpret_cast<sockaddr*>(&peer), &peer_len);
        if (conn_fd < 0) {
            if (errno == EINTR) continue;
            std::perror("accept");
            continue;
        }

        char ip[INET_ADDRSTRLEN] = {0};
        ::inet_ntop(AF_INET, &peer.sin_addr, ip, sizeof(ip));
        std::printf("accepted %s:%u (conn_fd=%d)\n", ip,
                    static_cast<unsigned>(ntohs(peer.sin_port)), conn_fd);

        // 阻塞在这里处理这一个连接，其他连接只能等在内核 accept 队列里
        echo_loop(conn_fd);
        ::close(conn_fd);
        std::printf("connection closed (conn_fd=%d)\n", conn_fd);
    }

    ::close(listen_fd);
    return 0;
}
