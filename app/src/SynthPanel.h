/**
 * 내장 신스의 패널입니다.
 *
 * 프리셋 이름을 표시하고 영역마다 노브와 그래프를 그립니다.
 * 영역은 오실레이터, 필터, 앰프 엔벨로프, 비브라토, 음높이, 출력, 울림입니다.
 * 노브는 엔진의 파라미터 표(synthParameters)로 생성하고 그래프는 엔진이 계산합니다.
 * 값은 곡의 트랙 synth에 저장합니다.
 * 드래그하는 동안에는 onPreview로 실시간 재생기에만 반영하고 손을 떼면 편집 하나를 기록합니다.
 */
#pragma once

#include "Project.h"
#include "instruments/SimpleSynth.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace daw
{

class SynthPanel final : public juce::Component, private Project::Listener
{
public:
    /**
     * 트랙의 내장 신스 패널을 생성합니다.
     *
     * preset은 트랙이 연주하는 내장 신스 프리셋입니다.
     * base는 레지스트리 항목의 값이고 트랙에 값이 없을 때의 기본값입니다.
     */
    SynthPanel (Project& project, size_t track, std::string preset, mr::SynthValues base);
    ~SynthPanel() override;

    size_t track() const noexcept { return track_; }
    const std::string& preset() const noexcept { return preset_; }

    /**
     * key의 노브를 반환합니다.
     *
     * 테스트에서 사용합니다.
     */
    juce::Slider* knob (const juce::String& key);

    /**
     * key의 선택형 파라미터 목록을 반환합니다.
     *
     * 테스트에서 사용합니다.
     * filterMode가 선택형 파라미터입니다.
     */
    juce::ComboBox* choice (const juce::String& key);

    /**
     * key의 켜고 끄는 값의 버튼을 반환합니다.
     *
     * 테스트에서 사용합니다.
     * filter와 mono가 켜고 끄는 값입니다.
     */
    juce::Button* toggle (const juce::String& key);
    juce::Button* filterSwitch() { return toggle ("filter"); }
    juce::Button& resetButton() noexcept { return reset_; }

    /**
     * 트랙의 synth를 삭제합니다.
     *
     * 삭제는 편집 하나입니다.
     */
    bool reset();

    std::function<void (const mr::Composition&)> onPreview;
    std::function<void (const juce::String& text, bool error)> onStatus;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    struct Knob;
    struct Choice;
    struct Section
    {
        std::string name;
        juce::Rectangle<int> area, graph;
        std::vector<Knob*> knobs;
    };

    void projectEdited (int track) override;
    void updateValues();
    double valueOf (const std::string& key) const;

    /**
     * 기본값 위에 곡의 값과 드래그 중인 값을 적용한 값을 반환합니다.
     */
    mr::SynthValues currentValues() const;
    void preview (const std::string& key, double value);
    void commit (const std::string& key, double value, const juce::String& label);
    void layoutSections();
    void paintSection (juce::Graphics& g, const Section& s);
    void paintWaveform (juce::Graphics& g, juce::Rectangle<float> r);
    void paintFilter (juce::Graphics& g, juce::Rectangle<float> r);
    void paintEnvelope (juce::Graphics& g, juce::Rectangle<float> r);
    void paintDecay (juce::Graphics& g, juce::Rectangle<float> r);
    void paintKit (juce::Graphics& g, juce::Rectangle<float> r);
    void paintVelocity (juce::Graphics& g, juce::Rectangle<float> r);

    Project& project_;
    size_t track_;
    std::string preset_, engine_;
    mr::SynthValues base_;
    std::vector<mr::ParameterInfo> params_;
    std::vector<std::unique_ptr<Knob>> knobs_;
    std::vector<std::unique_ptr<Choice>> choices_;
    std::vector<Section> sections_;
    struct Switch
    {
        mr::ParameterInfo info;
        std::unique_ptr<juce::ToggleButton> button;
    };
    std::vector<Switch> switches_;
    juce::TextButton reset_;

    /**
     * 드래그 중인 값
     *
     * 그래프가 이 값을 따라 그려집니다.
     */
    std::map<std::string, double> dragging_;
    bool updating_ = false;
    juce::Colour accent_;
};

} // namespace daw
