// 01 Socket 基础：阻塞式 TCP echo client
// 用法：echo_client [host] [port] [message]
// 默认：127.0.0.1 12345 "hello, network!\n"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

void die(const char* what) {
    std::fprintf(stderr, "%s: %s\n", what, std::strerror(errno));
    std::exit(EXIT_FAILURE);
}

bool send_all(int fd, const char* data, std::size_t n) {
    std::size_t sent = 0;
    while (sent < n) {
        ssize_t r = ::send(fd, data + sent, n - sent, MSG_NOSIGNAL);
        if (r < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (r == 0) return false;
        sent += static_cast<std::size_t>(r);
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const char* host = argc > 1 ? argv[1] : "127.0.0.1";
    uint16_t port = argc > 2 ? static_cast<uint16_t>(std::atoi(argv[2])) : 12345;
    const char* msg = argc > 3 ? argv[3] : "hello, network!\n";

    // 1. 创建 socket（主动方）
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) die("socket");

    // 2. 填写服务端地址：inet_pton 把点分十进制字符串转成网络字节序的 IPv4
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (::inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        std::fprintf(stderr, "invalid IPv4 address: %s\n", host);
        ::close(fd);
        return EXIT_FAILURE;
    }

    // 3. connect：三次握手在这里完成；返回 0 表示连接已建立
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        die("connect");
    }

    // 4. 发送数据
    if (!send_all(fd, msg, std::strlen(msg))) {
        std::perror("send");
        ::close(fd);
        return EXIT_FAILURE;
    }

    // 5. 半关闭写端：发送 FIN，告诉服务端"发完了"；
    //    读端仍然打开，可以继续接收服务端的回显
    ::shutdown(fd, SHUT_WR);

    // 6. 读取回显直到对端关闭（recv 返回 0）
    char buf[4096];
    for (;;) {
        ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            std::perror("recv");
            break;
        }
        if (n == 0) break;
        std::fwrite(buf, 1, static_cast<std::size_t>(n), stdout);
    }

    ::close(fd);
    return 0;
}
