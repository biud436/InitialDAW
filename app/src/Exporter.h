/**
 * 곡을 오디오 파일로 내보냅니다.
 *
 * 엔진의 오프라인 렌더링으로 곡을 오디오 파일에 저장합니다.
 * 오프라인 렌더링은 재생과 같은 트랙 체인을 사용합니다.
 * 내보내기는 백그라운드 스레드에서 실행하고 진행률을 알립니다.
 */
#pragma once

#include "composition/Composition.h"
#include "io/AudioFile.h"
#include "media/Video.h"
#include "rendering/OfflineRenderer.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <memory>

namespace daw
{

enum class ExportRange { song, loop, bars };

struct ExportSettings
{
    juce::File output;
    mr::AudioFileType type = mr::AudioFileType::wav;
    /**
     * 비트 깊이
     *
     * WAV는 16, 24, 32이고 FLAC은 16, 24입니다.
     */
    int bitDepth = 24;

    /**
     * 품질
     *
     * Ogg는 0~10이고 MP3는 kbps입니다.
     * 0보다 작으면 기본값을 사용합니다.
     */
    int quality = -1;
    double sampleRate = 48000.0;
    ExportRange range = ExportRange::song;

    /**
     * 마디 범위
     *
     * 1부터 세고 끝 마디를 포함합니다.
     */
    int firstBar = 1, lastBar = 1;

    /**
     * 마디 범위의 끝 뒤에서 음량을 줄이는 길이
     */
    double fadeSeconds = 2.0;

    /**
     * 스템 저장 여부
     *
     * 곡 전체를 내보낼 때만 사용합니다.
     * output 옆의 <이름>_stems 폴더에 트랙과 버스마다 WAV를 저장합니다.
     */
    bool stems = false;

    /**
     * MIDI 파일 저장 여부
     *
     * output 옆에 <이름>.mid를 저장합니다.
     */
    bool midi = false;

    /**
     * 영상 내보내기 여부
     *
     * 곡의 영상에 음악을 입힌 .mp4를 저장합니다.
     * 영상 샘플은 그대로 복사합니다.
     * 소리는 AAC로 인코딩하고 quality는 kbps 단위입니다.
     * 범위는 영상의 길이이고 스템은 저장하지 않습니다.
     */
    bool video = false;

    /**
     * 영상의 원래 소리를 섞을지 여부
     */
    bool videoMixOriginal = false;
};

const char* extensionFor (mr::AudioFileType type);
juce::String extensionFor (const ExportSettings& settings);
/**
 * 곡의 영상 파일을 반환합니다.
 *
 * 곡에 영상이 없거나 영상을 열 수 없으면 빈 File을 반환합니다.
 */
juce::File exportableVideo (const mr::Composition& composition);
juce::File stemsFolderFor (const juce::File& output);
juce::File midiFileFor (const juce::File& output);
mr::RenderOptions renderOptionsFor (const mr::Composition& composition, const ExportSettings& settings);
bool usesPluginInstruments (const mr::Composition& composition);

struct ExportResult
{
    bool ok = false;
    bool cancelled = false;
    juce::String error;
    mr::RenderReport report;
    juce::File output, stems, midi;
    std::optional<mr::media::ScoreVideoReport> video;
};

/**
 * 곡을 내보내는 작업
 *
 * 플러그인 악기가 있으면 악기를 start() 안에서 생성합니다.
 * start()는 메시지 스레드에서 호출합니다.
 * 렌더링은 백그라운드 스레드에서 실행합니다.
 * 작업이 끝나면 onDone을 메시지 스레드에서 호출합니다.
 * 객체를 삭제하면 작업을 멈추고 끝날 때까지 기다립니다.
 * 악기는 객체를 삭제하는 스레드에서 삭제합니다.
 */
class ExportJob final : private juce::Thread
{
public:
    ExportJob (mr::Composition composition, ExportSettings settings, std::function<void (const ExportResult&)> onDone);
    ~ExportJob() override;

    void start();
    void cancel() noexcept { cancel_.store (true); }
    float progress() const noexcept { return progress_.load(); }
    bool builtOnMessageThread() const noexcept { return builtOnMessageThread_; }

private:
    void run() override;
    /**
     * 렌더링 옵션을 반환합니다.
     *
     * 옵션은 멈추기, 진행률 보고, 영상에 입히기를 설정합니다.
     */
    mr::RenderOptions options();

    mr::Composition composition_;
    std::optional<mr::media::ScoreVideoReport> video_;
    ExportSettings settings_;
    std::function<void (const ExportResult&)> onDone_;
    std::unique_ptr<mr::OfflineRender> render_;
    juce::String buildError_;
    bool builtOnMessageThread_ = false;
    bool stemsExisted_ = false;
    std::atomic<bool> cancel_ { false };
    std::atomic<float> progress_ { 0.0f };
    std::shared_ptr<bool> alive_ = std::make_shared<bool> (true);
};

} // namespace daw
