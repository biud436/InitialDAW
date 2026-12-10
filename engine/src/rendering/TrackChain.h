/**
 * 트랙 하나의 신호 체인입니다.
 *
 * 악기, 연주 처리한 이벤트, 표현 단계, 트랙 효과, 페이더, 센드로 이루어집니다.
 * 오프라인 렌더러와 실시간 재생기가 같은 함수로 체인을 생성합니다.
 * 그래서 두 결과가 달라지지 않습니다.
 */
#pragma once

#include "composition/Composition.h"
#include "core/Diagnostics.h"
#include "effects/Automation.h"
#include "effects/Effects.h"
#include "instruments/Registry.h"
#include "mixer/Mixer.h"
#include "rendering/EventBuilder.h"
#include "rendering/Expression.h"
#include "timing/TempoMap.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mr
{

struct TrackChainOptions
{
    double sampleRate = 48000.0;
    int blockSize = 512;

    /**
     * 곡이나 명령줄의 시드
     *
     * 트랙 이름과 섞어 사용합니다.
     */
    uint64_t seed = 0;

    /**
     * 명령줄 --seed
     *
     * 연주 처리의 시드를 덮어씁니다.
     */
    std::optional<uint64_t> seedOverride;
    juce::File pluginCache;
    bool realtime = false;
};

struct TrackSend
{
    size_t bus = 0;
    float gain = 1.0f;
    bool preFader = false;

    /**
     * 센드 크기 오토메이션(automation.levelDb, dB)
     *
     * 있으면 gain 대신 사용합니다.
     */
    SampleLane level;
};

/**
 * 센드 하나를 생성합니다.
 *
 * 오토메이션이 있으면 tempo를 복사해 둡니다.
 */
TrackSend makeTrackSend (const SendSpec& send, size_t bus, const TempoMap& tempo, double sampleRate);

/**
 * source의 [sourceStart, +n)을 센드 크기만큼 destination의 [destStart, +n)에 더합니다.
 *
 * position은 정렬된 신호에서 source의 첫 샘플이 곡의 몇 번째 샘플인지 나타냅니다.
 * 오토메이션이 있는 센드만 position을 사용합니다.
 */
void addSend (juce::AudioBuffer<float>& destination, int destStart, const juce::AudioBuffer<float>& source, int sourceStart, int n,
              const TrackSend& send, BlockPosition position);

/**
 * 곡 위치 position에서 센드의 게인을 반환합니다.
 *
 * 오토메이션이 없으면 고정값을 반환합니다.
 */
float sendGainAt (const TrackSend& send, int64_t position);

/**
 * 음표와 컨트롤러 오토메이션에서 생성하는 부분입니다.
 *
 * 연주 처리한 이벤트와 표현 단계를 담습니다.
 * 편집하면 이 부분만 새로 생성합니다.
 */
struct TrackContent
{
    /**
     * 트랙 설정
     *
     * 표현 단계가 이 안의 오토메이션을 가리키므로 생성한 뒤 이동하지 않습니다.
     */
    TrackSpec spec;
    std::vector<ScheduledEvent> events;

    /**
     * 레가토 레인의 게인
     *
     * 레인이 없으면 비어 있습니다.
     */
    LaneGains laneGains;
    ExpressionStage expression;
    size_t notes = 0;
    double lastNoteEndSec = 0.0;

    /**
     * 앞당겨 켠 음이 들려야 하는 샘플보다 가장 많이 앞선 샘플 수
     */
    int64_t maxLead = 0;
};

struct TrackChain
{
    const TrackSpec* spec = nullptr;
    CreatedInstrument created;
    std::unique_ptr<TrackContent> content;
    int instrumentLatency = 0;

    /**
     * 악기와 트랙 효과의 레이턴시 합
     */
    int latency = 0;
    float instrumentGain = 1.0f;
    ChannelGains fader;

    /**
     * 페이더 오토메이션(mixer.automation)
     *
     * 비어 있으면 fader를 사용합니다.
     */
    FaderLanes faderLanes;
    std::vector<TrackSend> sends;
    EffectChain effects;
    std::vector<Diagnostic> warnings;
};

/**
 * 트랙 체인을 생성합니다.
 *
 * 악기를 생성할 수 없거나 트랙이 악기 프로필과 맞지 않으면 Failure를 던집니다.
 */
TrackChain buildTrackChain (const Composition& composition, const TrackSpec& track, const Registry& registry,
                            const TempoMap& tempo, const std::map<std::string, size_t>& busIndex, const TrackChainOptions& options);

/**
 * track의 음표와 오토메이션으로 트랙 내용을 생성합니다.
 *
 * 트랙이 악기 프로필과 맞지 않으면 Failure를 던집니다.
 * 경고는 warnings에 추가합니다.
 */
std::unique_ptr<TrackContent> buildTrackContent (const Composition& composition, const TrackSpec& track, const InstrumentDef& instrument,
                                                 const TempoMap& tempo, const TrackChainOptions& options,
                                                 std::vector<Diagnostic>& warnings);

/**
 * 트랙을 처리할 순서를 반환합니다.
 *
 * 사이드체인 키 트랙은 그 키를 사용하는 트랙보다 먼저 처리합니다.
 * 조건이 같으면 원래 순서를 유지합니다.
 */
std::vector<size_t> trackProcessOrder (const Composition& composition);

/**
 * 트랙 효과의 사이드체인 키를 컴프레서 위치의 소리에 맞춥니다.
 *
 * 트랙의 레이턴시(latency)도 다시 계산합니다.
 * 키는 키 트랙의 정렬 전 신호입니다.
 * chains는 곡의 트랙 순서이고 nullptr은 생성하지 않은 트랙입니다. 그런 트랙의 키는 무음이고 레이턴시는 0입니다.
 */
void alignTrackSidechains (const Composition& composition, const std::vector<TrackChain*>& chains);

/**
 * 곡이 끝나는 시각(초, 꼬리 앞)을 반환합니다.
 *
 * 마지막 음표의 끝과 컨트롤러 오토메이션의 마지막 포인트 가운데 늦은 쪽을 사용합니다.
 * render.endBeat가 있으면 그 박을 사용합니다.
 */
double songEndSeconds (const Composition& composition, const TempoMap& tempo, double lastNoteEndSec,
                       std::vector<Diagnostic>* warnings = nullptr);

} // namespace mr
