/**
 * 어택을 찾고 템포를 측정합니다.
 *
 * 어택은 로그 크기 스펙트럼의 증가량(스펙트럴 플럭스)의 피크입니다.
 * 어택 시각은 그 위치의 1 ms 엔벨로프가 피크의 -12 dB 아래로 내려가거나 골이 되는 위치까지 거슬러 찾습니다.
 * 가파르게 차오르는 머리는 -40 dB까지 거슬러 찾습니다.
 * 템포는 플럭스의 자기상관에서 박의 배수 위치를 더한 값(빗살)이 가장 큰 BPM입니다.
 */
#pragma once

#include <juce_core/juce_core.h>

#include <optional>
#include <vector>

namespace mr
{

struct OnsetOptions
{
    /**
     * 어택 사이의 가장 짧은 틈
     */
    double minGapSeconds = 0.03;

    /**
     * 감도(0.25~4)
     *
     * 클수록 여린 어택도 찾습니다.
     */
    double sensitivity = 1.0;
};

/**
 * 어택 시각을 반환합니다.
 *
 * 시각은 신호의 0번 샘플 기준 초이고 오름차순입니다.
 */
std::vector<double> detectOnsets (const float* mono, int numSamples, double sampleRate, const OnsetOptions& options = {});

struct TempoEstimate
{
    double bpm = 120.0;

    /**
     * 신뢰도(0..1)
     *
     * 빗살 값이 가장 큰 다른 후보보다 얼마나 큰지 나타냅니다.
     */
    double confidence = 0.0;

    /**
     * 박이 놓이는 첫 위치(신호의 처음부터의 초)
     */
    double firstBeatSeconds = 0.0;
};

/**
 * 템포(60~200 BPM)를 추정합니다.
 *
 * 신호의 길이가 정수 마디(4박의 배수)에 0.5% 안으로 가까우면 잘라 낸 루프로 간주하고 그 길이에 맞춥니다.
 * 어택이 넷보다 적으면 nullopt를 반환합니다.
 */
std::optional<TempoEstimate> estimateTempo (const float* mono, int numSamples, double sampleRate, double minBpm = 60.0, double maxBpm = 200.0);

/**
 * 박 추적(trackBeats)의 옵션입니다.
 *
 * 박 추적은 템포가 바뀌는 연주의 박 위치(초, 오름차순)를 찾습니다.
 * 동적 계획법으로 박마다 플럭스의 세기와 벌점을 더해 가장 좋은 박 열을 찾습니다.
 * 벌점은 앞 박과의 간격이 전체 템포에서 벗어난 정도(로그 비의 제곱 x tightness)입니다.
 * 박 주변(앞 35 ms, 뒤 10 ms)에 어택이 있으면 박을 그 위치로 이동합니다.
 * 첫 어택 앞과 마지막 어택 뒤의 박은 제외합니다.
 * 어택이 넷보다 적으면 결과가 비어 있습니다.
 */
struct BeatTrackOptions
{
    double minBpm = 60.0, maxBpm = 200.0;

    /**
     * 템포 고정 정도
     *
     * 클수록 템포가 덜 바뀝니다.
     */
    double tightness = 100.0;
};
std::vector<double> trackBeats (const float* mono, int numSamples, double sampleRate, const BeatTrackOptions& options = {});
std::vector<double> trackBeats (const juce::File& audio, double startSeconds = 0.0, std::optional<double> lengthSeconds = std::nullopt,
                                const BeatTrackOptions& options = {});

/**
 * 어택마다 그 뒤 30 ms의 피크(dBFS)를 반환합니다.
 *
 * 다음 어택이 더 가까우면 다음 어택 앞까지 측정합니다.
 */
std::vector<double> onsetLevelsDb (const float* mono, int numSamples, double sampleRate, const std::vector<double>& onsets);

/**
 * 파일의 범위를 모노로 읽어 어택을 찾습니다.
 *
 * 시각은 파일의 초입니다.
 */
std::vector<double> detectOnsets (const juce::File& audio, double startSeconds, std::optional<double> lengthSeconds, const OnsetOptions& options = {});
std::optional<TempoEstimate> estimateTempo (const juce::File& audio, double startSeconds = 0.0, std::optional<double> lengthSeconds = std::nullopt);
std::vector<double> onsetLevelsDb (const juce::File& audio, const std::vector<double>& onsets);

} // namespace mr
