/**
 * 악기 프로필입니다.
 *
 * 아티큘레이션을 전환하는 방법, 컨트롤러를 처리하는 주체, 다이내믹스를 표현하는 방법을 담습니다.
 * 악기마다 방식이 다르므로 코드에 고정하지 않고 레지스트리에 적습니다.
 */
#pragma once

#include "core/Diagnostics.h"

#include <juce_core/juce_core.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace mr
{

struct ArticulationDef
{
    std::string name;

    /**
     * 키스위치 건반
     *
     * 이 건반을 눌러 아티큘레이션을 전환하고 아티큘레이션이 바뀔 때만 보냅니다.
     */
    std::optional<int> keyswitch;
    int keyswitchVelocity = 100;

    /**
     * 이 아티큘레이션의 SFZ 파일(sfz)
     *
     * 별도 악기로 불러와 음표를 보냅니다.
     */
    juce::File file;

    /**
     * 프로그램 체인지
     */
    std::optional<int> program;

    /**
     * 음표 앞에 보낼 CC 번호와 값
     */
    std::vector<std::pair<int, int>> ccs;

    /**
     * 길이 배율(스타카토 0.4 등)
     */
    double lengthFactor = 1.0;
    int velocityOffset = 0;

    /**
     * 음표를 겹쳐 연결하는지 여부
     *
     * 겹치는 길이는 performance.legatoOverlapMs이고 없으면 40ms입니다.
     */
    bool legato = false;

    /**
     * 이 아티큘레이션의 음표를 이동하는 시간(ms)
     *
     * 소리가 늦게 올라오면 음수입니다.
     * 트랙의 articulationDelayMs가 이 값을 덮어씁니다.
     */
    double delayMs = 0.0;
};

/**
 * 컨트롤러를 처리하는 방식입니다.
 *
 * native는 MIDI로 악기에 보냅니다.
 * engine은 엔진이 처리합니다(cc7, cc11은 게인, cc10은 밸런스, 다이내믹스 컨트롤러는 게인과 밝기).
 * both는 두 방식을 모두 적용하고 ignore는 버립니다.
 */
enum class ControllerMode { native, engine, both, ignore };

struct DynamicsSpec
{
    /**
     * 다이내믹스를 결정하는 CC
     */
    int controller = 1;

    /**
     * 값 0과 127의 게인
     */
    double gainDbLow = -24.0, gainDbHigh = 0.0;

    /**
     * 값 0과 127의 저역 통과 차단 주파수
     */
    std::optional<double> brightnessLowHz, brightnessHighHz;

    /**
     * 함께 울릴 벨로시티 층(sfz)
     *
     * 각 음표를 이 벨로시티들로 함께 울리고 다이내믹스 값으로 크로스페이드합니다.
     */
    std::vector<int> layers;
};

struct InstrumentProfile
{
    std::map<std::string, ArticulationDef> articulations;
    std::string defaultArticulation;

    /**
     * 컨트롤러마다의 처리 방식
     *
     * 적지 않은 컨트롤러는 defaultMode()를 따릅니다.
     */
    std::map<int, ControllerMode> controllers;
    DynamicsSpec dynamics;

    ControllerMode modeFor (int controller, const std::string& instrumentType) const;
    static ControllerMode defaultMode (int controller, const std::string& instrumentType, int dynamicsController);
};

std::string controllerModeName (ControllerMode m);

/**
 * 엔진이 처리하는 컨트롤러인지 판단합니다.
 *
 * cc7, cc10, cc11, 다이내믹스 컨트롤러가 해당합니다.
 */
bool engineCanHandle (int controller, const InstrumentProfile& profile);

} // namespace mr
