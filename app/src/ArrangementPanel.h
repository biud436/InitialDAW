/**
 * 트랙 보기입니다.
 *
 * 왼쪽에는 트랙 머리를 그립니다.
 * 트랙 머리에는 이름, 악기, 뮤트, 솔로, 레벨이 있습니다.
 * 오른쪽에는 눈금자와 트랙마다의 음표와 다이내믹스 오토메이션을 그립니다.
 */
#pragma once

#include "Project.h"
#include "TimelineDrawing.h"
#include "VideoView.h"
#include "composition/Arrange.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace daw
{

class ArrangementPanel final : public juce::Component,
                               public juce::FileDragAndDropTarget,
                               private TimelineState::Listener,
                               private juce::ScrollBar::Listener
{
public:
    static constexpr int headerWidth = 230;
    /**
     * 마디 번호와 반복 구간을 그리는 눈금자의 높이
     */
    static constexpr int timeRulerHeight = 30;

    /**
     * 눈금자 아래 마커 띠의 높이
     */
    static constexpr int markerHeight = 20;

    /**
     * 마커 띠 아래 구간 띠의 높이
     *
     * 구간은 마커에서 다음 마커까지입니다.
     */
    static constexpr int sectionHeight = 20;

    /**
     * 레인이 시작하는 높이
     */
    static constexpr int rulerHeight = timeRulerHeight + markerHeight + sectionHeight;
    static constexpr int laneHeight = 60;

    /**
     * 트랙 아래 추가 버튼 줄의 높이
     */
    static constexpr int addRowHeight = 48;
    static constexpr int scrollBarSize = 10;

    ArrangementPanel (Project& project, TimelineState& timeline);
    ~ArrangementPanel() override;

    void projectChanged();

    /**
     * 트랙 목록이 변경된 뒤 호출합니다.
     *
     * 보기 위치는 그대로 둡니다.
     */
    void tracksChanged();

    /**
     * 뮤트와 솔로를 곡에서 다시 읽습니다.
     */
    void refreshFlags();
    void setTrackFlags (size_t index, bool mute, bool solo);
    void setTrackDescription (size_t index, const juce::String& description);

    /**
     * 입력 모니터링 중인 트랙을 지정합니다.
     *
     * -1은 없음입니다.
     */
    void setInputMonitorTrack (int index);

    // 폴더는 같은 폴더 이름이 이어진 트랙 위의 머리 줄입니다. 접으면 그 트랙들을 숨깁니다. 접힌 상태는 화면 상태이고 곡에 저장하지 않습니다.
    static constexpr int folderHeight = 26;

    /**
     * 트랙의 폴더가 변경된 뒤 배치를 다시 계산합니다.
     */
    void refreshLayout();
    void setFolderCollapsed (const std::string& folder, bool collapsed);
    bool folderCollapsed (const std::string& folder) const { return collapsed_.count (folder) > 0; }

    /**
     * 폴더의 첫 머리 줄 영역을 반환합니다.
     *
     * 없으면 빈 사각형을 반환합니다.
     */
    juce::Rectangle<int> folderHeaderBounds (const std::string& folder) const;
    bool trackHidden (size_t index) const;

    /**
     * 폴더 머리를 우클릭하면 호출하는 함수
     */
    std::function<void (const std::string& folder)> onFolderMenu;

    /**
     * 트랙 순서대로 0..1 선형 레벨을 지정합니다.
     */
    void setLevels (const std::vector<float>& peaks);

    std::function<void (double beat)> onSeek;
    std::function<void (size_t index, bool mute)> onMute;
    std::function<void (size_t index, bool solo)> onSolo;

    /**
     * 이름 밖의 트랙 머리를 더블클릭하면 호출하는 함수
     */
    std::function<void (size_t index)> onOpenInstrument;

    /**
     * 트랙 머리를 우클릭하면 호출하는 함수
     */
    std::function<void (size_t index)> onTrackMenu;

    /**
     * 이름 칸에서 이름을 수정하면 호출하는 함수
     */
    std::function<void (size_t index, const juce::String& name)> onRenameTrack;

    /**
     * 트랙 머리를 드래그해 놓으면 호출하는 함수
     */
    std::function<void (size_t from, size_t to)> onMoveTrack;

    /**
     * 트랙 아래의 추가 버튼을 누르면 호출하는 함수
     */
    std::function<void()> onAddTrack;

    // 마커 띠: 더블클릭하면 그 마디에 마커를 추가하고 마커를 드래그해 이동합니다. 마커를 더블클릭하면 이름을 수정합니다.
    std::function<void (double beat)> onAddMarker;
    std::function<void (size_t marker, double beat)> onMoveMarker;
    std::function<void (size_t marker, const juce::String& name)> onRenameMarker;

    /**
     * 마커 띠를 우클릭하면 호출하는 함수
     *
     * marker가 -1이면 빈 곳을 우클릭한 것입니다.
     */
    std::function<void (int marker, double beat)> onMarkerMenu;
    void beginMarkerRename (size_t marker);
    juce::Rectangle<int> markerStrip() const;
    std::optional<size_t> markerAt (juce::Point<int> p) const;

    // 구간 띠에는 마커에서 다음 마커까지를 구간 하나로 그립니다.
    // 드래그해 놓으면 onSectionMoved로 그 위치 앞으로 이동합니다. before는 구간 번호이고 구간 수이면 맨 뒤입니다.
    // 누르면 구간의 처음으로 이동하고 더블클릭하면 모든 트랙의 그 구간을 선택합니다. 우클릭은 onSectionMenu를 호출합니다.
    juce::Rectangle<int> sectionStrip() const;
    const std::vector<mr::Section>& sections() const noexcept { return sections_; }

    /**
     * 구간 띠의 구간 안에서 가로 비율 fraction의 x를 반환합니다.
     *
     * 테스트가 마우스 동작을 재현할 때 사용합니다.
     */
    float sectionX (size_t section, float fraction) const;
    std::function<void (size_t section, size_t before)> onSectionMoved;
    std::function<void (size_t section)> onSectionMenu;


    /**
     * 레인을 드래그해 선택한 범위입니다.
     *
     * 트랙 범위와 박 범위로 구성하고 박은 격자에 맞춥니다.
     * 변경되면 onRangeChanged를 호출합니다.
     */
    struct Range
    {
        size_t firstTrack = 0, lastTrack = 0;
        double start = 0.0, end = 0.0;
        bool operator== (const Range& o) const
        {
            return firstTrack == o.firstTrack && lastTrack == o.lastTrack && start == o.start && end == o.end;
        }
        std::vector<size_t> tracks() const;
        double length() const noexcept { return end - start; }
    };
    const std::optional<Range>& range() const noexcept { return range_; }
    void setRange (std::optional<Range> range);
    std::function<void()> onRangeChanged;

    /**
     * 범위를 맞추는 격자를 박 단위로 반환합니다.
     *
     * 넓게 보면 그 위치의 마디 길이이고 아니면 1박입니다.
     */
    double rangeSnap() const;

    /**
     * 넓게 볼 때 마디에 맞추는지 반환합니다.
     *
     * 마디는 박자 맵으로 계산합니다.
     */
    bool snapsToBars() const;

    /**
     * 격자의 앞 줄을 반환합니다.
     */
    double snapFloor (double beat) const;

    /**
     * 격자의 뒤 줄을 반환합니다.
     */
    double snapCeil (double beat) const;

    /**
     * 가장 가까운 격자 줄을 반환합니다.
     */
    double snapRound (double beat) const;

    /**
     * 그 트랙 레인의 가운데 높이에서 beat 위치를 반환합니다.
     *
     * 테스트가 마우스 동작을 재현할 때 사용합니다.
     */
    juce::Point<float> lanePoint (size_t track, double beat) const;

    // ---- 오디오 클립 ----
    // 오디오 트랙(악기 audio)의 레인에는 클립을 파형과 함께 그립니다.
    // 몸통을 드래그하면 클립을 이동하고 ⌥를 누르면 사본을 생성합니다. 양 끝을 드래그하면 클립을 자릅니다.
    // 위 모서리의 핸들을 드래그하면 페이드를 조절합니다.
    // 위치는 범위 선택과 같은 격자에 맞추고 ⌘를 누르면 맞추지 않습니다. 마우스를 놓을 때 편집 하나를 기록합니다.
    // 아래 모서리의 삼각형은 워프 마커입니다. 드래그하면 그 위치의 소리를 이동하고 이웃 마커 사이가 늘거나 줄어듭니다.
    // 워프 마커를 ⌥ 누르면 삭제하고 클립을 더블클릭하면 워프 마커를 추가합니다.
    // 게인 곡선 편집을 켜면 몸통을 눌러 게인 곡선의 포인트를 추가하고 드래그합니다. 위가 +12 dB이고 아래가 -36 dB입니다.
    // 게인 곡선 편집 중에 포인트를 ⌥ 누르면 삭제하고 클립은 이동하지 않습니다.
    struct ClipRef
    {
        size_t track = 0, clip = 0;
        bool operator== (const ClipRef& o) const { return track == o.track && clip == o.clip; }
        bool operator!= (const ClipRef& o) const { return ! (*this == o); }
    };
    bool isAudioTrack (size_t track) const;
    const std::optional<ClipRef>& selectedClip() const noexcept { return selectedClip_; }
    void setSelectedClip (std::optional<ClipRef> clip);

    /**
     * 화면에서 클립이 차지하는 영역을 반환합니다.
     *
     * 테스트가 마우스 동작을 재현할 때 사용합니다.
     */
    juce::Rectangle<float> clipBounds (size_t track, size_t clip) const;

    /**
     * 워프 마커 핸들의 위치를 반환합니다.
     *
     * 테스트가 마우스 동작을 재현할 때 사용합니다.
     */
    juce::Point<float> warpMarkerPoint (size_t track, size_t clip, size_t marker) const;
    void setGainCurveEditing (bool on);
    bool gainCurveEditing() const noexcept { return gainEditing_; }

    /**
     * 클립 안에서 파일의 초와 데시벨에 해당하는 화면 위치를 반환합니다.
     *
     * 테스트가 마우스 동작을 재현할 때 사용합니다.
     */
    juce::Point<float> gainCurvePoint (size_t track, size_t clip, double sourceSeconds, double db) const;

    /**
     * 양 끝을 드래그해 자른 위치를 가까운 영점 교차로 옮길지 여부
     */
    bool zeroCrossingCuts = false;
    std::function<void (ClipRef ref, const mr::AudioClip& edited, bool copy)> onClipEdited;

    /**
     * 클립을 우클릭하면 호출하는 함수
     */
    std::function<void (ClipRef ref)> onClipMenu;

    /**
     * 클립을 선택하면 호출하는 함수
     *
     * 범위 선택과 음표 선택을 해제합니다.
     */
    std::function<void()> onClipSelected;

    /**
     * 오디오 파일을 놓으면 호출하는 함수
     */
    std::function<void (const juce::StringArray& files, std::optional<size_t> track, double beat)> onDropAudio;

    /**
     * 오디오 녹음 중인 위치입니다.
     *
     * 빨간 띠와 입력 피크로 그립니다.
     */
    struct RecordingRegion
    {
        size_t track = 0;
        double start = 0.0, end = 0.0;
        float peak = 0.0f;
    };
    void setRecordingRegion (std::optional<RecordingRegion> region);

    // ---- 영상 레인 (곡에 영상이 있을 때 마커 띠 아래): 타임코드 줄과 섬네일, 장면 전환 후보 ----
    // 몸통을 드래그하면 영상의 위치를 이동합니다. 위치는 격자에 맞추고 ⌘를 누르면 프레임에 맞춥니다.
    // 마우스를 놓을 때 onVideoMoved를 호출합니다. 장면 전환 후보를 더블클릭하면 onSceneMarker를 호출합니다.
    static constexpr int videoHeight = 58;
    static constexpr int videoTimecodeHeight = 16;
    struct VideoLane
    {
        juce::File file;

        /**
         * 영상 0초가 놓인 곡의 초
         */
        double offsetSeconds = 0.0;
        double durationSeconds = 0.0;
        mr::media::FrameRate rate;
        int width = 0, height = 0;
    };

    /**
     * 영상 레인을 지정합니다.
     *
     * 비우면 레인을 숨깁니다.
     */
    void setVideo (std::optional<VideoLane> video, bool synchronousThumbnails = false);
    const std::optional<VideoLane>& video() const noexcept { return video_; }
    void setSceneChanges (std::vector<double> videoSeconds);
    const std::vector<double>& sceneChanges() const noexcept { return scenes_; }

    /**
     * 영상 레인의 영역을 반환합니다.
     *
     * 영상이 없으면 빈 사각형을 반환합니다.
     */
    juce::Rectangle<int> videoLaneBounds() const;

    /**
     * 트랙 레인이 시작하는 높이를 반환합니다.
     */
    int lanesTop() const noexcept { return rulerHeight + (video_ ? videoHeight : 0); }

    /**
     * 영상의 초가 놓인 x를 반환합니다.
     *
     * 테스트가 마우스 동작을 재현할 때 사용합니다.
     */
    float videoX (double videoSeconds) const;
    std::function<void (double offsetSeconds)> onVideoMoved;
    std::function<void()> onVideoMenu;
    std::function<void (double videoSeconds)> onSceneMarker;

    /**
     * 트랙 이름을 수정하는 칸을 엽니다.
     *
     * 리턴은 이름을 수정하고 이스케이프는 취소합니다.
     */
    void beginRename (size_t index);

    /**
     * 이름 칸을 닫습니다.
     *
     * commit이면 수정한 이름을 알립니다.
     */
    void finishRename (bool commit);
    juce::TextEditor* renameEditor() const noexcept { return renameEditor_.get(); }
    juce::Rectangle<int> addTrackBox() const;

    /**
     * 트랙 머리에서 이름 글자가 놓이는 영역을 반환합니다.
     */
    juce::Rectangle<int> nameBox (size_t index) const;

    /**
     * 눈금자에서 반복 구간을 드래그해 놓으면 호출하는 함수
     *
     * 값이 비어 있으면 반복 구간을 삭제합니다.
     */
    std::function<void (std::optional<std::pair<double, double>>)> onLoopEdited;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify (const juce::MouseEvent& e, float scaleFactor) override;

    /**
     * 오디오 파일의 드래그만 받습니다.
     *
     * MIDI 파일과 곡 파일은 창이 받습니다.
     */
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    struct TrackRow
    {
        bool mute = false;
        bool solo = false;
        float level = 0.0f;
        juce::String description;
    };

    void timelineChanged() override;
    void scrollBarMoved (juce::ScrollBar* bar, double newRangeStart) override;
    void updateScrollBars();
    juce::Rectangle<int> lanesArea() const;

    /**
     * 머리와 레인을 합친 행의 영역을 스크롤을 반영해 반환합니다.
     */
    juce::Rectangle<int> rowBounds (size_t index) const;
    juce::Rectangle<int> muteBox (size_t index) const;
    juce::Rectangle<int> soloBox (size_t index) const;
    int contentHeight() const;
    void paintHeader (juce::Graphics& g, size_t index, juce::Rectangle<int> r);
    void paintLane (juce::Graphics& g, size_t index, juce::Rectangle<int> r);

    Project& project_;
    TimelineState& timeline_;
    int inputMonitorTrack_ = -1;
    std::vector<TrackRow> rows_;
    struct FolderRow
    {
        std::string name;

        /**
         * 폴더에 이어진 트랙의 처음과 끝
         */
        size_t first = 0, last = 0;

        /**
         * 스크롤 전 내용 안의 y
         */
        int top = 0;
    };
    std::vector<FolderRow> folderRows_;

    /**
     * 트랙마다 내용 안의 y와 높이
     *
     * 접힌 트랙의 높이는 0입니다.
     */
    std::vector<int> rowTop_, rowHeight_;

    /**
     * 마지막 줄의 아래 끝
     */
    int rowsBottom_ = 0;
    std::set<std::string> collapsed_;
    void paintFolder (juce::Graphics& g, const FolderRow& folder, juce::Rectangle<int> r);
    int scrollY_ = 0;

    /**
     * 드래그해 놓을 위치를 0부터 트랙 수까지의 번호로 반환합니다.
     */
    int dropIndexAt (int y) const;

    /**
     * 그릴 마커 목록을 반환합니다.
     *
     * 드래그 중인 마커는 드래그 위치에 놓습니다.
     */
    std::vector<MarkerView> markerViews() const;

    /**
     * 그 높이의 트랙을 반환합니다.
     *
     * 위아래 바깥이면 끝 트랙을 반환합니다.
     */
    int trackAtY (int y) const;
    void paintClips (juce::Graphics& g, size_t index, juce::Rectangle<int> lane, juce::Colour colour, bool audible);

    /**
     * 클립의 시작 박과 끝 박을 반환합니다.
     */
    std::pair<double, double> clipBeats (const mr::AudioClip& clip) const;

    /**
     * 파일 길이를 반환합니다.
     *
     * 길이를 모르면 0을 반환합니다.
     */
    double fileSeconds (const mr::AudioClip& clip) const;
    enum class ClipDrag { none, move, trimStart, trimEnd, fadeIn, fadeOut, warp, gain };
    ClipDrag clipHit (size_t track, size_t clip, juce::Point<float> p) const;
    std::optional<size_t> warpMarkerAt (size_t track, size_t clip, juce::Point<float> p) const;
    std::optional<size_t> gainPointAt (size_t track, size_t clip, juce::Point<float> p) const;

    /**
     * 게인 곡선을 그리는 영역을 반환합니다.
     */
    static juce::Rectangle<float> gainArea (juce::Rectangle<float> box);
    static float gainY (juce::Rectangle<float> box, double db);
    static double gainDbAt (juce::Rectangle<float> box, float y);
    mr::AudioClip draggedClip (const juce::MouseEvent& e) const;

    bool draggingRuler_ = false;
    bool draggingLoop_ = false;

    /**
     * 머리를 누른 트랙
     *
     * 드래그하면 트랙을 이동합니다.
     */
    std::optional<size_t> pressedHeader_;
    bool movingTrack_ = false;
    int dropIndex_ = -1;
    std::unique_ptr<juce::TextEditor> renameEditor_;
    size_t renaming_ = 0;
    bool renamingMarker_ = false;

    /**
     * 누른 마커
     *
     * 드래그하면 마커를 이동합니다.
     */
    std::optional<size_t> pressedMarker_;
    std::optional<double> markerDragBeat_;
    int selectedMarker_ = -1;

    /**
     * 레인을 누른 트랙과 박
     */
    std::optional<std::pair<size_t, double>> rangeAnchor_;
    bool selectingRange_ = false;
    std::optional<Range> range_;
    std::optional<ClipRef> selectedClip_;
    std::optional<RecordingRegion> recording_;
    std::optional<ClipRef> pressedClip_;
    ClipDrag clipDrag_ = ClipDrag::none;

    /**
     * 드래그 중인 워프 마커
     */
    size_t warpMarker_ = 0;

    /**
     * 드래그 중인 게인 곡선의 포인트
     */
    size_t gainPoint_ = 0;

    /**
     * 포인트를 드래그하기 시작할 때의 클립
     *
     * 누를 때 추가한 포인트를 포함합니다.
     */
    mr::AudioClip gainBase_;
    bool gainEditing_ = false;

    /**
     * 드래그하는 동안의 클립
     */
    std::optional<mr::AudioClip> clipPreview_;
    bool clipCopy_ = false;
    mutable std::map<juce::String, double> fileSeconds_;
    LoopRulerDrag loopDrag_;
    std::vector<mr::Section> sections_;
    std::optional<size_t> pressedSection_;

    /**
     * 드래그하는 동안 구간이 놓일 경계 번호
     */
    std::optional<size_t> sectionTarget_;
    float sectionPressX_ = 0.0f, sectionDragX_ = 0.0f;
    std::optional<size_t> sectionAt (juce::Point<int> p) const;
    void paintSections (juce::Graphics& g, const TimelineGeometry& geo);
    std::optional<VideoLane> video_;
    std::unique_ptr<VideoThumbnails> thumbnails_;
    std::vector<double> scenes_;

    /**
     * 드래그하는 동안의 영상 위치 (곡의 초)
     */
    std::optional<double> videoDragOffset_;
    float videoPressX_ = 0.0f;
    bool videoDragFree_ = false;
    void paintVideoLane (juce::Graphics& g, const TimelineGeometry& geo);
    double videoOffsetNow() const { return videoDragOffset_.value_or (video_ ? video_->offsetSeconds : 0.0); }
    std::optional<size_t> sceneAt (juce::Point<int> p) const;
    juce::ScrollBar vertical_ { true };
    juce::ScrollBar horizontal_ { false };
};

} // namespace daw
