/**
 * 2의 거듭제곱 길이인 실수 신호의 FFT입니다.
 *
 * macOS의 vDSP로 계산합니다.
 * 버퍼는 길이의 두 배(float 2N개)입니다.
 * 결과는 복소수(실수, 허수) 쌍으로 N/2+1개 bin에 저장합니다. 음의 주파수까지 채우면 N개 bin입니다.
 * bin의 배치와 배율은 이전에 사용하던 JUCE dsp::FFT의 vDSP 엔진과 같습니다.
 * 그래서 같은 곡이 같은 샘플로 렌더링됩니다.
 */
#pragma once

#include <cstddef>
#include <memory>

namespace mr::dsp
{

class Fft
{
public:
    explicit Fft (int order);
    ~Fft();
    Fft (Fft&&) noexcept;
    Fft& operator= (Fft&&) noexcept;
    Fft (const Fft&) = delete;
    Fft& operator= (const Fft&) = delete;

    int size() const noexcept { return size_; }

    /**
     * 실수 신호의 정방향 변환을 계산합니다.
     *
     * data의 앞 N개 값이 실수 신호이고 뒤 N개 값은 작업 공간입니다.
     * ignoreNegative이면 N/2+1개 bin만 채웁니다.
     */
    void forwardReal (float* data, bool ignoreNegative) const noexcept;

    /**
     * forwardReal의 결과(N/2+1개 bin)를 N개 값의 실수 신호로 역변환합니다.
     *
     * 뒤 N개 값은 0으로 채웁니다.
     */
    void inverseReal (float* data) const noexcept;

    /**
     * forwardReal을 계산한 뒤 bin마다 크기 |X|를 data[i]에 저장합니다.
     *
     * 나머지 값은 0입니다.
     */
    void forwardMagnitudes (float* data, bool ignoreNegative) const noexcept;

private:
    struct Setup;
    int order_ = 0, size_ = 1;
    std::unique_ptr<Setup> setup_;
};

/**
 * 직접 합성곱을 계산합니다.
 *
 * out[i] = sum_j taps[j] * line[numTaps - 1 + i - j] (i < count)입니다.
 * line은 numTaps - 1 + count 샘플입니다.
 */
void convolve (const float* line, const float* taps, int numTaps, float* out, int count) noexcept;

} // namespace mr::dsp
