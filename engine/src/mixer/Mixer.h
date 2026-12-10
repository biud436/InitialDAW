/**
 * 믹서의 게인을 계산합니다.
 *
 * 밸런스(`pan`)는 스테레오 밸런스입니다.
 * 가운데에서는 두 채널을 모두 그대로 둡니다.
 * 한쪽으로 갈수록 반대쪽 채널을 등전력 곡선(cos)으로 줄이고 끝(-1, 1)에서는 반대쪽 채널을 끕니다.
 */
#pragma once

#include "composition/Composition.h"
#include "effects/Automation.h"
#include "timing/TempoMap.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace mr
{

struct ChannelGains
{
    float left = 1.0f;
    float right = 1.0f;
};

ChannelGains faderGains (const MixerSettings& mixer);
ChannelGains balanceGains (double pan);

/**
 * 페이더와 밸런스의 오토메이션입니다.
 *
 * 곡 위치의 32 샘플 격자에서 값을 읽습니다.
 * 오토메이션이 없는 쪽은 고정값을 사용합니다.
 */
struct FaderLanes
{
    /**
     * 페이더, 밸런스, VCA의 오토메이션
     *
     * vca는 채널이 속한 VCA의 게인 오토메이션이고 페이더 게인에 더합니다.
     */
    SampleLane gain, pan, vca;
    double gainDb = 0.0, panValue = 0.0, vcaDb = 0.0;
    bool empty() const noexcept { return gain.empty() && pan.empty() && vca.empty(); }
};
FaderLanes makeFaderLanes (const MixerSettings& mixer, const TempoMap& tempo, double sampleRate);

/**
 * 곡 위치의 채널 게인을 반환합니다.
 *
 * 격자 포인트의 게인 사이는 직선으로 보간합니다.
 */
ChannelGains faderGainsAt (const FaderLanes& lanes, int64_t position);

/**
 * buffer의 [start, start + n)에 곡 위치 position부터의 페이더를 곱합니다.
 *
 * position이 held이면 그 위치의 값을 사용합니다.
 */
void applyFaderLanes (juce::AudioBuffer<float>& buffer, int start, int n, const FaderLanes& lanes, BlockPosition position);

/**
 * 레이턴시 보상 정렬에 사용하는 딜레이 라인입니다.
 *
 * 블록을 제자리에서 delay 샘플만큼 늦춥니다.
 */
class DelayLine
{
public:
    void prepare (int channels, int delaySamples);
    void process (juce::AudioBuffer<float>& buffer, int numSamples);
    int delay() const noexcept { return delay_; }

private:
    int delay_ = 0;
    int position_ = 0;
    std::vector<std::vector<float>> lines_;
};

/**
 * 스템 파일 이름을 반환합니다.
 *
 * 경로에 사용할 수 없는 글자는 '_'로 변경합니다.
 */
std::string stemFileName (const std::string& name);

} // namespace mr
