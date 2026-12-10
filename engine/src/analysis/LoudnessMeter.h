/**
 * 실시간 라우드니스 미터(ITU-R BS.1770-4, EBU R128)입니다.
 *
 * 순간(400ms), 단기(3초), 통합(절대 -70, 상대 -10 게이트) 라우드니스와 트루 피크를 측정합니다.
 * 오디오 스레드가 process를 호출하고 할당과 잠금을 하지 않습니다.
 * 다른 스레드는 값을 읽기만 합니다.
 * 통합 값은 0.1 LU 칸의 히스토그램으로 게이트합니다.
 */
#pragma once

#include "analysis/KWeighting.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace mr
{

class LoudnessMeter
{
public:
    static constexpr float silent = -1000.0f;

    /**
     * 미터를 준비합니다.
     *
     * 처음과 샘플레이트가 바뀔 때 오디오 스레드가 돌지 않는 상태에서 호출합니다.
     */
    void prepare (double sampleRate);

    /**
     * 측정을 처음부터 다시 시작하도록 요청합니다.
     *
     * 어느 스레드에서나 호출하고 다음 process에서 적용합니다.
     */
    void requestReset() noexcept { resetRequested_.store (true); }
    void process (const float* left, const float* right, int numSamples) noexcept;

    /**
     * 순간 라우드니스(LUFS)를 반환합니다.
     *
     * 값이 없으면 silent를 반환합니다.
     */
    float momentary() const noexcept { return momentary_.load (std::memory_order_relaxed); }
    float shortTerm() const noexcept { return shortTerm_.load (std::memory_order_relaxed); }
    float integrated() const noexcept { return integrated_.load (std::memory_order_relaxed); }

    /**
     * 측정을 다시 시작한 뒤의 가장 큰 트루 피크를 반환합니다.
     */
    float truePeakDb() const noexcept { return truePeak_.load (std::memory_order_relaxed); }
    double measuredSeconds() const noexcept { return measured_.load (std::memory_order_relaxed); }

private:
    static constexpr int binsPerLu = 10;
    static constexpr float lowest = -70.0f, highest = 10.0f;
    static constexpr int histogramSize = (int) ((highest - lowest) * binsPerLu) + 1;

    void resetState() noexcept;
    void finishSubBlock() noexcept;

    double sampleRate_ = 48000.0;
    int subLength_ = 4800;                       // 100ms
    KBiquad shelf_[2], highpass_[2];
    double subEnergy_ = 0.0;
    int subCount_ = 0;

    /**
     * 지난 3초 동안 100ms 칸마다의 평균 제곱
     */
    std::array<double, 30> recent_ {};
    int recentCount_ = 0, recentNext_ = 0;
    std::array<uint32_t, histogramSize> counts_ {};
    std::array<double, histogramSize> energy_ {};

    /**
     * 트루 피크 보간에 사용하는 지난 샘플
     */
    std::array<float, 12> history_[2] {};
    int historyNext_ = 0;
    float peak_ = 0.0f;
    int64_t samples_ = 0;

    std::atomic<bool> resetRequested_ { false };
    std::atomic<float> momentary_ { silent }, shortTerm_ { silent }, integrated_ { silent }, truePeak_ { silent };
    std::atomic<double> measured_ { 0.0 };
};

} // namespace mr
