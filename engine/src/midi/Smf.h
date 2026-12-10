/**
 * 표준 MIDI 파일(SMF)을 읽고 저장합니다.
 *
 * 이벤트는 틱 단위 시각과 상태 바이트부터 시작하는 원래 바이트를 담습니다.
 */
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mr::midi
{

struct Event
{
    /**
     * 시각(틱)
     *
     * SMPTE 파일을 초로 변환한 뒤에는 초입니다.
     */
    double time = 0.0;

    /**
     * 상태 바이트부터 시작하는 바이트
     *
     * 메타 이벤트는 FF, 종류, 가변 길이, 데이터 순입니다.
     */
    std::vector<uint8_t> bytes;

    uint8_t status() const noexcept { return bytes.empty() ? 0 : bytes[0]; }

    /**
     * 채널(1~16)을 반환합니다.
     *
     * 채널 메시지가 아니면 0을 반환합니다.
     */
    int channel() const noexcept;
    int data1() const noexcept { return bytes.size() > 1 ? bytes[1] : 0; }
    int data2() const noexcept { return bytes.size() > 2 ? bytes[2] : 0; }
    bool isNoteOn() const noexcept { return (status() & 0xf0) == 0x90 && data2() != 0; }
    bool isNoteOff() const noexcept { return (status() & 0xf0) == 0x80 || ((status() & 0xf0) == 0x90 && data2() == 0); }
    bool isController() const noexcept { return (status() & 0xf0) == 0xb0; }
    bool isProgramChange() const noexcept { return (status() & 0xf0) == 0xc0; }
    bool isChannelPressure() const noexcept { return (status() & 0xf0) == 0xd0; }
    bool isPitchWheel() const noexcept { return (status() & 0xf0) == 0xe0; }
    int pitchWheelValue() const noexcept { return data1() | (data2() << 7); }

    /**
     * 메타 이벤트의 종류를 반환합니다.
     *
     * 메타 이벤트가 아니면 -1을 반환합니다.
     */
    int metaType() const noexcept;

    /**
     * 메타 이벤트의 데이터 부분을 반환합니다.
     */
    std::vector<uint8_t> metaData() const;
    bool isText() const noexcept { const int t = metaType(); return t > 0 && t < 16; }

    /**
     * 텍스트 메타 이벤트의 UTF-8 문자열을 반환합니다.
     */
    std::string text() const;
    bool isTempo() const noexcept { return metaType() == 0x51; }

    /**
     * 4분음표 하나의 초를 반환합니다.
     *
     * 템포 이벤트가 아니면 0을 반환합니다.
     */
    double tempoSecondsPerQuarter() const;
    bool isTimeSignature() const noexcept { return metaType() == 0x58; }
    bool isKeySignature() const noexcept { return metaType() == 0x59; }
    bool isEndOfTrack() const noexcept { return metaType() == 0x2f; }

    static Event noteOn (int channel, int note, int velocity, double time);
    static Event noteOff (int channel, int note, double time);
    static Event controller (int channel, int number, int value, double time);
    static Event channelPressure (int channel, int value, double time);
    static Event pitchWheel (int channel, int value, double time);   // 0~16383
    static Event textMeta (int type, const std::string& utf8, double time);
    static Event tempo (int microsecondsPerQuarter, double time);
    static Event timeSignature (int numerator, int denominator, double time);
    static Event keySignature (int fifths, bool minor, double time);
};

/**
 * 트랙 하나의 이벤트 목록입니다.
 *
 * 음 켜짐마다 짝이 되는 음 끔을 찾아 연결합니다.
 */
class Sequence
{
public:
    Sequence() = default;

    /**
     * 목록을 복사합니다.
     *
     * 음 끔의 짝도 사본 안에서 다시 연결합니다.
     */
    Sequence (const Sequence& other);
    Sequence& operator= (const Sequence& other);
    Sequence (Sequence&&) noexcept = default;
    Sequence& operator= (Sequence&&) noexcept = default;

    /**
     * 이벤트를 삽입합니다.
     *
     * 같은 시각의 이벤트 뒤, 더 늦은 이벤트 앞에 삽입합니다.
     */
    void add (Event e);

    /**
     * 시각순으로 정렬합니다.
     *
     * 같은 시각의 이벤트는 삽입한 순서를 유지합니다.
     */
    void sort();

    /**
     * 음 켜짐마다 짝이 되는 음 끔을 연결합니다.
     *
     * 뒤에서 처음 만나는 같은 채널, 같은 음의 음 끔을 짝으로 둡니다.
     * 끄기 전에 같은 음이 다시 켜지면 그 위치에 음 끔을 삽입해 짝으로 둡니다.
     */
    void matchNoteOffs();

    size_t size() const noexcept { return items_.size(); }
    const Event& operator[] (size_t i) const { return items_[i]->event; }
    Event& operator[] (size_t i) { return items_[i]->event; }

    /**
     * i번 음 켜짐의 짝인 음 끔을 반환합니다.
     *
     * matchNoteOffs를 호출한 뒤에 사용하고 짝이 없으면 nullptr를 반환합니다.
     */
    const Event* noteOffFor (size_t i) const { return items_[i]->off; }

private:
    friend struct SequenceAccess;
    struct Item
    {
        Event event;
        const Event* off = nullptr;
    };
    std::vector<std::unique_ptr<Item>> items_;
};

struct File
{
    int format = 1;

    /**
     * 시간 형식
     *
     * 양수이면 4분음표당 틱입니다.
     * 음수이면 SMPTE이고 상위 바이트가 -초당 프레임, 하위 바이트가 프레임당 틱입니다.
     */
    int timeFormat = 960;
    std::vector<Sequence> tracks;
};

/**
 * 형식 1의 파일 바이트를 반환합니다.
 *
 * 트랙마다 같은 상태 바이트가 이어지면 생략합니다(러닝 스테이터스).
 * 트랙 끝 이벤트가 없으면 추가합니다.
 */
std::vector<uint8_t> write (const File& file);

/**
 * 파일 바이트를 읽습니다.
 *
 * 읽은 트랙은 시각순입니다.
 * 같은 시각에서는 음 끔이 같은 음의 켜짐보다 앞에 위치합니다.
 * 음 끔의 짝을 미리 찾아 둡니다.
 * MIDI 파일이 아니면 nullopt를 반환합니다.
 */
std::optional<File> read (const std::vector<uint8_t>& bytes);

/**
 * SMPTE 시각(틱)을 초로 변환합니다.
 *
 * timeFormat이 음수일 때 사용합니다.
 */
void convertSmpteToSeconds (File& file);

} // namespace mr::midi
