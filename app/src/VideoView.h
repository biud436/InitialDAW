/**
 * 영상 보기입니다.
 *
 * 트랙 보기의 영상 레인에 섬네일을 표시합니다.
 * 섬네일은 백그라운드 스레드가 미리 읽어 둡니다.
 * 영상 창은 재생 위치의 프레임을 표시합니다.
 */
#pragma once

#include "media/Timecode.h"
#include "media/Video.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <vector>

namespace daw
{

juce::Image toImage (const mr::media::VideoImage& image);

/**
 * 영상 레인의 섬네일 캐시입니다.
 *
 * step초 길이의 칸마다 그 시각 주변의 프레임을 백그라운드 스레드가 읽습니다.
 * 프레임은 칸 길이의 절반 안에 있으면 됩니다.
 * synchronous이면 get이 그 자리에서 프레임을 읽습니다.
 * 이 방식은 스냅샷과 테스트에서 사용합니다.
 */
class VideoThumbnails final : private juce::Thread, private juce::AsyncUpdater
{
public:
    VideoThumbnails (const juce::File& file, int height, bool synchronous, std::function<void()> changed);
    ~VideoThumbnails() override;

    const juce::File& file() const noexcept { return file_; }

    /**
     * 칸 번호 index의 섬네일을 반환합니다.
     *
     * 칸의 시각은 index * step입니다.
     * 섬네일이 없으면 읽기를 요청하고 빈 그림을 반환합니다.
     */
    juce::Image get (int64_t index, double step);

private:
    /**
     * 캐시 키
     *
     * 칸 번호와 마이크로초 단위의 칸 길이입니다.
     */
    using Key = std::pair<int64_t, int64_t>;
    void run() override;
    void handleAsyncUpdate() override;
    juce::Image read (const Key& key);
    void store (const Key& key, const juce::Image& image);

    const juce::File file_;
    const int height_;
    const bool synchronous_;
    std::function<void()> changed_;

    /**
     * 프레임 읽기 객체
     *
     * 읽는 스레드 하나만 사용합니다.
     */
    std::unique_ptr<mr::media::VideoFrames> frames_;
    std::mutex lock_;
    std::map<Key, juce::Image> cache_;

    /**
     * 캐시에 추가한 순서
     *
     * 오래된 키부터 놓고 캐시 크기를 제한할 때 사용합니다.
     */
    std::deque<Key> order_;

    /**
     * 읽기를 요청한 키
     *
     * 나중에 요청한 키를 먼저 읽습니다.
     */
    std::vector<Key> pending_;
    std::set<Key> failed_;
};

/**
 * 재생 위치의 프레임을 표시합니다.
 *
 * 프레임은 백그라운드 스레드가 읽습니다.
 * 멈춘 동안에는 그 시각의 프레임을 찾아 읽습니다.
 * 재생 중에는 순차 디코딩으로 프레임을 미리 읽어 둡니다.
 */
class VideoView final : public juce::Component, private juce::AsyncUpdater
{
public:
    VideoView();
    ~VideoView() override;

    /**
     * 영상 파일을 지정합니다.
     *
     * 빈 File이면 영상이 없는 상태입니다.
     */
    void setVideo (const juce::File& file, mr::media::FrameRate rate, double durationSeconds);

    /**
     * 표시할 시각을 영상의 초 단위로 지정합니다.
     *
     * 곡의 위치가 영상 밖이면 영상 밖의 시각을 지정합니다.
     */
    void setTime (double videoSeconds, bool playing);

    /**
     * videoSeconds 시각의 프레임을 바로 읽어 표시합니다.
     *
     * 스냅샷과 테스트에서 사용합니다.
     */
    void showFrameNow (double videoSeconds);

    /**
     * 표시 중인 프레임의 시각을 반환합니다.
     *
     * 표시 중인 프레임이 없으면 빈 값을 반환합니다.
     */
    std::optional<double> shownSeconds() const;
    const juce::Image& shownImage() const noexcept { return image_; }

    /**
     * 백그라운드 스레드가 새로 읽은 프레임을 가져옵니다.
     *
     * 보통은 알림을 받아 프레임을 가져옵니다.
     * 메시지 루프 없이 기다리는 테스트가 이 함수를 호출합니다.
     */
    bool pollFrame();

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    class Feed;
    void handleAsyncUpdate() override;

    juce::File file_;
    mr::media::FrameRate rate_;
    double duration_ = 0.0;
    double time_ = 0.0;
    juce::Image image_;
    std::optional<double> imageSeconds_;
    std::unique_ptr<Feed> feed_;
};

class VideoWindow final : public juce::DocumentWindow
{
public:
    explicit VideoWindow (juce::Component* centreAround);
    VideoView& view() noexcept { return *view_; }
    std::function<void()> onClose;
    void closeButtonPressed() override;

private:
    VideoView* view_ = nullptr;
};

} // namespace daw
