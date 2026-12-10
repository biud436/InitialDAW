/**
 * 단선율의 음높이를 추적하고 멜로디를 받아 적습니다.
 *
 * 음높이는 YIN으로 프레임마다 측정합니다.
 * YIN은 차이 함수를 FFT 상관으로 구하고 누적 평균으로 나눈 값에 문턱을 적용합니다.
 * 받아 적기는 소리 없는 틈, 음높이 변화, 다시 치는 어택에서 음을 나눕니다.
 */
#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <functional>
#include <optional>
#include <vector>

namespace mr
{

struct PitchFrame
{
    /**
     * 창의 가운데(신호의 0번 샘플 기준 초)
     */
    double seconds = 0.0;

    /**
     * 음높이(소수, 69 = A4)
     *
     * 0이면 음높이가 없습니다.
     */
    double midi = 0.0;

    /**
     * 명료도(1 - YIN의 비주기성)
     *
     * 1에 가까울수록 음높이가 분명합니다.
     */
    double clarity = 0.0;

    /**
     * 가운데 10 ms의 RMS
     */
    double levelDb = -120.0;

    /**
     * 차선 후보의 음높이
     *
     * 비주기성의 다른 골(0.5 아래, 선택한 주기의 배수는 제외)의 음높이입니다.
     * 두 음이 겹친 위치에서 약한 쪽 음이 여기에 나타납니다.
     */
    std::array<float, 3> others {};
    int otherCount = 0;
};

struct PitchTrackOptions
{
    double minHz = 50.0, maxHz = 2000.0;
    double hopSeconds = 0.005;

    /**
     * YIN의 비주기성 문턱
     */
    double threshold = 0.15;
};

/**
 * mono[from, to)의 음높이를 hop마다 측정합니다.
 *
 * 창(40 ms)이 신호 밖으로 나가면 그 부분을 0으로 간주합니다.
 */
std::vector<PitchFrame> trackPitch (const float* mono, int numSamples, double sampleRate, int from, int to, const PitchTrackOptions& options = {});

struct TranscribedNote
{
    /**
     * 시작과 끝(신호나 파일의 초)
     */
    double startSeconds = 0.0, endSeconds = 0.0;
    int pitch = 60;
    int velocity = 80;

    /**
     * 적은 음에서 측정한 음높이(중앙값)까지의 차이(센트)
     */
    double cents = 0.0;
};

struct TranscribeOptions
{
    PitchTrackOptions pitch;
    double minNoteSeconds = 0.06;
    double minClarity = 0.8;

    /**
     * 소리 없음으로 판단하는 음량 범위
     *
     * 가장 큰 프레임보다 이만큼 작으면 소리가 없다고 판단합니다.
     */
    double rangeDb = 35.0;

    /**
     * 소리 없음으로 판단하는 최소 음량
     *
     * 이보다 작으면 소리가 없다고 판단합니다.
     */
    double floorDb = -60.0;

    /**
     * 음높이가 바뀐 음의 시작을 차선 후보로 거슬러 찾는 한도
     */
    double backtrackSeconds = 0.15;
};

/**
 * 받아 적기가 사용한 프레임입니다.
 *
 * 옥타브 튐을 보정한 음높이와 소리 있음 여부를 담습니다.
 * 오디오 음표의 음높이 곡선에 사용합니다.
 */
struct TranscribeFrames
{
    std::vector<PitchFrame> frames;
    std::vector<double> pitch;
    std::vector<bool> voiced;
};
std::vector<TranscribedNote> transcribeMelody (const float* mono, int numSamples, double sampleRate, const TranscribeOptions& options = {},
                                               TranscribeFrames* detail = nullptr);

/**
 * 파일의 범위를 모노로 읽어 멜로디를 받아 적습니다.
 *
 * 음의 시각은 파일의 초입니다.
 * 읽을 수 없으면 Failure를 던집니다.
 */
std::vector<TranscribedNote> transcribeMelody (const juce::File& audio, double startSeconds = 0.0, std::optional<double> lengthSeconds = std::nullopt,
                                               const TranscribeOptions& options = {});

/**
 * 피치 보정 곡선의 포인트 하나(신호의 초, 반음)입니다.
 *
 * 곡선은 hop마다 포인트를 둡니다.
 * 음높이가 분명한 프레임은 가까운 허용 음까지의 거리에 strength를 곱합니다.
 * 앞 목표에서 0.65반음 안이면 앞 목표를 유지합니다.
 * 음높이가 없는 프레임은 앞 값을 50 ms 유지한 뒤 0으로 돌아갑니다.
 * 값은 speedMs의 1극 필터로 따라가고 speedMs가 0이면 바로 따라갑니다.
 */
struct CorrectionPoint
{
    double seconds = 0.0;
    double semitones = 0.0;

    /**
     * 측정한 음높이
     *
     * 0이면 음높이가 없습니다.
     */
    double midi = 0.0;
};

/**
 * 신호에서 피치 보정 곡선을 계산합니다.
 *
 * transpose는 소리를 이동하는 반음이고 측정한 음높이에 더해 목표를 선택합니다.
 */
std::vector<CorrectionPoint> pitchCorrectionCurve (const float* mono, int numSamples, double sampleRate, int from, int to,
                                                   const std::array<bool, 12>& allowed, double strength, double speedMs, double transpose = 0.0);

/**
 * 이미 측정한 프레임에서 피치 보정 곡선을 계산합니다.
 *
 * frames는 60~1500 Hz로 측정한 trackPitch의 결과입니다.
 */
std::vector<CorrectionPoint> pitchCorrectionCurve (const std::vector<PitchFrame>& frames, const std::array<bool, 12>& allowed, double strength,
                                                   double speedMs, double transpose = 0.0);

/**
 * 피치 보정과 피치 편집에서 소리가 있는 프레임인지 판단합니다.
 *
 * 명료도가 0.8 위이고 가장 큰 프레임에서 40 dB 안이며 -60 dBFS 위이면 소리가 있다고 판단합니다.
 */
bool correctionVoiced (const PitchFrame& frame, double loudestDb);

/**
 * 곡선에서 seconds의 값을 반환합니다.
 *
 * 포인트 사이는 선형으로 보간하고 범위 밖은 끝 값을 사용합니다.
 */
double correctionAt (const std::vector<CorrectionPoint>& curve, double seconds);

/**
 * seconds에 가까운 프레임에서 측정한 음높이를 반환합니다.
 *
 * 없으면 0을 반환합니다.
 */
double measuredPitchAt (const std::vector<CorrectionPoint>& curve, double seconds);

/**
 * 받아 적은 음을 곡의 음표 객체로 변환합니다.
 *
 * beatOf는 파일의 초를 곡의 박(소수 5자리)으로 변환합니다.
 * 연주의 흔들림이 이미 들어 있으므로 "humanize": false를 붙입니다.
 */
juce::Array<juce::var> transcribedNotesJson (const std::vector<TranscribedNote>& notes, const std::function<double (double)>& beatOf, int transpose = 0);

} // namespace mr
