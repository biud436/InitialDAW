/**
 * 악보의 음표를 연주된 음표로 변환합니다.
 *
 * 스윙, 악센트, 휴머나이즈(시드 고정), 레가토 겹침을 적용합니다.
 * 휴머나이즈의 난수는 음표의 내용(음높이와 박)과 트랙 이름에서 시드를 얻습니다.
 * 그래서 다른 음표를 수정해도 수정하지 않은 음표의 흔들림은 그대로입니다.
 */
#pragma once

#include "composition/Composition.h"
#include "instruments/Profile.h"
#include "timing/MeterMap.h"
#include "timing/TempoMap.h"

#include <cstdint>
#include <optional>
#include <string>
#include <map>
#include <vector>

namespace mr
{

struct ResolvedPerformance
{
    double timingHumanizeMs = 0.0;
    double velocityHumanize = 0.0;
    double noteLengthHumanize = 0.0;
    double legatoOverlapMs = 0.0;
    double swing = 0.0;
    double swingGrid = 0.5;
    std::vector<int> accentPattern;
    double accentGrid = 1.0;
    uint64_t humanizeSeed = 0;
};

/**
 * 곡 설정 위에 트랙 설정을 덮어 연주 설정을 결정합니다.
 *
 * seedOverride는 곡의 humanizeSeed만 교체합니다.
 * 트랙에 적은 시드는 그대로 둡니다.
 */
ResolvedPerformance resolvePerformance (const PerformanceSettings& composition, const PerformanceSettings& track,
                                        std::optional<uint64_t> seedOverride);

struct PerformedNote
{
    int pitch = 60;
    int velocity = 100;
    double startSec = 0.0;
    double endSec = 0.0;
    int channel = 1;
    std::string articulation;
    bool legato = false;
    size_t sourceIndex = 0;
};

struct PerformanceContext
{
    const TempoMap& tempo;
    double barBeats = 4.0;
    std::string trackName;
    int transpose = 0;

    /**
     * 악기 프로필
     *
     * 있으면 아티큘레이션을 해석하고 길이, 벨로시티, 레가토를 맞춥니다.
     */
    const InstrumentProfile* profile = nullptr;
    std::string trackArticulation;

    /**
     * 조옮김한 뒤의 건반에서 악기의 건반으로 가는 표(악기 정의의 keymap)
     */
    const std::map<int, int>* keymap = nullptr;

    /**
     * 박자 맵
     *
     * 있으면 강세 패턴을 마디마다 적용합니다. 박자가 바뀌는 곡에 사용합니다.
     */
    const MeterMap* meters = nullptr;
};

/**
 * 조옮김과 악기의 건반 변환을 거친 건반(0..127)을 반환합니다.
 */
int instrumentKey (int pitch, int transpose, const std::map<int, int>* keymap);

std::vector<PerformedNote> perform (const std::vector<Note>& notes, const ResolvedPerformance& settings,
                                    const PerformanceContext& context);

/**
 * 스윙을 적용해 이동한 박을 반환합니다.
 *
 * 테스트와 MIDI 내보내기가 사용합니다.
 */
double swingBeat (double beat, double swing, double grid);

} // namespace mr
