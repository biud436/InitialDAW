/**
 * 녹음의 노이즈를 제거합니다.
 *
 * 클릭을 메우고 전기 험(기본 주파수와 배음)을 제거하고 넓은 대역의 노이즈(쉿 소리)를 줄입니다.
 * 클립을 준비할 때 한 번 실행하는 오프라인 처리입니다.
 * 처리 순서는 클릭, 험, 노이즈입니다. 그래야 클릭과 험이 노이즈 프로필에 섞이지 않습니다.
 */
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mr::dsp
{

struct RestoreSettings
{
    /**
     * 노이즈를 줄이는 양의 상한(dB)
     *
     * 0이면 노이즈를 줄이지 않습니다.
     */
    double noiseDb = 0.0;

    /**
     * 노이즈 프로필을 측정하는 범위의 시작(버퍼의 초)
     *
     * 없으면 가장 조용한 10% 프레임에서 bin마다 중앙값을 사용합니다.
     */
    std::optional<double> profileStart;
    double profileLength = 0.0;

    /**
     * 험의 공칭 주파수
     *
     * 0이면 험을 제거하지 않습니다.
     * 50이나 60이면 그 근처에서 측정합니다.
     * -1이면 50과 60 가운데에서 찾습니다.
     */
    double humHz = 0.0;
    bool declick = false;
};

struct RestoreReport
{
    /**
     * 메운 클릭 수
     */
    int clicks = 0;

    /**
     * 측정한 험의 기본 주파수
     *
     * 찾지 못했으면 0입니다.
     */
    double humHz = 0.0;

    /**
     * 노치를 적용한 주파수
     */
    std::vector<double> humNotches;
    bool denoised = false;

    /**
     * 노이즈를 줄이지 않은 이유
     *
     * 조용한 곳이 없어 노이즈 프로필을 측정할 수 없을 때 채웁니다.
     */
    std::string noiseSkipped;

    /**
     * 노이즈 프로필의 음량(샘플의 RMS, dBFS)
     */
    double noiseFloorDb = -200.0;
};

RestoreReport restoreAudio (juce::AudioBuffer<float>& buffer, double sampleRate, const RestoreSettings& settings);

/**
 * 클릭 하나의 위치(시작 샘플, 길이)입니다.
 *
 * 클릭은 2차 차분이 주변의 중앙값보다 크게 튀는 짧은 범위입니다.
 * 2 ms보다 긴 범위는 어택으로 간주하고 클릭에 포함하지 않습니다.
 */
struct ClickSpan
{
    int64_t start = 0;
    int length = 0;
};
std::vector<ClickSpan> findClicks (const float* mono, int64_t frames, double sampleRate);

/**
 * 클릭 위치를 메웁니다.
 *
 * 양쪽에 2048 샘플이 있으면 예측 오차의 제곱합이 가장 작은 값으로 채웁니다.
 * 이 예측은 짧은 예측과 음높이 한 주기 앞의 샘플을 사용합니다.
 * 양쪽 샘플이 부족하면 앞쪽 예측과 뒤쪽의 역방향 예측을 연결합니다.
 */
void fillGap (float* samples, int64_t frames, const ClickSpan& gap, double sampleRate);

/**
 * 험의 기본 주파수와 배음 열 개의 주파수입니다.
 *
 * nominal이 50이나 60이면 그 주변 ±0.3 Hz에서 기본 주파수를 찾습니다.
 * nominal이 -1이면 50과 60 주변을 모두 찾습니다.
 * 험은 주변보다 10 dB 넘게 솟아야 하고 녹음 내내 고르게 울려야 합니다.
 * 뚜렷한 배음은 측정한 주파수를 사용합니다.
 * 찾지 못하면 fundamental이 0입니다.
 */
struct HumEstimate
{
    double fundamental = 0.0;
    std::vector<double> harmonics;
};
HumEstimate measureHum (const float* mono, int64_t frames, double sampleRate, double nominal);

} // namespace mr::dsp
