/**
 * 단선율 녹음의 오디오 음표와 음표마다의 피치 편집 곡선입니다.
 *
 * 오디오 음표는 받아 적기로 나눈 음에 음마다의 음높이 곡선을 붙인 것입니다.
 * 음높이 곡선은 가운데 음높이, 느린 흔들림(0.2초 이동 평균 두 번), 빠른 흔들림(비브라토)으로 나눕니다.
 */
#pragma once

#include "analysis/PitchTrack.h"
#include "composition/Composition.h"

#include <juce_core/juce_core.h>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace mr
{

struct NoteSegment
{
    /**
     * 시작과 끝(신호나 파일의 초)
     */
    double startSeconds = 0.0, endSeconds = 0.0;

    /**
     * 가운데 음높이
     *
     * 측정한 음높이의 중앙값(소수, 69 = A4)입니다.
     */
    double midi = 0.0;

    /**
     * 음높이 곡선의 첫 프레임(초)
     */
    double curveStart = 0.0;
    double hopSeconds = 0.005;

    /**
     * 프레임마다 측정한 음높이
     *
     * 0이면 음높이가 없습니다.
     */
    std::vector<float> curve;

    /**
     * 느린 흔들림의 표준 편차(센트)
     */
    double driftCents = 0.0;

    /**
     * 빠른 흔들림의 표준 편차(센트)
     */
    double vibratoCents = 0.0;
    int velocity = 80;
};

std::vector<NoteSegment> noteSegments (const float* mono, int numSamples, double sampleRate, const TranscribeOptions& options = {});

/**
 * 파일의 범위를 모노로 읽어 오디오 음표를 계산합니다.
 *
 * 시각은 파일의 초입니다.
 * 읽을 수 없으면 Failure를 던집니다.
 */
std::vector<NoteSegment> noteSegments (const juce::File& audio, double startSeconds = 0.0, std::optional<double> lengthSeconds = std::nullopt);

/**
 * 파일 전체의 오디오 음표를 반환합니다.
 *
 * 파일과 수정 시각마다 한 번만 측정하고 여러 스레드에서 호출해도 됩니다.
 * 읽을 수 없으면 빈 목록을 반환합니다.
 * 앱이 음을 포인터로 가리키므로 한 번 저장한 목록은 변경하거나 삭제하지 않습니다.
 */
std::shared_ptr<const std::vector<NoteSegment>> fileNoteSegments (const juce::File& audio);

/**
 * 이미 측정한 파일의 오디오 음표만 반환합니다.
 *
 * 아직 측정하지 않았으면 nullptr을 반환합니다.
 */
std::shared_ptr<const std::vector<NoteSegment>> cachedFileNoteSegments (const juce::File& audio);

/**
 * 파일의 [from, to) 초를 재생하는 클립의 음 범위를 반환합니다.
 *
 * 가운데가 그 범위 안에 드는 음의 [첫 번호, 끝 번호)를 반환합니다.
 * 클립의 음 번호는 이 범위 안에서 0부터 셉니다.
 */
std::pair<size_t, size_t> segmentRange (const std::vector<NoteSegment>& all, double from, double to);

/**
 * 음 하나의 음높이 곡선을 나눈 결과입니다.
 *
 * 음높이가 없는 프레임은 이웃 음높이로 연결하고 가운데에서 9반음 넘게 떨어진 프레임은 옥타브를 접습니다.
 * 음의 처음과 끝에서 가운데와 반음의 절반 넘게 다른 프레임은 소리 없음으로 간주하고 연결합니다.
 * 이런 프레임은 이웃 음에서 넘어오는 위치입니다.
 */
struct PitchParts
{
    /**
     * 소리 있는 프레임의 중앙값
     */
    double centre = 0.0;

    /**
     * 프레임마다 느린 흔들림까지의 음높이와 나머지(반음)
     */
    std::vector<double> slow, fast;
    std::vector<bool> voiced;
};
PitchParts splitPitch (const std::vector<float>& curve, double hopSeconds);

/**
 * 편집이 그 프레임에서 변경하는 반음 가운데 평탄화와 비브라토의 몫을 반환합니다.
 *
 * 값은 -flatten x (느린 - 가운데) + (vibrato - 1) x 빠른이고 각각 ±3, ±1.5반음으로 제한합니다.
 * 소리 없음으로 간주한 프레임은 0입니다.
 */
double pitchEditShape (const PitchParts& parts, size_t frame, const PitchEdit& edit);

/**
 * 화면에 표시할 편집 적용 음높이 곡선을 프레임마다 반환합니다.
 *
 * 음높이가 없는 프레임은 0입니다.
 */
std::vector<float> editedPitchCurve (const NoteSegment& segment, const PitchEdit& edit);

/**
 * 클립 렌더링에 사용할 음높이 곡선을 반환합니다.
 *
 * frames마다 이동할 반음과 측정한 음높이를 담고 신호의 0번 샘플은 파일의 fileOffsetSeconds입니다.
 * 편집 밖은 correction을 사용하고 correction이 비어 있으면 0입니다.
 * 편집 안은 편집 값을 사용합니다.
 * 반음 이동은 경계 앞뒤 10 ms에 걸쳐 연결합니다.
 * 평탄화와 비브라토는 음 안의 처음과 끝 20 ms에 걸쳐 연결합니다.
 */
std::vector<CorrectionPoint> pitchEditCurve (const std::vector<PitchFrame>& frames, const std::vector<PitchEdit>& edits, double fileOffsetSeconds,
                                             const std::vector<CorrectionPoint>& correction);

} // namespace mr
