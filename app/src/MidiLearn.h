/**
 * 하드웨어 컨트롤러(CC)를 믹서의 컨트롤에 연결하는 MIDI 배우기입니다.
 *
 * 연결 대상은 믹서의 페이더, 밸런스, 뮤트, 솔로, VCA, 효과 파라미터입니다.
 * 연결은 앱 설정에 저장하고 채널은 "트랙 1 페이더"처럼 순서로 가리킵니다.
 * 컨트롤러를 움직이면 손으로 드래그한 것과 같게 처리합니다.
 * 처음 값에서 드래그를 시작하고 0.4초 동안 값이 바뀌지 않으면 드래그를 끝냅니다.
 * 드래그하는 동안에는 미리 듣기만 하고 드래그를 끝내면 편집 하나가 됩니다.
 * 오토메이션 기록 모드에서는 움직임이 오토메이션으로 기록됩니다.
 */
#pragma once

#include "Project.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace daw
{

class MixerPanel;

struct LearnTarget
{
    enum class Kind { fader, pan, mute, solo, vcaFader, vcaMute, effect };
    Kind kind = Kind::fader;
    ChannelRef channel = ChannelRef::master();
    size_t vca = 0;

    /**
     * 채널 안의 효과 번호
     *
     * 효과 파라미터 대상일 때만 사용합니다.
     */
    int effect = -1;

    /**
     * 효과 파라미터의 키
     */
    std::string key;

    /**
     * 앱 설정에 저장하는 문자열을 반환합니다.
     *
     * 문자열은 "track:0/fader", "master/fader", "vca:1/mute", "bus:0/effect:2/cutoffHz" 같은 형식입니다.
     */
    std::string text() const;
    static std::optional<LearnTarget> parse (const std::string& text);
    bool operator== (const LearnTarget& o) const { return text() == o.text(); }
};

struct LearnBinding
{
    int midiChannel = 1;   // 1..16
    int controller = 0;    // 0..127
    LearnTarget target;
};

class MidiLearn final : private juce::Timer
{
public:
    MidiLearn (MixerPanel& mixer, Project& project);
    ~MidiLearn() override;

    bool learning() const noexcept { return learning_; }
    void setLearning (bool on);

    /**
     * 다음에 움직이는 컨트롤러를 이 대상에 연결하도록 준비합니다.
     */
    void arm (const LearnTarget& target);
    const std::optional<LearnTarget>& armed() const noexcept { return armed_; }
    const std::vector<LearnBinding>& bindings() const noexcept { return bindings_; }
    std::optional<LearnBinding> bindingOf (const LearnTarget& target) const;
    void unbind (const LearnTarget& target);
    void clear();

    /**
     * 컨트롤러 메시지를 처리합니다.
     *
     * MIDI 배우기 중이고 대상을 선택했으면 컨트롤러를 그 대상에 연결합니다.
     * 이미 연결된 컨트롤러이면 연결된 대상을 움직입니다.
     * 메시지를 사용했으면 true를 반환하고 그 메시지는 트랙으로 보내지 않습니다.
     */
    bool handle (const juce::MidiMessage& message);

    /**
     * 움직이던 컨트롤을 모두 놓습니다.
     *
     * 테스트가 기다리지 않고 호출합니다.
     */
    void finishGestures();

    juce::String toSettings() const;
    void fromSettings (const juce::String& json);
    juce::String describe (const LearnTarget& target) const;

    /**
     * 연결이나 선택한 대상이 바뀌면 호출하는 함수
     */
    std::function<void()> onChanged;
    std::function<void (const juce::String& text, bool error)> onStatus;

private:
    struct Gesture
    {
        LearnTarget target;
        double lastMs = 0.0;

        /**
         * 미리 듣는 효과 목록
         *
         * 효과 파라미터 대상일 때 사용합니다.
         */
        juce::Array<juce::var> effects;
    };
    void timerCallback() override;
    void move (const LearnTarget& target, int value, int previous);
    void finish (Gesture& g);
    void status (const juce::String& text, bool error = false) { if (onStatus) onStatus (text, error); }

    MixerPanel& mixer_;
    Project& project_;
    bool learning_ = false;
    std::optional<LearnTarget> armed_;
    std::vector<LearnBinding> bindings_;
    std::vector<Gesture> gestures_;

    /**
     * 컨트롤러마다의 이전 값
     *
     * 버튼은 값이 오를 때만 누릅니다.
     */
    std::map<std::string, int> lastValues_;
};

} // namespace daw
