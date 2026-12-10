/**
 * 레가토 레인입니다.
 *
 * 같은 악기 여럿을 한 악기로 묶습니다.
 * 음표는 MIDI 채널(레인 + 1)로 레인을 선택하고 음표가 아닌 메시지(컨트롤러, 프로그램, 벤드)는 모든 레인에 보냅니다.
 * 레인마다의 게인은 곡 위치만의 함수입니다.
 */
#pragma once

#include "instruments/Instrument.h"

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace mr
{

/**
 * 레인마다의 게인 포인트 목록입니다.
 *
 * (곡의 샘플, 게인) 포인트를 직선으로 연결합니다.
 * 첫 포인트 앞과 포인트가 없는 레인의 게인은 1입니다.
 */
struct LaneGains
{
    std::vector<std::vector<std::pair<int64_t, float>>> lanes;

    bool empty() const noexcept { return lanes.empty(); }
    float at (size_t lane, int64_t sample) const;

    /**
     * [from, to)에서 게인을 target으로 직선 변경합니다.
     *
     * from의 현재 값에서 시작하고 from 뒤의 포인트는 삭제합니다.
     */
    void ramp (size_t lane, int64_t from, int64_t to, float target);

    /**
     * 모든 포인트를 delta만큼 이동합니다.
     *
     * 곡의 처음보다 앞의 포인트는 처음에 둡니다.
     */
    void shift (int64_t delta);
};

class LegatoLanes final : public Instrument
{
public:
    /**
     * 레가토 레인을 생성합니다.
     *
     * lanes는 이미 prepare한 악기들입니다.
     */
    LegatoLanes (std::vector<std::unique_ptr<Instrument>> lanes, int maxBlockSize);

    void prepare (double sampleRate, int maxBlockSize) override;
    void render (juce::AudioBuffer<float>& buffer, int numSamples, const juce::MidiBuffer& midi, int64_t blockStart) override;
    int latencySamples() const override;
    std::string description() const override;
    juce::AudioPluginInstance* plugin() override { return lanes_.front()->plugin(); }
    std::vector<juce::AudioPluginInstance*> plugins() override;
    std::string pluginBaseState() const override { return lanes_.front()->pluginBaseState(); }
    bool setSynthParameters (const std::map<std::string, double>& values) override;
    void setTransportPlaying (bool playing) override;
    void setLaneGains (const LaneGains* gains) override { gains_ = gains; }

    size_t laneCount() const noexcept { return lanes_.size(); }

private:
    std::vector<std::unique_ptr<Instrument>> lanes_;
    std::vector<juce::MidiBuffer> midi_;
    juce::AudioBuffer<float> scratch_;
    const LaneGains* gains_ = nullptr;
    bool playing_ = true;
};

} // namespace mr
