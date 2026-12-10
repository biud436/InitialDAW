/**
 * 메시지 스레드가 생성한 값을 오디오 스레드에 전달합니다.
 *
 * 오디오 스레드는 이전 값을 retired에 내려놓습니다.
 * 메시지 스레드는 내려놓은 값을 삭제합니다.
 */
#pragma once

#include <atomic>
#include <memory>

namespace mr
{

template <typename T>
class Handoff
{
public:
    Handoff() = default;
    Handoff (const Handoff&) = delete;
    Handoff& operator= (const Handoff&) = delete;
    ~Handoff()
    {
        delete next_.exchange (nullptr);
        delete retired_.exchange (nullptr);
    }

    /**
     * 메시지 스레드에서 새 값을 전달합니다.
     *
     * 오디오 스레드가 아직 가져가지 않은 이전 값은 버립니다.
     */
    void post (std::unique_ptr<T> value) { delete next_.exchange (value.release(), std::memory_order_acq_rel); }
    void collect() { delete retired_.exchange (nullptr, std::memory_order_acq_rel); }

    /**
     * 오디오 스레드에서 새 값을 가져옵니다.
     *
     * 새 값이 없거나 이전 값을 아직 삭제하지 않았으면 nullptr를 반환합니다.
     * 새 값을 가져갔으면 이전 값을 retire로 내려놓습니다.
     */
    T* take()
    {
        if (next_.load (std::memory_order_acquire) == nullptr || retired_.load (std::memory_order_acquire) != nullptr)
            return nullptr;
        return next_.exchange (nullptr, std::memory_order_acq_rel);
    }
    void retire (T* old) { retired_.store (old, std::memory_order_release); }

private:
    std::atomic<T*> next_ { nullptr };
    std::atomic<T*> retired_ { nullptr };
};

} // namespace mr
