/**
 * 마스터의 스펙트럼과 라우드니스를 표시하는 분석 패널입니다.
 *
 * 스펙트럼은 Hann 창을 적용한 4096 포인트 FFT를 20 Hz~20 kHz의 로그 눈금으로 표시합니다.
 * 라우드니스는 순간, 단기, 통합 LUFS와 트루 피크, 곡의 목표 음량과의 차이를 표시합니다.
 * 값은 실시간 재생기의 마스터에서 읽습니다.
 * 읽는 위치는 리미터 뒤이고 메트로놈 앞입니다.
 * 메시지 스레드의 타이머가 update를 호출합니다.
 */
#pragma once

#include "realtime/RealtimePlayer.h"

#include <juce_dsp/juce_dsp.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <optional>
#include <vector>

namespace daw
{

class AnalyzerPanel final : public juce::Component
{
public:
    static constexpr int width = 250;

    AnalyzerPanel();
    void update (mr::RealtimePlayer* player, std::optional<double> targetLufs);
    std::function<void()> onReset;

    struct Reading
    {
        float momentary = mr::LoudnessMeter::silent, shortTerm = mr::LoudnessMeter::silent, integrated = mr::LoudnessMeter::silent;
        float truePeak = mr::LoudnessMeter::silent;
        double seconds = 0.0;
    };
    const Reading& reading() const noexcept { return reading_; }

    /**
     * 표시 칸마다의 dB 값을 반환합니다.
     *
     * 테스트에서 사용합니다.
     */
    const std::vector<float>& spectrum() const noexcept { return shown_; }

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    juce::Rectangle<int> spectrumArea() const;

    static constexpr int order = 12, size = 1 << order;
    juce::dsp::FFT fft_ { order };
    juce::dsp::WindowingFunction<float> window_ { (size_t) size, juce::dsp::WindowingFunction<float>::hann, false };
    std::vector<float> samples_ = std::vector<float> ((size_t) size, 0.0f);
    std::vector<float> work_ = std::vector<float> ((size_t) size * 2, 0.0f);

    /**
     * 표시 칸마다의 dB
     *
     * 칸 하나는 가로 픽셀 2개입니다.
     * 값은 천천히 내려옵니다.
     */
    std::vector<float> shown_;
    Reading reading_;
    std::optional<double> target_;
    juce::TextButton reset_;
};

} // namespace daw
