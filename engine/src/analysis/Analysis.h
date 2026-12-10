/**
 * 렌더링 결과를 측정합니다.
 *
 * RMS는 모든 채널의 평균 전력(dBFS, 최대 진폭 사인파 = -3.01)입니다.
 * LUFS는 ITU-R BS.1770-4 통합 라우드니스(K 가중, 400ms 블록, 절대 -70과 상대 -10 게이트)입니다.
 */
#pragma once

#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

#include <cstdint>
#include <optional>

namespace mr
{

struct AudioStats
{
    double sampleRate = 0.0;
    int channels = 0;
    int64_t samples = 0;
    double durationSeconds = 0.0;

    /**
     * 피크(dBFS)
     *
     * 소리가 없으면 아주 작은 값이고 JSON에서는 null입니다.
     */
    double peakDb = -1.0e9;

    /**
     * 4배 오버샘플로 측정한 트루 피크(샘플 사이의 피크)
     */
    double truePeakDb = -1.0e9;
    double rmsDb = -1.0e9;

    /**
     * 통합 라우드니스
     *
     * 400ms보다 짧거나 무음이면 값이 없습니다.
     */
    std::optional<double> lufs;
    bool clipping = false;
    int64_t clippedSamples = 0;
};

AudioStats analyseAudio (const juce::AudioBuffer<float>& buffer, int numSamples, double sampleRate, float clipThreshold = 0.99997f);
std::optional<double> integratedLoudness (const juce::AudioBuffer<float>& buffer, int numSamples, double sampleRate);

/**
 * 게인을 dB로 변환합니다.
 *
 * 0이면 -1e9를 반환합니다.
 */
double gainToDb (double gain);

/**
 * 4배 보간의 세 위상(샘플 사이 1/4, 2/4, 3/4)을 반환합니다.
 *
 * 4배 오버샘플(창을 씌운 sinc, 위상마다 12탭)로 샘플 사이의 피크까지 측정할 때 사용합니다.
 * 탭 j는 기준 샘플에서 j-5번째 샘플입니다(j = 0..11).
 */
const std::vector<std::vector<double>>& truePeakInterpolator();
double truePeak (const juce::AudioBuffer<float>& buffer, int numSamples);

} // namespace mr
