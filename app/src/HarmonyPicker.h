// 코드와 스케일 고르기 패널: 근음 열둘과 엔진의 화음표나 음계표 전부를 묶음별 열로 한 화면에 보이고, 항목을 누르면 고른 것을 알린다.
// 가리킨 항목은 아래의 건반에 보인다. 패널은 PickerWindow 에 띄우고, 빈 곳(제목 줄)을 끌어 옮긴다.
#pragma once

#include "HarmonyMenu.h"

#include "notation/Key.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace daw
{

class HarmonyPicker final : public juce::Component
{
public:
    // 스케일 넣기와 코드 넣기의 근음은 음높이, 음계에 맞추기의 근음은 0~11
    enum class Mode { insertScale, snapScale, insertChord };

    HarmonyPicker (Mode mode, int rootPitch, std::shared_ptr<HarmonyOptions> options, juce::String title, juce::String hint = {});

    // 음계나 화음을 눌렀다 (id). 패널이 PickerWindow 안에 있으면 닫는다.
    std::function<void (int rootPitch, const std::string& id)> onChoose;

    void setSongKey (std::optional<mr::KeySignature> key);   // 그 조의 으뜸음과 음계에 "곡의 조" 표시
    void fitHeight (int maxHeight);                           // 화면이 낮으면 항목 줄을 32 px 까지 줄인다
    int rootPitch() const noexcept { return root_; }
    Mode mode() const noexcept { return mode_; }

    // option1 은 음계의 방향 (0~2) 이나 화음의 자리바꿈 (0~3), option2 는 음계의 범위 (1~3) 나 화음의 길이 (0~3, 격자 한 칸부터)
    enum class Part { root, item, option1, option2, octaveDown, octaveUp, close };
    // 누를 수 있는 칸의 자리 (없으면 빈 사각형): 근음은 0~11, 항목은 id
    juce::Rectangle<int> area (Part part, int value = 0, const std::string& id = {}) const;
    juce::Rectangle<int> dragArea() const;      // 끌어 창을 옮기는 제목 줄 (닫기 단추 밖)
    void preview (const std::string& id);       // 아래 건반에 보일 항목 (가리킨 것과 같다)
    const std::string& previewed() const noexcept { return preview_; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Item
    {
        std::string id, group;
        const mr::ScaleType* scale = nullptr;
        const mr::ChordType* chord = nullptr;
    };
    struct Target
    {
        Part part;
        int value = 0;
        const Item* item = nullptr;
        juce::Rectangle<int> bounds;
        juce::String text;   // 칩의 글자
    };

    bool chords() const noexcept { return mode_ == Mode::insertChord; }
    bool inserts() const noexcept { return mode_ != Mode::snapScale; }
    int groupHeight (const std::string& group) const;
    int columnHeight (const std::vector<std::string>& groups) const;
    void layoutColumns();
    int targetAt (juce::Point<int> p) const;
    void activate (const Target& t);
    bool optionOn (const Target& t) const;
    const Item* findItem (const std::string& id) const;
    std::vector<int> itemPitches (const Item& item) const;   // 화음은 자리바꿈한 실제 음, 음계는 근음부터 한 옥타브
    juce::String itemTitle (const Item& item) const;          // "Em7", "Dorian"
    juce::String itemLongName (const Item& item) const;       // 아래에 보이는 온전한 이름
    void paintChip (juce::Graphics& g, const Target& t, bool on, float fontHeight) const;
    void paintItemRow (juce::Graphics& g, const Target& t, int index) const;
    void paintPreview (juce::Graphics& g, juce::Rectangle<int> area) const;
    bool isSongKey (const Item& item) const;
    int rootClass() const noexcept { return ((root_ % 12) + 12) % 12; }

    Mode mode_;
    int root_;
    std::shared_ptr<HarmonyOptions> options_;
    juce::String title_, hint_;
    std::optional<mr::KeySignature> songKey_;
    std::vector<Item> items_;
    std::vector<std::string> groups_;
    std::vector<std::vector<std::string>> columns_;
    std::vector<Target> targets_;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> headers_;   // 묶음 이름의 자리
    juce::Rectangle<int> titleArea_, rootLabel_, octaveLabel_, octaveValue_, previewArea_, option1Label_, option2Label_;
    std::string preview_;
    int hovered_ = -1, pressed_ = -1;
    int rowHeight_ = 36, columnCount_ = 5, panelWidth_ = 1180;
    juce::ComponentDragger dragger_;
    juce::Component* dragging_ = nullptr;
};

// 떠 있는 고르기 창: 내용을 화면의 anchor 아래에 띄운다. 내용의 빈 곳을 끌어 옮기고, Esc, 닫기 단추, 바깥 누르기, 앱이 뒤로 가면 닫힌다.
class PickerWindow final : public juce::Component, private juce::Timer
{
public:
    explicit PickerWindow (std::unique_ptr<juce::Component> content);
    static void show (std::unique_ptr<juce::Component> content, juce::Point<int> anchor);
    void dismiss();

    void paintOverChildren (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void inputAttemptWhenModal() override { dismiss(); }

private:
    void timerCallback() override;
    std::unique_ptr<juce::Component> content_;
};

} // namespace daw
