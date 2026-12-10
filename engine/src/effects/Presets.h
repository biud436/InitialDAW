/**
 * 효과의 기본 프리셋입니다.
 *
 * 형식마다 id와 효과 객체를 둡니다.
 * 프리셋을 적용하면 곡에는 값이 그대로 남고 곡이 프리셋을 가리키지 않습니다.
 */
#pragma once

#include <juce_core/juce_core.h>

#include <string>
#include <vector>

namespace mr
{

struct EffectPreset
{
    std::string id;

    /**
     * "type"을 포함한 효과 객체
     */
    juce::var effect;
};

/**
 * 형식의 기본 프리셋 목록(화면 순서)을 반환합니다.
 *
 * 없으면 빈 목록을 반환합니다.
 */
const std::vector<EffectPreset>& effectPresets (const std::string& type);

/**
 * effect에 preset(같은 형식의 효과 객체)의 값을 적용합니다.
 *
 * 파라미터는 프리셋의 값으로 교체합니다.
 * 바이패스, 주석, 컴프레서의 사이드체인 키는 유지합니다.
 * 프리셋을 적용한 뒤에도 오토메이션을 둘 수 있는 파라미터의 오토메이션도 유지합니다.
 */
juce::var withPreset (const juce::var& effect, const juce::var& preset);

} // namespace mr
