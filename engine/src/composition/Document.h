/**
 * 편집하는 Composition JSON입니다.
 *
 * 읽은 JSON 트리를 그대로 보관하므로 저장할 때 모르는 필드, 주석, 키 순서가 남습니다.
 * 편집은 트리의 일부(트랙, 템포, 박자)를 새 값으로 교체하고 다시 파싱해 확인합니다.
 */
#pragma once

#include "composition/Composition.h"

#include <juce_core/juce_core.h>

#include <optional>
#include <string>
#include <vector>

namespace mr
{

class CompositionDocument
{
public:
    /**
     * 텍스트에서 문서를 생성합니다.
     *
     * JSON이 아니거나 최상위가 객체가 아니면 nullopt를 반환하고 error에 오류 문장을 기록합니다.
     */
    static std::optional<CompositionDocument> fromText (const juce::String& text, const juce::File& file, std::string& error);
    static std::optional<CompositionDocument> load (const juce::File& file, std::string& error);

    ParseResult parse() const;
    std::string toJson() const;

    /**
     * 같은 폴더의 임시 파일에 저장한 뒤 원래 파일과 교체합니다.
     *
     * 성공하면 file()이 바뀝니다.
     */
    bool save (const juce::File& file, std::string& error);

    const juce::var& root() const noexcept { return root_; }
    const juce::File& file() const noexcept { return file_; }

    size_t trackCount() const;

    /**
     * index 위치 트랙의 깊은 사본을 반환합니다.
     */
    juce::var track (size_t index) const;
    void setTrack (size_t index, const juce::var& track);

    /**
     * 최상위 속성의 깊은 사본을 반환합니다.
     *
     * 없으면 void를 반환합니다.
     */
    juce::var property (const juce::Identifier& name) const;
    void setProperty (const juce::Identifier& name, const juce::var& value);

private:
    CompositionDocument (juce::var root, juce::File file) : root_ (std::move (root)), file_ (std::move (file)) {}

    juce::var root_;
    juce::File file_;
};

ParseResult parseCompositionValue (const juce::var& root, const juce::File& sourceFile);

/**
 * 값을 저장 형식의 JSON 문자열로 변환합니다.
 *
 * 들여쓰기는 한 칸이고 값이 스칼라뿐인 객체와 배열은 한 줄에 작성합니다.
 * 숫자는 다시 읽었을 때 같은 값이 되는 가장 짧은 표기로 작성합니다.
 */
std::string writeJson (const juce::var& value);

/**
 * 편집 중인 음표입니다.
 *
 * 파싱한 값과 원래 JSON 객체를 담고 새 음표의 원래 객체는 void입니다.
 * 저장할 때 원래 객체의 다른 필드를 유지합니다.
 */
struct EditNote
{
    Note note;
    juce::var source;
};

/**
 * trackJson의 notes[i]와 parsed.notes[i]를 짝짓습니다.
 *
 * 두 목록은 같은 순서로 파싱합니다.
 */
std::vector<EditNote> editNotes (const juce::var& trackJson, const TrackSpec& parsed);

/**
 * 음표를 교체한 트랙 JSON의 깊은 사본을 반환합니다.
 *
 * 음높이는 원래 형식(이름 또는 번호)을 따릅니다.
 */
juce::var withNotes (const juce::var& trackJson, const std::vector<EditNote>& notes);

/**
 * 컨트롤러 오토메이션을 교체한 트랙 JSON을 반환합니다.
 *
 * 오토메이션이 있던 위치("automation" 안 또는 트랙 바로 아래)에 기록하고 빈 오토메이션은 삭제합니다.
 */
juce::var withLane (const juce::var& trackJson, int controller, const AutomationLane& lane);

/**
 * 오토메이션의 JSON(포인트의 배열)을 반환합니다.
 *
 * 빈 오토메이션은 void입니다.
 */
juce::var laneJson (const AutomationLane& lane);

/**
 * 믹서 설정을 변경한 트랙, 버스, 마스터의 깊은 사본을 반환합니다.
 *
 * owner가 비어 있으면 새 객체를 생성합니다.
 * 원래 있던 필드는 새 값으로 변경하고 없던 필드는 기본값(0, false)과 다를 때만 추가합니다.
 * mixer 객체의 다른 필드는 남습니다.
 */
juce::var withMixer (const juce::var& owner, const MixerSettings& mixer);

/**
 * 센드를 교체한 트랙을 반환합니다.
 *
 * i번째 센드는 원래 i번째 객체에 기록하므로 주석 같은 다른 필드가 남습니다.
 * preFader는 참이거나 원래 있을 때만 기록합니다.
 * 크기 오토메이션(automation.levelDb)은 SendSpec의 levelLane을 사용합니다.
 * 센드가 없어지면 sends 키를 삭제합니다.
 */
juce::var withSends (const juce::var& track, const std::vector<SendSpec>& sends);

/**
 * 효과 목록을 교체한 객체를 반환합니다.
 *
 * 목록이 비어 있고 원래 키가 없었으면 추가하지 않습니다.
 */
juce::var withEffects (const juce::var& owner, const juce::Array<juce::var>& effects);

/**
 * 파라미터 하나를 변경한 효과 객체의 깊은 사본을 반환합니다.
 *
 * value가 void이면 그 키를 삭제합니다.
 */
juce::var withEffectParameter (const juce::var& effect, const juce::Identifier& key, const juce::var& value);

/**
 * owner의 effects 배열의 깊은 사본을 반환합니다.
 *
 * 없으면 빈 배열을 반환합니다.
 */
juce::var effectsJson (const juce::var& owner);

/**
 * 플러그인 상태를 기록한 트랙을 반환합니다.
 *
 * 상태가 모든 값을 담으므로 그 트랙의 plugin.program과 plugin.parameters는 삭제합니다.
 */
juce::var withPluginState (const juce::var& track, const std::string& stateBase64);

/**
 * 악기를 변경한 트랙을 반환합니다.
 *
 * 이전 악기의 플러그인 설정(plugin)과 신스 값(synth)은 삭제합니다.
 */
juce::var withInstrument (const juce::var& track, const std::string& instrument);

/**
 * 내장 신스 값 하나를 변경한 트랙을 반환합니다.
 *
 * value가 void이면 그 키를 삭제해 기본값으로 되돌리고 synth가 비면 synth를 삭제합니다.
 */
juce::var withSynthValue (const juce::var& track, const std::string& key, const juce::var& value);

/**
 * 곡의 instruments 값에 곡 안의 악기 정의를 추가합니다.
 *
 * 첫 객체에 추가하고 객체가 없으면 새 객체를 추가합니다.
 * 파일 경로 항목은 그대로 둡니다.
 */
juce::var withInlineInstrument (const juce::var& instruments, const std::string& name, const juce::var& definition);

/**
 * 오디오 클립의 JSON을 반환합니다.
 *
 * original이 있으면 그 객체의 다른 필드(주석)를 유지합니다.
 * 값이 0인 선택 필드(offsetSeconds, gainDb, 페이드)는 원래 없었으면 기록하지 않습니다.
 */
juce::var clipJson (const AudioClip& clip, const juce::var& original = {});
// 아래 세 함수는 트랙의 clips를 변경한 사본을 반환합니다. index 위치의 교체, 맨 뒤에 추가, 삭제가 있습니다.
juce::var withClip (const juce::var& track, size_t index, const AudioClip& clip);
juce::var withClipAdded (const juce::var& track, const AudioClip& clip);
juce::var withClipRemoved (const juce::var& track, size_t index);

/**
 * 템포 맵의 JSON을 반환합니다.
 *
 * 포인트가 하나이고 램프가 없으면 숫자 하나입니다.
 */
juce::var tempoJson (const std::vector<TempoPoint>& tempo);
juce::var timeSignatureJson (int beatsPerBar, int beatUnit);

/**
 * MIDI 번호의 음이름을 반환합니다(C4 = 60).
 *
 * flats이면 Bb4로, 아니면 A#4로 작성합니다.
 */
std::string noteName (int pitch, bool flats = false);

} // namespace mr
