/**
 * 오디오 파일 형식을 인코딩하고 디코딩합니다.
 *
 * WAV(저장, 읽기), AIFF(읽기), FLAC(libFLAC), Ogg Vorbis(libvorbis), MP3(macOS의 AudioToolbox로 읽기)를 다룹니다.
 * 정수 샘플로 변환하는 규칙과 헤더 배치는 이전에 사용하던 JUCE의 저장 방식과 같습니다.
 * 그래서 같은 오디오는 같은 바이트가 됩니다.
 */
#pragma once

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace mr::codec
{

/**
 * 디코딩한 오디오입니다.
 *
 * 채널마다 -1..1 범위의 float 배열을 담습니다.
 */
struct Decoded
{
    std::vector<std::vector<float>> channels;
    double sampleRate = 0.0;
    int bitDepth = 0;
    bool floatingPoint = false;
    int64_t frames = 0;
    std::string format;   // "WAV file", "AIFF file", "FLAC file", "Ogg-Vorbis file", "MP3 file"
};

/**
 * 오디오 파일의 길이와 형식입니다.
 *
 * 전체를 디코딩하지 않고 읽습니다.
 * MP3는 AudioToolbox가 반환한 값을 사용합니다.
 */
struct Probe
{
    double sampleRate = 0.0;
    int64_t frames = 0;
    int channels = 0;
    int bitDepth = 0;
    bool floatingPoint = false;
    std::string format;
};

std::optional<Probe> probeFile (const std::string& path);

/**
 * 오디오 파일을 디코딩합니다.
 *
 * 읽지 못하면 nullopt를 반환하고 error에 이유를 기록합니다.
 */
std::optional<Decoded> decodeFile (const std::string& path, std::string& error);

/**
 * float를 32비트 정수로 변환합니다.
 *
 * 양 끝을 자르고 INT_MAX를 곱한 뒤 가장 가까운 정수로 반올림합니다.
 * 정확히 가운데이면 짝수 쪽으로 반올림합니다.
 */
int32_t floatToInt32 (float sample) noexcept;

struct WavLoop
{
    /**
     * 첫 샘플
     */
    int64_t start = 0;

    /**
     * 마지막 샘플(포함)
     */
    int64_t endInclusive = 0;
};

/**
 * WAV로 인코딩합니다.
 *
 * bitDepth 16, 24는 정수이고 32는 부동소수점입니다.
 */
std::vector<uint8_t> encodeWav (const float* const* channels, int numChannels, int64_t numFrames, double sampleRate, int bitDepth,
                                const std::optional<WavLoop>& loop = std::nullopt);

/**
 * 블록마다 이어서 기록하는 WAV 파일입니다.
 *
 * close()가 헤더의 크기를 수정합니다.
 */
class WavFileWriter
{
public:
    WavFileWriter (const std::string& path, double sampleRate, int numChannels, int bitDepth);
    ~WavFileWriter();
    WavFileWriter (const WavFileWriter&) = delete;
    WavFileWriter& operator= (const WavFileWriter&) = delete;

    bool ok() const noexcept { return file_ != nullptr; }
    bool write (const float* const* channels, int numFrames);
    bool close();
    int64_t frames() const noexcept { return frames_; }

private:
    std::FILE* file_ = nullptr;
    double sampleRate_;
    int channels_, bitDepth_;
    int64_t frames_ = 0;
    std::vector<uint8_t> scratch_;
};

/**
 * FLAC 16, 24비트로 인코딩합니다.
 *
 * compression은 libFLAC의 압축 단계 0~8입니다.
 * 실패하면 빈 벡터를 반환합니다.
 */
std::vector<uint8_t> encodeFlac (const float* const* channels, int numChannels, int64_t numFrames, double sampleRate, int bitDepth,
                                 int compression);

/**
 * Ogg Vorbis VBR(quality 0~10)로 인코딩합니다.
 *
 * 스트림 번호는 serial입니다.
 * 실패하면 빈 벡터를 반환합니다.
 */
std::vector<uint8_t> encodeVorbis (const float* const* channels, int numChannels, int64_t numFrames, double sampleRate, int quality,
                                   uint32_t serial);

} // namespace mr::codec
