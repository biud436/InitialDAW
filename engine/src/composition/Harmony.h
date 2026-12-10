/**
 * 화음과 스케일의 표입니다.
 *
 * 근음으로부터 센 반음 간격을 담습니다.
 * 앱의 화음과 스케일 삽입 메뉴와 명령줄(chords, scales)이 같은 표를 사용합니다.
 */
#pragma once

#include "composition/Composition.h"

#include <string>
#include <vector>

namespace mr
{

struct ChordType
{
    std::string id;            // "m7"

    /**
     * 화음 기호에서 근음 뒤에 붙는 글자("m7")
     */
    std::string suffix;

    /**
     * 묶음
     *
     * triad, sixth, seventh, added, ninth, eleventh, thirteenth, altered, other 가운데 하나입니다.
     */
    std::string group;

    /**
     * 영어 이름
     */
    std::string name;

    /**
     * 근음으로부터 센 반음 간격(오름차순, 0으로 시작)
     */
    std::vector<int> intervals;
};

struct ScaleType
{
    std::string id;
    std::string group;         // diatonic, minor, melodic-minor-modes, harmonic-minor-modes, pentatonic, hexatonic, symmetric, bebop, exotic
    std::string name;

    /**
     * 근음으로부터 센 반음 간격
     *
     * 한 옥타브 안에 있고 0으로 시작하는 오름차순입니다.
     */
    std::vector<int> intervals;
};

const std::vector<ChordType>& chordTypes();
const std::vector<ScaleType>& scaleTypes();

/**
 * 화음 묶음을 메뉴 순서로 반환합니다.
 */
const std::vector<std::string>& chordGroups();
const std::vector<std::string>& scaleGroups();

/**
 * 스케일 묶음의 영어 이름("Melodic minor modes")을 반환합니다.
 *
 * 모르는 묶음이면 빈 문자열을 반환합니다.
 */
std::string scaleGroupName (const std::string& group);
const ChordType* findChordType (const std::string& id);
const ScaleType* findScaleType (const std::string& id);

// C Db D Eb E F F# G Ab A Bb B
std::string pitchClassName (int pitch);
// "Em7", "Bbmaj7", "Ab It+6"
std::string chordSymbol (int rootPitch, const ChordType& chord);

/**
 * 근음(MIDI)에서 위로 쌓은 화음의 음높이를 반환합니다.
 *
 * inversion 수만큼 아래 음을 한 옥타브 올려 자리바꿈합니다.
 * 0~127 밖의 음은 제외합니다.
 */
std::vector<int> chordPitches (int rootPitch, const ChordType& chord, int inversion = 0);

enum class ScaleDirection { up, down, upDown };

/**
 * 근음에서 octaves 옥타브에 걸친 스케일의 음높이를 반환합니다.
 *
 * 오르기는 근음에서 시작해 맨 위 근음에서 끝나고 내리기는 맨 위 근음에서 시작해 근음에서 끝납니다.
 * 오르고 내리기는 맨 위 음을 한 번만 칩니다.
 * 0~127 밖의 음은 제외합니다.
 */
std::vector<int> scalePitches (int rootPitch, const ScaleType& scale, int octaves, ScaleDirection direction);

// 아래 두 함수는 메뉴가 삽입하는 음표를 반환합니다. 화음은 모든 음표가 startBeat에서 lengthBeats 동안 울리고 스케일은 stepBeats마다 음표 하나씩입니다.
std::vector<Note> chordNotes (int rootPitch, const ChordType& chord, int inversion, double startBeat, double lengthBeats, int velocity);
std::vector<Note> scaleNotes (int rootPitch, const ScaleType& scale, int octaves, ScaleDirection direction, double startBeat,
                              double stepBeats, int velocity);

} // namespace mr
