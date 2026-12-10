/**
 * 화음과 스케일을 선택하는 패널입니다.
 *
 * 근음 12개와 엔진의 화음 표나 스케일 표 전체를 묶음별 열로 한 화면에 표시합니다.
 * 항목을 누르면 선택한 항목을 알립니다.
 * 마우스가 가리키는 항목은 아래의 건반에 표시합니다.
 * 패널은 PickerWindow에 띄우고 빈 곳인 제목 줄을 드래그해 이동합니다.
 */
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
    /**
     * 패널의 용도
     *
     * 스케일 삽입과 화음 삽입의 근음은 음높이입니다.
     * 스케일에 맞추기의 근음은 0~11입니다.
     */
    enum class Mode { insertScale, snapScale, insertChord };

    HarmonyPicker (Mode mode, int rootPitch, std::shared_ptr<HarmonyOptions> options, juce::String title, juce::String hint = {});

    /**
     * 스케일이나 화음의 id를 누르면 호출하는 함수
     *
     * 패널이 PickerWindow 안에 있으면 창을 닫습니다.
     */
    std::function<void (int rootPitch, const std::string& id)> onChoose;

    /**
     * 곡의 조를 지정합니다.
     *
     * 그 조의 으뜸음과 스케일에 "곡의 조"를 표시합니다.
     */
    void setSongKey (std::optional<mr::KeySignature> key);

    /**
     * 화면 높이에 맞춰 패널 높이를 줄입니다.
     *
     * 화면이 낮으면 항목 줄을 32 px까지 줄입니다.
     */
    void fitHeight (int maxHeight);
    int rootPitch() const noexcept { return root_; }
    Mode mode() const noexcept { return mode_; }


    /**
     * 누를 수 있는 칸의 종류
     *
     * option1은 스케일의 방향(0~2)이나 화음의 자리바꿈(0~3)입니다.
     * option2는 스케일의 범위(1~3)나 화음의 길이(0~3)입니다.
     * 화음의 길이 0은 격자 한 칸입니다.
     */
    enum class Part { root, item, option1, option2, octaveDown, octaveUp, close };

    /**
     * 누를 수 있는 칸의 위치를 반환합니다.
     *
     * 근음은 value 0~11로 가리키고 항목은 id로 가리킵니다.
     * 칸이 없으면 빈 사각형을 반환합니다.
     */
    juce::Rectangle<int> area (Part part, int value = 0, const std::string& id = {}) const;

    /**
     * 드래그해 창을 이동하는 제목 줄을 반환합니다.
     *
     * 닫기 버튼은 포함하지 않습니다.
     */
    juce::Rectangle<int> dragArea() const;

    /**
     * 아래 건반에 표시할 항목을 지정합니다.
     *
     * 마우스가 가리키는 항목과 같은 동작입니다.
     */
    void preview (const std::string& id);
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

        /**
         * 칩에 표시할 글자
         */
        juce::String text;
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

    /**
     * 항목의 음높이 목록을 반환합니다.
     *
     * 화음은 자리바꿈을 적용한 실제 음을 반환합니다.
     * 스케일은 근음부터 한 옥타브를 반환합니다.
     */
    std::vector<int> itemPitches (const Item& item) const;

    /**
     * "Em7", "Dorian" 같은 항목의 제목을 반환합니다.
     */
    juce::String itemTitle (const Item& item) const;

    /**
     * 아래에 표시하는 전체 이름을 반환합니다.
     */
    juce::String itemLongName (const Item& item) const;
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

    /**
     * 묶음 이름과 그 위치
     */
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> headers_;
    juce::Rectangle<int> titleArea_, rootLabel_, octaveLabel_, octaveValue_, previewArea_, option1Label_, option2Label_;
    std::string preview_;
    int hovered_ = -1, pressed_ = -1;
    int rowHeight_ = 36, columnCount_ = 5, panelWidth_ = 1180;
    juce::ComponentDragger dragger_;
    juce::Component* dragging_ = nullptr;
};

/**
 * 떠 있는 선택 창입니다.
 *
 * 내용을 화면의 anchor 아래에 띄웁니다.
 * 내용의 빈 곳을 드래그해 이동합니다.
 * Esc, 닫기 버튼, 창 바깥 클릭으로 닫힙니다.
 * 앱이 뒤로 가도 닫힙니다.
 */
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
