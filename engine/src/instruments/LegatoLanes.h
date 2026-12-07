// 레가토 잇기의 레인: 같은 악기 여럿을 한 악기로 묶는다. 음은 MIDI 채널 (레인 + 1) 로 레인을 고르고,
// 음이 아닌 메시지 (컨트롤러, 프로그램, 벤드) 는 모든 레인에 보낸다. 레인마다의 게인은 곡 위치만의 함수다.
#pragma once

#include "instruments/Instrument.h"

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace mr
{

// 레인마다의 게인 곡선: (곡의 샘플, 게인) 점을 곧게 잇는다. 첫 점 앞과 점이 없는 레인은 1 이다
struct LaneGains
{
    std::vector<std::vector<std::pair<int64_t, float>>> lanes;

    bool empty() const noexcept { return lanes.empty(); }
    float at (size_t lane, int64_t sample) const;
    // [from, to) 에서 게인을 target 으로 곧게 옮긴다 (from 의 지금 값에서 시작하고 from 뒤의 점은 지운다)
    void ramp (size_t lane, int64_t from, int64_t to, float target);
    // 모든 점을 delta 만큼 옮긴다 (곡의 처음보다 앞은 처음에)
    void shift (int64_t delta);
};

class LegatoLanes final : public Instrument
{
public:
    // lanes 는 이미 prepare 한 악기들이다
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
