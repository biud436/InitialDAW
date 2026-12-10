/**
 * 트랙 악기의 창입니다.
 *
 * 플러그인 악기는 플러그인 자체의 화면을 표시합니다.
 * 자체 화면이 없으면 JUCE 일반 편집기로 파라미터 목록을 표시합니다.
 * 내장 신스는 앱이 그린 신스 패널을 표시합니다.
 * 플러그인이 값 변경을 알린 뒤 0.5초 동안 변경이 없으면 플러그인 상태를 트랙의 plugin.state에 저장합니다.
 * 이 저장은 실행 취소 기록에 편집 하나로 남습니다.
 */
#pragma once

#include "Project.h"
#include "SynthPanel.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <string>
#include <vector>

namespace daw
{

class InstrumentPanel final : public juce::Component,
                              private juce::AudioProcessorListener,
                              private juce::Timer
{
public:
    InstrumentPanel (Project& project, size_t track, juce::AudioPluginInstance& plugin);

    /**
     * 효과 슬롯의 플러그인 패널을 생성합니다.
     *
     * 변경한 소리는 그 효과 객체의 state에 저장합니다.
     * 패널은 창을 닫을 때까지 플러그인을 공동으로 소유합니다.
     * 그래서 체인이 바뀌어도 플러그인이 유지됩니다.
     */
    InstrumentPanel (Project& project, ChannelRef channel, size_t effect, std::shared_ptr<juce::AudioPluginInstance> plugin);
    ~InstrumentPanel() override;

    bool isEffect() const noexcept { return effect_.has_value(); }

    size_t track() const noexcept { return track_; }
    juce::AudioPluginInstance& plugin() noexcept { return plugin_; }
    juce::AudioProcessorEditor* editor() noexcept { return editor_.get(); }
    bool hasOwnEditor() const noexcept { return ownEditor_; }

    /**
     * 플러그인 상태가 마지막으로 동기화한 상태와 다르면 곡에 저장합니다.
     *
     * 저장은 편집 하나입니다.
     * 저장했으면 true를 반환합니다.
     */
    bool captureNow();

    /**
     * 현재 플러그인 상태를 동기화한 상태로 기록합니다.
     *
     * 실행 취소나 다시 실행으로 곡의 상태를 플러그인에 적용한 뒤에 호출합니다.
     */
    void resync();

    std::function<void (const juce::String& text, bool error)> onStatus;

    void resized() override;
    void childBoundsChanged (juce::Component* child) override;

private:
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override { markDirty(); }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
    {
        if (details.parameterInfoChanged || details.programChanged || details.nonParameterStateChanged)
            markDirty();
    }

    /**
     * 플러그인 상태가 바뀌었다고 표시합니다.
     *
     * 어느 스레드에서나 호출됩니다.
     */
    void markDirty();
    void timerCallback() override;

    void open();

    Project& project_;
    size_t track_ = 0;

    /**
     * 효과 슬롯의 채널과 번호
     *
     * 효과 슬롯의 패널일 때만 값이 있습니다.
     */
    std::optional<std::pair<ChannelRef, size_t>> effect_;

    /**
     * 효과 슬롯의 패널이 소유한 플러그인
     */
    std::shared_ptr<juce::AudioPluginInstance> owned_;
    juce::AudioPluginInstance& plugin_;
    std::unique_ptr<juce::AudioProcessorEditor> editor_;
    bool ownEditor_ = false;

    /**
     * 곡과 동기화한 플러그인 상태
     *
     * base64로 인코딩한 값입니다.
     */
    std::string known_;
    std::atomic<bool> dirty_ { false };

    /**
     * 마지막 변경 시각
     *
     * 단위는 밀리초입니다.
     */
    std::atomic<double> lastChange_ { 0.0 };
};

/**
 * before와 after 사이에 플러그인 설정(plugin)이 바뀐 트랙의 번호를 반환합니다.
 *
 * before와 after의 트랙 목록이 같을 때 사용합니다.
 */
std::vector<size_t> tracksWithChangedPluginSettings (const mr::Composition& before, const mr::Composition& after);

class InstrumentWindow final : public juce::DocumentWindow
{
public:
    InstrumentWindow (Project& project, size_t track, juce::AudioPluginInstance& plugin, juce::Component* centreAround);
    InstrumentWindow (Project& project, ChannelRef channel, size_t effect, std::shared_ptr<juce::AudioPluginInstance> plugin,
                      juce::Component* centreAround);
    InstrumentWindow (std::unique_ptr<SynthPanel> panel, const juce::String& title, juce::Component* centreAround);

    /**
     * 플러그인 패널을 반환합니다.
     *
     * 플러그인 창이 아니면 nullptr을 반환합니다.
     */
    InstrumentPanel* pluginPanel() noexcept { return pluginPanel_; }

    /**
     * 신스 패널을 반환합니다.
     *
     * 신스 창이 아니면 nullptr을 반환합니다.
     */
    SynthPanel* synthPanel() noexcept { return synthPanel_; }

    /**
     * 닫기 버튼을 누르면 호출하는 함수
     *
     * 창은 소유자가 삭제합니다.
     */
    std::function<void()> onClose;
    void closeButtonPressed() override;

private:
    void show (juce::Component* centreAround, bool resizable);

    InstrumentPanel* pluginPanel_ = nullptr;
    SynthPanel* synthPanel_ = nullptr;
};

} // namespace daw
