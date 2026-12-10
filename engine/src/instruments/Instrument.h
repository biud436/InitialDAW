/**
 * 렌더러가 사용하는 악기 인터페이스입니다.
 *
 * 블록마다 MIDI 이벤트(블록 안의 샘플 위치)를 입력받아 스테레오 오디오를 기록합니다.
 */
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace juce
{
class AudioPluginInstance;
}

namespace mr
{

struct AudioClip;
struct LaneGains;
class TempoMap;

class Instrument
{
public:
    virtual ~Instrument() = default;

    virtual void prepare (double sampleRate, int maxBlockSize) = 0;

    /**
     * 블록 하나를 렌더링합니다.
     *
     * buffer는 2채널이고 길이가 numSamples 이상입니다.
     * 악기는 [0, numSamples)를 덮어씁니다.
     * blockStart는 곡의 처음부터 센 이 블록의 첫 샘플이고 플러그인의 플레이헤드가 사용합니다.
     */
    virtual void render (juce::AudioBuffer<float>& buffer, int numSamples, const juce::MidiBuffer& midi, int64_t blockStart) = 0;

    /**
     * 플러그인이 알리는 레이턴시(샘플)를 반환합니다.
     *
     * 렌더러가 그만큼 당겨 섞습니다.
     */
    virtual int latencySamples() const { return 0; }
    virtual std::string description() const = 0;

    /**
     * 플러그인 악기이면 그 인스턴스를 반환합니다.
     *
     * 편집기 창과 상태 저장에 사용하고 플러그인 악기가 아니면 nullptr를 반환합니다.
     */
    virtual juce::AudioPluginInstance* plugin() { return nullptr; }

    /**
     * 모든 플러그인 인스턴스를 반환합니다.
     *
     * 레가토 레인은 레인마다 인스턴스가 하나이고 설정은 모든 인스턴스에 적용합니다.
     */
    virtual std::vector<juce::AudioPluginInstance*> plugins()
    {
        if (auto* p = plugin())
            return { p };
        return {};
    }

    /**
     * 레가토 레인의 게인 오토메이션을 전달합니다.
     *
     * 게인 오토메이션은 트랙 내용이 보관하고 렌더러가 블록마다 전달합니다.
     * 레인이 없는 악기는 사용하지 않습니다.
     */
    virtual void setLaneGains (const LaneGains* gains) { (void) gains; }

    /**
     * 레지스트리 설정만 적용했을 때의 플러그인 상태(base64)를 반환합니다.
     *
     * 트랙 설정을 삭제하면 이 상태로 돌아갑니다.
     */
    virtual std::string pluginBaseState() const { return {}; }

    /**
     * 내장 신스이면 프리셋 위에 values를 덮어쓴 소리로 교체합니다.
     *
     * 한 스레드에서 호출하고 오디오 스레드는 다음 블록에서 교체합니다.
     * 내장 신스가 아니면 false를 반환합니다.
     */
    virtual bool setSynthParameters (const std::map<std::string, double>& values) { (void) values; return false; }

    /**
     * 오디오 클립을 재생하는 악기이면 클립 목록을 교체합니다.
     *
     * 메시지 스레드에서 호출하고 오디오 스레드는 다음 블록에서 교체합니다.
     * 클립을 재생하는 악기가 아니면 false를 반환합니다.
     */
    virtual bool setClips (const std::vector<AudioClip>& clips, const TempoMap& tempo, std::vector<std::string>& warnings)
    {
        (void) clips; (void) tempo; (void) warnings;
        return false;
    }

    /**
     * 실시간 재생기가 블록마다 재생 중인지 알립니다.
     *
     * 곡 위치를 따라 소리를 내는 악기는 멈추면 소리를 내지 않습니다.
     */
    virtual void setTransportPlaying (bool playing) { (void) playing; }

    /**
     * setClips의 준비(타임 스트레치와 피치 시프트 렌더링)를 백그라운드 스레드에서 할지 설정합니다.
     *
     * 앱의 재생기가 사용합니다.
     * 준비하는 동안은 이전 클립이 들립니다.
     */
    virtual void prepareClipsInBackground (bool on) { (void) on; }

    /**
     * 백그라운드 스레드가 아직 클립을 준비하고 있는지 반환합니다.
     */
    virtual bool clipsPending() const { return false; }
};

} // namespace mr
