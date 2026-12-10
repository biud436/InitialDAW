/**
 * 곡을 표준 MIDI 파일(형식 1, 4분음표당 960틱)로 내보냅니다.
 *
 * 다른 DAW에서 열어 편집할 때 사용합니다.
 */
#pragma once

#include "composition/Composition.h"

#include <cstdint>
#include <optional>

namespace mr
{

struct MidiExportReport
{
    int tracks = 0;
    int notes = 0;

    /**
     * 가사 메타 이벤트 수
     */
    int lyrics = 0;

    /**
     * 마커 메타 이벤트 수
     */
    int markers = 0;
    double lengthBeats = 0.0;
};

/**
 * 곡을 MIDI 파일로 내보냅니다.
 *
 * humanized이면 연주 처리(휴머나이즈, 스윙, 레가토)를 거친 시각을 박으로 되돌려 기록합니다.
 * 음표의 가사는 음 켜짐 위치의 가사 메타 이벤트로 기록합니다.
 * 곡의 마커는 첫 트랙의 마커 메타 이벤트로 기록합니다.
 */
MidiExportReport exportMidi (const Composition& composition, const juce::File& output, bool humanized, std::optional<uint64_t> seed);

} // namespace mr
