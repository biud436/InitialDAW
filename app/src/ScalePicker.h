// 스케일 고르기 패널: 근음 열둘과 엔진의 음계표 전부를 묶음별 열로 한 화면에 보이고, 음계를 누르면 고른 것을 알린다.
// 가리킨 음계는 아래의 한 옥타브 건반에 보인다. 넣기는 시작 옥타브, 방향, 범위를 함께 고른다.
#pragma once

#include "HarmonyMenu.h"

#include "notation/Key.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace daw
{

class ScalePicker final : public juce::Component
{
public:
    enum class Mode { insert, snap };   // 스케일 넣기 (근음은 음높이), 음계에 맞추기 (근음은 0~11)

    ScalePicker (Mode mode, int rootPitch, std::shared_ptr<HarmonyOptions> options, juce::String title, juce::String hint = {});

    // 음계를 눌렀다. 패널이 CallOutBox 안에 있으면 닫는다.
    std::function<void (int rootPitch, const mr::ScaleType& scale)> onChoose;

    void setSongKey (std::optional<mr::KeySignature> key);   // 그 조의 으뜸음과 음계에 "곡의 조" 표시
    void fitHeight (int maxHeight);   // 화면이 낮으면 음계 줄을 36 px 에서 32 px 까지 줄인다
    int rootPitch() const noexcept { return root_; }
    Mode mode() const noexcept { return mode_; }

    enum class Part { root, scale, direction, octaves, octaveDown, octaveUp };
    // 누를 수 있는 칸의 자리 (없으면 빈 사각형): 근음은 0~11, 방향은 0~2, 범위는 1~3, 음계는 id
    juce::Rectangle<int> area (Part part, int value = 0, const std::string& scaleId = {}) const;
    void preview (const std::string& scaleId);   // 아래 건반에 보일 음계 (가리킨 것과 같다)
    const std::string& previewed() const noexcept { return preview_; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Target
    {
        Part part;
        int value = 0;
        const mr::ScaleType* scale = nullptr;
        juce::Rectangle<int> bounds;
    };
    struct Column
    {
        std::vector<std::string> groups;
    };

    void layoutColumns();
    int targetAt (juce::Point<int> p) const;
    void activate (const Target& t);
    void paintChip (juce::Graphics& g, const Target& t, const juce::String& text, bool on, float fontHeight) const;
    void paintScaleRow (juce::Graphics& g, const Target& t, int index) const;
    void paintPreview (juce::Graphics& g, juce::Rectangle<int> area) const;
    bool isSongKey (const mr::ScaleType& s) const;
    int rootClass() const noexcept { return ((root_ % 12) + 12) % 12; }

    Mode mode_;
    int root_;
    std::shared_ptr<HarmonyOptions> options_;
    juce::String title_, hint_;
    std::optional<mr::KeySignature> songKey_;
    std::vector<Column> columns_;
    std::vector<Target> targets_;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> headers_;   // 묶음 이름의 자리
    juce::Rectangle<int> titleArea_, rootLabel_, octaveLabel_, octaveValue_, previewArea_, directionLabel_, octavesLabel_;
    std::string preview_;
    int hovered_ = -1, pressed_ = -1;
    int rowHeight_ = 36;
};

} // namespace daw
