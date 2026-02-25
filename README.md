# C++ Async Reactor Server (epoll + C10K)

프레임워크 없이 C++14와 Linux 커널 API(`epoll`)만으로 밑바닥부터 구현한 비동기 Event-Driven 서버입니다. 

## 🚀 Core Performance (C10K Load Test)
`wrk` 부하 테스트 결과, 평균 지연 시간 8.76ms 방어 및 **113,770 RPS** 달성.
- **Environment:** 4 Threads, 1000 Concurrent Connections, 30s Duration
- **Socket Errors:** 0 (메모리 누수 및 스레드 경합 완벽 차단)

## 🛠 Hardcore Architecture & Troubleshooting
1. **Dangling Pointer & Memory Leak 완벽 제어**
   - 워커 스레드의 I/O 처리 중 발생하는 급작스러운 RST/FIN 패킷으로 인한 `Segmentation Fault` 방어.
   - 커널 소켓 생명주기에 의존하지 않고, 애플리케이션 레벨에서 `std::shared_ptr` Reference Counting을 도입하여 스레드 작업 큐와 메모리 동기화 달성.
2. **Re-arming Window 틈새의 Heap Corruption 타파**
   - `EPOLLONESHOT` 플래그 사용 시 발생하는 찰나의 Overlapping Execution(`double free or corruption`) 부검 및 분석.
   - 커널 레벨 제어(`EPOLLONESHOT`)와 유저 레벨 제어(`std::mutex`)를 결합한 **이중 방어선(Belt and Suspenders)** 구축으로 Thread-safety 보장.

## ⚙️ Build & Run
```bash
make
./async_server