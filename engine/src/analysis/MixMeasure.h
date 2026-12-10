/**
 * 렌더링하면서 스템 파일 없이 스템마다 음량을 측정합니다.
 *
 * 10 ms 칸의 전력과 8192 샘플 프레임의 대역 전력을 모아 둡니다.
 * 렌더링이 끝나면 마디와 음표 머리의 창으로 묶습니다.
 * 전력은 두 채널의 평균 제곱입니다.
 */
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace mr
{

constexpr int measureBandCount = 12;

/**
 * 대역의 경계(Hz)를 반환합니다.
 *
 * 경계는 0, 30, 60, 120, 250, 400, 500, 1000, 2000, 4000, 8000, 16000, 나이퀴스트입니다.
 */
const std::array<double, measureBandCount + 1>& measureBandEdges (double sampleRate);

class StemMeter
{
public:
    explicit StemMeter (double sampleRate);

    /**
     * 곡의 처음부터 이어지는 샘플을 순서대로 추가합니다.
     *
     * 두 채널을 사용하고 채널이 하나이면 두 채널에 같은 신호가 있다고 간주합니다.
     */
    void add (const juce::AudioBuffer<float>& buffer, int start, int count);
    void finish();

    /**
     * 샘플 [s0, s1)의 평균 전력을 반환합니다.
     *
     * 아래 함수들은 대역마다의 전력(합이 평균 전력과 같습니다)과 사이드((L-R)/2)의 평균 전력을 반환합니다.
     * 모두 10 ms 칸 단위로 묶습니다.
     */
    double power (int64_t s0, int64_t s1) const;
    std::array<double, measureBandCount> bandPower (int64_t s0, int64_t s1) const;
    double sidePower (int64_t s0, int64_t s1) const;
    int64_t samples() const noexcept { return written_; }

private:
    void flushHop();
    void flushFrame();

    double sampleRate_;
    int hop_;                               // 10 ms
    int frame_ = 8192;
    std::vector<double> hopPower_, hopSide_;
    std::vector<int64_t> frameCentre_;

    /**
     * 프레임 안의 대역 에너지(제곱합, 두 채널의 평균)
     */
    std::vector<std::array<double, measureBandCount>> frameEnergy_;
    std::vector<int> frameLength_;
    std::array<std::vector<float>, 2> pending_;
    double hopSum_ = 0.0, hopSideSum_ = 0.0;
    int hopFill_ = 0;
    int64_t written_ = 0;
    std::vector<float> fftData_;
    std::vector<float> window_;
    std::array<double, measureBandCount + 1> edges_ {};
    bool finished_ = false;
};

struct NoteLevel
{
    double beat = 0.0;
    int pitch = 0;

    /**
     * 음 켜짐에서 음 끔까지의 길이(연주 처리 뒤)
     */
    double seconds = 0.0;

    /**
     * 음 머리 0.03~0.25초의 음량
     */
    double attackDb = -120.0;

    /**
     * 0.05~0.1초의 음량
     */
    double earlyDb = -120.0;

    /**
     * 0.25~0.35초의 음량
     *
     * 머리 뒤에 갑자기 사라지는 음을 찾을 때 사용합니다.
     */
    double lateDb = -120.0;
};

struct MeasuredStem
{
    std::string name;
    std::string kind;                                           // track, bus, master

    /**
     * 마디마다의 평균 전력(dB, 무음은 -120)
     */
    std::vector<double> barDb;
    std::vector<double> barSideDb;
    std::vector<std::array<double, measureBandCount>> barBandDb;
    std::vector<NoteLevel> notes;
};

struct MeasureReport
{
    bool applied = false;
    double sampleRate = 0.0;
    std::array<double, measureBandCount + 1> bandEdges {};

    /**
     * 마디 시작 박(마디 수 + 1개, 마지막은 끝)
     */
    std::vector<double> barStartBeats;
    std::vector<double> barStartSeconds;
    std::vector<MeasuredStem> stems;
};

/**
 * 전력을 dB(10 log10)로 변환합니다.
 *
 * 무음은 -120입니다.
 */
double powerDb (double power);

} // namespace mr
