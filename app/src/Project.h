/**
 * 열린 곡(Composition JSON)과 화면이 함께 사용하는 보기 상태입니다.
 *
 * Project는 원래 JSON 트리를 보관하고 편집합니다.
 * 편집마다 실행 취소 기록을 남깁니다.
 */
#pragma once

#include "composition/Composition.h"
#include "composition/Document.h"
#include "timing/TempoMap.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace daw
{

/**
 * 믹서의 채널을 가리킵니다.
 *
 * 채널은 트랙, 버스, 마스터입니다.
 */
struct ChannelRef
{
    enum class Kind { track, bus, master };
    Kind kind = Kind::track;
    size_t index = 0;

    static ChannelRef track (size_t i) { return { Kind::track, i }; }
    static ChannelRef bus (size_t i) { return { Kind::bus, i }; }
    static ChannelRef master() { return { Kind::master, 0 }; }
    bool operator== (const ChannelRef& o) const { return kind == o.kind && (kind == Kind::master || index == o.index); }
    bool operator!= (const ChannelRef& o) const { return ! (*this == o); }
};

struct TrackSummary
{
    int lowPitch = 60;
    int highPitch = 72;
    size_t notes = 0;
    juce::Colour colour;

    /**
     * 오토메이션이 있는 컨트롤러 (번호 순)
     */
    std::vector<int> lanes;
};

class Project
{
public:
    struct Listener
    {
        virtual ~Listener() = default;
        /**
         * 편집, 실행 취소, 다시 실행 뒤에 호출합니다.
         *
         * track은 변경된 트랙입니다.
         * -1은 템포나 박자가 변경되어 모든 트랙의 시각이 변경되었다는 뜻입니다.
         */
        virtual void projectEdited (int track) = 0;
    };

    Project();
    ~Project();

    /**
     * 곡 파일을 엽니다.
     *
     * 실패하면 false를 반환하고 error에 사람이 읽을 오류 문장을 기록합니다.
     * 실패해도 현재 곡은 그대로 둡니다.
     * 성공하면 실행 취소 기록을 비웁니다.
     */
    bool load (const juce::File& file, juce::String& error);
    void clear();

    bool loaded() const noexcept { return composition_.has_value(); }
    const mr::Composition& composition() const { return *composition_; }
    const mr::TempoMap& tempo() const { return *tempo_; }
    juce::File file() const { return file_; }
    juce::Time modificationTime() const { return modified_; }

    /**
     * 파일의 수정 시각을 지정합니다.
     *
     * 바깥에서 파일이 변경된 것을 알고도 편집을 유지하기로 했을 때 호출합니다.
     */
    void setModificationTime (juce::Time t) { modified_ = t; }
    juce::String title() const;

    /**
     * 처음 박자의 마디 길이를 반환합니다.
     */
    double barBeats() const { return loaded() ? composition_->barBeats() : 4.0; }

    /**
     * 곡 중간의 박자 변경을 포함한 박자 맵을 반환합니다.
     */
    const mr::MeterMap& meters() const noexcept { return meters_; }
    double lengthSeconds() const noexcept { return lengthSeconds_; }
    double lengthBeats() const noexcept { return lengthBeats_; }
    size_t trackCount() const { return loaded() ? composition_->tracks.size() : 0; }
    const TrackSummary& summary (size_t index) const { return summaries_.at (index); }
    const std::vector<mr::Diagnostic>& warnings() const noexcept { return warnings_; }

    double beatAtSeconds (double seconds) const { return loaded() ? tempo_->beatAt (seconds) : seconds * 2.0; }
    double secondsAtBeat (double beat) const { return loaded() ? tempo_->secondsAt (beat) : beat * 0.5; }

    /**
     * 곡의 반복 구간을 박 단위로 반환합니다.
     *
     * 값은 metadata.loop에서 읽습니다.
     */
    std::optional<std::pair<double, double>> loopRange() const;

    static juce::Colour trackColourFor (size_t index);

    // ---- 편집 ----

    /**
     * 문서의 한 부분을 변경하는 값입니다.
     *
     * track이 0 이상이면 그 트랙의 JSON입니다.
     * 그 밖에는 tempo, timeSignature, buses, master 같은 최상위 속성입니다.
     * value가 void이면 속성을 삭제합니다.
     */
    struct Change
    {
        int track = -1;
        juce::Identifier property;
        juce::var value;
    };

    juce::var trackJson (size_t track) const { return document_->track (track); }
    juce::var property (const juce::Identifier& name) const { return document_ ? document_->property (name) : juce::var(); }
    std::vector<mr::EditNote> editNotes (size_t track) const;

    /**
     * 트랙 JSON을 변경하는 편집입니다.
     *
     * 다시 파싱하고 checkTrack으로 검사해 통과하면 실행 취소 기록에 추가하고 적용합니다.
     * 실패하면 false를 반환하고 error에 오류 문장을 기록합니다.
     * 실패하면 아무것도 변경하지 않습니다.
     */
    bool editTrack (size_t track, const juce::var& after, const juce::String& name, juce::String& error);
    bool editTempo (const juce::var& tempo, const juce::var& timeSignature, const juce::String& name, juce::String& error);

    /**
     * 반복 구간(metadata.loop)을 변경하는 편집입니다.
     *
     * range가 비어 있으면 반복 구간을 삭제합니다.
     * metadata의 다른 필드는 그대로 둡니다.
     */
    bool editLoop (const std::optional<std::pair<double, double>>& range, juce::String& error);

    /**
     * 여러 부분을 한 번에 변경하는 편집입니다.
     *
     * 실행 취소 한 단계로 기록합니다.
     * 다시 파싱하고 변경된 트랙을 checkTrack으로 검사합니다.
     */
    bool edit (const std::vector<Change>& changes, const juce::String& name, juce::String& error);

    /**
     * 곡 JSON 트리 전체를 교체하는 것처럼 편집합니다.
     *
     * after는 mr::Arrange의 함수가 생성한 트리입니다.
     * 변경된 최상위 속성만 편집에 포함합니다.
     * 변경된 것이 없으면 false를 반환합니다.
     */
    bool editRoot (const juce::var& after, const juce::String& name, juce::String& error);

    /**
     * 편집 중인 JSON 트리를 반환합니다.
     *
     * 깊은 사본이 아니므로 읽기만 합니다.
     */
    const juce::var& documentRoot() const { return document_->root(); }

    /**
     * 박 오름차순의 마커 목록을 반환합니다.
     */
    const std::vector<mr::Marker>& markers() const { return composition_->markers; }

    // ---- 믹서 ----
    size_t busCount() const { return loaded() ? composition_->buses.size() : 0; }
    const mr::MixerSettings& mixerOf (ChannelRef channel) const;
    const std::vector<mr::EffectSpec>& effectsOf (ChannelRef channel) const;
    juce::String channelName (ChannelRef channel) const;

    /**
     * 채널 JSON의 깊은 사본을 반환합니다.
     *
     * 마스터가 없으면 void를 반환합니다.
     */
    juce::var channelJson (ChannelRef channel) const;
    Change channelChange (ChannelRef channel, const juce::var& json) const;
    bool editChannel (ChannelRef channel, const juce::var& json, const juce::String& name, juce::String& error);

    /**
     * 마지막 편집이 트랙의 음표를 변경했는지 반환합니다.
     *
     * 실행 취소와 다시 실행도 편집에 포함합니다.
     * 피아노 롤은 이 값으로 선택을 유지할지 결정합니다.
     */
    bool lastEditChangedNotes() const noexcept { return lastEditChangedNotes_; }
    juce::UndoManager& undoManager() noexcept { return undo_; }

    /**
     * 실행 취소 기록의 한 위치로 이동합니다.
     *
     * steps가 음수이면 그만큼 되돌리고 양수이면 다시 실행합니다.
     * 곡은 마지막에 한 번 다시 읽고 track -1로 알립니다.
     */
    bool jumpHistory (int steps);
    bool hasUnsavedEdits() const noexcept { return loaded() && depth_ != savedDepth_; }
    bool save (const juce::File& file, juce::String& error);
    std::string toJson() const { return document_ ? document_->toJson() : std::string(); }

    /**
     * 트랙이 악기와 맞는지 검사하는 함수
     *
     * 빈 문자열을 반환하면 통과입니다.
     * 앱이 실시간 재생기의 악기로 이 함수를 지정합니다.
     */
    std::function<juce::String (size_t track, const mr::TrackSpec& spec)> checkTrack;

    void addListener (Listener* l) { listeners_.add (l); }
    void removeListener (Listener* l) { listeners_.remove (l); }

private:
    class ReplaceAction;

    /**
     * 문서의 부분들을 변경하고 다시 파싱합니다.
     *
     * 실행과 되돌리기가 호출합니다.
     * step은 실행이면 +1이고 되돌리기이면 -1입니다.
     */
    bool apply (const std::vector<Change>& changes, int step);
    void setPart (const Change& change);
    Change currentPart (const Change& like) const;
    void adopt (mr::Composition composition, std::vector<mr::Diagnostic> warnings);
    static juce::String describeErrors (const mr::ParseResult& result);

    std::optional<mr::CompositionDocument> document_;
    std::optional<mr::Composition> composition_;
    std::unique_ptr<mr::TempoMap> tempo_;
    mr::MeterMap meters_;
    std::vector<TrackSummary> summaries_;
    std::vector<mr::Diagnostic> warnings_;
    juce::File file_;
    juce::Time modified_;
    double lengthSeconds_ = 0.0;
    double lengthBeats_ = 0.0;

    juce::UndoManager undo_ { 2000000, 200 };

    /**
     * 실행한 편집 수
     *
     * 되돌리면 줄어듭니다.
     */
    int depth_ = 0;

    /**
     * 저장할 때의 depth_
     *
     * -1이면 저장한 상태로 돌아갈 수 없습니다.
     */
    int savedDepth_ = 0;
    bool performingNew_ = false;

    /**
     * jumpHistory 안에서 걸음마다 다시 읽지 않는지 여부
     */
    bool batching_ = false;

    /**
     * edit가 검사하며 파싱한 결과
     *
     * 첫 실행이 이 결과를 다시 사용합니다.
     */
    std::optional<mr::ParseResult> parsedAfter_;
    bool lastEditChangedNotes_ = false;
    juce::ListenerList<Listener> listeners_;
};

/**
 * 트랙 보기와 피아노 롤이 함께 사용하는 가로축(박)과 선택입니다.
 *
 * 값이 변경되면 리스너에 알립니다.
 */
class TimelineState
{
public:
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void timelineChanged() = 0;
    };

    double pixelsPerBeat() const noexcept { return pixelsPerBeat_; }
    double viewStartBeat() const noexcept { return viewStartBeat_; }
    int selectedTrack() const noexcept { return selectedTrack_; }
    double playheadBeat() const noexcept { return playheadBeat_; }
    double lengthBeats() const noexcept { return lengthBeats_; }

    /**
     * 눈금자에 표시할 반복 구간을 반환합니다.
     */
    const std::optional<std::pair<double, double>>& loopRange() const noexcept { return loopRange_; }
    bool loopOn() const noexcept { return loopOn_; }

    void setLengthBeats (double beats);
    void setView (double startBeat, double pixelsPerBeat);
    void scrollBy (double beats) { setView (viewStartBeat_ + beats, pixelsPerBeat_); }

    /**
     * anchorBeat가 화면의 같은 위치에 머물도록 확대합니다.
     */
    void zoomAround (double factor, double anchorBeat, double anchorOffsetPixels);
    void setSelectedTrack (int index);

    /**
     * 재생 위치를 지정합니다.
     *
     * 리스너에 알리지만 보기를 이동하지 않습니다.
     */
    void setPlayheadBeat (double beat);
    void setLoopRange (const std::optional<std::pair<double, double>>& range);
    void setLoopOn (bool on);

    void addListener (Listener* l) { listeners_.add (l); }
    void removeListener (Listener* l) { listeners_.remove (l); }

private:
    void notify() { listeners_.call ([] (Listener& l) { l.timelineChanged(); }); }

    double pixelsPerBeat_ = 28.0;
    double viewStartBeat_ = 0.0;
    int selectedTrack_ = 0;
    double playheadBeat_ = 0.0;
    double lengthBeats_ = 64.0;
    std::optional<std::pair<double, double>> loopRange_;
    bool loopOn_ = false;
    juce::ListenerList<Listener> listeners_;
};

/**
 * 컨트롤러 번호의 화면 이름을 반환합니다.
 */
juce::String controllerLabel (int id);

} // namespace daw
