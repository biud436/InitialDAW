/**
 * 악보 모델입니다.
 *
 * 곡의 음표를 마디, 보표, 음가(점, 셋잇단), 붙임줄, 쉼표, 조표와 임시표로 변환합니다.
 * MusicXML 저장과 앱의 악보 보기가 사용합니다.
 * 보표마다 성부는 하나입니다.
 * 음표의 시작과 끝마다 시간을 나누고 그 사이에 울리는 음을 화음으로 적습니다.
 * 이어지는 음은 붙임줄로 연결합니다.
 * 마디 안의 4분음표 칸마다 16분음표(필요하면 32분음표) 격자와 셋잇단 격자 가운데 음표 위치에 더 맞는 쪽으로 퀀타이즈합니다.
 */
#pragma once

#include "composition/Composition.h"
#include "notation/Key.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace mr
{

/**
 * 4분음표 하나의 divisions
 *
 * 32분음표는 3이고 셋잇단 16분음표는 4입니다.
 */
constexpr int divisionsPerQuarter = 24;

enum class Clef { treble, bass, percussion };

struct NotatedPitch
{
    /**
     * 울리는 음높이(트랙의 transpose 포함)
     */
    int pitch = 60;
    Spelling spelling;

    /**
     * 다음 음표로 이어지는지 여부
     */
    bool tieStart = false;

    /**
     * 앞 음표에서 이어졌는지 여부
     */
    bool tieStop = false;

    /**
     * 적는 임시표(-2..2)
     *
     * 0은 제자리표입니다.
     */
    std::optional<int> accidental;

    /**
     * 타악기 보표의 위치(GM 드럼 건반)
     */
    int displayStep = 0, displayOctave = 5;

    /**
     * 타악기 보표의 음표 머리
     *
     * "x", "circle-x", "diamond" 가운데 하나이고 비어 있으면 보통 머리입니다.
     */
    std::string notehead;
};

struct NotatedEvent
{
    /**
     * 마디 안의 위치(divisions)
     */
    int start = 0;

    /**
     * 길이(divisions)
     */
    int duration = 0;

    /**
     * 음표 종류("whole", "half", "quarter", "eighth", "16th", "32nd")
     */
    std::string type;
    int dots = 0;

    /**
     * 셋잇단(3:2) 여부
     */
    bool triplet = false;
    bool tupletStart = false, tupletStop = false;
    bool rest = false;

    /**
     * 마디 전체의 쉼표 여부
     */
    bool measureRest = false;

    /**
     * 음높이 목록(낮은 음부터)
     *
     * 쉼표이면 비어 있습니다.
     */
    std::vector<NotatedPitch> pitches;

    /**
     * 이 음표에서 시작한 음의 가장 큰 벨로시티
     *
     * 이어진 음만 있으면 0입니다.
     */
    int velocity = 0;

    /**
     * 이 음표에서 시작한 음의 가사
     *
     * "-"는 앞 음절을 이어 부른다는 뜻입니다.
     */
    std::string lyric;

    /**
     * 이 음표 앞의 앞꾸밈음(시작한 순서)
     */
    std::vector<NotatedPitch> grace;

    /**
     * 굴려 친 화음(물결선) 여부
     */
    bool arpeggio = false;

    /**
     * 음가보다 짧게 끊은 음인지 여부
     */
    bool staccato = false;
};

/**
 * 마디 안의 기호입니다.
 *
 * 셈여림과 페달을 나타냅니다.
 */
struct Direction
{
    /**
     * 마디 안의 위치(divisions)
     */
    int offset = 0;

    /**
     * 기호 종류("dynamic", "pedal-start", "pedal-change", "pedal-stop")
     */
    std::string kind;

    /**
     * 셈여림 이름(pp, p, mp, mf, f, ff)
     */
    std::string text;
};

struct TempoMark
{
    /**
     * 마디 안의 위치(divisions)
     */
    int offset = 0;

    /**
     * 템포(4분음표 기준)
     */
    double bpm = 120.0;

    /**
     * 템포 기호로 표시하는지 여부
     *
     * 첫 템포와 5% 넘게 바뀐 템포를 마디에 하나씩 표시합니다.
     * false이면 재생 템포로만 사용합니다.
     */
    bool shown = true;
};

struct NotatedMeasure
{
    int number = 1;
    double startBeat = 0.0;

    /**
     * 마디 길이(divisions)
     */
    int length = 96;
    int beatsPerBar = 4, beatUnit = 4;

    /**
     * 박자를 표시하는지 여부
     *
     * 첫 마디와 박자가 바뀐 마디에서 true입니다.
     */
    bool timeChanged = false;
    KeySignature key;

    /**
     * 조표를 표시하는지 여부
     */
    bool keyChanged = false;
    std::vector<TempoMark> tempo;

    /**
     * 보표마다의 음표 목록
     */
    std::vector<std::vector<NotatedEvent>> staves;

    /**
     * 이 마디에서 시작하는 마커 이름
     */
    std::vector<std::string> markers;

    /**
     * 셈여림과 페달 기호(위치 순서)
     *
     * 셈여림은 보표 사이에, 페달은 맨 아래 보표 아래에 표시합니다.
     */
    std::vector<Direction> directions;
};

struct NotatedPart
{
    std::string name;
    std::string instrument;
    size_t track = 0;
    bool percussion = false;

    /**
     * 보표마다의 음자리표
     */
    std::vector<Clef> clefs;
    std::vector<NotatedMeasure> measures;
};

struct Score
{
    std::string title;

    /**
     * 처음 조
     */
    KeySignature key;

    /**
     * 조를 추정했는지 여부
     *
     * 곡에 key가 없어 음표로 추정했으면 true입니다.
     */
    bool keyEstimated = false;
    std::vector<NotatedPart> parts;
};

struct ScoreOptions
{
    /**
     * 악보로 변환할 트랙
     *
     * 비어 있으면 오디오 트랙을 뺀 모든 트랙을 사용합니다.
     */
    std::vector<size_t> tracks;

    /**
     * 타악기 보표로 표시할 악기인지 판단하는 함수
     *
     * 건반 이름이 있는 악기가 해당합니다.
     */
    std::function<bool (const TrackSpec&)> percussion;

    /**
     * 큰보표(높은음자리와 낮은음자리 두 보표)를 사용하는 건반 악기인지 판단하는 함수
     *
     * 없으면 악기 이름으로 판단합니다.
     */
    std::function<bool (const TrackSpec&)> grandStaff;

    /**
     * 악보의 끝 박
     *
     * 비어 있으면 선택한 트랙의 마지막 음표 끝을 사용합니다.
     */
    std::optional<double> endBeat;
};

Score buildScore (const Composition& composition, const ScoreOptions& options = {});

/**
 * 악보의 조를 반환합니다.
 *
 * 곡의 key와 keyChanges를 사용합니다.
 * 둘 다 없으면 선택한 트랙의 음표 길이로 조를 추정합니다.
 */
KeySignature scoreKey (const Composition& composition, const std::vector<size_t>& tracks, bool* estimated = nullptr);

/**
 * 큰보표를 사용하는 악기 이름인지 판단합니다.
 *
 * grand-piano, salamander-piano, piano, harp, celeste, synth.piano, synth.ep 같은 악기가 해당합니다.
 */
bool isGrandStaffInstrument (const std::string& instrument);

} // namespace mr
