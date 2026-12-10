/**
 * 트랙을 오디오로 바운스합니다.
 *
 * 엔진의 BounceRender를 백그라운드 스레드에서 실행합니다.
 * 바운스가 끝나면 곡에 오디오 트랙을 추가하는 편집을 생성합니다.
 */
#pragma once

#include "composition/Composition.h"
#include "rendering/Bounce.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <memory>

namespace daw
{

struct BounceOutcome
{
    bool ok = false;
    bool cancelled = false;
    juce::String error;
    mr::BounceResult result;
};

/**
 * 바운스한 파일을 저장할 경로를 반환합니다.
 *
 * 경로는 곡 폴더의 audio/<트랙> bounce N.wav입니다.
 */
juce::File nextBounceFile (const juce::File& songFile, const std::string& trackName);

/**
 * 곡 JSON에 바운스한 오디오 트랙을 추가합니다.
 *
 * 새 트랙의 이름은 "<이름> 오디오"이고 원래 트랙 바로 뒤에 위치합니다.
 * 새 트랙은 원래 트랙의 색, 믹서, 센드를 복사하고 효과와 음표는 복사하지 않습니다.
 * 원래 트랙은 뮤트합니다.
 * 원래 트랙은 이름으로 찾고 찾지 못하면 void를 반환합니다.
 */
juce::var withBounce (const juce::var& root, const std::string& trackName, const mr::BounceResult& result, const juce::File& songFolder);

/**
 * 트랙 하나를 바운스하는 작업
 *
 * 플러그인 악기가 있으면 악기를 start() 안에서 생성합니다.
 * start()는 메시지 스레드에서 호출합니다.
 * 작업이 끝나면 onDone을 메시지 스레드에서 호출합니다.
 */
class BounceJob final : private juce::Thread
{
public:
    BounceJob (mr::Composition composition, size_t track, juce::File output, std::function<void (const BounceOutcome&)> onDone);
    ~BounceJob() override;

    void start();
    void cancel() noexcept { cancel_.store (true); }
    float progress() const noexcept { return progress_.load(); }
    const juce::File& output() const noexcept { return output_; }
    bool running() const { return isThreadRunning(); }

private:
    void run() override;

    mr::Composition composition_;
    size_t track_;
    juce::File output_;
    std::function<void (const BounceOutcome&)> onDone_;
    std::unique_ptr<mr::BounceRender> render_;
    juce::String buildError_;
    bool outputExisted_ = false;
    std::atomic<bool> cancel_ { false };
    std::atomic<float> progress_ { 0.0f };
    std::shared_ptr<bool> alive_ = std::make_shared<bool> (true);
};

} // namespace daw
