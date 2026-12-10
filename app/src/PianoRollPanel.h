/**
 * 피아노 롤입니다.
 *
 * 선택한 트랙의 음표를 음높이 격자에 그리고 편집합니다.
 * 아래 레인은 벨로시티와 오토메이션을 표시합니다.
 * 가로축은 트랙 보기와 같습니다.
 *
 * 드래그하는 동안에는 미리 보여 주기만 합니다.
 * 마우스를 떼면 편집 하나로 곡에 기록하고 실행 취소 한 번에 되돌아갑니다.
 */
#pragma once

#include "analysis/NoteSegments.h"
#include "composition/Groove.h"
#include "AutomationTargets.h"
#include "HarmonyMenu.h"
#include "Project.h"
#include "HarmonyPicker.h"
#include "TimelineDrawing.h"
#include "composition/NoteEdits.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <utility>

namespace daw
{

struct TimelineGeometry;

class PianoRollPanel final : public juce::Component,
                             private TimelineState::Listener,
                             private Project::Listener,
                             private juce::ScrollBar::Listener
{
public:
    /**
     * 왼쪽 영역의 너비
     *
     * 트랙 보기의 머리 너비와 같아서 가로축이 맞습니다.
     */
    static constexpr int leftWidth = 230;
    static constexpr int keyboardWidth = 64;
    static constexpr int rulerHeight = 24;
    static constexpr int laneHeight = 110;
    static constexpr int scrollBarSize = 10;

    PianoRollPanel (Project& project, TimelineState& timeline);
    ~PianoRollPanel() override;

    void projectChanged();
    std::function<void (double beat)> onSeek;

    /**
     * 드럼 보기의 줄이 변경되면 호출하는 함수
     */
    std::function<void()> onRowsChanged;

    /**
     * 마우스를 누르면 호출하는 함수
     *
     * 트랙 보기의 범위 선택을 해제합니다.
     */
    std::function<void()> onPressed;
    std::function<void (const juce::String& text, bool error)> onStatus;

    /**
     * 악기 프로필의 아티큘레이션을 반환하는 함수
     */
    std::function<std::vector<std::string> (size_t track)> articulationsFor;

    /**
     * 악기 정의의 건반 이름을 반환하는 함수
     *
     * 드럼과 타악기에서 사용합니다.
     */
    std::function<std::map<int, juce::String> (size_t track)> keyNamesFor;
    const std::map<int, juce::String>& keyNames() const noexcept { return keyNames_; }

    /**
     * 누른 음표를 바로 들려주는 함수
     *
     * 건반, 음표 누르기와 이동, 새 음표에서 호출합니다.
     * 인자는 트랙, 곡의 음높이, 벨로시티, 아티큘레이션, 채널입니다.
     * 벨로시티가 0이면 소리를 끕니다.
     */
    std::function<void (size_t track, int pitch, int velocity, const std::string& articulation, int channel)> onAudition;

    /**
     * 눈금자에서 반복 구간을 드래그해 놓으면 호출하는 함수
     *
     * 값이 비어 있으면 반복 구간을 삭제합니다.
     */
    std::function<void (std::optional<std::pair<double, double>>)> onLoopEdited;

    // ---- 여러 트랙 ----

    /**
     * 다른 트랙을 피아노 롤에 함께 표시하는 방식입니다.
     *
     * shown은 다른 트랙의 음표를 그 트랙 색으로 흐리게 표시합니다.
     * edited는 함께 편집하는 트랙입니다.
     * 함께 편집하는 트랙에는 선택, 이동, 길이, 삭제, 조옮김, 음표 다듬기를 함께 적용하고 실행 취소 한 번에 되돌아갑니다.
     * 새 음표, 벨로시티, 복사와 붙여넣기는 보이는 트랙에만 적용합니다.
     * 흐린 음표를 더블클릭하면 그 트랙을 표시합니다.
     * 방식은 트랙 이름으로 기억하는 화면 상태이고 곡에 저장하지 않습니다.
     */
    enum class Companion { none, shown, edited };
    void setCompanion (size_t track, Companion mode);
    Companion companion (size_t track) const;

    /**
     * mode 방식인 트랙을 트랙 순서로 반환합니다.
     *
     * 보이는 트랙과 오디오 트랙은 제외합니다.
     */
    std::vector<size_t> companionTracks (Companion mode) const;
    const std::map<size_t, mr::NoteSelection>& otherSelection() const noexcept { return others_; }
    juce::PopupMenu companionMenu();

    /**
     * pitch가 beat 위치의 조(곡의 key, keyChanges) 스케일에 속하는지 반환합니다.
     *
     * 조가 적혀 있지 않으면 false를 반환합니다.
     * 피아노 롤은 조에 속한 줄을 밝게 그립니다.
     */
    bool inKey (double beat, int pitch) const;

    // ---- 오디오 트랙의 오디오 음표 ----

    /**
     * 오디오 트랙의 오디오 음표를 가리킵니다.
     *
     * 오디오 트랙을 표시하면 클립마다 오디오 음표를 음높이 줄에 그립니다.
     * 오디오 음표는 가운데 음높이의 막대와 음높이 곡선으로 그립니다.
     * 오디오 음표는 백그라운드 스레드에서 파일마다 한 번 측정합니다.
     * 위아래로 드래그하면 가운데 음높이가 반음에 맞고 ⌥를 누르면 센트 단위로 움직입니다.
     * 선택한 오디오 음표 위의 핸들로 펴기와 비브라토를 조절합니다.
     * 양 끝을 드래그하면 워프 마커를 이동합니다.
     */
    struct AudioNoteRef
    {
        /**
         * 클립 번호와 그 클립이 재생하는 오디오 음표 가운데 번호 (0부터)
         */
        size_t clip = 0, note = 0;
        bool operator== (const AudioNoteRef& o) const { return clip == o.clip && note == o.note; }
    };
    std::optional<AudioNoteRef> selectedAudioNote() const noexcept { return audioNote_; }
    void selectAudioNote (std::optional<AudioNoteRef> ref);

    /**
     * 보이는 오디오 트랙의 오디오 음표를 즉시 측정합니다.
     *
     * 테스트와 스냅샷에서 사용합니다.
     */
    void measureAudioNotes();

    /**
     * 측정한 오디오 음표의 수를 반환합니다.
     *
     * 아직 측정하지 않았으면 0을 반환합니다.
     */
    size_t audioNoteCount (size_t clip) const;
    const mr::NoteSegment* audioNoteSegment (AudioNoteRef ref) const;
    std::optional<mr::PitchEdit> audioNoteEdit (AudioNoteRef ref) const;

    /**
     * 오디오 음표의 피치 편집을 변경합니다.
     *
     * edit가 nullopt이면 원래 음높이로 되돌립니다.
     * 변경은 편집 하나입니다.
     */
    bool setAudioNoteEdit (AudioNoteRef ref, std::optional<mr::PitchEdit> edit, const juce::String& name);

    /**
     * 오디오 음표를 반음 단위로 이동합니다 (↑↓).
     */
    bool shiftAudioNote (AudioNoteRef ref, int semitones);

    /**
     * 가운데 음높이를 가까운 반음에 맞춥니다.
     */
    bool snapAudioNote (AudioNoteRef ref);

    /**
     * 오디오 음표의 시작이나 끝을 곡의 songBeat 위치로 이동합니다.
     *
     * 워프 마커로 이동합니다.
     */
    bool moveAudioNoteEdge (AudioNoteRef ref, bool end, double songBeat);

    /**
     * 막대 가운데 줄의 위치를 반환합니다.
     *
     * xFraction은 0이면 왼쪽 끝이고 1이면 오른쪽 끝입니다.
     */
    juce::Point<float> audioNotePoint (AudioNoteRef ref, float xFraction) const;

    /**
     * 선택한 오디오 음표 위의 펴기 핸들이나 비브라토 핸들의 위치를 반환합니다.
     */
    juce::Point<float> audioNoteHandle (AudioNoteRef ref, bool vibrato) const;

    // 아래는 메뉴와 단축키가 호출하는 편집 명령입니다. 할 일이 없으면 false를 반환합니다.
    bool hasSelection() const noexcept;

    /**
     * 선택한 음표의 첫 시작부터 마지막 끝까지의 박 범위를 반환합니다.
     */
    std::optional<std::pair<double, double>> selectionRange() const;

    /**
     * 건반에 컴퓨터 키보드의 글자를 적습니다.
     *
     * labels가 비어 있으면 글자를 삭제합니다.
     */
    void setTypingKeys (std::map<int, juce::String> labels);

    /**
     * 컴퓨터 키보드와 MIDI 입력으로 누르고 있는 음을 건반에 칠합니다.
     */
    void setTypedNotes (std::vector<int> pitches);

    /**
     * 녹음 중이라 아직 곡에 없는 음표를 지정합니다.
     */
    void setRecordingNotes (std::vector<mr::Note> notes);

    /**
     * 선택한 음표를 변경합니다.
     *
     * 녹음한 음표를 선택할 때 사용합니다.
     */
    void setSelection (mr::NoteSelection selection);

    /**
     * 선택한 음표의 수를 반환합니다.
     *
     * 함께 편집하는 트랙에서 선택한 음표도 포함합니다.
     */
    size_t selectionSize() const noexcept;
    bool canPaste() const;
    bool selectAll();
    void deselect();
    bool deleteSelection();
    bool copySelection();
    bool cutSelection();
    bool paste (double atBeat);
    bool duplicateSelection();
    bool transposeSelection (int semitones);
    bool nudgeSelection (int gridSteps);
    bool quantize();

    /**
     * 음표 다듬기의 퀀타이즈를 적용합니다.
     *
     * 아래의 음표 다듬기는 선택한 음표에 적용하고 선택한 음표가 없으면 트랙의 모든 음표에 적용합니다.
     * 각 다듬기는 편집 하나입니다.
     */
    bool quantizeWith (const mr::QuantizeOptions& options, const juce::String& name);

    /**
     * 벨로시티를 평균 중심으로 넓히거나 좁힙니다.
     */
    bool scaleVelocities (double factor);

    /**
     * 크레셴도나 디미누엔도를 적용합니다.
     *
     * 크레셴도는 가장 여린 값에서 가장 센 값으로 벨로시티를 키웁니다.
     */
    bool rampVelocities (bool up);

    /**
     * 벨로시티를 ±velocity, 시작을 ±milliseconds만큼 흔듭니다.
     *
     * 밀리초는 곡의 템포로 박으로 변환합니다.
     */
    bool humanize (int velocity, double milliseconds);

    /**
     * 음표를 다음 음표의 시작까지 늘입니다.
     */
    bool legato();
    bool setLengths (double beats);
    bool snapToScale (int root, const std::string& scaleId);
    bool retrograde();
    bool invert();

    /**
     * 화음을 현재 격자마다 한 음씩 펼칩니다.
     */
    bool arpeggiate (mr::ArpeggioOrder order);

    /**
     * 화음의 음을 milliseconds씩 늦춥니다.
     *
     * 밀리초는 곡의 템포로 박으로 변환합니다.
     */
    bool strum (bool upward, double milliseconds);

    /**
     * 그루브를 적용합니다.
     *
     * 선택한 음표의 시작을 그루브 위치 쪽으로 timing만큼 이동합니다.
     * 벨로시티는 그 칸의 강세 쪽으로 velocity만큼 이동합니다.
     * 선택한 음표가 없으면 모든 음표에 적용합니다.
     */
    bool applyGroove (const mr::Groove& groove, double timing, double velocity);

    /**
     * 선택한 음표에서 현재 격자로 한 마디 그루브를 추출해 grooveFolder에 저장합니다.
     *
     * 선택한 음표가 없으면 모든 음표를 사용합니다.
     */
    bool saveGrooveFromNotes (const juce::String& name, juce::String& error);

    /**
     * 내 그루브 폴더
     *
     * 비어 있으면 기본 그루브만 사용합니다.
     */
    juce::File grooveFolder;

    /**
     * 위의 다듬기 도구 메뉴를 반환합니다.
     *
     * 편집 메뉴와 음표 우클릭 메뉴에서 사용합니다.
     */
    juce::PopupMenu toolsMenu();

    /**
     * 선택한 음표의 아티큘레이션을 지정합니다.
     *
     * 빈 문자열이면 트랙 기본값을 사용합니다.
     */
    bool setArticulation (const std::string& articulation);
    double grid() const noexcept { return grid_; }

    /**
     * 드럼 보기인지 반환합니다.
     *
     * 드럼 보기는 이름 있는 건반과 사용한 건반만 위에서 아래로 높은 음부터 줄로 표시합니다.
     * 음표는 친 위치의 마름모로 그리고 빈 칸을 누르면 그 칸에 음표를 추가합니다.
     */
    bool drumView() const noexcept { return ! rows_.empty(); }
    bool canUseDrumView() const noexcept { return ! keyNames_.empty(); }
    void setDrumView (bool on);
    const std::vector<int>& drumRows() const noexcept { return rows_; }

    /**
     * 격자 상자의 항목 가운데 beats와 같은 값을 선택합니다.
     */
    void setGrid (double beats);

    /**
     * 화음을 삽입합니다.
     *
     * 빈 곳 우클릭 메뉴와 편집 메뉴가 화음 삽입과 스케일 삽입을 호출합니다.
     * 삽입한 음표를 선택하고 들려줍니다.
     * 할 일이 없거나 삽입하지 못하면 false를 반환합니다.
     */
    bool insertChord (int rootPitch, const std::string& chordId, double atBeat);
    bool insertScale (int rootPitch, const std::string& scaleId, double atBeat);

    /**
     * 화음과 스케일 선택 패널을 생성합니다.
     *
     * 삽입 패널은 atBeat 위치에 삽입합니다.
     * rootPitch가 없으면 곡의 조의 으뜸음을 4옥타브에서 사용합니다.
     * 스케일에 맞추기 패널은 선택한 음표나 모든 음표에 적용합니다.
     */
    std::unique_ptr<HarmonyPicker> makeHarmonyPicker (HarmonyPicker::Mode mode, std::optional<int> rootPitch, double atBeat);

    /**
     * 선택 패널을 화면의 anchor 아래에 이동할 수 있는 창으로 엽니다.
     *
     * anchor가 피아노 롤 밖이면 피아노 롤 가운데에 엽니다.
     */
    void showHarmonyPicker (HarmonyPicker::Mode mode, std::optional<int> rootPitch, double atBeat, juce::Point<int> anchor);
    std::shared_ptr<HarmonyOptions> harmonyOptions() const { return harmony_; }

    /**
     * 아래 레인에 표시하는 오토메이션의 키를 반환합니다.
     *
     * 비어 있으면 벨로시티를 표시합니다.
     * 키는 cc1, mixer/gainDb, mixer/pan, sends/<버스>, effects/<번호>:<종류>/<파라미터> 같은 형식입니다.
     */
    const std::string& laneShown() const noexcept { return laneKey_; }

    /**
     * key의 오토메이션이 있으면 아래 레인에 표시합니다.
     *
     * key가 비어 있으면 벨로시티를 표시합니다.
     */
    void showLane (const std::string& key);

    /**
     * 오토메이션을 추가합니다.
     *
     * 대상의 현재 값으로 포인트 하나를 추가합니다.
     * 오디오 트랙의 볼륨처럼 처음 그리는 오토메이션에 사용합니다.
     * 추가했으면 true를 반환합니다.
     */
    bool addLane (const std::string& key);

    // 아래 함수는 화면 위치를 반환하고 편집 테스트가 마우스 동작을 재현할 때 사용합니다.

    /**
     * beat 위치에서 pitch 음높이 줄의 가운데를 반환합니다.
     */
    juce::Point<float> notePoint (double beat, int pitch) const;

    /**
     * 아래 레인 값 영역의 위치를 반환합니다.
     *
     * fraction은 0이면 아래쪽이고 1이면 위쪽입니다.
     */
    juce::Point<float> lanePoint (double beat, float fraction) const;

    /**
     * 건반의 위치를 반환합니다.
     *
     * fraction은 건반의 가로 비율이고 0이면 왼쪽, 1이면 오른쪽입니다.
     */
    juce::Point<float> keyPoint (int pitch, float fraction) const;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify (const juce::MouseEvent& e, float scaleFactor) override;

private:
    enum class Drag { none, ruler, loop, keys, move, resize, band, velocity, point, audioPitch, audioStart, audioEnd, audioFlatten, audioVibrato };

    void timelineChanged() override;
    void projectEdited (int track) override;
    void scrollBarMoved (juce::ScrollBar* bar, double newRangeStart) override;


    /**
     * 보이는 트랙을 반환합니다.
     *
     * 없으면 -1을 반환합니다.
     */
    int track() const;

    /**
     * 보이는 트랙이 오디오 트랙인지 반환합니다.
     *
     * 오디오 트랙이면 음표를 편집하지 않습니다.
     */
    bool audioTrack() const;
    void centreOnTrack();
    void updateScrollBars();
    void refreshLaneBox();
    void pruneSelection();
    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> keyboardArea() const;

    /**
     * 건반을 누른 가로 위치의 벨로시티를 반환합니다.
     *
     * 건반의 오른쪽을 누를수록 벨로시티가 커집니다.
     */
    int keyVelocity (float x) const;

    /**
     * 들리는 음을 변경합니다.
     */
    void audition (int pitch, int velocity, const std::string& articulation = {}, int channel = 1, int onTrack = -1);
    void auditionBriefly (int pitch, int velocity, const std::string& articulation = {}, int channel = 1);
    void stopAudition();
    juce::Rectangle<int> laneArea() const;
    juce::Rectangle<float> laneValueArea() const;
    float pitchY (int pitch) const;
    int pitchAt (float y) const;

    /**
     * 음높이를 세로 위치로 변환합니다.
     *
     * 피아노 보기의 세로 위치는 음높이입니다.
     * 드럼 보기의 세로 위치는 127에서 줄 번호를 뺀 값이고 맨 위 줄이 127입니다.
     */
    int virtualOf (int pitch) const;
    int pitchOfVirtual (int v) const;
    int lowestVirtual() const noexcept { return rows_.empty() ? 0 : 128 - (int) rows_.size(); }

    /**
     * pitch를 세로로 delta 칸 이동한 음높이를 반환합니다.
     *
     * 드럼 보기에서는 줄 단위로 이동합니다.
     */
    int movedPitch (int pitch, int delta) const;
    void rebuildRows();
    void scrollToUsedRows();
    double snapRound (double beat) const;
    double snapFloor (double beat) const;
    bool isSelected (size_t index) const;
    juce::Rectangle<float> noteRect (const mr::Note& n, const TimelineGeometry& geo) const;
    int noteAt (juce::Point<float> p, bool& onRightEdge) const;
    int velocityBarAt (juce::Point<float> p) const;
    int pointAt (juce::Point<float> p) const;
    double laneValueAt (float y) const;
    float laneY (double value) const;

    /**
     * 보이는 오토메이션을 반환합니다.
     *
     * 없으면 nullopt를 반환합니다.
     */
    std::optional<mr::AutomationLane> currentLane() const;
    std::optional<LaneTarget> currentTarget() const;

    bool commitNotes (const mr::NoteEditResult& result, const juce::String& name);
    using TrackEdits = std::vector<std::pair<size_t, mr::NoteEditResult>>;

    /**
     * 여러 트랙의 편집 결과를 편집 하나로 기록합니다.
     *
     * 보이는 트랙 하나뿐이면 commitNotes를 사용합니다.
     * 선택한 음표는 결과의 선택으로 교체합니다.
     */
    bool commitTracks (TrackEdits results, const juce::String& name);

    /**
     * 선택한 음표가 있는 트랙마다 edit를 호출합니다.
     *
     * 대상은 보이는 트랙과 함께 편집하는 트랙입니다.
     * 선택한 음표가 없으면 false를 반환합니다.
     */
    bool editSelection (const std::function<mr::NoteEditResult (const std::vector<mr::EditNote>&, const mr::NoteSelection&)>& edit,
                        const juce::String& name);

    /**
     * 함께 편집하는 트랙인지 반환합니다.
     */
    bool editable (size_t track) const;
    struct Hit
    {
        size_t track = 0, note = 0;

        /**
         * 오른쪽 끝 여부
         *
         * true이면 길이를 조절합니다.
         */
        bool edge = false;
    };

    /**
     * p 위치의 음표를 반환합니다.
     *
     * 보이는 트랙, 함께 편집하는 트랙 순서로 찾습니다.
     * shown이 true이면 흐리게 표시하는 트랙도 찾습니다.
     */
    std::optional<Hit> hitNote (juce::Point<float> p, bool shown) const;

    /**
     * 다듬기 도구 하나를 선택한 음표에 적용합니다.
     *
     * 선택한 음표가 없으면 모든 음표에 적용합니다.
     * 변경된 것이 없으면 상태 줄에 알리고 false를 반환합니다.
     */
    bool applyTool (const std::function<mr::NoteEditResult (const std::vector<mr::EditNote>&, const mr::NoteSelection&)>& tool,
                    const juce::String& name);
    bool commitLane (const std::string& key, const mr::AutomationLane& lane, const juce::String& name);
    void showCurveShapeMenu (int point);
    void showAddCurveMenu();
    void showArticulationMenu();
    void showInsertMenu (int pitch, double beat);
    void auditionChord (const std::vector<int>& pitches, int velocity);
    void status (const juce::String& text, bool error = false) { if (onStatus) onStatus (text, error); }

    /**
     * 그루브 이름 대화상자
     */
    std::unique_ptr<juce::AlertWindow> grooveDialog_;

    /**
     * 그린 음표입니다.
     *
     * 가사를 그 위에 적습니다.
     */
    struct ShownNote
    {
        juce::Rectangle<float> rect;
        std::string lyric;

        /**
         * 아티큘레이션을 포함한 음높이 이름
         */
        juce::String label;
        float alpha = 1.0f;
    };
    void paintNotes (juce::Graphics& g, const TimelineGeometry& geo);
    void paintLyrics (juce::Graphics& g, const std::vector<ShownNote>& shown, const juce::Font& pitchFont);
    void paintKeyboard (juce::Graphics& g, juce::Rectangle<int> area);
    void paintInfo (juce::Graphics& g, juce::Rectangle<int> area);
    void paintLane (juce::Graphics& g);
    void paintVelocities (juce::Graphics& g, juce::Rectangle<int> lane, const TimelineGeometry& geo);
    void paintCurve (juce::Graphics& g, juce::Rectangle<int> lane, const TimelineGeometry& geo);

    Project& project_;
    TimelineState& timeline_;
    int shownTrack_ = -1;
    float keyHeight_ = 12.0f;

    /**
     * 격자 맨 위 줄의 음높이
     *
     * 부드럽게 스크롤하려고 실수로 저장합니다.
     */
    double topPitch_ = 84.0;

    /**
     * 아래 레인에 표시하는 오토메이션의 키
     *
     * 비어 있으면 벨로시티를 표시합니다.
     */
    std::string laneKey_;

    /**
     * 레인 상자의 오토메이션 항목 (번호 - laneItemBase)
     */
    std::vector<std::string> laneItems_;

    mr::NoteSelection selection_;

    /**
     * 사각형 선택을 시작할 때의 선택
     *
     * ⇧를 눌러 선택을 추가할 때 사용합니다.
     */
    mr::NoteSelection bandBase_;

    /**
     * 함께 편집하는 트랙마다 선택한 음표
     */
    std::map<size_t, mr::NoteSelection> others_;

    /**
     * 사각형 선택을 시작할 때 함께 편집하는 트랙의 선택
     */
    std::map<size_t, mr::NoteSelection> othersBase_;

    /**
     * 트랙 이름마다의 보기 방식
     */
    std::map<std::string, Companion> companions_;

    /**
     * 드래그를 시작한 음표의 트랙
     */
    int anchorTrack_ = -1;
    juce::TextButton companionButton_;
    Drag drag_ = Drag::none;

    /**
     * 드래그를 시작한 음표
     */
    int anchor_ = -1;

    /**
     * 미리보기에서 이동하는 박 수나 늘이는 길이
     */
    double dragBeats_ = 0.0;
    int dragPitch_ = 0;
    bool dragCopy_ = false;
    bool dragMoved_ = false;

    /**
     * ⇧ 클릭한 선택 음표의 선택 해제 대기 여부
     *
     * 드래그하지 않고 마우스를 떼면 그 음표를 선택에서 뺍니다.
     */
    bool pendingToggle_ = false;
    juce::Rectangle<float> band_;

    /**
     * 미리보기에서 드래그하는 막대의 벨로시티
     */
    int velocityValue_ = 0;
    int pointIndex_ = -1;

    /**
     * 미리보기에서 드래그하는 포인트를 반영한 오토메이션
     */
    mr::AutomationLane laneEdit_;
    bool committing_ = false;

    /**
     * 들려주고 있는 음 (곡의 음높이)
     */
    int auditionPitch_ = -1;
    int auditionTrack_ = -1;

    /**
     * 짧게 들려준 음을 끌 때 사용하는 번호
     *
     * 그 사이에 새로 누른 음은 끄지 않습니다.
     */
    int auditionToken_ = 0;

    /**
     * 보이는 트랙 악기의 건반 이름
     */
    std::map<int, juce::String> keyNames_;

    /**
     * 드럼 보기의 줄
     *
     * 비어 있으면 피아노 보기입니다.
     */
    std::vector<int> rows_;

    /**
     * 트랙 이름마다 사람이 선택한 보기
     *
     * 선택이 없으면 건반 이름이 있는 트랙을 드럼 보기로 표시합니다.
     */
    std::map<std::string, bool> drumChoice_;

    /**
     * 드럼 보기에서 클릭으로 막 추가한 음표
     *
     * 이어지는 더블클릭이 이 음표를 삭제하지 않게 합니다.
     */
    int clickAdded_ = -1;
    juce::TextButton drumButton_;
    void refreshKeyNames();
    std::map<int, juce::String> typingLabels_;
    std::vector<int> typedNotes_;
    std::vector<mr::Note> recordingNotes_;
    LoopRulerDrag loopDrag_;

    uint64_t humanizeCount_ = 0;
    double grid_ = 0.25;

    /**
     * 새 음표의 길이
     *
     * 마지막으로 누른 음표의 길이를 사용합니다.
     */
    double lastLength_ = 0.25;
    int lastVelocity_ = 100;
    std::shared_ptr<HarmonyOptions> harmony_ = std::make_shared<HarmonyOptions>();

    juce::ComboBox gridBox_;
    juce::ComboBox laneBox_;
    juce::ScrollBar vertical_ { true };
    juce::ScrollBar horizontal_ { false };

    /**
     * 오디오 트랙의 오디오 음표입니다.
     *
     * 오디오 음표의 편집은 PianoRollAudio.cpp에 있습니다.
     */
    struct AudioNote
    {
        AudioNoteRef ref;
        std::shared_ptr<const std::vector<mr::NoteSegment>> owner;
        const mr::NoteSegment* segment = nullptr;
        std::optional<mr::PitchEdit> edit;

        /**
         * 곡의 박 범위
         *
         * 클립이 재생하는 범위로 자릅니다.
         */
        double startBeat = 0.0, endBeat = 0.0;

        /**
         * 들리는 가운데 음높이
         *
         * 클립의 음높이와 피치 편집을 포함합니다.
         */
        double heard = 0.0;
    };
    juce::File songFolder() const;

    /**
     * 클립 소리 파일의 오디오 음표를 반환합니다.
     *
     * 아직 없으면 백그라운드 스레드에 측정을 맡깁니다.
     */
    std::shared_ptr<const std::vector<mr::NoteSegment>> notesOfClip (const mr::AudioClip& clip) const;
    std::vector<AudioNote> audioNotes() const;
    std::optional<AudioNote> findAudioNote (AudioNoteRef ref) const;

    /**
     * 소수 음높이의 줄 가운데를 반환합니다.
     */
    float centreY (double midi) const;
    juce::Rectangle<float> audioNoteRect (const AudioNote& n, const TimelineGeometry& geo) const;

    /**
     * p 위치의 오디오 음표를 반환합니다.
     *
     * edge는 시작이면 -1, 끝이면 1, 몸통이면 0입니다.
     */
    std::optional<AudioNoteRef> audioNoteAt (juce::Point<float> p, int& edge) const;

    /**
     * p 위치의 핸들을 반환합니다.
     *
     * 펴기는 0, 비브라토는 1, 핸들이 없으면 -1입니다.
     */
    int audioHandleAt (juce::Point<float> p) const;
    mr::PitchEdit editOrDefault (const AudioNote& n) const;
    bool commitClip (size_t clip, const mr::AudioClip& edited, const juce::String& name);
    void paintAudioNotes (juce::Graphics& g, const TimelineGeometry& geo);
    void paintAudioInfo (juce::Graphics& g, juce::Rectangle<int>& r);
    void showAudioNoteMenu (AudioNoteRef ref);
    void audioMouseDown (const juce::MouseEvent& e);
    void audioMouseDrag (const juce::MouseEvent& e);
    void audioMouseUp (Drag drag);
    void centreOnAudioNotes();

    std::optional<AudioNoteRef> audioNote_;

    /**
     * 드래그하는 동안의 피치 편집
     */
    mr::PitchEdit audioPreview_;

    /**
     * 드래그하는 동안의 경계 (곡의 박)
     */
    double edgePreview_ = 0.0;

    /**
     * 측정한 오디오 음표의 음높이로 화면을 맞췄는지 여부
     */
    bool audioCentred_ = false;

    /**
     * 백그라운드 스레드에서 측정하는 파일
     */
    mutable std::set<juce::String> measuring_;

    /**
     * 측정 스레드 풀
     *
     * 소멸할 때 가장 먼저 삭제하고 작업이 끝나기를 기다립니다.
     */
    std::unique_ptr<juce::ThreadPool> measurePool_ = std::make_unique<juce::ThreadPool> (1);
};

} // namespace daw
