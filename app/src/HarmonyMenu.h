// 화음과 음계의 화면 이름과 넣기 설정 (고르기 패널은 HarmonyPicker).
// 화음 이름은 한국어(여기의 표), 음계와 그 묶음은 엔진의 영어 이름을 쓴다.
#pragma once

#include "composition/Harmony.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <string>

namespace daw
{

struct HarmonyOptions
{
    enum class ChordLength { grid, beat, twoBeats, bar };
    int inversion = 0;                       // 0 기본형, 1 첫째 자리바꿈, ...
    ChordLength chordLength = ChordLength::bar;
    mr::ScaleDirection direction = mr::ScaleDirection::up;
    int octaves = 1;
    std::string scale = "major";             // 고르기 패널에서 마지막으로 고른 음계와 화음
    std::string chord = "maj";
};

juce::String chordGroupLabel (const std::string& group);
juce::String chordLabel (const std::string& id);   // 비면 이름이 없는 것
juce::String scaleGroupLabel (const std::string& group);   // 영어
juce::String scaleLabel (const std::string& id);           // 영어 ("Dorian")
juce::StringArray missingHarmonyLabels();          // 표에 있는데 화면 이름이 없는 것 (시험)

} // namespace daw
