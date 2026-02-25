#include <iostream>
#include <unordered_map>
#include <memory>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include "ThreadPool.h"
#include "Session.h"

#define MAX_EVENTS 1024
#define PORT 8080
#define BUFFER_SIZE 4096

void set_non_blocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

void handle_client_io(std::shared_ptr<Session> session, int epoll_fd) {
    // 2차 방어선: 데이터 경합 및 Heap Corruption 원천 차단
    std::lock_guard<std::mutex> lock(session->session_mutex);

    char buffer[BUFFER_SIZE];
    bool is_disconnected = false;

    // 1. 커널 버퍼 Drain (EAGAIN이 뜰 때까지 영혼까지 흡입)
    while (true) {
        ssize_t bytes_read = read(session->fd, buffer, sizeof(buffer));
        if (bytes_read > 0) {
            // [C10K 타격을 위한 HTTP 200 OK 하드코딩 응답]
            std::string http_response = "HTTP/1.1 200 OK\r\nContent-Length: 13\r\n\r\nHello, epoll!";
            write(session->fd, http_response.c_str(), http_response.length());
        } else if (bytes_read == 0) {
            is_disconnected = true;
            break;
        } else {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            is_disconnected = true;
            break;
        }
    }

    // 2. 1차 방어선: 재장전 (Re-arming)
    if (!is_disconnected) {
        struct epoll_event event;
        event.data.fd = session->fd;
        event.events = EPOLLIN | EPOLLET | EPOLLONESHOT;
        epoll_ctl(epoll_fd, EPOLL_CTL_MOD, session->fd, &event);
    }
}

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    set_non_blocking(server_fd);

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr));
    listen(server_fd, SOMAXCONN);

    int epoll_fd = epoll_create1(0);
    struct epoll_event event, events[MAX_EVENTS];
    
    event.events = EPOLLIN | EPOLLET; 
    event.data.fd = server_fd;
    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event);

    ThreadPool threadPool(4); 
    std::unordered_map<int, std::shared_ptr<Session>> sessions;

    std::cout << "[Core System] Async C++ Server Started on port " << PORT << "..." << std::endl;

    while (true) {
        int event_count = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);

        for (int i = 0; i < event_count; ++i) {
            int active_fd = events[i].data.fd;
            uint32_t active_events = events[i].events;

            if (active_fd == server_fd) {
                while (true) {
                    sockaddr_in client_addr;
                    socklen_t client_len = sizeof(client_addr);
                    int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
                    
                    if (client_fd == -1) break;

                    set_non_blocking(client_fd);
                    sessions[client_fd] = std::make_shared<Session>(client_fd);

                    struct epoll_event client_ev;
                    client_ev.events = EPOLLIN | EPOLLET | EPOLLONESHOT; // 최초 등록 시 완벽 방어
                    client_ev.data.fd = client_fd;
                    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &client_ev);
                }
            } else {
                if (active_events & (EPOLLERR | EPOLLHUP)) {
                    // 메모리 해제는 shared_ptr에게 위임하고 맵에서만 제거
                    sessions.erase(active_fd);
                    continue;
                }

                if (active_events & EPOLLIN) {
                    std::shared_ptr<Session> session = sessions[active_fd];
                    if (session) {
                        threadPool.enqueue([session, epoll_fd]() {
                            handle_client_io(session, epoll_fd); 
                        });
                    }
                }
            }
        }
    }
    close(server_fd);
    return 0;
}