/**
 * Composition JSON의 모델과 파서입니다.
 *
 * 박(beat)은 MIDI 관례에 따라 언제나 4분음표 하나입니다.
 */
#pragma once

#include "core/Diagnostics.h"
#include "plugins/PluginSettings.h"
#include "notation/Key.h"
#include "timing/MeterMap.h"

#include <juce_core/juce_core.h>

#include <cstdint>
#include <map>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace mr
{

enum class CurveShape { linear, step, exponential, smooth };

struct AutomationPoint
{
    double beat = 0.0;
    double value = 0.0;

    /**
     * 이 포인트에서 다음 포인트까지의 모양
     */
    CurveShape curve = CurveShape::linear;
    bool operator== (const AutomationPoint& o) const noexcept { return beat == o.beat && value == o.value && curve == o.curve; }
};

struct AutomationLane
{
    /**
     * 포인트 목록(beat 오름차순)
     */
    std::vector<AutomationPoint> points;

    bool empty() const noexcept { return points.empty(); }
    double valueAt (double beat) const;
    bool operator== (const AutomationLane& o) const { return points == o.points; }
};

// 컨트롤러 번호입니다. 0..127은 CC이고 그 위는 특수 컨트롤러입니다.

/**
 * 피치 벤드 컨트롤러 번호
 *
 * 값은 -1..1이고 벤드 범위는 악기가 결정합니다.
 */
constexpr int kPitchBend = 128;

/**
 * 채널 애프터터치 컨트롤러 번호(값 0..127)
 */
constexpr int kAftertouch = 129;
std::string controllerName (int id);
std::optional<int> parseControllerName (const std::string& name);

/**
 * 오토메이션 모양의 이름(linear, step, exponential, smooth)을 읽습니다.
 */
std::optional<CurveShape> parseCurveShape (const std::string& name);

struct Note
{
    int pitch = 60;
    double startBeat = 0.0;
    double durationBeat = 1.0;
    int velocity = 100;
    int channel = 1;

    /**
     * 아티큘레이션
     *
     * 비어 있으면 트랙 기본값을 사용합니다.
     */
    std::string articulation;
    bool humanize = true;

    /**
     * 이 음표에서 부르는 음절(UTF-8)
     *
     * "-"는 앞 음절을 이어 부릅니다.
     * 소리에는 사용하지 않습니다.
     */
    std::string lyric;
};

/**
 * 가사를 이어 부르는 음표의 표시인지 반환합니다.
 */
inline bool isLyricExtension (const std::string& lyric) { return lyric == "-"; }

struct PerformanceSettings
{
    std::optional<double> timingHumanizeMs;
    std::optional<double> velocityHumanize;
    std::optional<double> noteLengthHumanize;
    std::optional<double> legatoOverlapMs;
    std::optional<double> swing;
    std::optional<double> swingGrid;
    std::optional<std::vector<int>> accentPattern;
    std::optional<double> accentGrid;
    std::optional<uint64_t> humanizeSeed;
};

struct MixerSettings
{
    double gainDb = 0.0;
    double pan = 0.0;
    bool mute = false;
    bool solo = false;

    /**
     * 페이더 오토메이션(automation.gainDb, dB)
     *
     * 있으면 gainDb 대신 사용합니다.
     */
    AutomationLane gainLane;

    /**
     * 밸런스 오토메이션(automation.pan, -1..1)
     *
     * 있으면 pan 대신 사용합니다.
     */
    AutomationLane panLane;

    // 아래 값은 채널이 속한 VCA에서 풀어 낸 값입니다. 곡을 읽을 때 resolveVcas가 채우고 채널의 JSON에는 저장하지 않습니다.
    double vcaDb = 0.0;
    bool vcaMute = false;

    /**
     * VCA의 automation.gainDb
     *
     * 있으면 vcaDb 대신 사용합니다.
     */
    AutomationLane vcaLane;

    double totalGainDb() const noexcept { return gainDb + vcaDb; }
    bool muted() const noexcept { return mute || vcaMute; }
};

/**
 * VCA입니다.
 *
 * 소리를 모으지 않고 속한 채널(트랙, 버스)의 페이더에 게인을 더하고 뮤트를 적용합니다.
 */
struct VcaSpec
{
    std::string name;
    double gainDb = 0.0;
    bool mute = false;
    AutomationLane gainLane;
    std::string path;
};

struct EffectSpec
{
    std::string type;

    /**
     * 효과 객체 전체(type, bypass, comment 포함)
     */
    juce::var params;
    bool bypass = false;
    std::string path;
};

struct SendSpec
{
    std::string bus;
    double levelDb = 0.0;
    bool preFader = false;

    /**
     * 센드 크기 오토메이션(automation.levelDb, dB)
     *
     * 있으면 levelDb 대신 사용합니다.
     */
    AutomationLane levelLane;
};

struct Composition;

/**
 * 채널의 vca 이름으로 찾은 VCA의 값을 MixerSettings의 vcaDb, vcaMute, vcaLane에 풀어 기록합니다.
 *
 * 곡을 읽을 때와 앱이 미리 듣기 전에 호출합니다.
 */
void resolveVcas (Composition& composition);

/**
 * 워프 마커입니다.
 *
 * 파일의 초 seconds가 클립 안의 박 beat에 놓입니다.
 * 박은 차이만 사용하고 클립의 offsetSeconds 위치가 startBeat입니다.
 */
struct WarpPoint
{
    double seconds = 0.0;
    double beat = 0.0;
    bool operator== (const WarpPoint& o) const { return seconds == o.seconds && beat == o.beat; }
};

/**
 * 클립의 피치 보정입니다.
 *
 * 측정한 음높이를 가까운 허용 음(반음, 또는 조나 스케일의 음)으로 끌어옵니다.
 */
struct PitchCorrection
{
    /**
     * 강도(0..1)
     *
     * 목표까지의 거리 가운데 이동하는 비율입니다.
     */
    double strength = 1.0;

    /**
     * 보정이 따라가는 시간
     *
     * 0이면 바로 따라가고 길수록 비브라토와 꾸밈이 남습니다.
     */
    double speedMs = 30.0;

    /**
     * 포먼트(목소리의 음색) 유지 여부
     */
    bool formant = true;

    /**
     * 조("A minor")
     *
     * 비어 있으면 scale과 root를 사용하고 둘 다 비어 있으면 반음마다 맞춥니다.
     */
    std::string key;

    /**
     * 스케일 id("dorian")
     */
    std::string scale;

    /**
     * 스케일의 근음("A")
     */
    std::string root;

    /**
     * 허용하는 음이름(0 = C)
     *
     * 곡을 읽을 때 채웁니다.
     */
    std::array<bool, 12> allowed {};
    bool operator== (const PitchCorrection& o) const
    {
        return strength == o.strength && speedMs == o.speedMs && formant == o.formant && key == o.key && scale == o.scale && root == o.root;
    }
};

/**
 * 오디오 음표 하나의 피치 편집입니다.
 *
 * 파일의 [seconds, +lengthSeconds)를 semitones만큼 이동합니다.
 * 느린 흔들림은 flatten만큼 평탄하게 하고 빠른 흔들림(비브라토)은 vibrato배로 변경합니다.
 */
struct PitchEdit
{
    double seconds = 0.0;
    double lengthSeconds = 0.0;
    double semitones = 0.0;

    /**
     * 평탄화 정도(0..1)
     */
    double flatten = 0.0;

    /**
     * 비브라토 배율(0..2)
     *
     * 1이면 그대로 둡니다.
     */
    double vibrato = 1.0;
    double endSeconds() const noexcept { return seconds + lengthSeconds; }
    bool operator== (const PitchEdit& o) const
    {
        return seconds == o.seconds && lengthSeconds == o.lengthSeconds && semitones == o.semitones && flatten == o.flatten && vibrato == o.vibrato;
    }
};

/**
 * 클립 소리의 노이즈 제거 설정입니다.
 *
 * 클립을 준비할 때 파일의 소리에 한 번 적용하고 캐시합니다.
 * 클릭 메우기, 전기 험 제거, 넓은 대역 노이즈 줄이기를 합니다.
 */
struct ClipRestore
{
    /**
     * 노이즈를 줄이는 양의 상한(dB, 0..40)
     *
     * 0이면 노이즈를 줄이지 않습니다.
     */
    double noiseDb = 0.0;

    /**
     * 노이즈 프로필을 측정하는 범위의 시작(파일의 초)
     *
     * 없으면 가장 조용한 10% 프레임을 사용합니다.
     */
    std::optional<double> profileSeconds;
    double profileLengthSeconds = 0.0;

    /**
     * 험 주파수
     *
     * 0이면 끄고 50이나 60이면 그 주변에서 측정합니다.
     * -1이면 둘 가운데에서 찾고 JSON에서는 "auto"입니다.
     */
    double humHz = 0.0;
    bool declick = false;
    bool active() const noexcept { return noiseDb > 0.0 || humHz != 0.0 || declick; }
    bool operator== (const ClipRestore& o) const
    {
        return noiseDb == o.noiseDb && profileSeconds == o.profileSeconds && profileLengthSeconds == o.profileLengthSeconds && humHz == o.humHz
               && declick == o.declick;
    }
};

/**
 * 클립 페이드의 모양입니다(t는 0..1).
 *
 * sine은 사인 제곱이고 마주 보는 두 페이드의 크기 합이 1입니다.
 * linear는 t입니다.
 * equalPower는 사인이고 마주 보는 두 페이드의 전력 합이 1입니다.
 * exponential은 -60 dB에서 0 dB까지 데시벨로 곧게 변하고 처음 값은 0입니다.
 */
enum class FadeShape { sine, linear, equalPower, exponential };
std::optional<FadeShape> parseFadeShape (const std::string& name);
const char* fadeShapeName (FadeShape shape);

/**
 * 오디오 트랙의 클립입니다.
 *
 * 곡의 박 위치에서 파일의 [offsetSeconds, +lengthSeconds)를 재생합니다.
 * 소리는 템포에 따라 늘거나 줄지 않습니다.
 */
struct AudioClip
{
    /**
     * 파일 경로
     *
     * 곡 파일의 폴더가 기준이고 절대 경로도 사용합니다.
     */
    std::string file;
    double startBeat = 0.0;
    double offsetSeconds = 0.0;

    /**
     * 길이(초)
     *
     * 없으면 파일 끝까지입니다.
     */
    std::optional<double> lengthSeconds;
    double gainDb = 0.0;
    double fadeInSeconds = 0.0;
    double fadeOutSeconds = 0.0;
    FadeShape fadeInShape = FadeShape::sine;
    FadeShape fadeOutShape = FadeShape::sine;

    /**
     * 뒤집기 여부
     *
     * 클립의 소리는 파일 전체를 거꾸로 돌린 소리입니다.
     * 클립의 모든 파일의 초(offsetSeconds, lengthSeconds, warp, pitchEdits, gainCurve)는 거꾸로 돌린 파일의 초이고 파일 끝에서 셉니다.
     */
    bool reverse = false;

    /**
     * 클립 안의 게인 곡선(데시벨)
     *
     * 포인트의 beat 항목이 파일의 초입니다.
     * 곡선 밖은 끝 포인트의 값이고 gainDb에 더합니다.
     */
    AutomationLane gainCurve;

    // 아래 값은 타임 스트레치와 피치 시프트입니다. offsetSeconds와 lengthSeconds는 늘 파일의 초입니다.

    /**
     * 파일의 템포
     *
     * 파일의 한 박이 곡의 한 박에 놓이도록 늘이고 곡의 템포를 따릅니다.
     */
    std::optional<double> sourceBpm;

    /**
     * 소리 길이의 배수
     *
     * sourceBpm이 없을 때 사용합니다.
     */
    double stretch = 1.0;

    /**
     * 음높이 이동(반음)
     *
     * 길이는 그대로 둡니다.
     */
    double pitchSemitones = 0.0;

    /**
     * 워프 마커(둘 이상, 초와 박이 함께 오름차순)
     *
     * 마커 사이를 곡의 박에 맞춰 늘입니다.
     * 마커 밖은 sourceBpm을 사용하고 없으면 가장 가까운 마커 사이의 빠르기를 사용합니다.
     */
    std::vector<WarpPoint> warp;

    /**
     * 워프 방식이 slice인지 여부
     *
     * stretch는 음높이를 유지하며 마커 사이를 늘이고 줄입니다.
     * slice는 마커마다 잘라 그 위치에서 원래 빠르기로 재생해 타악기의 어택을 유지합니다.
     */
    bool warpSlices = false;
    std::optional<PitchCorrection> pitchCorrection;

    /**
     * 오디오 음표마다의 피치 편집
     *
     * 파일의 초를 사용하고 시작 순서이며 서로 겹치지 않습니다.
     */
    std::vector<PitchEdit> pitchEdits;

    /**
     * 노이즈, 험, 클릭 줄이기
     *
     * 다른 처리보다 먼저 파일의 소리에 적용합니다.
     */
    std::optional<ClipRestore> restore;

    /**
     * 들리지 않는 클립인지 여부
     *
     * 겹쳐 녹음한 테이크 가운데 선택하지 않은 클립입니다.
     */
    bool muted = false;
    std::string path;

    bool stretched() const noexcept
    {
        return sourceBpm.has_value() || stretch != 1.0 || pitchSemitones != 0.0 || ! warp.empty() || pitchCorrection.has_value() || ! pitchEdits.empty();
    }
    bool operator== (const AudioClip& o) const
    {
        return file == o.file && startBeat == o.startBeat && offsetSeconds == o.offsetSeconds && lengthSeconds == o.lengthSeconds
               && gainDb == o.gainDb && fadeInSeconds == o.fadeInSeconds && fadeOutSeconds == o.fadeOutSeconds && fadeInShape == o.fadeInShape
               && fadeOutShape == o.fadeOutShape && reverse == o.reverse && gainCurve == o.gainCurve && sourceBpm == o.sourceBpm
               && stretch == o.stretch && pitchSemitones == o.pitchSemitones && warp == o.warp && warpSlices == o.warpSlices
               && pitchCorrection == o.pitchCorrection && pitchEdits == o.pitchEdits && restore == o.restore && muted == o.muted;
    }
    bool operator!= (const AudioClip& o) const { return ! (*this == o); }
};

/**
 * 아티큘레이션 하나의 지연(ms)입니다.
 *
 * 한 값이나 건반마다의 표입니다.
 * 표에 없는 건반은 가장 가까운 건반의 값을 사용합니다.
 */
struct ArticulationDelay
{
    double ms = 0.0;
    std::map<int, double> keys;

    double at (int pitch) const;

    /**
     * 가장 늦은 값을 반환합니다.
     *
     * 곡 끝에서 소리가 잘리지 않게 할 때 사용합니다.
     */
    double latest() const;
    bool operator== (const ArticulationDelay&) const = default;
};

/**
 * 레가토 연결 설정입니다.
 *
 * 레가토 아티큘레이션이 없는 악기를 트랙 안에서 둘 이상(레인) 생성해 이어지는 음표를 번갈아 울리고 겹쳐 넘깁니다.
 * 다음 음표는 쉬는 레인에서 미리 켜 두었다가 박 주변의 fadeMs에 걸쳐 앞 음표와 전환합니다.
 * 쉼 뒤의 첫 음표와 같은 음높이의 음표는 연결하지 않고 새로 칩니다.
 */
struct LegatoSettings
{
    /**
     * 레인 수(2..4)
     *
     * 0이면 끕니다.
     */
    int lanes = 0;

    /**
     * 전환 길이
     *
     * 박을 가운데에 둡니다.
     */
    double fadeMs = 160.0;

    /**
     * 다음 음표를 아티큘레이션 지연보다 더 먼저 켜는 시간
     *
     * 소리가 다 올라온 뒤에 전환합니다.
     */
    double preMs = 500.0;

    /**
     * 연결 간격
     *
     * 앞 음표의 끝과 다음 음표의 시작 사이가 이 값 안이면 연결합니다.
     */
    double gapMs = 80.0;

    /**
     * 연결하는 아티큘레이션
     *
     * 비어 있으면 악기의 기본 아티큘레이션을 사용합니다.
     */
    std::vector<std::string> articulations;

    bool enabled() const noexcept { return lanes >= 2; }
    bool operator== (const LegatoSettings&) const = default;
};

struct TrackSpec
{
    std::string name;
    std::string instrument;
    std::string articulation;
    int transpose = 0;

    /**
     * 트랙 지연(ms)
     *
     * 음표와 컨트롤러를 이만큼 늦추고 음수이면 앞당깁니다.
     * 소리가 늦게 올라오는 악기를 박에 맞출 때 사용합니다.
     * 오디오 클립은 이동하지 않습니다.
     */
    double delayMs = 0.0;

    /**
     * 아티큘레이션마다의 지연(ms, 한 값이나 건반마다)
     *
     * 악기 정의의 아티큘레이션 delayMs를 덮어씁니다.
     * 그 아티큘레이션의 음표만 이동하고 오토메이션은 delayMs만 따릅니다.
     */
    std::map<std::string, ArticulationDelay> articulationDelayMs;
    LegatoSettings legato;
    std::vector<Note> notes;

    /**
     * 클립 목록
     *
     * 악기가 audio인 트랙에서 사용하고 박 오름차순이 아니어도 됩니다.
     */
    std::vector<AudioClip> clips;
    std::map<int, AutomationLane> automation;
    PerformanceSettings performance;
    MixerSettings mixer;
    bool mixerSpecified = false;
    std::vector<EffectSpec> effects;
    std::vector<SendSpec> sends;

    /**
     * 페이더 뒤의 소리를 보낼 버스(서브그룹)
     *
     * 비어 있으면 마스터로 보냅니다.
     */
    std::string output;

    /**
     * 속한 VCA의 이름
     *
     * 비어 있으면 VCA가 없습니다.
     */
    std::string vca;

    /**
     * 트랙 보기의 폴더 이름
     *
     * 비어 있으면 폴더 밖에 있습니다.
     * 소리에는 사용하지 않습니다.
     */
    std::string folder;

    /**
     * 악보 파트 이름
     *
     * 같은 이름의 트랙을 악보의 한 파트로 묶고 트랙마다 보표 하나를 둡니다(피아노의 두 손).
     * 소리에는 사용하지 않습니다.
     */
    std::string scorePart;

    /**
     * 화면의 트랙 색("#rrggbb")
     *
     * 비어 있으면 앱이 순서에 따라 지정합니다.
     * 소리에는 사용하지 않습니다.
     */
    std::string colour;

    /**
     * 플러그인 설정
     *
     * 악기가 플러그인이면 레지스트리 설정 뒤에 적용합니다.
     */
    PluginSettings plugin;

    /**
     * 내장 신스 값
     *
     * 악기가 내장 신스이면 레지스트리의 parameters 뒤에 프리셋 값을 덮어씁니다.
     */
    std::map<std::string, double> synth;
    std::string path;
};

struct BusSpec
{
    std::string name;

    /**
     * 속한 VCA의 이름
     *
     * 비어 있으면 VCA가 없습니다.
     */
    std::string vca;
    MixerSettings mixer;
    std::vector<EffectSpec> effects;
    std::string path;
};

struct MasterSpec
{
    MixerSettings mixer;
    bool mixerSpecified = false;
    std::vector<EffectSpec> effects;
    std::optional<double> targetLufs;
};

struct TempoPoint
{
    double beat = 0.0;
    double bpm = 120.0;

    /**
     * 다음 포인트까지 bpm을 선형으로 변경하는지 여부
     */
    bool ramp = false;
};

struct RenderSpec
{
    std::optional<double> endBeat;
    double tailSeconds = 2.0;
    double fadeOutSeconds = 0.0;
};

/**
 * 게임에서 반복할 반복 구간(metadata.loop)입니다.
 *
 * 끝 박에서 시작 박으로 돌아갑니다.
 */
struct LoopSpec
{
    double startBeat = 0.0;
    double endBeat = 0.0;
};

/**
 * 마커(최상위 markers)입니다.
 *
 * 소리에는 사용하지 않습니다.
 */
struct Marker
{
    double beat = 0.0;
    std::string name;
};

/**
 * 곡에 붙인 영상(최상위 video)입니다.
 *
 * 소리에는 사용하지 않습니다.
 * 영상의 0초가 곡의 offsetSeconds초에 놓입니다.
 * 음수이면 영상의 앞부분이 곡의 시작보다 앞으로 나갑니다.
 */
struct VideoSpec
{
    /**
     * 영상 파일 경로
     *
     * 곡 파일의 폴더가 기준이고 절대 경로도 사용합니다.
     */
    std::string file;
    double offsetSeconds = 0.0;
};

struct Composition
{
    std::string title;
    std::optional<LoopSpec> loop;

    /**
     * 마커 목록(박 오름차순)
     */
    std::vector<Marker> markers;
    std::optional<VideoSpec> video;
    std::vector<TempoPoint> tempo;

    /**
     * 처음 박자의 한 마디 박 수
     */
    int beatsPerBar = 4;
    int beatUnit = 4;

    /**
     * 곡 중간의 박자 변경(박 오름차순)
     */
    std::vector<MeterChange> meterChanges;

    /**
     * 처음 조("key": "Bb minor")
     *
     * 없으면 악보가 음표로 추정합니다.
     */
    std::optional<KeySignature> key;

    /**
     * 곡 중간의 조 변경(마디선, 박 오름차순)
     */
    std::vector<KeyChange> keyChanges;
    PerformanceSettings performance;
    std::vector<juce::File> registries;
    struct InlineInstruments
    {
        /**
         * 이름에서 악기 정의로 대응하는 표
         *
         * 레지스트리 파일의 instruments와 같은 모양입니다.
         */
        juce::var table;
        std::string path;
    };

    /**
     * 곡 안의 악기 정의
     *
     * 파일 레지스트리 뒤에 읽습니다.
     */
    std::vector<InlineInstruments> inlineInstruments;
    std::vector<TrackSpec> tracks;
    std::vector<BusSpec> buses;
    std::vector<VcaSpec> vcas;
    MasterSpec master;
    RenderSpec render;
    juce::File sourceFile;

    /**
     * 처음 박자의 한 마디 길이(4분음표 박)를 반환합니다.
     *
     * 박자가 바뀌는 곡은 meters()로 셉니다.
     */
    double barBeats() const noexcept { return beatsPerBar * 4.0 / beatUnit; }
    MeterMap meters() const { return MeterMap (beatsPerBar, beatUnit, meterChanges); }
};

struct ParseResult
{
    /**
     * 읽은 곡
     *
     * 오류가 없을 때만 채웁니다.
     */
    std::optional<Composition> composition;

    /**
     * 부분적으로 읽은 곡
     *
     * JSON을 읽었으면 오류가 있어도 채웁니다. validate가 악기 이름까지 검사할 때 사용합니다.
     */
    std::optional<Composition> partial;
    Diagnostics diagnostics;
};

ParseResult parseComposition (const juce::String& text, const juce::File& sourceFile);

/**
 * beat 위치의 조를 반환합니다.
 *
 * 곡에 적힌 key와 keyChanges만 사용하고 없으면 nullopt를 반환합니다.
 * 적히지 않은 조를 추정하지 않습니다.
 */
std::optional<KeySignature> keyAt (const Composition& composition, double beat);

/**
 * 곡의 영상 파일을 반환합니다.
 *
 * video.file을 곡 파일의 폴더 기준으로 해석하고 영상이 없으면 빈 File을 반환합니다.
 */
juce::File videoFileOf (const Composition& composition);

/**
 * 오토메이션 하나를 읽습니다.
 *
 * 값은 포인트 {beat, value, curve}의 배열이고 박은 오름차순, 값은 [lo, hi]입니다.
 * 컨트롤러, 효과 파라미터, 센드가 함께 사용합니다.
 */
AutomationLane readAutomationLane (const juce::var& value, const std::string& path, double lo, double hi, Diagnostics& diagnostics);
ParseResult loadComposition (const juce::File& file);

/**
 * juce::JSON의 오류 문구를 "invalid JSON at line L, column C: ..."로 변환합니다.
 */
std::string describeJsonError (const juce::String& juceMessage);

/**
 * 음이름을 MIDI 번호로 변환합니다(C4 = 60).
 *
 * "F#3", "Bb2", "c-1"을 입력받습니다.
 */
std::optional<int> parseNoteName (const std::string& name);

} // namespace mr
