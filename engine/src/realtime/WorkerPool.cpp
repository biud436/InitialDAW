#include "realtime/WorkerPool.h"

#include <algorithm>

#if defined(__APPLE__)
 #include <mach/mach.h>
 #include <mach/mach_time.h>
 #include <mach/thread_policy.h>
 #include <pthread.h>
#endif

namespace mr
{

int WorkerPool::defaultWorkers()
{
    const int cores = (int) std::thread::hardware_concurrency();
    return std::clamp (cores - 1, 0, 8);
}

bool WorkerPool::makeCurrentThreadRealtime (double periodSeconds)
{
   #if defined(__APPLE__)
    if (periodSeconds <= 0.0)
        return false;
    mach_timebase_info_data_t timebase {};
    mach_timebase_info (&timebase);
    const double ticksPerSecond = 1.0e9 * (double) timebase.denom / (double) timebase.numer;
    const double period = std::min (periodSeconds, 0.1);
    thread_time_constraint_policy_data_t policy {};
    policy.period = (uint32_t) (period * ticksPerSecond);
    policy.computation = (uint32_t) (0.5 * period * ticksPerSecond);
    policy.constraint = (uint32_t) (period * ticksPerSecond);
    policy.preemptible = 1;
    return thread_policy_set (pthread_mach_thread_np (pthread_self()), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t) &policy,
                              THREAD_TIME_CONSTRAINT_POLICY_COUNT) == KERN_SUCCESS;
   #else
    (void) periodSeconds;
    return false;
   #endif
}

WorkerPool::WorkerPool (int workers, double periodSeconds)
{
    workers = std::clamp (workers, 0, 32);
    for (int i = 0; i < workers; ++i)
        threads_.emplace_back ([this, periodSeconds] { loop (periodSeconds); });
}

WorkerPool::~WorkerPool()
{
    quit_.store (true);
    start_.release ((std::ptrdiff_t) threads_.size());
    for (auto& t : threads_)
        t.join();
}

void WorkerPool::loop (double periodSeconds)
{
   #if defined(__APPLE__)
    if (! makeCurrentThreadRealtime (periodSeconds))
        pthread_set_qos_class_self_np (QOS_CLASS_USER_INTERACTIVE, 0);   // 오디오 스레드를 기다리게 하지 않도록 높은 우선순위를 사용합니다.
   #endif
    for (;;)
    {
        start_.acquire();
        if (quit_.load())
            return;
        work();
        idle_.fetch_add (1, std::memory_order_release);
    }
}

void WorkerPool::work()
{
    for (;;)
    {
        const size_t i = next_.fetch_add (1, std::memory_order_acq_rel);
        if (i >= count_)
            return;
        fn_ (context_, i);
        done_.fetch_add (1, std::memory_order_release);
    }
}

void WorkerPool::run (size_t count, void (*fn) (void*, size_t), void* context)
{
    if (threads_.empty() || count <= 1)
    {
        for (size_t i = 0; i < count; ++i)
            fn (context, i);
        return;
    }
    fn_ = fn;
    context_ = context;
    count_ = count;
    next_.store (0, std::memory_order_relaxed);
    done_.store (0, std::memory_order_relaxed);
    idle_.store (0, std::memory_order_relaxed);
    start_.release ((std::ptrdiff_t) threads_.size());   // release-acquire 순서로 위의 값들이 워커 스레드에 보입니다.
    work();
    while (done_.load (std::memory_order_acquire) < count)
        std::this_thread::yield();
    // 모든 워커 스레드가 빠져나온 뒤에 반환해야 다음 블록이 값을 변경합니다.
    while (idle_.load (std::memory_order_acquire) < (int) threads_.size())
        std::this_thread::yield();
}

} // namespace mr
