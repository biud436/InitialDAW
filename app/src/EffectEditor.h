/**
 * 효과 파라미터 패널입니다.
 *
 * 믹서 오른쪽에 붙습니다.
 * 엔진의 파라미터 표(effectParameters)로 줄을 생성합니다.
 * eq는 대역과 주파수 응답 곡선을 그립니다.
 */
#pragma once

#include "Project.h"
#include "effects/Effects.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <memory>
#include <string>
#include <vector>

namespace daw
{

class MixerPanel;

/**
 * eq의 주파수 응답을 그립니다.
 *
 * dB 값은 엔진이 계산합니다.
 */
class EqCurve final : public juce::Component
{
public:
    void setParams (const juce::var& params);
    void paint (juce::Graphics& g) override;

private:
    juce::var params_;
};

class EffectEditor final : public juce::Component
{
public:
    static constexpr int width = 360;

    EffectEditor (MixerPanel& panel, Project& project);
    ~EffectEditor() override;

    void show (ChannelRef channel, int index);

    /**
     * 곡이 변경된 뒤 화면을 갱신합니다.
     *
     * 효과의 구성이 그대로이면 값만 갱신합니다.
     * 구성이 변경되었으면 줄을 다시 생성합니다.
     */
    void refresh();
    ChannelRef channel() const noexcept { return channel_; }
    int index() const noexcept { return index_; }
    bool valid() const;


    /**
     * 파라미터 키의 슬라이더를 반환합니다.
     *
     * 테스트에서 사용합니다.
     * 대역의 키는 "bands.0.gainDb" 형식입니다.
     * 슬라이더가 없으면 nullptr를 반환합니다.
     */
    juce::Slider* slider (const juce::String& key);
    juce::Button* toggle (const juce::String& key);

    /**
     * 방식, 사이드체인 키, 기울기의 목록을 반환합니다.
     */
    juce::ComboBox* combo (const juce::String& key);

    /**
     * 줄의 이름을 반환합니다.
     *
     * 오토메이션이 있으면 "(오토메이션)"이 붙습니다.
     */
    juce::String rowLabel (const juce::String& key) const;

    /**
     * 프리셋을 적용하거나 저장합니다.
     *
     * 기본 프리셋은 엔진의 id로 가리킵니다.
     * 사용자 프리셋은 프리셋 폴더의 Effects/<형식>/<이름>.json입니다.
     * 프리셋 적용은 편집 하나입니다.
     */
    bool applyFactoryPreset (const std::string& id);
    bool applyUserPreset (const juce::String& name);
    bool saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::StringArray userPresets() const;
    void showPresetMenu();

    /**
     * MIDI 배우기에 사용할 (키, 슬라이더) 목록을 반환합니다.
     *
     * 대역이 아닌 숫자 파라미터 줄만 포함합니다.
     */
    std::vector<std::pair<std::string, juce::Slider*>> learnableSliders();

    std::function<void()> onClose;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    struct Row;

    /**
     * 현재 곡의 효과 객체 사본을 반환합니다.
     */
    juce::var effectJson() const;
    std::string effectType() const;

    /**
     * 줄 구성을 결정하는 값을 반환합니다.
     *
     * 형식, 방식, 대역 수, 켠 선택적 파라미터로 구성합니다.
     */
    juce::String shapeOf (const juce::var& effect) const;
    void build();
    void updateValues();
    void layoutRows();
    void addNumberRow (const std::string& key, const mr::EffectParameter& info, const juce::String& label, int band = -1);
    void addChoiceRow (const std::string& key, const juce::String& label, const juce::StringArray& items, int band = -1);
    void addButtonRow (const juce::String& text, std::function<void()> click);
    void addHeadingRow (const juce::String& text);

    /**
     * 효과 객체에 값 하나를 기록한 효과 목록을 반환합니다.
     *
     * band가 0 이상이면 key는 그 대역의 키입니다.
     */
    juce::Array<juce::var> withValue (const std::string& key, const juce::var& value, int band) const;
    void preview (const std::string& key, const juce::var& value, int band);
    void commit (const std::string& key, const juce::var& value, int band, const juce::String& what);

    /**
     * 모듈레이션 효과의 박 단위 주기를 켜거나 끕니다.
     *
     * 켜면 rateHz를 삭제합니다.
     * 끄면 첫 템포에서 같은 주기의 rateHz를 기록합니다.
     */
    void setRateBeats (bool on, double beats, const juce::String& what);
    void commitEffects (juce::Array<juce::var> effects, const juce::String& what);

    /**
     * 딜레이의 박 단위 시간을 켜거나 끕니다.
     *
     * 켜면 timeMs를 삭제합니다.
     * 끄면 첫 템포에서 같은 길이의 timeMs를 기록합니다.
     */
    void setDelayBeats (bool on, double beats, const juce::String& what);

    MixerPanel& panel_;
    Project& project_;
    ChannelRef channel_;
    int index_ = -1;
    juce::String shape_;

    juce::Label title_;
    juce::ToggleButton bypass_;
    juce::TextButton remove_, close_, preset_;
    juce::File userPresetFolder() const;
    bool applyPresetObject (const juce::var& preset, const juce::String& name);
    EqCurve curve_;
    juce::Viewport viewport_;
    juce::Component content_;
    std::vector<std::unique_ptr<Row>> rows_;
    bool updating_ = false;
};

} // namespace daw
