/**
 * 연주된 음과 컨트롤러 오토메이션을 샘플 위치의 MIDI 이벤트로 변환합니다.
 *
 * 아티큘레이션은 악기 프로필에 따라 키스위치(바뀔 때만), 프로그램 체인지, CC, SFZ 파일 채널로 변환합니다.
 * 같은 샘플 안의 순서는 컨트롤러와 프로그램 0, 노트 오프 1, 키스위치 2, 노트 온 3입니다.
 */
#pragma once

#include "composition/Composition.h"
#include "core/Diagnostics.h"
#include "instruments/LegatoLanes.h"
#include "instruments/Registry.h"
#include "performance/Performance.h"
#include "timing/TempoMap.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace mr
{

struct ScheduledEvent
{
    int64_t sample = 0;
    int priority = 0;
    size_t order = 0;
    juce::MidiMessage message;

    /**
     * 레가토로 연결한 음이 들리기 시작하는 샘플
     *
     * 미리 켠 음으로 넘어가기 시작하는 샘플이고 측정할 때 사용합니다.
     * 레가토로 연결한 음이 아니면 -1입니다.
     */
    int64_t heard = -1;

    /**
     * 앞당겨 켠 음이 들려야 하는 샘플
     *
     * 아티큘레이션 지연과 레가토 레인이 음을 앞당겨 켭니다.
     * 재생을 이 샘플 앞에서 시작하면 음을 다시 켭니다.
     * 앞당겨 켠 음이 아니면 -1입니다.
     */
    int64_t due = -1;
};

struct EventBuildContext
{
    const TempoMap& tempo;
    double sampleRate = 48000.0;
    const InstrumentDef& instrument;
    const TrackSpec& track;

    /**
     * 컨트롤러 오토메이션을 읽는 간격(ms)
     *
     * 이 간격으로 읽고 값이 바뀔 때 이벤트를 보냅니다.
     */
    double controlIntervalMs = 5.0;

    /**
     * 레가토 레인의 게인 출력
     *
     * 레가토 레인을 사용하면 레인마다의 게인 오토메이션을 여기에 기록합니다.
     */
    LaneGains* laneGains = nullptr;
};

/**
 * 트랙의 레가토 레인 수를 반환합니다.
 *
 * 레가토를 켰고 악기가 플러그인이나 내장 신스이고 모든 음표가 채널 1일 때만 레인을 사용합니다.
 * 그렇지 않으면 0을 반환합니다.
 */
int legatoLanes (const TrackSpec& track, const InstrumentDef& instrument);

/**
 * 아티큘레이션과 컨트롤러가 악기 프로필과 맞는지 확인합니다.
 *
 * validate와 render가 함께 사용합니다.
 */
void checkTrackAgainstInstrument (const TrackSpec& track, const InstrumentDef& instrument, Diagnostics& diagnostics);

/**
 * 음표의 아티큘레이션을 결정합니다.
 *
 * 음표, 트랙, 프로필 기본값 순으로 우선합니다.
 */
std::string resolveArticulation (const std::string& noteArticulation, const TrackSpec& track, const InstrumentProfile& profile);

std::vector<ScheduledEvent> buildTrackEvents (const std::vector<PerformedNote>& notes, const EventBuildContext& context);

} // namespace mr
