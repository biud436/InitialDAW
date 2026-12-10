/**
 * 오디오 스레드가 블록마다 작업을 나눠 맡기는 워커 풀입니다.
 *
 * 워커 스레드는 세마포어로 깨어나 작업 번호를 하나씩 가져가고 호출한 스레드도 함께 작업합니다.
 * 블록 안에서 할당하지 않습니다.
 * 모든 워커 스레드가 대기 상태로 돌아온 뒤에야 반환합니다.
 */
#pragma once

#include <atomic>
#include <cstddef>
#include <semaphore>
#include <thread>
#include <vector>

namespace mr
{

class WorkerPool
{
public:
    /**
     * 워커 풀을 생성합니다.
     *
     * workers가 0이면 호출한 스레드가 혼자 작업합니다.
     * periodSeconds가 0보다 크면 워커 스레드는 그 주기의 실시간 스레드이고 오디오 스레드처럼 다른 앱에 밀리지 않습니다.
     */
    explicit WorkerPool (int workers, double periodSeconds = 0.0);
    ~WorkerPool();

    int workers() const noexcept { return (int) threads_.size(); }

    /**
     * i = 0 .. count-1마다 fn(context, i)를 호출합니다.
     *
     * 모두 끝나면 반환합니다.
     */
    void run (size_t count, void (*fn) (void*, size_t), void* context);

    /**
     * 사용할 워커 스레드 수를 반환합니다.
     *
     * 코어 수에서 하나를 뺀 값이고 최대 8입니다.
     */
    static int defaultWorkers();

    /**
     * 호출한 스레드를 period 초마다 그 절반까지 작업하는 실시간 스레드로 전환합니다.
     *
     * macOS의 시간 제약 정책을 사용합니다.
     * 전환하지 못하면 false를 반환합니다.
     */
    static bool makeCurrentThreadRealtime (double periodSeconds);

private:
    void loop (double periodSeconds);
    void work();

    std::vector<std::thread> threads_;
    std::counting_semaphore<64> start_ { 0 };
    std::atomic<size_t> next_ { 0 };
    std::atomic<size_t> done_ { 0 };
    std::atomic<int> idle_ { 0 };
    std::atomic<bool> quit_ { false };
    size_t count_ = 0;
    void (*fn_) (void*, size_t) = nullptr;
    void* context_ = nullptr;
};

} // namespace mr
