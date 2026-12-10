/**
 * 오디오 파일을 저장하고(WAV, FLAC, Ogg Vorbis, MP3) 읽습니다(WAV, AIFF, FLAC, Ogg).
 *
 * 저장할 때 날짜 같은 메타데이터를 기록하지 않습니다.
 * 그래서 같은 오디오는 언제나 같은 바이트가 됩니다.
 */
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>


namespace mr
{

namespace codec { class WavFileWriter; }

enum class AudioFileType { wav, flac, ogg, mp3 };

/**
 * 오디오 파일 형식과 품질입니다.
 *
 * bitDepth는 WAV(16, 24 정수, 32 부동소수점)와 FLAC(16, 24)에 사용합니다.
 * quality는 Ogg의 VBR 품질 0~10이고 MP3의 CBR kbps입니다.
 * 0보다 작으면 기본값을 사용합니다.
 */
struct AudioFileFormat
{
    AudioFileType type = AudioFileType::wav;
    int bitDepth = 24;
    int quality = -1;
};

struct AudioFileTags
{
    /**
     * 제목
     *
     * Ogg와 FLAC의 TITLE, MP3의 ID3v2.4 TIT2에 기록합니다. WAV에는 기록하지 않습니다.
     */
    std::string title;

    /**
     * 반복 구간 [loopStart, loopEnd)의 시작 샘플
     *
     * WAV smpl 청크와 Ogg, FLAC의 LOOPSTART, LOOPLENGTH에 기록합니다.
     */
    std::optional<int64_t> loopStart;
    std::optional<int64_t> loopEnd;
};

/**
 * 확장자(.wav, .flac, .ogg, .mp3)로 형식을 선택합니다.
 *
 * 모르는 확장자이면 빈 값을 반환합니다.
 */
std::optional<AudioFileType> audioFileTypeFor (const juce::File& file);
const char* audioFileTypeName (AudioFileType type);
int defaultQuality (AudioFileType type);   // Ogg 6, MP3 320

/**
 * LAME와 함께 빌드했는지 반환합니다.
 */
bool mp3EncoderAvailable();

/**
 * 저장하기 전에 형식과 값을 검사합니다.
 *
 * 렌더링 전에 호출합니다.
 * 맞지 않으면 Failure("invalid-input", ...)를 던집니다.
 */
void checkAudioFileFormat (const AudioFileFormat& format, double sampleRate, int channels, bool loop);

/**
 * 오디오 파일을 저장합니다.
 *
 * 형식이나 값이 맞지 않으면 Failure("invalid-input", ...)를 던집니다.
 * 저장하지 못하면 Failure("io", ...)를 던집니다.
 */
void writeAudioFile (const juce::File& file, const juce::AudioBuffer<float>& buffer, int start, int numSamples, double sampleRate,
                     const AudioFileFormat& format, const AudioFileTags& tags = {});

/**
 * WAV 파일을 저장합니다.
 *
 * bitDepth 16, 24는 정수이고 32는 부동소수점입니다.
 * 실패하면 Failure("io", ...)를 던집니다.
 */
void writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer, int numSamples, double sampleRate, int bitDepth);

/**
 * 블록마다 이어서 기록하는 WAV(스템)입니다.
 *
 * close()나 소멸자가 헤더를 마무리합니다.
 */
class StreamingWavWriter
{
public:
    StreamingWavWriter (const juce::File& file, double sampleRate, int channels, int bitDepth);
    ~StreamingWavWriter();
    void write (const juce::AudioBuffer<float>& buffer, int start, int numSamples);
    void close();
    const juce::File& file() const noexcept { return file_; }
    int64_t written() const noexcept { return written_; }

private:
    juce::File file_;
    std::unique_ptr<codec::WavFileWriter> writer_;
    int64_t written_ = 0;
};

struct AudioData
{
    juce::AudioBuffer<float> buffer;
    double sampleRate = 0.0;
    int bitDepth = 0;
    bool floatingPoint = false;
    int64_t samples = 0;
    std::string format;
};

AudioData readAudioFile (const juce::File& file);

/**
 * Ogg Vorbis와 FLAC 파일의 Vorbis 주석("KEY=value")을 읽습니다.
 *
 * 테스트와 검사가 사용합니다.
 * 읽지 못하면 빈 목록을 반환합니다.
 */
std::vector<std::string> readVorbisComments (const juce::File& file);

} // namespace mr
