#ifndef SESSION_H
#define SESSION_H

#include <mutex>
#include <string>
#include <unistd.h>

struct Session {
    int fd;
    std::string outbound_buffer;
    std::mutex session_mutex; // 유저 레벨 2차 방어선 (Thread-safety)

    Session(int client_fd) : fd(client_fd) {}
    
    ~Session() {
        // 스마트 포인터의 참조 카운트가 0이 되어 소멸될 때 안전하게 소켓 닫기
        close(fd);
    }
};

#endif