/**
 * 오프라인 렌더러입니다.
 *
 * 트랙마다 악기를 생성하고 연주 처리한 음표를 샘플 위치의 MIDI로 변환해 블록 단위로 렌더링합니다.
 * 렌더링한 트랙을 합쳐 오디오 파일(WAV, FLAC, Ogg, MP3)로 저장합니다.
 * 실시간 처리가 아니므로 블록 크기와 상관없이 결과가 같습니다.
 */
#pragma once

#include "analysis/Analysis.h"
#include "analysis/MixMeasure.h"
#include "composition/Composition.h"
#include "instruments/Registry.h"
#include "io/AudioFile.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mr
{

struct RenderOptions
{
    double sampleRate = 48000.0;

    /**
     * 비트 깊이
     *
     * WAV와 FLAC의 출력, 스템에 사용합니다.
     */
    int bitDepth = 24;
    AudioFileType fileType = AudioFileType::wav;

    /**
     * 품질
     *
     * Ogg 품질 0~10이나 MP3 kbps입니다. 0보다 작으면 기본값을 사용합니다.
     */
    int quality = -1;
    int blockSize = 512;
    std::optional<uint64_t> seed;

    /**
     * 명령줄 --registry로 지정한 레지스트리
     *
     * 뒤의 레지스트리가 앞의 레지스트리를 덮어씁니다.
     */
    std::vector<juce::File> registries;
    bool useDefaultRegistry = true;

    /**
     * 출력 파일
     *
     * 비어 있으면 파일을 저장하지 않습니다. 음량만 측정할 때 사용합니다.
     */
    juce::File output;
    std::optional<juce::File> stemsDir;

    /**
     * 스템을 저장할 트랙
     *
     * 비어 있지 않으면 이 트랙들의 스템만 저장하고 버스와 마스터의 스템은 저장하지 않습니다.
     */
    std::vector<std::string> stemTracks;

    /**
     * 트랙 스템을 페이더 앞에서 저장하는지 여부
     *
     * true이면 페이더와 밸런스 앞, 악기와 트랙 효과와 레이턴시 정렬 뒤의 소리를 저장합니다.
     */
    bool stemsPreFader = false;

    /**
     * 취소 플래그
     *
     * true가 되면 블록 사이에서 Failure("cancelled")를 던집니다.
     */
    const std::atomic<bool>* cancel = nullptr;

    /**
     * 진행률(0에서 1)
     *
     * 블록 처리가 0.9까지 차지합니다.
     */
    std::atomic<float>* progress = nullptr;

    /**
     * 측정 여부
     *
     * true이면 스템 파일 없이 트랙, 버스, 마스터마다 마디의 음량과 대역, 음표 머리의 음량을 측정합니다.
     */
    bool measure = false;

    /**
     * 플러그인 캐시
     *
     * 비어 있으면 기본 캐시를 사용합니다.
     */
    juce::File pluginCache;

    // 아래 두 옵션은 곡 전체를 렌더링한 뒤 출력만 자릅니다. 목표 LUFS 맞춤은 곡 전체를 기준으로 하고 스템은 늘 곡 전체입니다.

    /**
     * 반복 파일 출력 여부(metadata.loop)
     *
     * 처음부터 반복 끝까지 출력합니다.
     * 끝은 반복 시작 앞의 소리로 연결하고 반복 위치를 파일에 기록합니다.
     */
    bool loop = false;

    /**
     * 출력 범위(박 [시작, 끝))
     *
     * 시작부터 끝 뒤 rangeFadeSeconds까지 출력하고 그동안 음량을 줄입니다.
     */
    std::optional<std::pair<double, double>> range;
    double rangeFadeSeconds = 2.0;

    /**
     * 자른 뒤의 마지막 소리를 전달받는 콜백
     *
     * 영상에 음악을 입힐 때 사용합니다.
     * output이 비어 있어도 호출하고 렌더링하는 스레드에서 호출합니다.
     */
    std::function<void (const juce::AudioBuffer<float>& audio, double sampleRate)> onAudio;
};

struct TrackReport
{
    std::string name;

    /**
     * 곡에 적힌 악기 이름
     */
    std::string instrument;

    /**
     * 실제로 사용한 레지스트리 이름
     */
    std::string resolved;

    /**
     * 악기 설명(synth:piano 등)
     */
    std::string description;
    size_t notes = 0;

    /**
     * 악기와 트랙 효과의 레이턴시 합
     */
    int latencySamples = 0;

    /**
     * 들리는 트랙인지 여부
     *
     * 뮤트되었거나 다른 트랙의 솔로 때문에 빠지면 false이고 렌더링하지 않습니다.
     */
    bool audible = true;
    double peakDb = -1.0e9;
    double rmsDb = -1.0e9;
    std::string stem;
};

struct BusReport
{
    std::string name;
    double peakDb = -1.0e9;
    double rmsDb = -1.0e9;
    std::string stem;
};

struct NormalisationReport
{
    bool applied = false;
    double targetLufs = 0.0;
    double gainDb = 0.0;
    int passes = 0;
    bool limited = false;
};

struct LoopReport
{
    bool applied = false;
    double startBeat = 0.0, endBeat = 0.0;
    int64_t startSample = 0, endSample = 0;
    int crossfadeSamples = 0;
    double seamWindowSeconds = 0.0;

    /**
     * 이음매 차이
     *
     * 반복 끝 바로 앞과 반복 시작 바로 앞의 차이를 끝 쪽 음량에 대한 dB로 나타냅니다.
     * 두 소리가 같으면 -1e9입니다.
     */
    std::optional<double> seamDb;

    /**
     * 이음매를 비교한 창의 음량(RMS dBFS)
     */
    std::optional<double> seamLevelDb;
};

struct RangeReport
{
    bool applied = false;
    double startBeat = 0.0, endBeat = 0.0;
    double startSeconds = 0.0, endSeconds = 0.0, fadeSeconds = 0.0;
};

struct RenderReport
{
    /**
     * 저장한 오디오의 통계(자른 뒤, 인코딩 전)
     */
    AudioStats stats;
    std::string format = "wav";

    /**
     * Ogg 품질이나 MP3 kbps
     */
    int quality = 0;
    LoopReport loop;
    RangeReport range;
    NormalisationReport normalisation;
    std::vector<BusReport> buses;
    std::string masterStem;
    int bitDepth = 24;
    uint64_t seed = 0;
    std::string output;
    std::vector<TrackReport> tracks;
    std::vector<Diagnostic> warnings;

    /**
     * 측정 결과
     *
     * options.measure일 때 채웁니다.
     */
    MeasureReport measure;
    double renderSeconds = 0.0;

    /**
     * 플러그인 악기가 샘플을 읽기를 기다린 시간(악기 정의의 loadSeconds)
     */
    double pluginLoadWaitSeconds = 0.0;
};

/**
 * 렌더링에 사용할 레지스트리를 생성합니다.
 *
 * 기본 레지스트리, 곡의 instruments, 명령줄 --registry 순으로 읽습니다.
 */
Registry buildRegistry (const Composition& composition, const RenderOptions& options, Diagnostics& diagnostics);

/**
 * 연주 처리 전의 음표 끝과 render 설정으로 곡 길이를 추정합니다.
 *
 * validate가 사용합니다.
 */
double estimateDurationSeconds (const Composition& composition);

/**
 * 렌더링을 준비 단계와 실행 단계로 나눕니다.
 *
 * 준비 단계는 악기와 트랙 체인을 생성하고 플러그인 악기는 메시지 스레드에서 생성합니다.
 * 실행 단계는 어느 스레드에서나 한 번 실행합니다.
 * 준비 단계가 실패하면 Failure를 던집니다.
 */
class OfflineRender
{
public:
    OfflineRender (const Composition& composition, const RenderOptions& options);
    ~OfflineRender();
    OfflineRender (const OfflineRender&) = delete;
    OfflineRender& operator= (const OfflineRender&) = delete;

    RenderReport run();

private:
    struct State;
    std::unique_ptr<State> state_;
};

RenderReport renderComposition (const Composition& composition, const RenderOptions& options);

} // namespace mr
