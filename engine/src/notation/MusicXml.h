/**
 * 악보 모델을 MusicXML 4.0(partwise)으로 저장합니다.
 *
 * 악보 프로그램(MuseScore, Finale, Sibelius, Dorico)이 이 파일을 읽습니다.
 */
#pragma once

#include "notation/Notation.h"

#include <juce_core/juce_core.h>

#include <string>

namespace mr
{

std::string musicXml (const Score& score);

/**
 * 악보를 MusicXML 파일로 저장합니다.
 *
 * 실패하면 Failure("io", ...)를 던집니다.
 */
void writeMusicXml (const Score& score, const juce::File& file);

} // namespace mr
