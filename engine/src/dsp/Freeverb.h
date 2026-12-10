/**
 * 알고리즘 리버브입니다.
 *
 * 좌우마다 빗살 필터 여덟 개와 올패스 네 개를 두는 Freeverb 구조(Jezar의 공개 알고리즘)입니다.
 * 파라미터, 음량 배율, 0.01초 선형 변화는 이전에 사용하던 JUCE Reverb와 같습니다.
 * 그래서 같은 곡이 같은 샘플로 렌더링됩니다.
 */
#pragma once

#include <vector>

namespace mr::dsp
{

/**
 * 지정한 샘플 수에 걸쳐 목표값으로 일정하게 이동하는 값입니다.
 */
class LinearRamp
{
public:
    void reset (double sampleRate, double seconds);
    void setTarget (float value);
    float next();

private:
    float current_ = 0.0f, target_ = 0.0f, step_ = 0.0f;
    int countdown_ = 0, steps_ = 0;
};

class Freeverb
{
public:
    struct Parameters
    {
        /**
         * 방 크기(0~1)
         */
        float roomSize = 0.5f;

        /**
         * 감쇠(0~1)
         */
        float damping = 0.5f;

        /**
         * 웨트 레벨(0~1)
         *
         * 내부에서 3배로 사용합니다.
         */
        float wetLevel = 0.33f;

        /**
         * 드라이 레벨(0~1)
         *
         * 내부에서 2배로 사용합니다.
         */
        float dryLevel = 0.4f;

        /**
         * 스테레오 폭(0~1)
         */
        float width = 1.0f;

        /**
         * 프리즈 모드
         *
         * 0.5 이상이면 잔향을 유지합니다.
         */
        float freezeMode = 0.0f;
    };

    Freeverb();

    void setParameters (const Parameters& p);
    const Parameters& parameters() const noexcept { return params_; }
    void setSampleRate (double sampleRate);
    void reset();
    void processStereo (float* left, float* right, int numSamples) noexcept;

private:
    class Delay
    {
    public:
        void setSize (int size);
        void clear();
        float comb (float input, float damp, float feedback) noexcept;
        float allPass (float input) noexcept;

    private:
        std::vector<float> buffer_;
        int index_ = 0;
        float last_ = 0.0f;
    };

    static constexpr int combs = 8, allPasses = 4;
    void updateDamping();

    Parameters params_;
    float gain_ = 0.0f;
    Delay comb_[2][combs], allPass_[2][allPasses];
    LinearRamp damping_, feedback_, dry_, wet1_, wet2_;
};

} // namespace mr::dsp
