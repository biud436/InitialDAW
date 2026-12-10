/**
 * 조와 음 이름의 철자를 다룹니다.
 *
 * 조표는 5도권의 위치(fifths)와 장단조로 나타냅니다.
 * fifths는 샵이면 양수, 플랫이면 음수입니다.
 */
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace mr
{

struct KeySignature
{
    /**
     * 5도권의 위치(-7..7)
     */
    int fifths = 0;
    bool minor = false;
    bool operator== (const KeySignature& o) const noexcept { return fifths == o.fifths && minor == o.minor; }
    bool operator!= (const KeySignature& o) const noexcept { return ! (*this == o); }
};

struct KeyChange
{
    double beat = 0.0;
    KeySignature key;
};

/**
 * 조 이름을 읽습니다.
 *
 * "Bb minor", "F# major", "C"(장조)처럼 영어 음 이름과 major, minor로 적습니다.
 * 조표가 일곱 개를 넘으면 nullopt를 반환합니다.
 */
std::optional<KeySignature> parseKeyName (const std::string& name);

/**
 * 조 이름("Bb minor")을 반환합니다.
 */
std::string keyName (const KeySignature& key);

/**
 * 으뜸음의 음이름 번호를 반환합니다(0 = C).
 */
int tonicPitchClass (const KeySignature& key);

/**
 * 음이름마다의 가중치(길이 합)로 조를 선택합니다.
 *
 * Krumhansl-Kessler 장조, 단조 표와의 상관이 가장 큰 조를 반환합니다.
 */
KeySignature estimateKey (const std::vector<double>& pitchClassWeights);

/**
 * 으뜸음과 장단조의 조표를 반환합니다.
 *
 * 샵과 플랫의 수가 같으면 장조는 F#, 단조는 Eb처럼 흔한 쪽을 선택합니다.
 */
KeySignature keyFor (int tonicPitchClass, bool minor);

/**
 * 나란한조를 반환합니다.
 */
KeySignature relativeKey (const KeySignature& key);

struct Spelling
{
    /**
     * 음이름 글자(0 C, 1 D, 2 E, 3 F, 4 G, 5 A, 6 B)
     */
    int step = 0;

    /**
     * 변화(-2..2)
     */
    int alter = 0;

    /**
     * 옥타브(과학적 표기, C4 = 60)
     */
    int octave = 4;
};

/**
 * 조표가 step 글자에 주는 변화(-1, 0, 1)를 반환합니다.
 */
int keyAlter (const KeySignature& key, int step);

/**
 * 음이 조의 스케일에 드는지 판단합니다.
 *
 * 장조는 major 스케일을, 단조는 natural minor 스케일을 사용합니다.
 */
bool inKeyScale (const KeySignature& key, int pitch);

/**
 * 음높이의 철자를 결정합니다.
 *
 * 조표의 음은 조표의 글자로 적습니다.
 * 조 밖의 음은 조와 장단조에 따라 샵이나 플랫으로 적습니다.
 * 단조의 이끎음과 올린 6도는 샵 쪽으로 적습니다.
 */
Spelling spellPitch (int pitch, const KeySignature& key);

/**
 * 철자의 이름("F#4", "Bb3")을 반환합니다.
 */
std::string spellingName (const Spelling& s);

} // namespace mr
