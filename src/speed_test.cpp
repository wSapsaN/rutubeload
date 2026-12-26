#include "speed_test.hpp"

int tcp_ping(const char* host, int port, int timeout_ms) {
    struct sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    // Преобразуем имя хоста в IP (можно заменить на getaddrinfo для IPv6)
    struct hostent* he = gethostbyname(host);
    if (!he || he->h_length == 0 || he->h_addrtype != AF_INET) {
        return -1; // ошибка разрешения имени
    }
    std::memcpy(&addr.sin_addr, he->h_addr_list[0], sizeof(in_addr));

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == -1) return -1;

    // Делаем сокет неблокирующим
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    auto start = std::chrono::steady_clock::now();
    int ret = connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));

    if (ret == 0) {
        // Соединение сразу
        auto end = std::chrono::steady_clock::now();
        close(sock);
        return static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count());
    }

    if (errno != EINPROGRESS) {
        close(sock);
        return -1; // другая ошибка
    }

    // Ждем с таймаутом через select/poll
    fd_set writefds;
    FD_ZERO(&writefds);
    FD_SET(sock, &writefds);

    struct timeval tv{};
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    ret = select(sock + 1, nullptr, &writefds, nullptr, &tv);
    if (ret <= 0) { // таймаут или ошибка
        close(sock);
        return -1;
    }

    // Проверяем, успешно ли соединение
    int error = 0;
    socklen_t len = sizeof(error);
    getsockopt(sock, SOL_SOCKET, SO_ERROR, &error, &len);
    close(sock);

    if (error != 0) return -1;

    auto end = std::chrono::steady_clock::now();
    return static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count());
}

// int main() {
//     int ms = tcp_ping("river-3-313.rtbcdn.ru", 443, 2000); // 2 секунды таймаут
//     if (ms >= 0)
//         std::cout << "TCP-пинг успешен, задержка: " << ms << " мс\n";
//     else
//         std::cout << "Не удалось соединиться (таймаут или хост недоступен)\n";
// }