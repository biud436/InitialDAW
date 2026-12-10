/**
 * 외부 파일이 필요 없는 내장 신스입니다.
 *
 * 테스트와 스케치용이며 결정적입니다. 노이즈도 시드에서 생성합니다.
 * 프리셋의 값(필터, 엔벨로프, 비브라토, 출력)은 파라미터 표로 제공하고 레지스트리와 트랙이 덮어씁니다.
 */
#pragma once

#include "core/Parameter.h"
#include "instruments/Instrument.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mr
{

class Diagnostics;
class TempoMap;
namespace json
{
class ObjectReader;
}

using SynthValues = std::map<std::string, double>;

std::vector<std::string> simpleSynthPresets();

/**
 * 프리셋의 합성 방식(subtractive, piano, pluck, drums)을 반환합니다.
 *
 * 모르는 프리셋이면 빈 문자열을 반환합니다.
 */
std::string synthEngineName (const std::string& preset);

/**
 * 프리셋의 파라미터 표를 화면 순서로 반환합니다.
 *
 * defaultValue는 프리셋의 값이고 base(레지스트리의 parameters)가 있으면 그 값이 기본값입니다.
 */
std::vector<ParameterInfo> synthParameters (const std::string& preset, const SynthValues* base = nullptr);

/**
 * 모든 프리셋을 통틀어 key의 범위를 반환합니다.
 *
 * 곡을 읽을 때 검사에 사용하고 없으면 nullptr를 반환합니다.
 */
const ParameterInfo* findSynthParameter (const std::string& key);
std::vector<std::string> synthParameterKeys();

/**
 * 선택형 파라미터(choiceNames가 있는 파라미터)의 이름을 값으로 변환합니다.
 *
 * 모르는 이름이면 nullopt를 반환합니다.
 */
std::optional<double> synthChoiceValue (const ParameterInfo& p, const std::string& name);

/**
 * 곡과 레지스트리의 신스 값 하나를 읽습니다.
 *
 * 값은 범위 안의 수이거나 선택형 파라미터의 이름("filterMode": "highpass")입니다.
 * 잘못되면 오류를 기록하고 nullopt를 반환합니다.
 */
std::optional<double> readSynthValue (json::ObjectReader& r, const std::string& key, const ParameterInfo& p, Diagnostics& d);

/**
 * 화면의 그래프에 사용하는 파형을 반환합니다.
 *
 * 감산 프리셋의 오실레이터를 섞은 파형의 한 주기(가장 낮은 옥타브의 주기)이고 최댓값을 1로 맞춥니다.
 * 감산 프리셋이 아니면 빈 목록을 반환합니다.
 */
std::vector<float> synthWaveform (const std::string& preset, const SynthValues& values, int points);

/**
 * 신스 필터(2극 SVF)의 주파수 응답(dB)을 반환합니다.
 *
 * 처리와 같은 수식을 사용합니다.
 * mode는 0이 저역 통과, 1이 고역 통과, 2가 대역 통과(가운데에서 0 dB)입니다.
 */
std::vector<double> synthFilterResponseDb (double cutoffHz, double resonance, double sampleRate, const std::vector<double>& frequenciesHz,
                                           int mode = 0);

/**
 * 내장 신스를 생성합니다.
 *
 * 프리셋 위에 base를, 그 다음에 track의 값을 덮어씁니다.
 * tempo는 박 단위 길이의 효과음(club-drums)이 사용하고 사본을 보관하며 없으면 120 BPM입니다.
 * 실패하면 nullptr를 반환하고 error에 이유를 기록합니다.
 */
std::unique_ptr<Instrument> makeSimpleSynth (const std::string& preset, uint64_t seed, std::string& error,
                                             const SynthValues* base = nullptr, const SynthValues* track = nullptr,
                                             const TempoMap* tempo = nullptr);

} // namespace mr
