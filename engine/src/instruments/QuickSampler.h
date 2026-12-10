/**
 * 퀵 샘플러입니다.
 *
 * 오디오 파일 하나나 그 파일의 한 범위를 건반에 펼친 SFZ 악기를 생성합니다.
 * 음높이를 측정해 기준 건반과 센트 보정을 결정합니다.
 */
#pragma once

#include <juce_core/juce_core.h>

#include <optional>
#include <string>
#include <vector>

namespace mr
{

struct PitchEstimate
{
    /**
     * 주파수(Hz)
     */
    double frequency = 0.0;

    /**
     * MIDI 음높이(소수, 69 = A4)
     */
    double midi = 0.0;

    /**
     * 명료도(0..1, YIN의 1 - 비주기성)
     *
     * 높을수록 음높이가 분명합니다.
     */
    double clarity = 0.0;
};

/**
 * 오디오 파일의 음높이를 측정합니다.
 *
 * 어택 뒤(앞 50 ms를 건너뜁니다)의 2048 샘플 창마다 YIN으로 측정하고 분명한 창의 중앙값을 반환합니다.
 * 측정 범위는 40~2000 Hz입니다.
 * 분명한 창이 없으면 nullopt를 반환합니다.
 */
std::optional<PitchEstimate> estimatePitch (const juce::File& audio, double startSeconds = 0.0, std::optional<double> lengthSeconds = std::nullopt);

struct SamplerOptions
{
    /**
     * 기준 건반
     *
     * 비어 있으면 음높이를 측정해 결정하고 측정하지 못하면 C4입니다.
     */
    std::optional<int> rootKey;

    /**
     * 원샷 여부
     *
     * 북처럼 건반을 떼도 끝까지 울리고 음높이를 따르지 않습니다(모든 건반이 같은 소리).
     */
    bool oneShot = false;

    /**
     * 파일 안의 범위 시작(초)
     *
     * 클립에서 생성할 때 사용합니다.
     */
    double startSeconds = 0.0;
    std::optional<double> lengthSeconds;
    double releaseSeconds = 0.25;

    /**
     * 상대 경로의 기준 폴더(곡 폴더)
     *
     * 소리와 SFZ가 이 폴더 안에 있으면 상대 경로로 적습니다.
     */
    juce::File relativeWithin;
};

struct SamplerResult
{
    int rootKey = 60;

    /**
     * SFZ의 tune(측정해 보정한 값)
     */
    double tuneCents = 0.0;
    std::optional<PitchEstimate> pitch;
};

/**
 * sample을 가리키는 SFZ를 sfzFile에 저장합니다.
 *
 * sample 경로는 sfzFile의 폴더 기준입니다.
 * 실패하면 Failure를 던집니다.
 */
SamplerResult writeSamplerSfz (const juce::File& sfzFile, const juce::File& sample, const SamplerOptions& options);

/**
 * 어택마다 나눈 슬라이스 SFZ를 저장합니다.
 *
 * 슬라이스 i(파일의 초 starts[i]에서 다음 슬라이스나 endSeconds까지)가 건반 firstKey + i에서 원래 음높이로 울립니다.
 * 건반을 떼면 5 ms에 걸쳐 잦아듭니다.
 * 128 건반을 넘는 슬라이스는 기록하지 않습니다.
 * 실패하면 Failure를 던집니다.
 */
void writeSliceSfz (const juce::File& sfzFile, const juce::File& sample, const std::vector<double>& starts, double endSeconds, int firstKey = 36,
                    const juce::File& relativeWithin = {});

} // namespace mr
