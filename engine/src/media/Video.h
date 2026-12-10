/**
 * macOS의 AVFoundation으로 영상 파일을 다룹니다.
 *
 * 정보 읽기, 시각의 프레임 읽기, 순서대로 디코딩하기, 소리 추출, 장면 전환 찾기, 음악을 입혀 저장하기를 제공합니다.
 * 곡의 소리에는 사용하지 않습니다.
 * 다른 플랫폼에서는 videoSupported()가 false이고 모든 함수가 실패합니다.
 */
#pragma once

#include "io/Codecs.h"
#include "media/Timecode.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mr::media
{

bool videoSupported();

/**
 * 영상으로 여는 확장자(.mp4, .mov, .m4v)인지 판단합니다.
 */
bool isVideoFileName (const std::string& path);

struct VideoInfo
{
    double durationSeconds = 0.0;

    /**
     * 프레임 레이트
     *
     * 영상 트랙의 가장 짧은 프레임 길이로 계산하고 없으면 명목 프레임 레이트를 사용합니다.
     */
    FrameRate rate;

    /**
     * 영상 트랙의 프레임 수
     */
    int64_t frames = 0;

    /**
     * 화면에 보이는 크기(회전 반영)
     */
    int width = 0, height = 0;

    /**
     * 코덱("avc1", "hvc1", "apcn" ...)
     */
    std::string codec;
    bool hasAudio = false;
    double audioSampleRate = 0.0;
    int audioChannels = 0;
};

std::optional<VideoInfo> probeVideo (const std::string& path, std::string& error);

/**
 * 8비트 RGBA(알파 255) 그림입니다.
 *
 * 위 줄부터 저장합니다.
 */
struct VideoImage
{
    int width = 0, height = 0;

    /**
     * 프레임이 보이기 시작하는 시각
     */
    double seconds = 0.0;
    std::vector<uint8_t> rgba;
    bool empty() const noexcept { return rgba.empty(); }
};

/**
 * 그림을 PNG로 저장합니다.
 *
 * 실패하면 false를 반환하고 error에 이유를 기록합니다.
 */
bool writePng (const VideoImage& image, const std::string& path, std::string& error);

/**
 * 지정한 시각의 프레임을 읽습니다.
 *
 * 파일을 열어 둔 채 여러 번 읽습니다.
 * 한 번에 한 스레드에서만 호출합니다.
 */
class VideoFrames
{
public:
    explicit VideoFrames (const std::string& path);
    ~VideoFrames();
    VideoFrames (const VideoFrames&) = delete;
    VideoFrames& operator= (const VideoFrames&) = delete;

    bool ok() const noexcept;
    const std::string& error() const noexcept;
    const VideoInfo& info() const noexcept;

    /**
     * seconds 위치의 프레임을 반환합니다.
     *
     * toleranceSeconds가 0이면 그 시각에 보이는 프레임을 반환합니다.
     * 그림은 비율을 유지하며 maxWidth, maxHeight 안으로 줄입니다. 0은 제한이 없다는 뜻입니다.
     */
    std::optional<VideoImage> frameAt (double seconds, int maxWidth = 0, int maxHeight = 0, double toleranceSeconds = 0.0);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/**
 * 재생용으로 프레임을 순서대로 디코딩합니다.
 *
 * startSeconds에 보이는 프레임부터 표시 순서로 디코딩합니다.
 */
class VideoDecoder
{
public:
    VideoDecoder (const std::string& path, double startSeconds, int maxWidth = 0, int maxHeight = 0);
    ~VideoDecoder();
    VideoDecoder (const VideoDecoder&) = delete;
    VideoDecoder& operator= (const VideoDecoder&) = delete;

    bool ok() const noexcept;
    const std::string& error() const noexcept;

    /**
     * 다음 프레임을 out에 디코딩합니다.
     *
     * 끝에 도달했거나 실패하면 false를 반환합니다.
     */
    bool next (VideoImage& out);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/**
 * 영상의 소리를 읽습니다.
 *
 * 소리 트랙을 모두 섞습니다.
 * sampleRate가 0이면 원래 샘플레이트를 사용합니다.
 * 소리가 없으면 nullopt를 반환하고 error에 이유를 기록합니다.
 */
std::optional<codec::Decoded> readVideoAudio (const std::string& path, double sampleRate, std::string& error);

// ---- 장면 바뀜 ----
struct SceneOptions
{
    /**
     * 이웃 프레임 밝기 히스토그램 차이(0..1)의 하한
     */
    double threshold = 0.2;

    /**
     * 주변 차이에 대한 배율
     *
     * 차이가 주변(앞뒤 0.5초) 차이의 중앙값보다 이 배율만큼 커야 합니다.
     */
    double ratio = 3.0;

    /**
     * 후보 사이의 가장 짧은 간격
     *
     * 후보가 이보다 가까우면 차이가 큰 후보를 선택합니다.
     */
    double minGapSeconds = 0.4;
};

struct SceneChange
{
    /**
     * 새 장면의 첫 프레임 시각
     */
    double seconds = 0.0;
    int64_t frame = 0;

    /**
     * 장면 전환 위치의 차이(0..1)
     */
    double score = 0.0;
};

/**
 * 프레임마다의 차이에서 장면 전환 후보를 선택합니다.
 *
 * 차이는 앞 프레임과의 차이이고 0번 프레임은 0입니다.
 * 계산만 하는 함수이고 테스트가 사용합니다.
 */
std::vector<size_t> pickSceneChanges (const std::vector<double>& differences, double fps, const SceneOptions& options);

/**
 * 영상 파일에서 장면 전환을 찾습니다.
 *
 * progress는 0..1 값을 입력받고 false를 반환하면 중단합니다.
 */
std::optional<std::vector<SceneChange>> detectSceneChanges (const std::string& path, const SceneOptions& options, std::string& error,
                                                            const std::function<bool (double)>& progress = {});

// ---- 음악을 영상에 입혀 저장하기 ----
/**
 * 영상에 입힐 곡의 소리입니다(채널마다 float).
 *
 * 영상의 t초에는 곡의 t + offsetSeconds초가 위치합니다.
 * 곡 밖은 무음입니다.
 */
struct ScoreAudio
{
    const float* const* channels = nullptr;
    int numChannels = 0;
    int64_t frames = 0;
    double sampleRate = 48000.0;
    double offsetSeconds = 0.0;
};

struct ScoreVideoOptions
{
    /**
     * 영상의 원래 소리를 섞는지 여부
     *
     * false이면 원래 소리를 제거합니다.
     */
    bool mixOriginal = false;
    double originalGainDb = 0.0;
    int aacBitrate = 256000;
};

struct ScoreVideoReport
{
    /**
     * 영상의 길이
     *
     * 소리도 이 길이입니다.
     */
    double durationSeconds = 0.0;

    /**
     * 다시 인코딩하지 않고 복사한 영상 샘플 수
     */
    int64_t videoSamples = 0;

    /**
     * 기록한 소리 프레임 수(AAC 인코딩 전)
     */
    int64_t audioFrames = 0;

    /**
     * 영상 안에 들어간 곡의 길이
     */
    double musicSeconds = 0.0;
    bool mixedOriginal = false;

    /**
     * 파일 형식("mp4", "mov", "m4v")
     */
    std::string fileType;
};

/**
 * 영상에 음악을 입혀 저장합니다.
 *
 * 영상 샘플은 그대로 복사하고 소리는 AAC로 인코딩합니다.
 * 출력 형식은 확장자(.mp4, .mov, .m4v)로 선택합니다.
 */
std::optional<ScoreVideoReport> writeScoredVideo (const std::string& videoPath, const ScoreAudio& audio, const std::string& outputPath,
                                                  const ScoreVideoOptions& options, std::string& error);

/**
 * 영상 트랙의 압축 샘플 하나의 표시 시각과 바이트 해시입니다.
 *
 * 표시 시각은 편집 목록을 적용한 영상의 초이고 마이크로초 단위로 반올림합니다.
 * 다시 인코딩하지 않았는지 비교하는 데 사용합니다.
 */
struct SampleDigest
{
    double seconds = 0.0;
    size_t bytes = 0;
    uint64_t hash = 0;
    bool operator== (const SampleDigest& o) const noexcept { return seconds == o.seconds && bytes == o.bytes && hash == o.hash; }
};
std::optional<std::vector<SampleDigest>> videoSampleDigests (const std::string& path, std::string& error);

// ---- 테스트 영상 ----
/**
 * 테스트 영상의 설정입니다.
 *
 * 프레임마다 맨 위 줄에 프레임 번호(그레이 부호 16비트)를 흰 칸과 검은 칸으로 그립니다.
 * 그 아래에는 장면마다 다른 배경과 움직이는 사각형을 그립니다.
 * clickSeconds가 있으면 그 시각에 짧은 클릭(1 kHz, 5 ms)이 든 AAC 소리 트랙을 추가합니다.
 */
struct TestPattern
{
    static constexpr int numberBits = 16;
    FrameRate rate { 30, 1 };
    int frames = 90;
    int width = 320, height = 180;

    /**
     * 새 장면이 시작하는 프레임
     */
    std::vector<int64_t> sceneCuts;
    std::vector<double> clickSeconds;
    double audioSampleRate = 48000.0;

    /**
     * 화면에서 시계 방향으로 90도씩 회전해 보이게 하는 횟수(preferredTransform)
     */
    int quarterTurns = 0;
};
bool writeTestPattern (const std::string& path, const TestPattern& pattern, std::string& error);

/**
 * 테스트 영상의 그림에서 프레임 번호를 읽습니다.
 *
 * 읽지 못하면 -1을 반환합니다.
 */
int64_t readPatternFrame (const VideoImage& image);

} // namespace mr::media
