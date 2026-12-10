/**
 * 메인 화면입니다.
 *
 * 트랜스포트, 트랙 보기, 아래 패널, 상태 줄을 배치합니다.
 * 아래 패널은 피아노 롤이나 믹서입니다.
 * 메뉴와 단축키, 실시간 재생기 생성, 파일 감시, 편집 명령과 저장을 담당합니다.
 */
#pragma once

#include "ArrangementPanel.h"
#include "AudioEngine.h"
#include "Bouncer.h"
#include "ExportDialog.h"
#include "InstrumentWindow.h"
#include "MidiInputs.h"
#include "NewSongDialog.h"
#include "MixerPanel.h"
#include "PianoRollPanel.h"
#include "Project.h"
#include "ScorePanel.h"
#include "ToolStrip.h"
#include "TransportBar.h"
#include "TypingKeyboard.h"
#include "VideoView.h"
#if JUCE_MAC
 #include "NativeKeys.h"
#endif
#include "composition/Arrange.h"
#include "instruments/Registry.h"
#include "midi/MidiRecorder.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <atomic>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <optional>

namespace daw
{

class MainComponent final : public juce::Component,
                            public juce::FileDragAndDropTarget,
                            public juce::ApplicationCommandTarget,
                            public juce::MenuBarModel,
                            private Project::Listener,
                            private juce::Timer
{
public:
    /**
     * 메인 화면을 생성합니다.
     *
     * withAudio가 false이면 스냅샷처럼 화면만 그리고 오디오 장치를 열지 않고 실시간 재생기를 생성하지 않습니다.
     * persist가 false이면 최근 파일, 장치, 믹서 보기 같은 앱 설정을 저장하지 않습니다. 자체 테스트가 이 값을 사용합니다.
     */
    explicit MainComponent (bool withAudio, bool persist = true);
    ~MainComponent() override;

    bool openProject (const juce::File& file);

    /**
     * 파일을 엽니다.
     *
     * 저장하지 않은 편집이 있으면 먼저 저장 여부를 묻습니다.
     */
    void requestOpen (const juce::File& file);
    void showOpenDialog();
    void reloadProject();

    bool hasUnsavedEdits() const noexcept { return project_.hasUnsavedEdits(); }

    /**
     * 저장하지 않은 편집이 있으면 저장 여부를 묻습니다.
     *
     * 저장했거나 버리기로 했으면 proceed를 호출합니다.
     * 취소하면 호출하지 않습니다.
     */
    void askToSave (std::function<void()> proceed);
    bool saveProject();
    void saveProjectAs (std::function<void (bool saved)> done = {});

    // 아래 함수는 스냅샷에서 트랙을 선택하고 재생 위치를 놓고 곡 전체가 보이게 맞출 때 사용합니다.
    void selectTrack (int index) { timeline_.setSelectedTrack (index); }
    int selectedTrack() const noexcept { return timeline_.selectedTrack(); }
    double playheadBeat() const noexcept { return timeline_.playheadBeat(); }

    /**
     * key의 오토메이션을 피아노 롤의 아래 레인에 표시합니다.
     *
     * key는 cc1, mixer/gainDb 같은 오토메이션의 키입니다.
     */
    void showLane (const std::string& key) { pianoRoll_.showLane (key); }
    void setPlayheadSeconds (double seconds);
    void zoomToFit();

    /**
     * firstBar부터 lastBar까지 화면에 꽉 차게 표시합니다.
     *
     * 마디 번호는 1부터 세고 끝 마디를 포함합니다.
     */
    void showBars (double firstBar, double lastBar);
    const Project& project() const noexcept { return project_; }
    Project& project() noexcept { return project_; }
    PianoRollPanel& pianoRoll() noexcept { return pianoRoll_; }
    TypingKeyboard& typingKeyboard() noexcept { return typing_; }
    MixerPanel& mixer() noexcept { return mixer_; }
    void showMixer (bool show);
    bool mixerShown() const noexcept { return mixerShown_; }

    /**
     * 아래 패널에 선택한 트랙의 악보를 표시합니다.
     *
     * 믹서를 닫습니다.
     */
    void showScore (bool show);

    /**
     * 트랙 보기가 차지하는 높이의 비율을 지정합니다.
     *
     * 범위는 0.15~0.85이고 분할 막대를 드래그한 것과 같습니다.
     */
    void setTrackViewShare (double share);
    bool scoreShown() const noexcept { return scoreShown_; }
    ScorePanel& scorePanel() noexcept { return score_; }

    /**
     * 파일 > MusicXML 내보내기를 실행합니다.
     *
     * 선택한 트랙의 악보를 내보내고 선택이 없으면 오디오 트랙을 뺀 모든 트랙을 내보냅니다.
     * 실패하면 error에 이유를 적습니다.
     */
    bool exportMusicXml (const juce::File& file, bool selectedOnly, juce::String& error);

    /**
     * 파일 > 악보 PDF 내보내기를 실행합니다.
     *
     * 선택한 트랙이나 음표가 있는 모든 트랙을 내보내고 트랙마다 새 쪽에서 시작합니다.
     * 실패하면 error에 이유를 적습니다.
     * pages에는 쪽 수를 적고 measures에는 쪽마다 실린 마디를 적습니다.
     */
    bool exportScorePdf (const juce::File& file, bool allTracks, juce::String& error, int* pages = nullptr, std::vector<std::vector<int>>* measures = nullptr);

    /**
     * 스냅샷용 미터 값을 준비합니다.
     *
     * 오디오 장치 없이 실시간 재생기를 생성해 seconds부터 잠깐 실행합니다.
     * 그 미터 값을 믹서에 지정합니다.
     */
    void primeMeters (double seconds);

    /**
     * 악기 창을 엽니다.
     *
     * 트랙의 악기가 플러그인이면 그 화면을 띄우고 이미 열려 있으면 앞으로 가져옵니다.
     * 플러그인이 아니면 상태 줄에 알리고 false를 반환합니다.
     */
    bool openInstrumentWindow (size_t track);
    void showInstrumentMenu (size_t track);

    /**
     * 트랙의 악기를 변경합니다.
     *
     * 변경은 편집 하나입니다.
     * definition이 있으면 곡 안의 악기 정의로 함께 추가합니다.
     * 플러그인이면 준비된 뒤 창을 엽니다.
     */
    bool changeInstrument (size_t track, const std::string& name, const juce::var& definition = {});

    /**
     * 앱을 따로 실행해 VST3와 AU를 찾고 플러그인 캐시에 기록합니다.
     */
    void scanPlugins();

    /**
     * 효과 슬롯의 플러그인 창을 엽니다.
     *
     * 실시간 재생기의 그 플러그인을 표시합니다.
     * 재생이 준비되지 않았으면 false를 반환합니다.
     */
    bool openEffectWindow (ChannelRef channel, size_t effect);

    /**
     * 실시간 재생기에서 효과 슬롯이 속한 채널의 이름을 반환합니다.
     *
     * 이름은 track:<번호>, bus:<번호>, master입니다.
     */
    static std::string effectOwner (ChannelRef channel);

    // ---- 트랙 목록 ----
    // 트랙 목록은 편집 하나씩 변경하고 녹음 중에는 편집하지 않습니다.

    /**
     * 악기의 트랙을 at 위치에 추가하고 선택합니다.
     *
     * at이 없으면 맨 뒤에 추가합니다.
     * 이름은 악기 이름에서 가져오고 겹치면 번호를 붙입니다.
     */
    bool addTrack (const std::string& instrument, const juce::var& definition = {}, std::optional<size_t> at = std::nullopt);
    bool duplicateTrack (size_t track);

    /**
     * 트랙을 바운스합니다.
     *
     * 백그라운드 스레드에서 렌더링하고 끝나면 finishBounce를 호출합니다.
     * 이미 바운스하는 중이면 false를 반환합니다.
     */
    bool bounceTrack (size_t track);

    /**
     * 입력 모니터링을 켜거나 끕니다.
     *
     * 오디오 트랙이 입력 소리를 그 트랙의 효과, 페이더, 센드로 출력합니다.
     * 한 번에 한 트랙만 모니터링합니다.
     * 입력이 꺼져 있으면 켭니다.
     */
    bool setInputMonitoring (size_t track, bool on);

    /**
     * 오토메이션 기록을 켜거나 끕니다.
     *
     * 켜면 재생 중에 믹서의 페이더와 밸런스를 움직인 값이 오토메이션으로 기록됩니다.
     */
    void setAutomationWrite (bool on);

    /**
     * MIDI 배우기 모드를 켜거나 끕니다.
     *
     * 믹서를 표시하고 덮개를 씌웁니다.
     */
    void setMidiLearn (bool on);
    MidiLearn& midiLearn() noexcept { return *learn_; }
    bool automationWrite() const noexcept { return automationWrite_; }

    /**
     * 트랙의 출력을 서브그룹 버스로 지정합니다.
     *
     * bus가 비어 있으면 마스터로 출력합니다.
     * 여러 트랙을 편집 하나로 변경합니다.
     */
    bool setTrackOutput (const std::vector<size_t>& tracks, const std::string& bus);

    /**
     * 트랙의 폴더를 지정합니다.
     *
     * folder가 비어 있으면 폴더에서 뺍니다.
     * 여러 트랙을 편집 하나로 변경합니다.
     */
    bool setTrackFolder (const std::vector<size_t>& tracks, const std::string& folder);

    /**
     * 폴더의 트랙을 같은 이름의 버스로 보냅니다.
     *
     * 버스가 없으면 생성합니다.
     */
    bool routeFolderToBus (const std::string& folder);
    bool renameFolder (const std::string& folder, const std::string& name);
    std::vector<size_t> folderTracks (const std::string& folder) const;

    /**
     * 입력을 모니터링하는 트랙을 반환합니다.
     *
     * 없으면 -1을 반환합니다.
     */
    int inputMonitorTrack() const;
    bool bouncing() const { return bounceJob_ != nullptr; }

    /**
     * 바운스 결과를 곡에 기록합니다.
     *
     * 원래 트랙 뒤에 오디오 트랙을 추가하고 원래 트랙은 뮤트합니다.
     * 변경은 편집 하나입니다.
     */
    bool finishBounce (const std::string& trackName, const BounceOutcome& outcome);

    /**
     * 트랙을 삭제합니다.
     *
     * 마지막 트랙 하나는 삭제하지 않습니다.
     */
    bool deleteTrack (size_t track);

    /**
     * 트랙 이름을 변경합니다.
     *
     * 사이드체인 키도 새 이름을 따라갑니다.
     */
    bool renameTrack (size_t track, const juce::String& name);
    bool moveTrack (size_t from, size_t to);

    /**
     * 트랙 색을 "#rrggbb"로 지정합니다.
     *
     * hex가 비어 있으면 기본 색을 사용합니다.
     */
    bool setTrackColour (size_t track, const juce::String& hex);

    /**
     * 트랙 머리의 우클릭 메뉴를 엽니다.
     */
    void showTrackMenu (size_t track);

    /**
     * 악기를 선택해 선택한 트랙 아래에 새 트랙을 추가하는 메뉴를 엽니다.
     */
    void showNewTrackMenu();
    static juce::String trackNameForInstrument (const std::string& instrument);

    // ---- 마커 (편집 하나씩) ----

    /**
     * beat 위치에 마커를 추가합니다.
     *
     * 이름이 비어 있으면 "마커 N"을 사용합니다.
     * rename이 true이면 이름 칸을 엽니다.
     */
    bool addMarker (double beat, const juce::String& name, bool rename);
    bool moveMarker (size_t marker, double beat);
    bool renameMarker (size_t marker, const juce::String& name);
    bool deleteMarker (size_t marker);

    /**
     * 재생 위치를 앞(-1)이나 뒤(+1) 마커로 이동합니다.
     */
    bool goToMarker (int direction);
    void showMarkerMenu (int marker, double beat);
    // ---- 구간 (마커에서 다음 마커까지, 편집 하나씩) ----

    /**
     * 구간을 before 번째 구간 앞으로 이동합니다.
     *
     * before가 구간 수와 같으면 맨 뒤로 이동합니다.
     */
    bool moveSection (size_t section, size_t before);

    /**
     * 구간을 복제해 바로 뒤에 삽입합니다.
     */
    bool duplicateSection (size_t section);
    bool deleteSection (size_t section);
    void showSectionMenu (size_t section);

    // ---- 트랙 보기의 범위 (선택한 트랙들의 박 범위) ----
    bool copyRange (bool cut);

    /**
     * 복사한 범위를 붙여넣습니다.
     *
     * 선택한 범위의 처음에 붙여넣고 선택이 없으면 재생 위치에 붙여넣습니다.
     * 그 위치의 내용은 삭제합니다.
     */
    bool pasteRange();

    /**
     * 범위를 바로 뒤에 복제하고 붙여넣은 범위를 선택합니다.
     */
    bool duplicateRange();
    bool clearRange();

    /**
     * 곡 전체에 빈 시간을 삽입합니다.
     */
    bool insertTime (double at, double length);

    /**
     * 곡 전체에서 from부터 to까지의 시간을 삭제합니다.
     */
    bool deleteTime (double from, double to);

    /**
     * 박 위치를 "5마디"나 "5.3" 같은 문자열로 반환합니다.
     */
    static juce::String describeBeats (double beat, const mr::MeterMap& meters);

    /**
     * beat 위치의 마디부터 박자를 변경합니다.
     *
     * 곡의 처음이면 처음 박자를 변경합니다.
     * meter가 nullopt이면 그 마디의 박자 변경을 삭제합니다.
     */
    bool setMeterAt (double beat, std::optional<std::pair<int, int>> meter);

    /**
     * 편집 메뉴의 실행 취소 기록 메뉴를 반환합니다.
     *
     * 처음 상태, 지난 편집(오래된 것부터), 현재 위치(표시), 다시 실행할 편집을 차례로 표시합니다.
     * 항목을 선택하면 그 위치로 이동합니다.
     */
    juce::PopupMenu historyMenu();

    /**
     * 스텝 입력을 켜거나 끕니다.
     *
     * 정지한 동안 컴퓨터 키보드와 MIDI 건반으로 친 음을 재생 위치에 격자 길이로 삽입하고 한 칸 나아갑니다.
     * 함께 누른 음은 모두 뗄 때 한 칸에 삽입합니다.
     * →는 쉼표를 입력해 한 칸 나아가고 ←는 한 칸 물러섭니다.
     * 선택한 음표가 없으면 백스페이스는 마지막 칸을 삭제하고 물러섭니다.
     */
    void setStepInput (bool on);
    bool stepInput() const noexcept { return stepInput_; }
    double stepCursor() const;
    void stepNote (int pitch, int velocity, bool on);
    bool stepRest();
    bool stepBack();
    bool stepDelete();
    bool jumpHistory (int steps);

    /**
     * 트랙 색 목록을 반환합니다.
     *
     * 항목은 이름과 "#rrggbb"입니다.
     */
    static const std::vector<std::pair<juce::String, juce::String>>& trackColourChoices();

    /**
     * 트랙 악기의 아티큘레이션 이름을 반환합니다.
     */
    std::vector<std::string> articulationsOf (size_t track) const;

    /**
     * 트랙 악기의 건반 이름을 반환합니다.
     *
     * 드럼과 타악기에서 사용합니다.
     */
    std::map<int, juce::String> keyNamesOf (size_t track) const;

    /**
     * 트랙의 악기가 내장 신스이면 그 신스 패널을 생성합니다.
     *
     * 창에 넣지 않은 패널이고 스냅샷과 테스트도 사용합니다.
     * 내장 신스가 아니면 nullptr를 반환합니다.
     */
    std::unique_ptr<SynthPanel> makeSynthPanel (size_t track);

    /**
     * 내보내기 대화상자를 생성합니다.
     *
     * 현재 문서와 앱 설정의 마지막 값을 사용합니다.
     * 창이나 스냅샷이 이 대화상자를 담습니다.
     */
    std::unique_ptr<ExportDialog> makeExportDialog();
    void showExportDialog();

    /**
     * 템플릿 목록이 있는 새 곡 대화상자를 생성합니다.
     *
     * 곡을 생성하면 그 곡을 엽니다.
     */
    std::unique_ptr<NewSongDialog> makeNewSongDialog();
    void showNewSongDialog();
    // ---- 오디오 트랙과 클립 (편집 하나씩) ----

    /**
     * 오디오 파일을 클립으로 삽입합니다.
     *
     * 파일은 곡 폴더의 audio/에 복사하고 이미 곡 폴더 안에 있으면 그대로 사용합니다.
     * track이 오디오 트랙이면 그 트랙에 삽입합니다.
     * 아니면 파일마다 새 오디오 트랙을 선택한 트랙 아래에 추가합니다.
     * beat는 클립의 시작입니다.
     */
    bool importAudio (const juce::StringArray& files, std::optional<size_t> track, double beat, juce::String& error);
    void showImportAudioDialog();

    /**
     * 빈 오디오 트랙을 추가합니다.
     */
    bool addAudioTrack (std::optional<size_t> at = std::nullopt);
    bool editClip (ArrangementPanel::ClipRef ref, const mr::AudioClip& edited, bool copy = false);
    bool deleteClip (ArrangementPanel::ClipRef ref);

    /**
     * 클립을 복제해 바로 뒤에 놓습니다.
     */
    bool duplicateClip (ArrangementPanel::ClipRef ref);
    bool splitClip (ArrangementPanel::ClipRef ref, double beat);

    /**
     * 테이크를 선택합니다 (컴핑).
     *
     * 이 클립이 그 위치에서 들리고 겹친 다른 클립은 그 위치에서 뮤트됩니다.
     * 트랙 보기에서 선택한 범위가 이 클립과 겹치면 그 범위에만 적용하고 경계에서 클립을 분할합니다.
     * 변경은 편집 하나입니다.
     */
    bool useTake (ArrangementPanel::ClipRef ref);

    /**
     * 퀵 샘플러로 오디오 파일의 한 범위를 건반에 펼친 악기를 생성합니다.
     *
     * 곡 폴더의 samples/에 SFZ를 저장합니다.
     * 곡 안의 악기 정의와 그 악기의 트랙을 편집 하나로 추가합니다.
     */
    bool makeSamplerTrack (const juce::File& audio, double startSeconds, std::optional<double> lengthSeconds, bool oneShot, juce::String& error);
    void showSamplerDialog();

    /**
     * 멜로디 받아 적기를 실행합니다.
     *
     * 클립이 재생하는 파일 범위의 단선율을 음표로 받아 적어 클립 아래 새 트랙에 놓습니다.
     * 변경은 편집 하나입니다.
     */
    bool transcribeClip (ArrangementPanel::ClipRef ref, juce::String& error);

    /**
     * 클립을 어택마다 조각으로 자릅니다.
     *
     * 조각을 C2부터 건반에 놓은 SFZ를 생성합니다.
     * 그 조각을 클립의 위치에서 치는 새 트랙을 편집 하나로 추가합니다.
     */
    bool sliceClip (ArrangementPanel::ClipRef ref, juce::String& error);

    /**
     * 클립이 재생하는 범위의 템포를 측정해 sourceBpm으로 지정합니다.
     *
     * 그 뒤 클립은 곡 템포를 따라 늘거나 줄어듭니다.
     */
    bool detectClipTempo (ArrangementPanel::ClipRef ref, juce::String& error);

    /**
     * 곡의 템포를 이 클립의 연주에 맞춥니다.
     *
     * 박마다 템포 포인트를 추가합니다.
     * 클립은 타임 스트레치하지 않고 첫 박을 마디 머리에 맞춥니다.
     * 변경은 편집 하나입니다.
     */
    bool followClipTempo (ArrangementPanel::ClipRef ref, juce::String& error);

    /**
     * 오디오 퀀타이즈를 적용합니다.
     *
     * 클립의 어택을 격자(박)로 당기는 워프 마커를 추가합니다.
     * strength는 0..1의 강도입니다.
     * 변경은 편집 하나입니다.
     */
    bool quantizeClipAudio (ArrangementPanel::ClipRef ref, double grid, double strength, juce::String& error, std::optional<mr::Groove> groove = {});

    /**
     * 클립의 어택에서 한 마디 그루브를 추출해 내 그루브 폴더에 저장합니다.
     *
     * 어택이 16분음표 격자에서 어긋난 만큼과 크기를 사용합니다.
     */
    bool saveGrooveFromClip (ArrangementPanel::ClipRef ref, const juce::String& name, juce::String& error);
    bool setClipMuted (ArrangementPanel::ClipRef ref, bool muted);
    bool setClipGain (ArrangementPanel::ClipRef ref, double gainDb);

    /**
     * 피크가 -1 dBFS가 되는 게인을 지정합니다.
     */
    bool normalizeClip (ArrangementPanel::ClipRef ref);

    /**
     * 거꾸로 재생을 켜거나 끕니다.
     *
     * 같은 위치에서 같은 소리 조각을 거꾸로 재생합니다.
     */
    bool reverseClip (ArrangementPanel::ClipRef ref);

    /**
     * 클립의 노이즈 제거(restore)를 지정합니다.
     *
     * restore가 nullopt이면 노이즈 제거를 끕니다.
     * 메운 클릭, 측정한 험, 노이즈 크기 같은 결과는 백그라운드 스레드에서 측정해 상태 줄에 알립니다.
     */
    bool setClipRestore (ArrangementPanel::ClipRef ref, std::optional<mr::ClipRestore> restore);

    /**
     * 트랙 보기에서 선택한 범위를 노이즈 프로필로 지정합니다.
     *
     * 범위는 이 클립의 트랙과 시간에 걸쳐 있어야 합니다.
     */
    bool setClipNoiseProfileFromRange (ArrangementPanel::ClipRef ref);
    bool setClipFadeShape (ArrangementPanel::ClipRef ref, bool fadeIn, mr::FadeShape shape);

    /**
     * 시작 순서로 바로 뒤의 들리는 클립과 사이에 크로스페이드를 적용합니다.
     *
     * 두 클립이 겹치거나 맞붙었을 때만 적용합니다.
     * 맞붙었으면 앞뒤를 10 ms씩 늘입니다.
     */
    bool crossfadeClip (ArrangementPanel::ClipRef ref);
    std::optional<ArrangementPanel::ClipRef> nextClip (ArrangementPanel::ClipRef ref) const;
    bool clearClipGainCurve (ArrangementPanel::ClipRef ref);

    /**
     * 트랙 보기에서 클립 게인 곡선 편집을 켜거나 끕니다.
     *
     * 켜면 클립 몸통을 눌러 포인트를 추가하고 드래그합니다.
     */
    void setClipGainEditing (bool on);

    /**
     * 클립을 분할하고 자르는 위치를 가까운 영점 교차로 맞출지 지정합니다.
     *
     * 이 값은 앱 설정에 저장합니다.
     */
    void setZeroCrossingCuts (bool on);
    bool zeroCrossingCuts() const noexcept { return arrangement_.zeroCrossingCuts; }
    void showClipMenu (ArrangementPanel::ClipRef ref);
    std::unique_ptr<juce::AlertWindow> grooveDialog_;

    // ---- 트랙 템플릿 ----

    /**
     * 내 트랙 템플릿 폴더
     *
     * 트랙의 소리와 처리(악기, 효과, 믹서, 센드, 출력, 색)를 앱 데이터 폴더의 InitialDAW/TrackTemplates/<이름>.json에 저장합니다.
     * 새 트랙은 템플릿으로 추가합니다.
     * 비어 있으면 기본 템플릿만 사용합니다.
     */
    juce::File trackTemplateFolder;
    bool saveTrackTemplate (size_t track, const juce::String& name, juce::String& error);

    /**
     * 기본 템플릿 다음에 내 템플릿을 반환합니다.
     *
     * 항목은 화면 이름과 템플릿입니다.
     */
    std::vector<std::pair<juce::String, juce::var>> trackTemplates() const;
    bool addTrackFromTemplate (const juce::var& templ, std::optional<size_t> at = std::nullopt);
    std::unique_ptr<juce::AlertWindow> templateDialog_;
    std::optional<mr::AudioClip> clipAt (ArrangementPanel::ClipRef ref) const;

    // ---- 자동 저장 ----

    /**
     * 자동 저장 간격 (초)
     *
     * 저장하지 않은 편집이 있으면 2분마다 앱 데이터 폴더에 곡 사본을 기록합니다.
     * 사본은 곡 파일 옆에 기록하지 않습니다.
     * 저장하거나 편집을 버리면 사본을 삭제합니다.
     * 곡을 열 때 그 곡보다 새로운 사본이 있으면 되살릴지 묻습니다.
     * 되살리기는 편집 하나이고 저장은 사람이 합니다.
     */
    static constexpr double autosaveSeconds = 120.0;

    /**
     * 자동 저장 폴더를 지정합니다.
     *
     * 비어 있으면 자동 저장하지 않고 persist=false의 기본값이 이 상태입니다.
     */
    void setAutosaveDirectory (const juce::File& dir) { autosaveDir_ = dir; }

    /**
     * 현재 곡 사본의 위치를 반환합니다.
     *
     * 곡이 없거나 자동 저장을 끄면 빈 File을 반환합니다.
     */
    juce::File autosaveFile() const;

    /**
     * 저장하지 않은 편집이 있으면 사본을 기록합니다.
     */
    bool autosaveNow();

    /**
     * 열린 곡 파일보다 새롭고 내용이 다른 사본이 있는지 반환합니다.
     */
    bool hasNewerAutosave() const;

    /**
     * 사본의 내용을 편집 하나로 곡에 기록합니다.
     */
    bool restoreAutosave();
    void discardAutosave();

    // ---- 영상 ----
    // 영상은 곡의 video이고 소리에는 사용하지 않습니다.

    /**
     * 곡에 영상을 연결합니다.
     *
     * 곡 폴더 안의 파일이면 상대 경로로 기록하고 밖이면 절대 경로로 기록합니다.
     * 이미 영상이 있으면 교체하고 위치는 곡의 0초로 지정합니다.
     * 변경은 편집 하나입니다.
     */
    bool attachVideo (const juce::File& file, juce::String& error);

    /**
     * 영상의 0초가 놓일 곡의 초를 지정합니다.
     */
    bool setVideoOffset (double offsetSeconds);
    bool detachVideo();
    void showAttachVideoDialog();
    void showVideoMenu();

    /**
     * 장면 전환 후보를 찾습니다.
     *
     * 백그라운드 스레드에서 찾고 끝나면 영상 레인에 표시합니다.
     * wait가 true이면 테스트용으로 이 스레드에서 끝까지 기다립니다.
     */
    bool findSceneChanges (bool wait = false);

    /**
     * 장면 전환 위치(영상의 초)마다 마커 "장면 N"을 추가합니다.
     *
     * 곡 앞의 위치는 제외하고 같은 박에 마커가 있으면 추가하지 않습니다.
     * 변경은 편집 하나입니다.
     */
    bool addSceneMarkers (const std::vector<double>& videoSeconds);

    /**
     * 영상의 소리를 가져옵니다.
     *
     * 소리를 곡 폴더의 audio/에 WAV로 저장하고 영상 위치에 놓인 오디오 트랙으로 추가합니다.
     * 변경은 편집 하나입니다.
     */
    bool importVideoSound (juce::String& error);
    void showVideoWindow (bool show);
    bool videoWindowShown() const noexcept { return videoWindow_ != nullptr && videoWindow_->isVisible(); }
    VideoWindow* videoWindow() noexcept { return videoWindow_.get(); }
    const std::optional<mr::media::VideoInfo>& videoInfo() const noexcept { return videoInfo_; }

    // ---- MIDI 가져오기 ----

    /**
     * MIDI 파일을 새 곡 JSON으로 저장하고 엽니다.
     *
     * 이미 있는 파일은 덮어쓰지 않습니다.
     */
    bool importMidiAsSong (const juce::File& midi, const juce::File& song, juce::String& error);

    /**
     * MIDI 파일의 트랙을 현재 곡의 맨 뒤에 추가합니다.
     *
     * 변경은 편집 하나입니다.
     * 템포와 박자는 현재 곡의 값을 사용합니다.
     */
    bool importMidiTracks (const juce::File& midi, juce::String& error);

    /**
     * MIDI 파일과 저장할 위치를 선택해 새 곡으로 가져옵니다.
     */
    void showImportMidiDialog();

    /**
     * 파일을 끌어 놓을 때 처리할 파일인지 반환합니다.
     *
     * .mid는 열린 곡에 트랙으로 추가하고 곡이 없으면 새 곡으로 엽니다.
     * .json은 엽니다.
     */
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;


    /**
     * 템플릿에서 곡을 생성해 엽니다.
     *
     * 실패하면 false를 반환하고 error에 문구를 적습니다.
     */
    bool createSong (const mr::SongTemplate& songTemplate, const juce::String& title, const juce::File& file, juce::String& error);

    // ---- 녹음, 반복, 메트로놈 ----

    /**
     * MIDI 입력이나 테스트가 수신한 메시지를 처리합니다.
     *
     * 선택한 트랙으로 들려주고 녹음 중이면 녹음기에 입력합니다.
     * positionSample은 수신한 순간의 재생 샘플입니다.
     */
    void liveMidi (const juce::MidiMessage& message, int64_t positionSample);

    /**
     * 선택한 트랙에 녹음을 시작합니다.
     *
     * 정지해 있으면 카운트인 뒤 재생 위치부터 녹음하고 재생 중이면 바로 녹음합니다.
     * 실시간 재생기나 트랙이 없으면 false를 반환합니다.
     */
    bool startRecording();

    /**
     * 녹음을 끝내고 음표와 오토메이션을 편집 하나로 트랙에 기록합니다.
     *
     * keep이 false이면 녹음을 버립니다.
     * 기록했으면 true를 반환합니다.
     */
    bool stopRecording (bool keep = true);
    bool isRecording() const noexcept { return recording_; }
    void setCountInBars (int bars);
    int countInBars() const noexcept { return countInBars_; }

    /**
     * 반복 재생을 켜거나 끕니다.
     *
     * 곡에 반복 구간이 없으면 켜지 않고 false를 반환합니다.
     */
    bool setLooping (bool on);
    bool looping() const noexcept { return looping_; }
    void setMetronome (bool on);
    bool metronome() const noexcept { return metronome_; }
    void setPunch (bool on) { punch_ = on; saveSettings(); }
    void setRecordQuantize (bool on) { recordQuantize_ = on; saveSettings(); }

    /**
     * 반복 구간을 변경하는 편집입니다.
     *
     * range가 비어 있으면 반복 구간을 삭제합니다.
     * 결과를 상태 줄에 알립니다.
     */
    bool editLoop (const std::optional<std::pair<double, double>>& range);
    MidiInputs* midiInputs() const noexcept { return midi_.get(); }
    ArrangementPanel& arrangement() noexcept { return arrangement_; }

    /**
     * 오디오 트랙에 녹음을 시작합니다.
     *
     * 입력을 곡 폴더의 audio/<트랙> take N.wav에 기록합니다.
     * 녹음이 끝나면 클립 하나를 편집 하나로 삽입합니다.
     */
    bool startAudioRecording (size_t track);
    bool isRecordingAudio() const noexcept { return audioRecording_; }

    /**
     * 테이크를 클립으로 삽입합니다.
     *
     * 첫 샘플의 곡 위치에서 레이턴시(실시간 재생기 출력과 장치 왕복)를 빼 제자리에 놓습니다.
     */
    static bool applyAudioTake (Project& project, size_t track, const mr::AudioTake& take, int latencySamples, juce::String& error);
    static juce::File nextTakeFile (const Project& project, size_t track);

    /**
     * 녹음한 내용을 트랙에 편집 하나로 기록합니다.
     *
     * 오토메이션은 기존 오토메이션에 포인트를 추가합니다.
     * selected에는 삽입한 음표를 적습니다.
     */
    static bool applyTake (Project& project, size_t track, const mr::RecordedTake& take, mr::NoteSelection& selected, juce::String& error);

    // 아래 함수는 자체 테스트에서 창 없이 앱의 재생 경로를 실행할 때 사용합니다.
    std::shared_ptr<mr::RealtimePlayer> player() const { return audio_ != nullptr ? audio_->player() : nullptr; }
    void setMonitorGainDb (double db) { transport_.setMonitorGainDb (db); }
    void play() { if (auto p = player()) p->play(); }
    void stop() { if (auto p = player()) p->stop(); }

    /**
     * fromBeat부터 toBeat까지의 범위만 모든 트랙으로 재생합니다.
     *
     * 범위 끝에서 멈추고 재생 위치를 범위의 처음으로 되돌립니다.
     * 실시간 재생기가 없으면 false를 반환합니다.
     */
    bool playBeats (double fromBeat, double toBeat);
    juce::String deviceDescription() const;
    bool loudnessMeasured() const noexcept { return loudnessMeasured_; }
    double monitorGainDb() const noexcept { return monitorGainDb_; }

    void paint (juce::Graphics& g) override;
    void resized() override;

    // ApplicationCommandTarget
    juce::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }
    void getAllCommands (juce::Array<juce::CommandID>& commands) override;
    void getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info) override;
    bool perform (const InvocationInfo& info) override;

    // MenuBarModel
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int index, const juce::String& name) override;
    void menuItemSelected (int menuItemID, int topLevelMenuIndex) override;

    juce::ApplicationCommandManager& commands() noexcept { return commands_; }

private:
    enum CommandIDs
    {
        openFile = 0x2001,
        newFile = 0x2100,
        reloadFile,
        toggleAutoReload,
        playStop,
        playSelection,
        toggleTyping,
        typingOctaveDown,
        typingOctaveUp,
        toStart,
        zoomIn,
        zoomOut,
        zoomFit,
        audioSettings,
        selectPrevTrack,
        selectNextTrack,
        saveFile,
        saveFileAs,
        exportFile,
        undoEdit,
        redoEdit,
        cutNotes,
        copyNotes,
        pasteNotes,
        duplicateNotes,
        deleteNotes,
        selectAllNotes,
        deselectNotes,
        quantizeNotes,
        octaveUp,
        octaveDown,
        nudgeLeft,
        nudgeRight,
        editTempo,
        toggleMixer,
        toggleScore,
        exportMusicXmlCommand,
        exportScorePdfCommand,
        exportScorePdfAllCommand,
        printScoreCommand,
        instrumentWindow,
        scanPluginsCommand,
        recordToggle,
        loopToggle,
        metronomeToggle,
        loopFromSelection,
        clearLoop,
        playSeam,
        newTrack,
        duplicateTrackCommand,
        deleteTrackCommand,
        renameTrackCommand,
        bounceTrackCommand,
        stepInputCommand,
        inputMonitorCommand,
        automationWriteCommand,
        samplerCommand,
        midiLearnCommand,
        moveTrackUp,
        moveTrackDown,
        addMarkerCommand,
        previousMarker,
        nextMarker,
        insertTimeCommand,
        deleteTimeCommand,
        importMidiCommand,
        importAudioCommand,
        splitClipCommand,
        zeroCrossingCommand,
        clipGainCommand,
        attachVideoCommand,
        videoWindowCommand,
        renderAheadCommand
    };
    static constexpr int recentBase = 0x3000;

    class Loader;
    class LoudnessJob;

    struct InstrumentChoice
    {
        std::string name;

        /**
         * 곡 안에 추가할 악기 정의
         *
         * 찾은 플러그인에 사용하고 레지스트리 악기는 void입니다.
         */
        juce::var definition;
    };

    /**
     * 악기 선택 하위 메뉴 네 개를 추가합니다.
     *
     * 하위 메뉴는 내장 신스, 샘플 악기, 플러그인, 찾은 플러그인입니다.
     * 항목 번호는 base에 choices의 번호를 더한 값입니다.
     */
    void addInstrumentMenus (juce::PopupMenu& m, std::vector<InstrumentChoice>& choices, int base, const std::string& current) const;

    /**
     * 트랙 목록을 변경한 곡 트리를 편집 하나로 기록합니다.
     *
     * 열린 악기 창은 닫습니다.
     * selectAfter가 0 이상이면 그 트랙을 선택합니다.
     */
    bool editTracks (const juce::var& root, const juce::String& name, int selectAfter);
    bool editMarkers (const juce::var& markers, const juce::String& name);

    /**
     * 범위 편집의 곡 트리를 편집 하나로 기록하고 select 범위를 선택합니다.
     */
    bool editRange (const juce::var& root, const juce::String& name, std::optional<ArrangementPanel::Range> select);
    bool pasteClipAt (const mr::ArrangeClip& clip, size_t firstTrack, double at, const juce::String& name);
    enum class Clipboard { notes, range };

    /**
     * 마지막으로 복사한 대상
     */
    Clipboard clipboard_ = Clipboard::notes;
    std::optional<mr::ArrangeClip> rangeClip_;

    /**
     * 명령의 상태가 변경되었음을 메뉴와 도구 줄에 알립니다.
     */
    void commandsChanged();
    void timerCallback() override;
    void projectEdited (int track) override;

    /**
     * 곡의 영상이 변경되었으면 영상 레인과 영상 창에 알립니다.
     */
    void refreshVideo();
    void showSceneChanges (const std::vector<mr::media::SceneChange>& scenes);

    /**
     * 영상 창을 재생 위치의 프레임으로 갱신합니다.
     */
    void updateVideoWindow();

    /**
     * 장면 전환 찾기 작업
     */
    std::unique_ptr<juce::Thread> sceneJob_;
    std::unique_ptr<VideoWindow> videoWindow_;
    std::optional<mr::media::VideoInfo> videoInfo_;
    juce::File videoInfoFile_;
    juce::Time videoInfoTime_;
    juce::String checkTrack (size_t index, const mr::TrackSpec& spec) const;
    void showTempoDialog();
    void rebuildPlayer();

    /**
     * 믹서를 드래그하는 동안 실시간 재생기에만 반영합니다.
     *
     * 문서는 변경하지 않습니다.
     */
    void previewOnPlayer (const mr::Composition& composition);
    void toggleTrackFlag (size_t index, bool solo);

    /**
     * 악기 창을 닫고 닫은 창의 트랙을 반환합니다.
     */
    std::vector<size_t> closeInstrumentWindows (bool capture, bool pluginsOnly = false);
    void checkSynthWindows();

    /**
     * 열린 악기 창에서 변경된 소리를 곡에 기록합니다.
     */
    void flushInstrumentWindows();
    void updateMeters();
    void playerReady (std::shared_ptr<mr::RealtimePlayer> player, const juce::String& error, int generation,
                      double resumeSeconds, bool resumePlaying);
    void startLoudnessAnalysis();
    void loudnessReady (double gainDb, const juce::String& error, int generation);

    /**
     * 앱이 결정한 모니터 게인을 지정합니다.
     *
     * 사람이 수정한 값으로 간주하지 않습니다.
     */
    void setMonitorGainQuietly (double db);
    void seekToBeat (double beat);
    void togglePlay();

    /**
     * 반복 구간, 반복 재생, 메트로놈 설정을 실시간 재생기에 반영합니다.
     */
    void applyTransportToPlayer (mr::RealtimePlayer& player);

    /**
     * 실시간 재생기의 현재 위치를 박 단위로 반환합니다.
     */
    double currentBeat() const;

    /**
     * 컴퓨터 키보드와 MIDI로 누른 음을 건반에 표시합니다.
     */
    void showHeldNotes();
    juce::PopupMenu midiInputMenu();
    void goToStart();
    void updateTitle();
    void updateTransport();
    void setStatus (const juce::String& text, bool error = false);
    void showAudioSettings();
    void saveSettings();
    juce::PropertiesFile& settings();

    const bool withAudio_;
    const bool persist_;
    Project project_;
    TimelineState timeline_;
    std::unique_ptr<AudioEngine> audio_;
    std::unique_ptr<MidiInputs> midi_;
    std::unique_ptr<juce::ApplicationProperties> properties_;
    juce::RecentlyOpenedFilesList recent_;
    juce::ApplicationCommandManager commands_;

    TransportBar transport_;
    ToolStrip tools_ { commands_ };
    ArrangementPanel arrangement_;
    PianoRollPanel pianoRoll_;
    TypingKeyboard typing_;

    /**
     * 마지막으로 확인한 트랙 목록
     *
     * 트랙 목록을 변경한 편집을 판단할 때 사용합니다.
     */
    std::vector<std::string> trackNames_;

    /**
     * 컴퓨터 키보드로 누른 음과 누를 때 선택한 트랙
     *
     * 트랙을 전환해도 그 트랙에서 음을 끕니다.
     */
    std::map<int, size_t> typedTracks_;
#if JUCE_MAC
    std::unique_ptr<NativeKeys> nativeKeys_;
#endif
    MixerPanel mixer_;
    ScorePanel score_ { project_, timeline_ };
    bool scoreShown_ = false;
    bool mixerShown_ = false;
    std::map<size_t, std::unique_ptr<InstrumentWindow>> instrumentWindows_;

    /**
     * 효과 슬롯의 플러그인 창
     *
     * 키는 (효과 슬롯이 속한 채널 이름, 번호)입니다.
     */
    std::map<std::pair<std::string, size_t>, std::unique_ptr<InstrumentWindow>> effectWindows_;

    /**
     * 체인이 변경되어 다른 플러그인이 된 창을 닫습니다.
     */
    void checkEffectWindows();

    /**
     * 실시간 재생기가 준비되면 열 악기 창의 트랙
     */
    std::vector<size_t> pendingInstrumentWindows_;
    std::unique_ptr<juce::ChildProcess> scanner_;
    juce::StretchableLayoutManager layout_;
    juce::StretchableLayoutResizerBar resizer_ { &layout_, 1, false };
    juce::TooltipWindow tooltips_ { this, 500 };
    std::unique_ptr<juce::FileChooser> chooser_;
    std::unique_ptr<juce::AlertWindow> tempoDialog_;

    /**
     * 편집을 검사할 악기 정의
     *
     * 곡을 열 때 생성합니다.
     */
    std::optional<mr::Registry> registry_;
    bool askingAboutChange_ = false;

    std::unique_ptr<Loader> loader_;

    /**
     * 다시 불러오기 때문에 결과를 버릴 로더
     *
     * 작업이 끝나기를 기다려 삭제합니다.
     */
    std::vector<std::unique_ptr<Loader>> retired_;
    std::unique_ptr<LoudnessJob> loudness_;

    /**
     * 사람이 모니터 게인을 수정했는지 여부
     *
     * true이면 측정한 값으로 맞추지 않습니다.
     */
    bool monitorTouched_ = false;
    int loudnessGeneration_ = 0;
    bool loudnessMeasured_ = false;
    bool settingMonitor_ = false;
    int generation_ = 0;
    bool autoReload_ = true;

    /**
     * 재생 버퍼 사용 여부
     *
     * 녹음과 입력 모니터링 동안에는 사용하지 않습니다.
     */
    bool renderAhead_ = true;
    void setTyping (bool on);
    void showTypingState();

    /**
     * 실시간 재생기가 없을 때의 재생 위치
     */
    double localSeconds_ = 0.0;

    /**
     * 범위 재생이 끝나면 돌아갈 위치
     */
    std::optional<double> rangeReturnBeat_;
    double monitorGainDb_ = 0.0;
    int ticks_ = 0;

    juce::File autosaveDir_;

    /**
     * 마지막으로 기록한 사본
     *
     * 내용이 같으면 다시 기록하지 않습니다.
     */
    std::string lastAutosaved_;
    double lastAutosaveMs_ = 0.0;

    /**
     * 열린 곡보다 새로운 사본이 있으면 되살릴지 묻습니다.
     */
    void offerAutosave();

    bool stopAudioRecording (bool keep);
    mr::AudioTakeRecorder audioRecorder_;
    bool audioRecording_ = false;
    mr::MidiRecorder recorder_;
    bool recording_ = false;
    size_t recordTrack_ = 0;

    /**
     * MIDI 입력으로 누른 음과 그 음의 트랙
     */
    std::map<int, size_t> midiTracks_;
    int countInBars_ = 1;
    bool looping_ = false;
    bool metronome_ = false;
    double metronomeGainDb_ = -6.0;
    bool punch_ = false;
    bool recordQuantize_ = false;
    std::unique_ptr<BounceJob> bounceJob_;

    /**
     * 스텝 입력으로 삽입한 칸입니다.
     *
     * 쉼표는 음이 없습니다.
     */
    struct Step
    {
        size_t track = 0;
        double beat = 0.0, length = 0.0;
        std::vector<int> pitches;
    };
    bool stepInput_ = false;

    /**
     * 다음 칸의 박
     */
    double stepCursor_ = 0.0;

    /**
     * 스텝 입력이 마지막으로 이동한 재생 위치
     *
     * 재생 위치가 이 값과 다르면 사람이 이동한 것입니다.
     */
    double stepShown_ = -1.0;
    std::set<int> stepHeld_;

    /**
     * 이번 칸의 (음높이, 벨로시티)
     */
    std::vector<std::pair<int, int>> stepChord_;
    std::vector<Step> steps_;
    void moveStepCursor (double beat);
    std::string bounceTrackName_;

    /**
     * 입력 모니터링 중인 트랙
     *
     * 이름으로 기억하므로 트랙 순서가 바뀌어도 따라갑니다.
     */
    std::string monitorTrackName_;
    bool automationWrite_ = false;
    std::unique_ptr<MidiLearn> learn_;

    /**
     * 퀵 샘플러와 조각내기의 소리 위치입니다.
     *
     * 소리는 곡 폴더의 samples/에 두고 곡 폴더 밖의 파일은 복사합니다.
     * 겹치지 않는 악기 이름과 SFZ 파일도 함께 지정합니다.
     */
    struct SampleTarget
    {
        juce::File sample, sfz;
        std::string name;
    };
    std::optional<SampleTarget> prepareSampleTarget (const juce::File& audio, const juce::String& suffix, juce::String& error);
    juce::var withInlineInstrument (const juce::var& root, const SampleTarget& target, const juce::String& description) const;
    void applyInputMonitor();

    /**
     * 녹음과 입력 모니터링 중이 아니면 재생 버퍼를 켭니다.
     */
    void applyRenderAhead (bool waitForAudioThread = false);
    void showTrackDelayDialog (std::vector<size_t> tracks, double current);
public:

    /**
     * 트랙 지연(ms)을 편집 하나로 지정합니다.
     *
     * --edit-test도 이 함수를 호출합니다.
     */
    bool setTrackDelay (const std::vector<size_t>& tracks, double ms);
private:
    void showFolderMenu (const std::string& folder);
    std::unique_ptr<juce::AlertWindow> folderDialog_;
    std::unique_ptr<juce::AlertWindow> delayDialog_;
};

} // namespace daw
