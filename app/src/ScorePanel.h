/**
 * 악보 보기입니다.
 *
 * 선택한 트랙을 엔진의 악보 모델(buildScore)로 변환해 오선에 그립니다.
 * 기호는 Bravura 글꼴의 SMuFL 기호를 사용합니다.
 * 마디는 줄을 바꿔 가며 늘어놓고 큰보표는 두 보표의 같은 위치를 맞춥니다.
 * 마디를 누르면 재생 위치를 그 마디로 이동합니다.
 * 악보 보기는 곡을 편집하지 않습니다.
 */
#pragma once

#include "Project.h"
#include "TimelineDrawing.h"
#include "notation/Notation.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <map>
#include <optional>

namespace daw
{

class ScorePanel final : public juce::Component,
                         private TimelineState::Listener,
                         private Project::Listener,
                         private juce::ScrollBar::Listener
{
public:
    static constexpr int scrollBarSize = 10;

    ScorePanel (Project& project, TimelineState& timeline);
    ~ScorePanel() override;

    /**
     * 건반 이름이 있는 악기인지 확인하는 함수
     *
     * 이런 악기는 타악기 보표로 그립니다.
     */
    std::function<bool (const mr::TrackSpec&)> percussion;
    std::function<void (double beat)> onSeek;

    static bool hasMusicFont();

    /**
     * 곡이나 선택한 트랙이 변경된 뒤 악보를 다시 생성합니다.
     */
    void refresh();
    const mr::Score& score() const noexcept { return score_; }
    int systemCount() const noexcept { return (int) systems_.size(); }
    float staffSpace() const noexcept { return sp_; }
    void setStaffSpace (float space);

    /**
     * p 위치의 마디 번호를 0부터 세어 반환합니다.
     */
    std::optional<int> measureAt (juce::Point<float> p) const;

    /**
     * 마디의 가운데 위치를 반환합니다.
     *
     * 테스트에서 사용합니다.
     */
    juce::Point<float> measurePoint (int measure) const;

    /**
     * 인쇄와 PDF의 설정입니다.
     *
     * 쪽 너비로 다시 배치하고 줄이 쪽 경계에서 잘리지 않게 나눠 그립니다.
     * 화면의 배치와 선택한 트랙은 그대로 둡니다.
     */
    struct PrintSetup
    {
        /**
         * A4 쪽의 크기 (포인트)
         */
        float pageWidth = 595.28f, pageHeight = 841.89f;
        float margin = 42.0f, staffSpace = 6.0f;
        float dpi = 300.0f;

        /**
         * 첫 쪽의 머리
         *
         * 비우면 파트 이름과 조를 적습니다.
         */
        juce::String title, subtitle;
    };
    struct PrintedPage
    {
        juce::Image image;

        /**
         * 이 쪽에 실린 마디 (0부터)
         */
        std::vector<int> measures;
    };
    std::vector<PrintedPage> printTrack (int track, PrintSetup setup);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    struct MeasureLayout
    {
        size_t index = 0;
        float x = 0.0f, width = 0.0f;

        /**
         * 첫 음표의 위치
         */
        float contentX = 0.0f;
        bool showKey = false, showTime = false;

        /**
         * 마디 안의 위치(divisions)와 x
         */
        std::map<int, float> xAt;
    };
    struct SystemLayout
    {
        /**
         * 첫 보표의 맨 윗줄
         */
        float top = 0.0f;
        float headerWidth = 0.0f;
        std::vector<MeasureLayout> measures;
    };

    void timelineChanged() override;
    void projectEdited (int track) override;
    void scrollBarMoved (juce::ScrollBar* bar, double newRangeStart) override;

    void layout();

    /**
     * width 너비에 마디를 배치합니다.
     *
     * width는 왼쪽 3칸과 오른쪽 2칸의 여백을 포함합니다.
     */
    void layoutFor (float width);
    mr::Score buildScoreFor (int track) const;
    std::vector<PrintedPage> printPages (const PrintSetup& setup);

    /**
     * 보표의 맨 윗줄 위치를 반환합니다.
     */
    float staffTop (const SystemLayout& s, int staff) const;
    float systemHeight() const;

    /**
     * 아래 줄에서 반 칸 단위로 센 위치의 y를 반환합니다.
     */
    float positionY (float staffTop, int position) const;
    int positionOf (const mr::NotatedPitch& p, mr::Clef clef) const;
    float xAt (const MeasureLayout& m, int division) const;

    void paintSystem (juce::Graphics& g, const SystemLayout& s, size_t systemIndex);
    void paintHeader (juce::Graphics& g, const SystemLayout& s, float x, size_t measure, bool clefs, bool key, bool time);
    void paintStaffEvents (juce::Graphics& g, const SystemLayout& s, const MeasureLayout& m, int staff);
    void glyph (juce::Graphics& g, juce::juce_wchar code, float x, float y, float scale = 1.0f) const;

    Project& project_;
    TimelineState& timeline_;
    mr::Score score_;
    int track_ = -1;

    /**
     * 오선 칸의 높이 (픽셀)
     */
    float sp_ = 8.0f;
    std::vector<SystemLayout> systems_;
    float scroll_ = 0.0f;
    juce::ScrollBar vertical_ { true };
    juce::Font music_;
    int playheadSystem_ = -1;

    /**
     * 쪽에 그리는 중인지 여부
     *
     * 이때는 흰 종이에 재생 위치 없이 그리고 기호를 소수점 위치에 놓습니다.
     */
    bool printing_ = false;
};

} // namespace daw
