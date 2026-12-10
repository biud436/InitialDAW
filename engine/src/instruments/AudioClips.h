/**
 * 오디오 트랙의 클립 재생입니다.
 *
 * 소리는 곡 위치(샘플)만의 함수이므로 탐색, 반복, 오프라인 렌더링이 같은 샘플을 냅니다.
 * 파일은 메시지 스레드에서 한 번 읽어 렌더링 샘플레이트의 스테레오로 변환해 두고 같은 파일은 공유합니다.
 * 오디오 스레드는 읽기만 합니다.
 */
#pragma once

#include "composition/Composition.h"
#include "composition/Groove.h"
#include "core/Handoff.h"
#include "dsp/Restore.h"
#include "instruments/Instrument.h"
#include "timing/TempoMap.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace mr
{

struct AudioFileInfo
{
    double sampleRate = 0.0;
    int64_t frames = 0;
    int channels = 0;
    double seconds() const noexcept { return sampleRate > 0.0 ? (double) frames / sampleRate : 0.0; }
};

/**
 * 오디오 파일의 헤더만 읽어 정보를 반환합니다(WAV, AIFF, FLAC, Ogg Vorbis, MP3).
 *
 * 읽을 수 없으면 nullopt를 반환합니다.
 */
std::optional<AudioFileInfo> audioFileInfo (const juce::File& file);

/**
 * 오디오 파일로 읽을 수 있는 확장자인지 판단합니다.
 */
bool isAudioFileName (const juce::String& name);
juce::File clipFile (const AudioClip& clip, const juce::File& songFolder);

/**
 * 클립이 소리를 내는 길이(초)를 반환합니다.
 *
 * lengthSeconds가 있으면 그 값이고 없으면 파일 끝까지입니다.
 * 파일을 읽을 수 없으면 lengthSeconds나 0을 반환합니다.
 */
double clipLengthSeconds (const AudioClip& clip, const juce::File& songFolder);

/**
 * 클립이 끝나는 곡 위치(초)를 반환합니다.
 *
 * 타임 스트레치한 클립은 늘어난 길이를 사용합니다.
 */
double clipEndSeconds (const AudioClip& clip, const TempoMap& tempo, const juce::File& songFolder);
// 아래 두 함수는 곡의 초를 파일의 초(offsetSeconds 포함)로 변환하고 그 반대로도 변환합니다.
// 타임 스트레치하지 않은 클립은 곡과 파일의 빠르기가 같습니다.
// sourceBpm이 있으면 클립의 시작 박에서 곡의 박을 세어 파일의 박(60/sourceBpm초)으로 변환하고 stretch가 있으면 그 배수로 나눕니다.
// 워프 마커가 있으면 마커 사이를 곡의 박으로 연결하고 파일의 offsetSeconds가 곡의 startBeat에 놓입니다.
double clipSourceAt (const AudioClip& clip, const TempoMap& tempo, double songSeconds);
double clipSongSecondsAt (const AudioClip& clip, const TempoMap& tempo, double sourceSeconds);
// 아래 두 함수는 워프의 박과 파일의 초를 변환합니다.
// 마커가 둘보다 적으면 sourceBpm의 박을 사용하고 sourceBpm도 없으면 초를 그대로 사용합니다.
double warpBeatAt (const AudioClip& clip, double sourceSeconds);
double warpSecondsAt (const AudioClip& clip, double beat);

// 아래 함수는 워프 마커를 편집합니다.
// 편집하지 않은 마커는 곡의 같은 박에 남고 클립 머리의 박이 바뀌면 startBeat를 이동합니다.

/**
 * sourceSeconds에 현재 위치 그대로의 워프 마커를 추가합니다.
 *
 * 마커가 없으면 클립의 양 끝에도 추가하고 고정 stretch를 마커로 변환합니다.
 */
AudioClip withWarpMarkerAdded (const AudioClip& clip, const TempoMap& tempo, double lengthSeconds, double sourceSeconds);

/**
 * index의 워프 마커를 클립 안의 박 beat로 이동합니다.
 *
 * 이동 범위는 이웃 마커 사이로 제한합니다.
 * 곡의 박은 startBeat + beat - warpBeatAt (offsetSeconds)입니다.
 */
AudioClip withWarpMarkerMoved (const AudioClip& clip, size_t index, double beat);

/**
 * index의 워프 마커를 삭제합니다.
 *
 * 마커가 둘보다 적게 남으면 마커를 모두 삭제합니다.
 */
AudioClip withWarpMarkerRemoved (const AudioClip& clip, size_t index);

/**
 * 워프 마커가 놓인 곡의 박을 반환합니다.
 */
double warpMarkerSongBeat (const AudioClip& clip, size_t index);

/**
 * 오디오 퀀타이즈의 설정입니다.
 *
 * 오디오 퀀타이즈는 어택(파일의 초)을 곡의 격자로 끌어오는 워프 마커를 생성합니다.
 * 클립의 양 끝은 제자리에 둡니다.
 * 같은 격자 위치로 가는 어택은 가까운 하나만 이동하고 이웃 마커 사이가 4배 넘게 늘거나 줄면 그 어택은 이동하지 않습니다.
 */
struct AudioQuantizeOptions
{
    /**
     * 격자(박)
     */
    double grid = 0.25;

    /**
     * 강도(0..1)
     */
    double strength = 1.0;

    /**
     * 스윙(0..1)
     *
     * 둘째 격자 칸을 늦추고 1이면 grid/3입니다.
     */
    double swing = 0.0;

    /**
     * 그루브
     *
     * 있으면 격자와 스윙 대신 그루브의 위치로 이동합니다.
     */
    std::optional<Groove> groove;
};
std::vector<WarpPoint> quantizedWarp (const AudioClip& clip, const TempoMap& tempo, double lengthSeconds, const std::vector<double>& onsets,
                                      const AudioQuantizeOptions& options);

/**
 * 타임 스트레치와 피치 시프트를 사용할 수 있는지 반환합니다.
 *
 * Signalsmith Stretch와 함께 빌드했으면 true입니다.
 */
bool clipStretchAvailable();

/**
 * 페이드 모양의 게인을 반환합니다.
 *
 * t는 0..1이고 0이 무음입니다.
 */
float fadeGain (FadeShape shape, double t);

/**
 * 파일 전체를 sampleRate의 스테레오로 읽습니다.
 *
 * 모노는 두 채널에 같은 소리를 둡니다.
 * 같은 파일과 샘플레이트는 한 번만 읽고 수정 시각이 바뀌면 다시 읽습니다.
 * reversed이면 원래 샘플레이트에서 거꾸로 돌린 뒤 변환합니다.
 */
std::shared_ptr<const juce::AudioBuffer<float>> loadClipAudio (const juce::File& file, double sampleRate, std::string& error, bool reversed = false);

/**
 * 클립의 소리(렌더링 샘플레이트, 스테레오)를 반환합니다.
 *
 * 노이즈 제거(restore)가 있으면 파일의 소리에 노이즈 제거를 적용한 소리입니다.
 * 파일, 뒤집기, 노이즈 제거 값마다 한 번 생성합니다.
 * 재생, 타임 스트레치, 슬라이스 재생이 모두 이 소리를 사용합니다.
 * report가 있으면 노이즈 제거의 결과(클릭 수, 측정한 험, 노이즈 음량)를 담습니다.
 */
std::shared_ptr<const juce::AudioBuffer<float>> clipAudio (const AudioClip& clip, const juce::File& songFolder, double sampleRate, std::string& error,
                                                           dsp::RestoreReport* report = nullptr);

/**
 * 캐시 키에 붙이는 노이즈 제거 값을 반환합니다.
 *
 * 노이즈 제거가 없으면 빈 문자열을 반환합니다.
 */
juce::String restoreKey (const AudioClip& clip);

/**
 * 클립의 파일의 초가 가리키는 소리의 파일을 반환합니다.
 *
 * 뒤집지 않은 클립은 그 파일을 반환하고 뒤집은 클립은 거꾸로 돌린 사본을 반환합니다.
 * 사본은 임시 폴더에 있고 원래 파일이 바뀌면 다시 저장합니다.
 * 클립의 소리를 측정하는 코드(어택, 템포, 받아 적기, 오디오 음표, 샘플러)는 이 파일을 읽습니다.
 * 사본을 저장하지 못하면 원래 파일을 반환합니다.
 */
juce::File clipSourceFile (const AudioClip& clip, const juce::File& songFolder);

/**
 * 거꾸로 돌린 사본이 놓이는 위치를 반환합니다.
 *
 * 파일을 저장하지는 않습니다.
 */
juce::File reversedCopyOf (const juce::File& file);

/**
 * 뒤집기를 켜고 끕니다.
 *
 * 같은 곡 범위에서 같은 소리 부분을 거꾸로 재생합니다.
 * 파일의 초(시작, 길이, 워프 마커, 피치 편집, 게인 곡선)는 파일 길이 fileSeconds의 대칭 위치로 이동합니다.
 * 워프 마커의 박은 클립 안에서 대칭 위치로 이동하고 곡의 박 범위는 그대로입니다.
 */
AudioClip withClipReversed (const AudioClip& clip, double fileSeconds);

/**
 * 게인 곡선을 좌우로 뒤집습니다.
 *
 * 위치 x를 length - x로 이동하고 값이 바로 바뀌는 모양은 같은 위치의 포인트 둘로 표현합니다.
 */
AutomationLane mirroredLane (const AutomationLane& lane, double length);

/**
 * 같은 트랙의 두 클립 사이에 크로스페이드를 적용합니다.
 *
 * a가 먼저 시작합니다.
 * 두 클립이 겹쳤으면 겹친 길이를 사용하고 맞붙었으면 lengthSeconds만큼 두 클립을 서로 쪽으로 연장해 겹칩니다.
 * 연장은 파일에 소리가 있는 만큼 이음매의 앞뒤로 절반씩 합니다.
 * 같은 파일의 이어지는 소리이면 사인 제곱(크기의 합이 1) 페이드를, 아니면 등전력 페이드를 사용합니다.
 * 겹치지도 맞붙지도 않았거나 겹칠 소리가 1 ms보다 짧으면 nullopt를 반환합니다.
 */
std::optional<std::pair<AudioClip, AudioClip>> crossfadedClips (const AudioClip& a, const AudioClip& b, const TempoMap& tempo, const juce::File& songFolder,
                                                                double lengthSeconds = 0.02);

/**
 * 클립 소리에서 파일의 초 sourceSeconds에 가장 가까운 영점 교차를 반환합니다.
 *
 * 영점 교차는 두 채널 합의 부호가 바뀌는 위치에서 0에 가까운 샘플이고 searchSeconds 안에서 찾습니다.
 * 없으면 sourceSeconds를 그대로 반환합니다.
 */
double nearestZeroCrossing (const AudioClip& clip, const juce::File& songFolder, double sourceSeconds, double searchSeconds = 0.01);

/**
 * 파형을 그릴 때 사용하는 파형 피크입니다.
 *
 * 파일을 원래 샘플레이트에서 bucketFrames 프레임씩 나눠 칸마다 채널을 합친 최솟값과 최댓값을 담습니다.
 * 같은 파일은 한 번만 측정합니다.
 */
struct ClipPeaks
{
    double sampleRate = 0.0;
    int bucketFrames = 256;
    std::vector<float> minimum, maximum;
};
std::shared_ptr<const ClipPeaks> clipPeaks (const juce::File& file, bool reversed = false);

class AudioClipPlayer final : public Instrument
{
public:
    /**
     * 클립 재생기를 생성합니다.
     *
     * 읽지 못한 파일의 클립은 소리 없이 두고 warnings에 알립니다.
     */
    AudioClipPlayer (const std::vector<AudioClip>& clips, const TempoMap& tempo, const juce::File& songFolder, double sampleRate,
                     std::vector<std::string>& warnings);
    ~AudioClipPlayer() override;

    void prepare (double sampleRate, int maxBlockSize) override;
    void render (juce::AudioBuffer<float>& buffer, int numSamples, const juce::MidiBuffer& midi, int64_t blockStart) override;
    std::string description() const override { return "audio clips"; }

    /**
     * 클립 목록을 교체합니다.
     *
     * 백그라운드 스레드에서 준비할 때는 warnings를 채우지 않고 가장 새 목록만 준비해 넘깁니다.
     */
    bool setClips (const std::vector<AudioClip>& clips, const TempoMap& tempo, std::vector<std::string>& warnings) override;
    void setTransportPlaying (bool playing) override { playing_.store (playing, std::memory_order_relaxed); }
    void prepareClipsInBackground (bool on) override;
    bool clipsPending() const override;

    struct Clip
    {
        /**
         * 시작(곡의 샘플)
         */
        int64_t start = 0;
        int64_t length = 0;

        /**
         * 데이터 안의 시작(샘플)
         */
        int64_t offset = 0;
        float gain = 1.0f;
        int fadeIn = 0, fadeOut = 0;
        FadeShape fadeInShape = FadeShape::sine, fadeOutShape = FadeShape::sine;

        /**
         * 게인 곡선을 계산한 값
         *
         * 클립 안의 envelopeStep 샘플마다의 게인이고 비어 있으면 게인 곡선이 없습니다.
         * 사이는 직선으로 연결합니다.
         */
        std::vector<float> envelope;
        std::shared_ptr<const juce::AudioBuffer<float>> data;
    };
    static constexpr int envelopeStep = 32;
    struct ClipList
    {
        std::vector<Clip> clips;
    };

private:
    std::unique_ptr<ClipList> makeList (const std::vector<AudioClip>& clips, const TempoMap& tempo, std::vector<std::string>& warnings) const;
    void prepareLoop();
    void stopWorker();

    juce::File songFolder_;
    double sampleRate_;

    /**
     * 오디오 스레드의 클립 목록
     */
    ClipList* current_ = nullptr;
    Handoff<ClipList> handoff_;
    std::atomic<bool> playing_ { true };

    /**
     * 앞 블록의 끝
     *
     * 위치가 끊기면 소리를 짧게 키워 딸깍 소리를 막습니다.
     */
    int64_t lastEnd_ = -1;

    /**
     * 백그라운드 스레드에 보내는 준비 요청입니다.
     *
     * 가장 새 요청 하나만 보관합니다.
     * 백그라운드 스레드를 켜면 넘기기(handoff_)는 그 스레드만 합니다.
     */
    struct Request
    {
        std::vector<AudioClip> clips;
        TempoMap tempo;
    };
    std::thread worker_;
    mutable std::mutex requestMutex_;
    std::condition_variable requestReady_;
    std::unique_ptr<Request> request_;

    /**
     * 요청을 받아 준비하고 있는지 여부
     */
    bool working_ = false;
    bool stopping_ = false;
};

} // namespace mr
