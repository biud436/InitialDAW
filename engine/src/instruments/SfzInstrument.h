/**
 * sfizz로 SFZ 악기를 연주합니다.
 *
 * 아티큘레이션마다 SFZ 파일이 따로 있으면 파일마다 MIDI 채널 하나를 배정하고 그 채널의 음표를 그 파일로 보냅니다.
 * 음표의 채널은 이벤트 빌더가 변경합니다.
 * 컨트롤러는 모든 파일에 보냅니다.
 *
 * 프로필의 dynamics.layers가 있고 이 트랙에 다이내믹스 오토메이션이 있으면 각 음표를 층의 벨로시티마다 함께 울립니다.
 * 그리고 다이내믹스 값으로 등전력 크로스페이드합니다.
 */
#pragma once

#include "instruments/Instrument.h"

#include <memory>
#include <string>

namespace mr
{

struct InstrumentDef;
struct InstrumentContext;

std::unique_ptr<Instrument> makeSfzInstrument (const InstrumentDef& def, const InstrumentContext& context, std::string& error);

/**
 * 이벤트 빌더가 사용하는 채널 배정을 반환합니다.
 *
 * 파일이 있는 아티큘레이션이면 그 채널(1부터)이고 없으면 0입니다.
 */
int sfzChannelFor (const InstrumentDef& def, const std::string& articulation);

bool sfzAvailable();

} // namespace mr
