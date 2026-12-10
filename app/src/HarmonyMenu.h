/**
 * 화음과 스케일의 화면 이름과 삽입 설정을 정의합니다.
 *
 * 선택 패널은 HarmonyPicker에 있습니다.
 * 화음 이름은 이 파일의 표에 있는 한국어 이름을 사용합니다.
 * 스케일과 그 묶음은 엔진의 영어 이름을 사용합니다.
 */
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
    /**
     * 자리바꿈
     *
     * 0은 기본형이고 1은 첫째 자리바꿈, 2는 둘째 자리바꿈입니다.
     */
    int inversion = 0;
    ChordLength chordLength = ChordLength::bar;
    mr::ScaleDirection direction = mr::ScaleDirection::up;
    int octaves = 1;

    /**
     * 선택 패널에서 마지막으로 선택한 스케일
     */
    std::string scale = "major";

    /**
     * 선택 패널에서 마지막으로 선택한 화음
     */
    std::string chord = "maj";
};

juce::String chordGroupLabel (const std::string& group);

/**
 * 화음의 화면 이름을 반환합니다.
 *
 * 이름이 없는 화음이면 빈 문자열을 반환합니다.
 */
juce::String chordLabel (const std::string& id);

/**
 * 스케일 묶음의 영어 이름을 반환합니다.
 */
juce::String scaleGroupLabel (const std::string& group);

/**
 * 스케일의 영어 이름을 반환합니다.
 *
 * 예를 들어 "Dorian"을 반환합니다.
 */
juce::String scaleLabel (const std::string& id);

/**
 * 엔진의 표에 있지만 화면 이름이 없는 항목을 반환합니다.
 *
 * 테스트에서 사용합니다.
 */
juce::StringArray missingHarmonyLabels();

} // namespace daw
