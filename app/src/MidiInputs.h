/**
 * MIDI 입력 장치를 관리합니다.
 *
 * 켠 장치를 모두 열고 수신한 메시지를 수신 시점의 재생 위치와 함께 메시지 스레드로 넘깁니다.
 * 메시지는 MIDI 스레드가 고정 크기의 FIFO에 기록하고 메시지 스레드가 AsyncUpdater로 꺼내 처리합니다.
 */
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace daw
{

class MidiInputs final : private juce::MidiInputCallback,
                         private juce::AsyncUpdater
{
public:
    struct Event
    {
        juce::MidiMessage message;
        /**
         * 수신 시점의 재생 샘플 위치
         *
         * positionSource에서 읽은 값입니다.
         */
        int64_t position = 0;
    };

    MidiInputs();
    ~MidiInputs() override;

    /**
     * 이벤트 처리 함수
     *
     * 메시지 스레드에서 호출합니다.
     */
    std::function<void (const Event&)> onEvent;

    /**
     * 재생 위치를 반환하는 함수
     *
     * 어느 스레드에서 호출해도 됩니다.
     */
    std::function<int64_t()> positionSource;

    /**
     * 장치 목록을 다시 읽어 켠 장치를 열고 없어진 장치를 닫습니다.
     *
     * 장치를 연결하거나 분리한 뒤에 호출합니다.
     */
    void refreshDevices();
    juce::Array<juce::MidiDeviceInfo> devices() const { return devices_; }
    size_t openCount() const noexcept { return open_.size(); }
    bool isEnabled (const juce::String& identifier) const;
    void setEnabled (const juce::String& identifier, bool on);
    /**
     * 끈 장치의 식별자 목록을 반환합니다.
     *
     * 앱 설정에 저장하는 값입니다.
     * 기본값은 모든 장치를 켠 상태입니다.
     */
    juce::StringArray disabledIdentifiers() const { return disabled_; }
    void setDisabledIdentifiers (const juce::StringArray& ids);

    /**
     * 테스트에서 장치 없이 메시지를 입력합니다.
     *
     * 메시지 스레드에서 바로 onEvent를 호출합니다.
     */
    void inject (const juce::MidiMessage& message);

private:
    void handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& message) override;
    void handleAsyncUpdate() override;

    juce::Array<juce::MidiDeviceInfo> devices_;
    std::vector<std::unique_ptr<juce::MidiInput>> open_;
    juce::StringArray disabled_;
    juce::AbstractFifo fifo_ { 512 };
    std::vector<Event> events_ = std::vector<Event> (512);
};

} // namespace daw
