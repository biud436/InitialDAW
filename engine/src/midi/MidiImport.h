/**
 * 표준 MIDI 파일(형식 0, 1)을 곡 JSON 트리로 읽습니다.
 *
 * 다른 곳에서 연주하거나 스케치한 음악을 곡으로 가져올 때 사용합니다.
 */
#pragma once

#include "instruments/Registry.h"

#include <juce_core/juce_core.h>

#include <string>
#include <vector>

namespace mr
{

struct MidiImportOptions
{
    /**
     * 곡 제목
     *
     * 비어 있으면 첫 트랙의 이름이나 파일 이름을 사용합니다.
     */
    std::string title;

    /**
     * 기본 악기
     *
     * 프로그램 체인지가 없거나 맞는 악기가 없을 때 사용합니다.
     */
    std::string defaultInstrument = "grand-piano";

    /**
     * 악기 레지스트리
     *
     * 있으면 GM 프로그램에 맞는 악기 가운데 등록된 악기만 선택합니다.
     */
    const Registry* registry = nullptr;
};

struct MidiImportReport
{
    int tracks = 0;
    int notes = 0;
    int lyrics = 0;
    int markers = 0;
    int controllerPoints = 0;
    int tempoPoints = 0;
    double lengthBeats = 0.0;
    std::vector<std::string> warnings;
};

/**
 * MIDI 파일을 곡 JSON 트리로 가져옵니다.
 *
 * MIDI 트랙마다 곡의 트랙을 하나씩 생성하고 한 트랙에 채널이 여럿이면 채널마다 생성합니다.
 * 채널 10은 드럼 세트입니다.
 * 가사(FF 05)는 같은 위치의 음표에 붙입니다.
 * 마커(FF 06)는 곡의 markers로 가져옵니다.
 * 컨트롤러, 피치 벤드, 채널 애프터터치는 step 오토메이션으로 가져옵니다.
 * 박자는 첫 박자만 사용하고 뒤의 박자 변경은 경고합니다.
 * 읽을 수 없으면 Failure("io" 또는 "midi")를 던집니다.
 */
juce::var importMidi (const juce::File& file, const MidiImportOptions& options, MidiImportReport& report);

/**
 * GM 프로그램 번호(0..127)에 맞는 악기 이름을 반환합니다.
 *
 * 드럼 채널은 drum-kit입니다.
 * 등록된 악기가 아니면 빈 문자열을 반환합니다.
 */
std::string instrumentForProgram (int program, bool drums, const Registry* registry);

} // namespace mr
