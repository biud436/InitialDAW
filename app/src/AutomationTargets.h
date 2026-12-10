/**
 * 오토메이션을 지정할 수 있는 대상을 정의합니다.
 *
 * 대상은 컨트롤러, 페이더와 밸런스, 센드 크기, 효과 파라미터입니다.
 * 대상의 키는 엔진의 mr::trackAutomationLanes와 같습니다.
 * 피아노 롤의 오토메이션 레인은 대상마다 값의 범위와 눈금, 표기를 여기에서 가져옵니다.
 */
#pragma once

#include "composition/Composition.h"
#include "effects/Effects.h"

#include <juce_core/juce_core.h>

#include <optional>
#include <string>
#include <vector>

namespace daw
{

struct LaneTarget
{
    /**
     * 값의 눈금
     *
     * fader는 믹서의 dB 눈금입니다.
     */
    enum class Scale { linear, logarithmic, fader };
    enum class Group { controller, mixer, send, effect, song };

    std::string key;
    juce::String label;
    Group group = Group::controller;
    double minimum = 0.0, maximum = 127.0, defaultValue = 100.0;
    Scale scale = Scale::linear;

    /**
     * 컨트롤러 번호
     *
     * 컨트롤러 대상일 때만 사용합니다.
     */
    int controller = -1;

    /**
     * 효과 파라미터의 설명
     *
     * 효과 파라미터 대상일 때만 값이 있습니다.
     */
    std::optional<mr::EffectParameter> parameter;

    /**
     * 값을 화면 높이 0..1로 변환합니다.
     */
    double toNorm (double value) const;
    double fromNorm (double norm) const;
    double round (double value) const;
    juce::String format (double value) const;
};

/**
 * 곡 전체의 템포 대상을 반환합니다.
 *
 * 키는 "tempo"이고 단위는 BPM입니다.
 * 눈금은 곡의 가장 느린 템포보다 40 BPM 아래부터 가장 빠른 템포보다 40 BPM 위까지입니다.
 * 오토메이션의 모양은 계단과 직선(램프)만 사용합니다.
 */
LaneTarget tempoTarget (const std::vector<mr::TempoPoint>& tempo);

/**
 * 템포 포인트를 오토메이션 레인으로 변환합니다.
 *
 * ramp인 포인트는 직선으로, 나머지 포인트는 계단으로 변환합니다.
 */
mr::AutomationLane tempoLane (const std::vector<mr::TempoPoint>& tempo);

/**
 * 오토메이션 레인을 템포 포인트로 변환합니다.
 *
 * 같은 박에 포인트가 여럿이면 뒤의 포인트를 사용합니다.
 * 첫 포인트는 0 박에 놓습니다.
 */
std::vector<mr::TempoPoint> tempoPoints (const mr::AutomationLane& lane);

/**
 * 트랙이 속한 VCA의 게인 대상을 반환합니다.
 *
 * 키는 "vca"이고 값은 곡의 vcas에 저장합니다.
 * 트랙이 VCA에 속하면 이 대상은 항상 오토메이션 레인 목록에 있습니다.
 */
LaneTarget vcaTarget (const mr::VcaSpec& vca);
const mr::VcaSpec* vcaOf (const mr::Composition& composition, const mr::TrackSpec& track);

/**
 * 트랙에서 선택할 수 있는 오토메이션 대상 목록을 반환합니다.
 *
 * 목록에는 컨트롤러 몇 개, 페이더, 밸런스, 센드마다의 대상이 들어갑니다.
 * 효과마다 오토메이션을 지정할 수 있는 파라미터도 들어갑니다.
 */
std::vector<LaneTarget> automationTargets (const mr::TrackSpec& track);
std::optional<LaneTarget> automationTarget (const mr::TrackSpec& track, const std::string& key);

/**
 * 트랙에 이미 오토메이션이 있는 대상 목록을 반환합니다.
 *
 * 목록은 컨트롤러, 믹서, 센드, 효과 순서입니다.
 */
std::vector<LaneTarget> automatedTargets (const mr::TrackSpec& track);

} // namespace daw
