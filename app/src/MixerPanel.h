/**
 * 믹서입니다.
 *
 * 트랙, 버스, 마스터의 채널 스트립과 효과 파라미터 패널을 표시합니다.
 * 채널 스트립에는 효과 슬롯, 센드, 밸런스, 페이더, 미터, 뮤트, 솔로가 있습니다.
 * 드래그하는 동안에는 onPreview로 실시간 재생기에만 반영합니다.
 * 손을 떼면 편집 하나로 곡에 기록하고 실행 취소 한 번에 되돌아갑니다.
 */
#pragma once

#include "AnalyzerPanel.h"
#include "MidiLearn.h"

#include "Project.h"
#include "realtime/RealtimePlayer.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <memory>
#include <vector>

namespace daw
{

class MixerPanel;
class EffectEditor;

/**
 * 좌우 미터의 표시 상태입니다.
 *
 * 레벨이 올라갈 때는 바로 따르고 내려갈 때는 초당 24 dB씩 내려갑니다.
 * 최고값은 1.5초 동안 표시합니다.
 */
struct MeterState
{

    /**
     * 좌우 레벨 (dB)
     */
    float level[2] { -120.0f, -120.0f };
    float hold[2] { -120.0f, -120.0f };
    double holdUntil[2] { 0.0, 0.0 };

    /**
     * 초기화한 뒤의 최고값 (선형)
     */
    float maxPeak = 0.0f;
    bool clipped = false;
    double last = 0.0;


    /**
     * 피크를 반영합니다.
     *
     * 그림이 변경되었으면 true를 반환합니다.
     */
    bool update (mr::StereoPeak peak, double now);
    void reset();
};

class ChannelStrip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int width = 98;
    static constexpr int nameHeight = 46;
    static constexpr int slotHeight = 20;
    static constexpr int panHeight = 50;
    static constexpr int readoutHeight = 22;
    static constexpr int buttonHeight = 26;

    ChannelStrip (MixerPanel& panel, Project& project, ChannelRef channel);

    ChannelRef channel() const noexcept { return channel_; }
    void setRows (int effectRows, int sendRows);

    /**
     * 값과 이름을 곡에서 다시 읽습니다.
     */
    void update();

    /**
     * 오토메이션이 있는 페이더와 밸런스를 beat 위치의 값으로 표시합니다.
     */
    void showAutomationAt (double beat);
    void setSelected (bool selected);
    bool isSelectedStrip() const noexcept { return selected_; }
    void setLevel (mr::StereoPeak peak, double now);
    void clearLevel();

    // 아래 함수는 테스트와 스냅샷에서 사용합니다.
    juce::Slider& fader() noexcept { return fader_; }
    juce::Slider& panKnob() noexcept { return pan_; }
    juce::Button& muteButton() noexcept { return mute_; }
    juce::Button& soloButton() noexcept { return solo_; }
    juce::Rectangle<int> effectSlot (int row) const;
    juce::Rectangle<int> sendSlot (int row) const;
    juce::Rectangle<int> nameArea() const { return { 0, 0, getWidth(), nameHeight }; }
    const MeterState& meter() const noexcept { return meter_; }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    juce::String getTooltip() override;

    /**
     * 센드에 오토메이션(automation.levelDb)이 있는지 반환합니다.
     *
     * 오토메이션이 있으면 오토메이션이 센드 크기를 결정합니다.
     * 이때는 드래그와 0 dB로 되돌리기를 막습니다.
     */
    bool sendAutomated (int row) const;

private:
    bool isTrack() const { return channel_.kind == ChannelRef::Kind::track; }
    bool isBus() const { return channel_.kind == ChannelRef::Kind::bus; }
    bool isMaster() const { return channel_.kind == ChannelRef::Kind::master; }
    juce::Rectangle<int> faderArea() const;
    juce::Rectangle<int> meterArea() const;
    juce::Rectangle<int> peakArea() const;

    /**
     * p 위치의 효과 슬롯 줄 번호를 반환합니다.
     *
     * 없으면 -1을 반환합니다.
     */
    int effectAt (juce::Point<int> p) const;
    int sendAt (juce::Point<int> p) const;
    void showEffectMenu (int row);
    void showSendMenu (int row);
    void showNameMenu();
    void commitFader (const juce::String& name);
    mr::MixerSettings faderSettings() const;
    void paintEffects (juce::Graphics& g);
    void paintSends (juce::Graphics& g);
    void paintMeter (juce::Graphics& g);
    void paintScale (juce::Graphics& g);

    MixerPanel& panel_;
    Project& project_;
    ChannelRef channel_;
    int effectRows_ = 4, sendRows_ = 3;
    bool selected_ = false;

    juce::Slider fader_, pan_;
    juce::TextButton mute_ { "M" }, solo_ { "S" };
    bool faderDragging_ = false, panDragging_ = false;

    /**
     * 오토메이션 기록 중에 드래그한 (박, 값)입니다.
     *
     * 기록 모드에서 재생 중일 때만 모읍니다.
     */
    struct Writing
    {
        /**
         * "gainDb"나 "pan"
         */
        std::string parameter;
        std::vector<std::pair<double, double>> points;
        mr::AutomationLane before;
        double fixed = 0.0;
    };
    std::optional<Writing> writing_;
    void beginWriting (const std::string& parameter);
    void recordWriting (double value);
    bool finishWriting();
    bool updating_ = false;

    // 센드 드래그 상태입니다.
    int sendDrag_ = -1;
    double sendStartDb_ = 0.0, sendDb_ = 0.0;
    bool sendMoved_ = false;

    MeterState meter_;
};

/**
 * VCA 스트립입니다.
 *
 * VCA는 소리를 모으지 않고 속한 트랙과 버스의 페이더에 게인을 더하고 뮤트를 겁니다.
 * 곡의 "vcas"에 저장합니다.
 */
class VcaStrip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int width = 78;

    VcaStrip (MixerPanel& panel, Project& project, size_t index);
    void update();

    /**
     * 오토메이션이 있으면 beat 위치의 값으로 표시합니다.
     */
    void showAutomationAt (double beat);
    size_t index() const noexcept { return index_; }
    juce::Slider& fader() noexcept { return fader_; }
    juce::Button& muteButton() noexcept { return mute_; }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    double faderDb() const;

    MixerPanel& panel_;
    Project& project_;
    size_t index_;
    juce::Slider fader_;
    juce::TextButton mute_ { "M" };
    bool dragging_ = false, updating_ = false;
};

class MixerPanel final : public juce::Component,
                         private TimelineState::Listener,
                         private Project::Listener
{
public:
    MixerPanel (Project& project, TimelineState& timeline);

    /**
     * 마스터 옆의 분석 패널을 반환합니다.
     *
     * 믹서가 넓을 때만 표시합니다.
     */
    AnalyzerPanel& analyzer() noexcept { return analyzer_; }
    ~MixerPanel() override;

    /**
     * 새 곡을 열면 스트립을 다시 생성합니다.
     */
    void projectChanged();
    void setLevels (const std::vector<mr::StereoPeak>& tracks, const std::vector<mr::StereoPeak>& buses, mr::StereoPeak master, double now);
    void clearLevels();

    /**
     * 오토메이션이 결정하는 페이더와 밸런스를 재생 위치의 값으로 이동합니다.
     */
    void showAutomationAt (double beat);

    /**
     * 드래그하는 동안 실시간 재생기에만 반영하는 함수
     */
    std::function<void (const mr::Composition&)> onPreview;

    /**
     * 스트립의 악기 줄을 누르면 호출하는 함수
     */
    std::function<void (size_t track)> onOpenInstrument;

    /**
     * 트랙 이름을 우클릭하면 호출하는 함수
     */
    std::function<void (size_t track)> onInstrumentMenu;

    /**
     * 플러그인 효과의 창을 여는 함수
     */
    std::function<void (ChannelRef channel, size_t effect)> onOpenPluginEffect;
    std::function<void (const juce::String& text, bool error)> onStatus;

    /**
     * 사용자 프리셋 폴더
     *
     * 비어 있으면 저장하지 않습니다.
     * 효과 프리셋은 Effects/<형식>/에 저장하고 효과 체인은 Chains/에 저장합니다.
     */
    juce::File presetFolder;

    /**
     * MIDI 배우기 상태
     *
     * 켜면 믹서 위에 덮개를 씌워 누른 컨트롤을 선택합니다.
     * MainComponent가 이 값을 지정합니다.
     */
    MidiLearn* learn = nullptr;
    void setLearnMode (bool on);
    bool learnMode() const;

    /**
     * 연결이 변경되면 덮개를 다시 그립니다.
     */
    void learnChanged();

    /**
     * MIDI 배우기 덮개를 반환합니다.
     *
     * 테스트가 이 덮개를 누릅니다.
     */
    juce::Component* learnOverlay() noexcept { return learnOverlay_.get(); }

    /**
     * 연결할 수 있는 컨트롤과 이 패널 좌표의 영역을 반환합니다.
     */
    std::vector<std::pair<LearnTarget, juce::Rectangle<int>>> learnableControls();

    // ---- 편집 ----
    // 스트립과 파라미터 패널이 아래 함수를 호출합니다. 실패하면 상태 줄에 알리고 false를 반환합니다.
    void previewMixer (ChannelRef channel, const mr::MixerSettings& mixer);

    /**
     * 오토메이션 기록에 사용할 현재 박을 반환하는 함수
     *
     * 기록 모드에서 재생 중이면 그 순간의 박을 반환하고 아니면 nullopt를 반환합니다.
     * MainComponent가 이 함수를 지정합니다.
     */
    std::function<std::optional<double>()> writeBeat;

    /**
     * 오토메이션 기록 모드
     *
     * 켜면 오토메이션이 있는 페이더도 드래그할 수 있습니다.
     */
    bool writeMode = false;
    void setWriteMode (bool on);

    /**
     * 드래그하는 동안 모은 포인트로 채널의 gainDb나 pan 오토메이션을 [첫 박, 끝 박]에서 변경합니다.
     *
     * 범위의 앞뒤는 원래 오토메이션이나 고정값으로 돌아갑니다.
     * 변경은 편집 하나입니다.
     */
    bool commitWrittenLane (ChannelRef channel, const std::string& parameter, const mr::AutomationLane& before, double fixed,
                            const std::vector<std::pair<double, double>>& points);
    bool commitMixer (ChannelRef channel, const mr::MixerSettings& mixer, const juce::String& name);
    void previewSends (size_t track, const std::vector<mr::SendSpec>& sends);
    bool commitSends (size_t track, const std::vector<mr::SendSpec>& sends, const juce::String& name);
    void previewEffects (ChannelRef channel, const juce::Array<juce::var>& effects);
    bool commitEffects (ChannelRef channel, const juce::Array<juce::var>& effects, const juce::String& name);

    /**
     * 효과를 체인 끝에 추가하고 파라미터 패널을 엽니다.
     */
    bool addEffect (ChannelRef channel, const std::string& type);

    /**
     * 플러그인 효과 객체를 체인 끝에 추가하고 그 창을 엽니다.
     */
    bool addPluginEffect (ChannelRef channel, const juce::var& effect);
    bool removeEffect (ChannelRef channel, int index);
    bool moveEffect (ChannelRef channel, int index, int delta);
    bool toggleBypass (ChannelRef channel, int index);
    bool addSend (size_t track, size_t bus);
    bool removeSend (size_t track, int index);
    bool setSendPreFader (size_t track, int index, bool preFader);
    bool addBus();
    bool renameBus (size_t bus, const juce::String& name);
    bool removeBus (size_t bus);
    void askBusName (size_t bus);

    /**
     * 곡의 "vcas"에 VCA를 추가합니다.
     *
     * member를 지정하면 그 채널을 포함해 생성합니다.
     * VCA를 삭제하거나 이름을 변경하면 속한 채널의 "vca"도 함께 변경하고 편집 하나로 기록합니다.
     */
    bool addVca (std::optional<ChannelRef> member = std::nullopt);
    bool renameVca (size_t vca, const juce::String& name);
    bool removeVca (size_t vca);
    void askVcaName (size_t vca);
    void previewVca (size_t vca, double gainDb);
    bool setVca (size_t vca, double gainDb, bool mute, const juce::String& name);

    /**
     * 채널을 VCA에 추가합니다.
     *
     * vca가 비어 있으면 VCA에서 뺍니다.
     */
    bool assignVca (ChannelRef channel, const std::string& vca);

    /**
     * 트랙과 버스 이름 메뉴의 "VCA" 하위 메뉴를 반환합니다.
     */
    juce::PopupMenu vcaMenu (ChannelRef channel);

    /**
     * 효과 체인 프리셋을 저장합니다.
     *
     * 프리셋은 효과 객체의 배열이고 Chains/<이름>.json에 저장합니다.
     * 불러오면 채널의 효과를 교체하고 편집 하나로 기록합니다.
     */
    bool saveChain (ChannelRef channel, const juce::String& name);
    bool loadChain (ChannelRef channel, const juce::String& name);
    juce::StringArray chainPresets() const;
    void askChainName (ChannelRef channel);
    VcaStrip* vcaStrip (size_t vca) { return vca < vcaStrips_.size() ? vcaStrips_[vca].get() : nullptr; }


    /**
     * 효과 파라미터 패널을 엽니다.
     *
     * index가 0보다 작으면 패널을 닫습니다.
     */
    void openEffect (ChannelRef channel, int index);
    bool isEffectOpen (ChannelRef channel, int index) const;
    void selectTrack (size_t track) { timeline_.setSelectedTrack ((int) track); }
    void status (const juce::String& text, bool error = false) { if (onStatus) onStatus (text, error); }

    ChannelStrip* strip (ChannelRef channel);
    EffectEditor& effectEditor() noexcept { return *editor_; }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void visibilityChanged() override;

private:
    void timelineChanged() override;
    void projectEdited (int track) override;
    void rebuildStrips();
    void scrollToShow (ChannelRef channel);
    void layoutRows();
    void preview (const std::function<void (mr::Composition&)>& change);
    static std::vector<mr::EffectSpec> specsFrom (const juce::Array<juce::var>& effects, const std::string& basePath);

    Project& project_;
    TimelineState& timeline_;
    juce::Viewport viewport_;
    juce::Component row_;

    /**
     * 트랙 스트립 다음에 버스 스트립을 놓은 목록
     */
    std::vector<std::unique_ptr<ChannelStrip>> strips_;
    std::vector<std::unique_ptr<VcaStrip>> vcaStrips_;
    std::unique_ptr<ChannelStrip> master_;
    AnalyzerPanel analyzer_;
    juce::TextButton addBus_, addVca_;

    /**
     * 곡의 "vcas" 배열의 깊은 사본을 반환합니다.
     *
     * 없으면 빈 배열을 반환합니다.
     */
    juce::var vcasJson() const;
    bool editVcas (const juce::var& vcas, std::vector<Project::Change> extra, const juce::String& name);
    std::unique_ptr<EffectEditor> editor_;
    std::unique_ptr<juce::AlertWindow> nameDialog_;
    std::unique_ptr<juce::Component> learnOverlay_;
    int effectRows_ = 4, sendRows_ = 3;
};

} // namespace daw
