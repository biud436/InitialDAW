/**
 * VST3와 AU 효과를 효과 체인의 슬롯에 삽입합니다.
 *
 * 효과 객체는 { "type": "plugin", "format": "vst3", "plugin": "<파일이나 식별자>", "name", "state", "program", "parameters" }입니다.
 * 플러그인은 메시지 스레드에서 생성합니다.
 * 재생 위치(곡의 샘플, 박, 템포)는 플러그인의 플레이헤드로 알립니다.
 */
#pragma once

#include "effects/Effects.h"
#include "plugins/PluginSettings.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <string>

namespace mr
{

class PluginEffect final : public Effect, private juce::AudioPlayHead
{
public:
    PluginEffect (std::shared_ptr<juce::AudioPluginInstance> plugin, std::shared_ptr<const TempoMap> tempo, bool realtime);
    ~PluginEffect() override;

    void prepare (double sampleRate, int maxBlockSize) override;
    void process (juce::AudioBuffer<float>& buffer, int numSamples) override;
    int latencySamples() const override { return plugin_->getLatencySamples(); }
    std::string type() const override { return "plugin"; }
    void setPosition (BlockPosition position) override { position_ = position; }
    bool followsPosition() const override { return true; }

    /**
     * 플러그인 인스턴스를 반환합니다.
     *
     * 플러그인 창도 이 인스턴스를 함께 소유합니다.
     * 그래서 체인을 교체해 효과를 삭제한 뒤에도 창을 닫을 때까지 인스턴스가 남아 있습니다.
     */
    std::shared_ptr<juce::AudioPluginInstance> instance() const { return plugin_; }

private:
    juce::Optional<PositionInfo> getPosition() const override;

    std::shared_ptr<juce::AudioPluginInstance> plugin_;
    std::shared_ptr<const TempoMap> tempo_;
    bool realtime_;
    double sampleRate_ = 48000.0;
    juce::AudioBuffer<float> scratch_;
    juce::MidiBuffer midi_;
    BlockPosition position_;
};

/**
 * 효과 객체에서 플러그인 설정(state, program, parameters)을 읽습니다.
 */
PluginSettings pluginEffectSettings (const juce::var& params);

/**
 * 효과 객체에서 플러그인 효과를 생성합니다.
 *
 * 메시지 스레드에서 호출합니다.
 * 실패하면 Failure("invalid-input")를 던집니다. "instrument" 코드는 사용하지 않습니다.
 */
std::unique_ptr<Effect> makePluginEffect (const EffectSpec& spec, const juce::File& baseDir, double sampleRate, int blockSize,
                                          const TempoMap* tempo, bool realtime);

/**
 * 플러그인 효과 객체를 검사합니다.
 *
 * 플러그인을 불러오지 않습니다.
 */
void validatePluginEffect (const EffectSpec& spec, Diagnostics& diagnostics);

} // namespace mr
