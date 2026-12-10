/**
 * 효과입니다.
 *
 * eq, compressor, reverb, limiter, gain, stereo, delay, distortion, filter, ducker, chorus, flanger, phaser, tremolo, gate가 있습니다.
 * 모두 스테레오이고 결정적입니다.
 * 모듈레이션 효과(chorus, flanger, phaser, tremolo)의 LFO 위상은 곡 위치만의 함수입니다.
 * compressor는 sidechain으로 다른 트랙의 신호를 검출기에 사용합니다. 킥이 패드를 누르는 펌핑이 그 예입니다.
 * 효과는 블록을 제자리에서 처리하고 자기 레이턴시(샘플)를 알립니다.
 * 트랙에서는 트랙 정렬이 그 레이턴시를 보상합니다.
 * 버스와 마스터에서는 전체 버퍼를 처리하고 레이턴시만큼 당겨 되돌립니다(processOffline).
 * 효과 객체의 "automation": { "<파라미터>": [포인트, ...] }는 곡 위치(템포 맵)에 따라 파라미터를 변경합니다(effects/Automation.h).
 */
#pragma once

#include "composition/Composition.h"
#include "core/Diagnostics.h"
#include "core/Parameter.h"
#include "effects/Automation.h"
#include "mixer/Mixer.h"
#include "timing/TempoMap.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include "dsp/Fft.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace mr
{

class Effect
{
public:
    virtual ~Effect() = default;
    virtual void prepare (double sampleRate, int maxBlockSize) = 0;
    virtual void process (juce::AudioBuffer<float>& buffer, int numSamples) = 0;
    virtual int latencySamples() const { return 0; }
    virtual std::string type() const = 0;

    /**
     * 사이드체인 키 트랙의 이름을 반환합니다.
     *
     * 없으면 빈 문자열을 반환합니다.
     */
    virtual std::string sidechainSource() const { return {}; }

    /**
     * 이번 블록의 키 신호(numSamples만큼)를 전달합니다.
     *
     * process 직전에 호출합니다.
     * 호출하지 않은 블록은 키를 무음으로 간주합니다.
     */
    virtual void setSidechainInput (const float* left, const float* right) { juce::ignoreUnused (left, right); }

    /**
     * 교체하기 전의 같은 형식 효과에서 처리 상태를 이어받습니다.
     *
     * 오디오 스레드에서 호출하고 할당하지 않습니다.
     */
    virtual void continueFrom (Effect& previous) { juce::ignoreUnused (previous); }

    /**
     * 다음 process가 내보내는 첫 샘플이 곡의 몇 번째 샘플인지 전달합니다.
     *
     * 오토메이션과 박을 따르는 효과가 사용합니다.
     * 효과의 레이턴시를 뺀 위치입니다.
     */
    virtual void setPosition (BlockPosition position) { juce::ignoreUnused (position); }

    /**
     * setPosition의 위치를 사용하는지 반환합니다.
     *
     * 실시간 재생은 위치가 끊긴 지점에서 이런 효과의 블록을 나눠 처리합니다.
     */
    virtual bool followsPosition() const { return false; }

    /**
     * 사이드체인 키를 이 위치의 소리에 맞춥니다.
     *
     * 키를 keyDelay 샘플, 소리를 audioDelay 샘플 늦춥니다.
     * 소리를 늦춘 시간은 latencySamples에 포함됩니다.
     */
    virtual void setSidechainAlignment (int keyDelay, int audioDelay) { juce::ignoreUnused (keyDelay, audioDelay); }
};

/**
 * 효과 체인입니다.
 *
 * 바이패스한 효과는 처리하지 않고 그 효과의 레이턴시만큼 늦춰 내보냅니다.
 * 그래서 체인의 레이턴시가 바뀌지 않습니다.
 */
class EffectChain
{
public:
    void add (std::unique_ptr<Effect> e, bool bypass = false);
    bool empty() const noexcept { return effects_.empty(); }
    size_t size() const noexcept { return effects_.size(); }
    Effect& at (size_t i) { return *effects_[i].effect; }
    bool bypassed (size_t i) const { return effects_[i].bypass; }
    void prepare (double sampleRate, int maxBlockSize);

    /**
     * 블록을 처리합니다.
     *
     * position은 이 블록의 첫 샘플이 체인 입력에서 곡의 몇 번째 샘플인지 나타냅니다.
     * 효과마다 앞 효과와 자기의 레이턴시를 빼고 전달합니다.
     */
    void process (juce::AudioBuffer<float>& buffer, int numSamples, int64_t position);

    /**
     * 실시간 재생에서 블록을 처리합니다.
     *
     * clock은 체인 입력의 첫 샘플의 시계입니다.
     * 효과마다 레이턴시만큼 거슬러 timeline에서 곡 위치를 읽습니다.
     * 위치가 끊긴 지점(되돌아가기, 정지)에서는 위치를 따르는 효과의 블록을 나눕니다.
     */
    void process (juce::AudioBuffer<float>& buffer, int numSamples, const SongTimeline& timeline, int64_t clock);
    int latencySamples() const;

    /**
     * 끝의 리미터를 떼어 반환합니다.
     *
     * 목표 LUFS 맞춤이 리미터 앞에서 측정할 때 사용합니다.
     */
    std::unique_ptr<Effect> takeTrailingLimiter();

    /**
     * 이 체인의 효과들이 키로 사용하는 트랙 이름을 반환합니다.
     *
     * 중복 없이 나온 순서대로 반환합니다.
     */
    const std::vector<std::string>& sidechainSources() const noexcept { return sources_; }

    /**
     * source를 키로 사용하는 효과마다 이번 블록의 키를 전달합니다.
     */
    void setSidechainInput (const std::string& source, const float* left, const float* right);

    /**
     * 앞 체인에서 같은 형식의 효과의 상태를 이어받습니다.
     *
     * 같은 형식 안에서 순서가 같은 효과끼리 상태를 이어받고 바이패스한 효과끼리는 이어받지 않습니다.
     * 오디오 스레드에서 호출하고 할당하지 않습니다.
     */
    void continueFrom (EffectChain& previous);

    /**
     * 사이드체인 키를 컴프레서 위치의 소리와 같은 곡 시각에 맞춥니다.
     *
     * inputLatency는 체인 입력이 곡보다 늦은 샘플 수이고 트랙은 악기 레이턴시, 버스와 마스터는 0입니다.
     * keyLatency는 키 신호가 늦은 샘플 수입니다.
     * 키가 더 늦으면 컴프레서 앞에서 소리를 늦춥니다.
     * 체인을 생성한 스레드에서 처리 전에 호출합니다.
     */
    void alignSidechains (int inputLatency, const std::function<int (const std::string&)>& keyLatency);

private:
    struct Slot
    {
        std::unique_ptr<Effect> effect;
        std::string type;
        bool bypass = false;
        std::string sidechain;

        /**
         * 바이패스할 때 효과의 레이턴시만큼 늦추는 딜레이 라인
         */
        DelayLine delay;

        /**
         * 앞 효과들의 레이턴시 합
         *
         * 이 효과가 처리하는 곡 위치를 계산할 때 체인 입력의 위치에서 뺍니다.
         */
        int offset = 0;
    };
    void updateOffsets();
    std::vector<Slot> effects_;
    std::vector<std::string> sources_;
};

/**
 * 효과 파라미터 하나의 설명입니다.
 *
 * 검사(validateEffectSpec)와 앱의 파라미터 화면이 같은 표를 사용합니다.
 */
using EffectParameter = ParameterInfo;

/**
 * 효과 형식 목록(화면 순서)을 반환합니다.
 */
const std::vector<std::string>& effectTypes();

/**
 * 형식의 파라미터 목록(화면 순서)을 반환합니다.
 *
 * 모르는 형식이면 빈 목록을 반환합니다.
 * eq의 bands, compressor의 sidechain, reverb와 filter의 mode, ir은 따로 처리합니다.
 */
const std::vector<EffectParameter>& effectParameters (const std::string& type);
const EffectParameter* findEffectParameter (const std::string& type, const std::string& key);

/**
 * eq 효과 객체의 주파수 응답(dB)을 반환합니다.
 *
 * 처리와 같은 바이쿼드 계수로 계산합니다.
 */
std::vector<double> eqResponseDb (const juce::var& params, double sampleRate, const std::vector<double>& frequenciesHz);

/**
 * filter의 방식 목록(화면 순서)을 반환합니다.
 */
const std::vector<std::string>& filterModes();

/**
 * tremolo의 shape 목록(화면 순서)을 반환합니다.
 *
 * 목록은 sine, triangle, square입니다.
 */
const std::vector<std::string>& tremoloShapes();

/**
 * 곡을 읽을 때 효과 파라미터를 검사합니다.
 *
 * 모르는 효과, 값의 범위, 모르는 파라미터, 오토메이션을 검사합니다.
 */
void validateEffectSpec (const EffectSpec& spec, Diagnostics& diagnostics);

/**
 * 효과 객체의 오토메이션을 파라미터 이름별로 반환합니다.
 *
 * 검사를 마친 객체에 사용합니다.
 */
std::map<std::string, AutomationLane> effectAutomation (const juce::var& params);

/**
 * 효과를 생성합니다.
 *
 * baseDir은 IR 파일 같은 상대 경로의 기준(곡 파일의 폴더)입니다.
 * tempo는 오토메이션과 박을 따르는 효과가 사용하고 nullptr이면 120 BPM으로 간주합니다.
 * 실패하면 Failure("invalid-input"|"io")를 던집니다.
 */
std::unique_ptr<Effect> createEffect (const EffectSpec& spec, const juce::File& baseDir, double sampleRate, int blockSize,
                                      const TempoMap* tempo = nullptr, bool realtime = false);

/**
 * 효과 체인을 생성합니다.
 *
 * realtime이면 플러그인 효과를 실시간 모드로 준비하고 오프라인이면 non-realtime 모드로 준비합니다.
 */
EffectChain createEffectChain (const std::vector<EffectSpec>& specs, const juce::File& baseDir, double sampleRate, int blockSize,
                               const TempoMap* tempo = nullptr, bool realtime = false);

/**
 * 사이드체인 키 목록입니다.
 *
 * 트랙 이름에서 곡 전체 길이의 신호로 대응하고 신호는 buffer와 같은 시간축입니다.
 */
using SidechainKeys = std::map<std::string, const juce::AudioBuffer<float>*>;

/**
 * 전체 버퍼를 처리하고 체인의 레이턴시만큼 당깁니다.
 *
 * 결과는 레이턴시가 없는 처리와 같은 시각에 놓입니다.
 * buffer의 0번 샘플이 곡의 0번 샘플입니다.
 */
void processOffline (EffectChain& chain, juce::AudioBuffer<float>& buffer, int numSamples, int blockSize,
                     const SidechainKeys* keys = nullptr);

/**
 * filter 효과 객체의 주파수 응답(dB)을 반환합니다.
 *
 * 오토메이션은 무시하고 고정값으로 계산합니다.
 * 처리와 같은 계수를 사용합니다.
 */
std::vector<double> filterResponseDb (const juce::var& params, double sampleRate, const std::vector<double>& frequenciesHz);

/**
 * 곡의 샘플 위치에서 ducker가 줄이는 깊이의 비율을 반환합니다.
 *
 * 한 박의 모양을 나타내고 0은 그대로, 1은 depthDb만큼 줄입니다.
 * 처리와 같은 식을 사용합니다.
 */
double duckerShape (const juce::var& params, const TempoMap& tempo, double sampleRate, int64_t musicSample);

/**
 * 홀 IR을 생성합니다.
 *
 * 초기 반사, 대역별 감쇠, 쌓이는 확산음으로 이루어집니다.
 * 낮은 대역은 길게 감쇠하고 높은 대역은 damping만큼 짧게 감쇠합니다.
 * 채널마다 시드가 다른 노이즈를 사용하므로 좌우가 어긋나고 width로 폭을 줄입니다.
 * 에너지는 1로 맞춥니다.
 */
juce::AudioBuffer<float> generateHallImpulse (double sampleRate, double decaySeconds, double preDelayMs, double damping,
                                              double width, uint64_t seed);

/**
 * IR 파일의 소리를 렌더링 샘플레이트에 맞춰 IR을 생성합니다.
 *
 * sinc로 샘플레이트를 변환합니다.
 * 적힌 preDelayMs만큼 앞을 비우고 적힌 decaySeconds로 뒤쪽을 지수로 줄입니다.
 */
juce::AudioBuffer<float> impulseFromFile (const juce::AudioBuffer<float>& file, double fileRate, double sampleRate, const juce::var& params);

/**
 * 레이턴시 없는 컨볼루션입니다.
 *
 * IR의 첫 분할은 샘플마다 직접 계산합니다(vDSP_conv).
 * 나머지 분할은 균일 분할 FFT(오버랩 세이브)가 한 분할 앞의 입력으로 미리 계산해 둡니다.
 * 모노 입력 하나를 IR 두 개로 처리해 스테레오로 출력합니다.
 */
class StereoConvolver
{
public:
    void prepare (const juce::AudioBuffer<float>& impulse, int partitionSize);
    void process (const float* input, float* outLeft, float* outRight, int numSamples);
    int latencySamples() const noexcept { return 0; }

    /**
     * 같은 분할 크기의 앞 컨볼버에서 입력 기록과 출력 대기열을 이어받습니다.
     *
     * 할당하지 않습니다.
     */
    void continueFrom (StereoConvolver& previous);

private:
    void processPartition();
    void direct (int count, float* outLeft, float* outRight) const;

    int partition_ = 0, fftSize_ = 0, partitions_ = 0, bins_ = 0;
    std::unique_ptr<dsp::Fft> fft_;
    float scale_ = 1.0f;

    /**
     * IR의 첫 분할 [채널]
     */
    std::vector<float> taps_[2];

    /**
     * 직접 계산의 입력
     *
     * 분할 크기 - 1 샘플의 기록 뒤에 이번 조각이 이어집니다.
     */
    std::vector<float> line_;

    /**
     * 첫 분할 뒤의 IR [채널][분할][bin]
     */
    std::vector<std::vector<float>> irRe_[2], irIm_[2];

    /**
     * 주파수 영역 딜레이 라인 [분할][bin]
     */
    std::vector<std::vector<float>> inRe_, inIm_;
    int head_ = 0;
    std::vector<float> previous_, current_, work_, accRe_, accIm_;

    /**
     * 다음 분할의 꼬리(FFT 쪽)
     */
    std::vector<float> outFifo_[2];
    int fifoPos_ = 0;
};

} // namespace mr
