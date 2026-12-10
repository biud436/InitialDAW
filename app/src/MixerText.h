/**
 * 믹서 화면의 이름, 값 표기, 페이더 눈금을 정의합니다.
 *
 * 효과와 파라미터의 화면 이름은 이 파일만 수정하면 됩니다.
 */
#pragma once

#include "effects/Effects.h"

#include <juce_core/juce_core.h>

#include <string>

namespace daw
{

/**
 * 페이더와 미터의 눈금입니다.
 *
 * dB와 위치를 서로 변환합니다.
 * 위치 0은 아래 끝이고 1은 위 끝입니다.
 * -120 dB 이하는 아래 끝인 -∞입니다.
 */
namespace faderlaw
{
constexpr double minDb = -120.0;
constexpr double maxDb = 24.0;
double toPosition (double db);
double toDb (double position);
} // namespace faderlaw

juce::String effectName (const std::string& type);

/**
 * 엔진의 id로 기본 프리셋의 이름을 반환합니다.
 */
juce::String presetName (const std::string& id);

/**
 * 효과 슬롯에 표시할 이름을 반환합니다.
 *
 * 플러그인 효과는 플러그인 이름을 반환합니다.
 */
juce::String effectSlotName (const mr::EffectSpec& effect);
juce::String parameterLabel (const std::string& type, const std::string& key);
juce::String parameterTooltip (const std::string& type, const std::string& key);
juce::String bandTypeName (const std::string& type);

/**
 * 내장 신스 패널의 영역 이름을 반환합니다.
 */
juce::String synthSectionName (const std::string& section);

/**
 * 드럼 프리셋의 키트 이름을 반환합니다.
 */
juce::String synthKitName (const std::string& preset);

/**
 * 선택형 신스 파라미터 값의 화면 이름을 반환합니다.
 *
 * 예를 들어 filterMode의 lowpass는 "저역 통과"입니다.
 */
juce::String synthChoiceLabel (const std::string& key, const std::string& name);

/**
 * 파라미터 값을 단위를 포함한 화면 표기로 변환합니다.
 */
juce::String formatParameter (const mr::EffectParameter& p, double value);

/**
 * 문자열에서 파라미터 값을 읽습니다.
 */
double parseParameter (const mr::EffectParameter& p, const juce::String& text);

/**
 * 저장할 값을 단위에 맞는 자리에서 반올림합니다.
 *
 * 드래그 중의 미리 듣기와 저장이 같은 값을 사용합니다.
 */
double roundParameter (const mr::EffectParameter& p, double value);

/**
 * 게인을 -3.0, +2.5, -∞ 같은 형식으로 표기합니다.
 */
juce::String formatGainDb (double db);

/**
 * 밸런스를 C, L30, R30 같은 형식으로 표기합니다.
 */
juce::String formatPan (double pan);

/**
 * 미터 아래에 표시하는 숫자를 반환합니다.
 */
juce::String formatPeakDb (float gain);

} // namespace daw
