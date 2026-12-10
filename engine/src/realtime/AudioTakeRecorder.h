/**
 * 오디오 입력을 WAV로 녹음합니다.
 *
 * 오디오 콜백이 블록마다 입력과 그 블록의 곡 위치를 잠금, 할당, 파일 입출력 없이 넘깁니다.
 * 백그라운드 스레드가 넘겨받은 입력을 파일에 저장합니다.
 * 재생이 시작된 첫 블록부터 입력받고 재생이 멈추거나 위치가 끊기면(탐색, 반복) 그 테이크는 끝납니다.
 * 반복 녹음(loopPasses)이면 위치가 끊겨도 계속 저장하고 끊긴 위치마다 새 반복(pass)을 기록합니다.
 * 그래서 파일 하나에 반복마다의 테이크가 들어갑니다.
 */
#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace mr
{

namespace codec { class WavFileWriter; }

/**
 * 두 채널의 샘플 링 버퍼입니다.
 *
 * 오디오 스레드 하나가 추가하고 저장 스레드 하나가 꺼냅니다.
 * 잠금과 할당이 없습니다.
 */
class SampleRing
{
public:
    void reset (size_t capacity);

    /**
     * 샘플을 추가합니다.
     *
     * 공간이 모자라면 추가하지 않고 false를 반환합니다.
     */
    bool push (const float* const* channels, int numSamples) noexcept;
    int pop (float* left, float* right, int maxSamples) noexcept;
    bool empty() const noexcept { return read_.load (std::memory_order_acquire) == write_.load (std::memory_order_acquire); }

private:
    std::vector<float> data_[2];
    size_t capacity_ = 0;
    std::atomic<size_t> write_ { 0 }, read_ { 0 };
};

struct AudioTake
{
    juce::File file;

    /**
     * 첫 샘플을 입력받은 블록의 곡 위치
     *
     * 레이턴시는 빼지 않은 값입니다.
     */
    int64_t startPosition = 0;
    int64_t samples = 0;
    double sampleRate = 0.0;
    int channels = 0;
    struct Pass
    {
        /**
         * 파일 안의 첫 샘플
         */
        int64_t fileStart = 0;

        /**
         * 그 샘플을 입력받은 곡 위치
         */
        int64_t startPosition = 0;
        int64_t samples = 0;
    };

    /**
     * 반복 녹음의 반복마다의 기록
     *
     * 한 번만 녹음했으면 하나입니다.
     */
    std::vector<Pass> passes;
};

class AudioTakeRecorder
{
public:
    AudioTakeRecorder();
    ~AudioTakeRecorder();

    /**
     * 24비트 WAV를 열고 녹음을 시작합니다.
     *
     * 메시지 스레드에서 호출합니다.
     * 파일이 이미 있으면 실패합니다.
     * channels는 1이나 2입니다.
     */
    bool start (const juce::File& file, double sampleRate, int channels, std::string& error, bool loopPasses = false);

    /**
     * input의 앞 채널들을 넘깁니다.
     *
     * 오디오 스레드에서 호출합니다.
     * 채널이 모자라면 첫 채널을 반복해 사용합니다.
     * playing은 이 블록에서 재생 중인지 나타냅니다.
     * start, stop과 겹쳐 호출하지 않습니다. 오디오 엔진이 콜백에 연결하고 해제하는 사이에만 호출합니다.
     */
    void push (const float* const* input, int numInputs, int numSamples, int64_t songPosition, bool playing) noexcept;

    /**
     * 파일을 닫고 녹음을 끝냅니다.
     *
     * 메시지 스레드에서 호출합니다.
     * 입력받은 샘플이 없으면 파일을 삭제하고 nullopt를 반환합니다.
     */
    std::optional<AudioTake> stop();

    bool recording() const noexcept { return writer_ != nullptr; }

    /**
     * 재생이 멈추거나 위치가 끊겨 더 받지 않는지 반환합니다.
     */
    bool ended() const noexcept { return ended_.load(); }
    int64_t samplesWritten() const noexcept { return written_.load(); }

    /**
     * 첫 샘플을 입력받은 곡 위치를 반환합니다.
     *
     * 아직 받지 않았으면 -1을 반환합니다.
     */
    int64_t startPosition() const noexcept { return startPosition_.load(); }

    /**
     * 지난번 호출 뒤의 입력 피크를 반환합니다.
     *
     * 미터에 사용합니다.
     */
    float peak() noexcept { return peak_.exchange (0.0f); }

private:
    void drain();

    std::unique_ptr<codec::WavFileWriter> writer_;
    SampleRing ring_;
    std::thread thread_;
    std::atomic<bool> running_ { false };
    juce::File file_;
    double sampleRate_ = 0.0;
    int channels_ = 0;
    std::atomic<int64_t> startPosition_ { -1 };
    std::atomic<int64_t> next_ { -1 };
    std::atomic<int64_t> written_ { 0 };
    std::atomic<bool> ended_ { false };
    std::atomic<float> peak_ { 0.0f };
    std::atomic<bool> overflow_ { false };
    bool loopPasses_ = false;
    static constexpr int maxPasses = 256;

    /**
     * 반복마다의 시작(파일 안의 샘플, 곡 위치)
     *
     * 오디오 스레드가 기록합니다.
     */
    std::array<std::pair<int64_t, int64_t>, maxPasses> passStarts_ {};
    std::atomic<int> passCount_ { 0 };
};

} // namespace mr
