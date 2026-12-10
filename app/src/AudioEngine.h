/**
 * 오디오 장치와 실시간 재생기를 연결합니다.
 *
 * 재생기는 메시지 스레드에서 교체합니다.
 * 오디오 콜백은 잠금을 잠깐 잡은 상태에서 재생기를 호출합니다.
 */
#pragma once

#include "realtime/AudioTakeRecorder.h"
#include "realtime/RealtimePlayer.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>

namespace daw
{

class AudioEngine final : private juce::AudioIODeviceCallback
{
public:
    AudioEngine();
    ~AudioEngine() override;

    /**
     * 저장된 장치 상태로 오디오 장치를 엽니다.
     *
     * 저장된 상태가 없으면 기본 출력 장치를 엽니다.
     * 실패하면 오류 문장을 반환합니다.
     */
    juce::String open (const juce::XmlElement* savedState);
    juce::AudioDeviceManager& devices() noexcept { return devices_; }


    /**
     * 재생기를 교체합니다.
     *
     * 앞의 재생기는 이 함수 안에서 해제합니다.
     * 이 함수는 메시지 스레드에서 호출합니다.
     */
    void setPlayer (std::shared_ptr<mr::RealtimePlayer> player);
    std::shared_ptr<mr::RealtimePlayer> player() const { return player_; }

    double sampleRate() const noexcept { return sampleRate_; }
    int bufferSize() const noexcept { return bufferSize_; }
    double cpuLoad() { return devices_.getCpuUsage(); }
    juce::String deviceName() const;

    /**
     * 현재 재생 중인 샘플 위치의 추정값을 반환합니다.
     *
     * 어느 스레드에서나 호출할 수 있고 MIDI 입력의 시각을 결정할 때 사용합니다.
     * 오디오 콜백이 마지막으로 처리한 블록의 시작 샘플에 그 뒤로 지난 시간을 더합니다.
     * 재생이 멈춰 있으면 그 블록의 시작 샘플을 반환합니다.
     */
    int64_t estimatedPosition() const noexcept;

    // ---- 오디오 입력 녹음 ----

    /**
     * 켠 입력 채널 수를 반환합니다.
     *
     * 켠 채널이 없으면 0을 반환합니다.
     */
    int inputChannels() const;

    /**
     * 입력이 꺼져 있으면 기본 입력 장치의 앞 두 채널을 켭니다.
     *
     * 이때 마이크 권한을 요청합니다.
     * 켠 채널 수를 반환합니다.
     */
    int enableInput();

    /**
     * 오디오 콜백이 블록마다 입력을 넘길 녹음기를 지정합니다.
     *
     * nullptr이면 녹음기를 분리합니다.
     * 녹음기는 분리한 뒤에 멈춥니다.
     */
    void setRecorder (mr::AudioTakeRecorder* recorder);

    /**
     * 장치의 입력 레이턴시와 출력 레이턴시의 합을 샘플 단위로 반환합니다.
     */
    int roundTripLatency() const;

    /**
     * 재생기가 생성한 소리가 들리기까지의 시간을 샘플 단위로 반환합니다.
     *
     * 값은 장치의 출력 레이턴시에 블록 하나의 길이를 더한 것입니다.
     */
    int outputLatency() const;

    /**
     * 장치의 샘플레이트가 바뀌면 호출하는 함수
     *
     * 메시지 스레드에서 호출합니다.
     * 이 함수는 재생기를 다시 생성해야 합니다.
     */
    std::function<void()> onDeviceChanged;

private:
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                           float* const* outputChannelData, int numOutputChannels, int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    juce::AudioDeviceManager devices_;
    juce::SpinLock lock_;
    std::shared_ptr<mr::RealtimePlayer> player_;

    /**
     * 오디오 스레드가 사용하는 재생기
     *
     * lock_을 잡은 상태에서만 변경합니다.
     */
    mr::RealtimePlayer* active_ = nullptr;

    /**
     * 오디오 스레드가 사용하는 녹음기
     *
     * 이 값도 lock_을 잡은 상태에서만 변경합니다.
     */
    mr::AudioTakeRecorder* recorder_ = nullptr;
    double sampleRate_ = 48000.0;
    int bufferSize_ = 512;

    /**
     * 마지막 블록의 시작 샘플
     *
     * 오디오 스레드가 블록을 처리하기 전에 기록합니다.
     */
    std::atomic<int64_t> blockStart_ { 0 };
    std::atomic<double> blockTimeMs_ { 0.0 };
    std::atomic<int> blockSamples_ { 0 };
    std::atomic<bool> blockPlaying_ { false };

    /**
     * 엔진의 생존 표시
     *
     * 비동기 호출이 삭제된 엔진에 접근하지 않게 합니다.
     */
    std::shared_ptr<int> alive_ = std::make_shared<int> (0);
};

} // namespace daw
