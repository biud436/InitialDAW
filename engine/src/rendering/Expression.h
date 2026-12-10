/**
 * 엔진이 처리하는 컨트롤러입니다(악기 출력 뒤, 페이더 앞).
 *
 * cc7 볼륨과 cc11 익스프레션은 게인((값/127)^2)으로 처리합니다.
 * cc10은 밸런스로 처리합니다.
 * 다이내믹스 컨트롤러는 프로필의 게인 범위(dB 선형)와 밝기(2극 저역 통과, 차단 주파수는 로그 보간)로 처리합니다.
 * 값은 32 샘플마다 오토메이션에서 읽고 그 사이는 선형으로 보간합니다.
 */
#pragma once

#include "composition/Composition.h"
#include "instruments/Profile.h"
#include "timing/TempoMap.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace mr
{

class ExpressionStage
{
public:
    void configure (const TrackSpec& track, const InstrumentProfile& profile, const std::string& instrumentType,
                    const TempoMap& tempo, double sampleRate);
    bool active() const noexcept { return ! gainLanes_.empty() || dynamics_ != nullptr || pan_ != nullptr; }

    /**
     * 블록에 컨트롤러를 적용합니다.
     *
     * musicSample은 이 블록의 첫 샘플이 곡에서 위치하는 샘플이고 악기 레이턴시를 뺀 값입니다.
     * held이면 멈춘 동안처럼 블록 내내 그 위치의 값을 사용합니다.
     */
    void process (juce::AudioBuffer<float>& buffer, int numSamples, int64_t musicSample, bool held = false);

private:
    struct Gains
    {
        float left = 1.0f, right = 1.0f;
        double cutoff = 0.0;
    };
    Gains valuesAt (int64_t sample) const;

    const TempoMap* tempo_ = nullptr;
    double sampleRate_ = 48000.0;

    /**
     * 트랙 지연(샘플)
     *
     * 오토메이션도 음표와 함께 이동합니다.
     */
    int64_t delaySamples_ = 0;
    std::vector<const AutomationLane*> gainLanes_;
    const AutomationLane* dynamics_ = nullptr;
    const AutomationLane* pan_ = nullptr;
    DynamicsSpec spec_;
    bool brightness_ = false;
    Gains last_;
    bool started_ = false;
    double ic1_[2] = { 0.0, 0.0 }, ic2_[2] = { 0.0, 0.0 };
};

} // namespace mr
