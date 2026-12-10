/**
 * 그루브입니다.
 *
 * 격자 칸마다의 타이밍 차이(박)와 벨로시티 배율을 한 주기(칸 수 x 격자) 동안 기록합니다.
 * 주기는 곡의 0박에서 시작합니다.
 * 음표나 오디오의 어택에서 추출하고 음표(NoteEdits)와 오디오 클립의 워프 마커(quantizedWarp)에 적용합니다.
 */
#pragma once

#include "composition/NoteEdits.h"

#include <juce_core/juce_core.h>

#include <optional>
#include <string>
#include <vector>

namespace mr
{

struct GrooveStep
{
    /**
     * 격자 위치와의 타이밍 차이(박)
     *
     * 양수이면 늦습니다.
     */
    double offset = 0.0;

    /**
     * 벨로시티 배율
     */
    double velocity = 1.0;
    bool operator== (const GrooveStep& o) const { return offset == o.offset && velocity == o.velocity; }
};

struct Groove
{
    /**
     * 기본 그루브의 id
     *
     * 사용자 그루브는 비어 있습니다.
     */
    std::string id;
    std::string name;
    double grid = 0.25;
    std::vector<GrooveStep> steps;
    double lengthBeats() const noexcept { return grid * (double) steps.size(); }
};

/**
 * 기본 그루브 목록을 반환합니다.
 *
 * 8분음표와 16분음표 스윙, 느긋하게, 서두르게가 있습니다.
 * 스윙은 짝의 둘째 음표가 박의 몇 %에 오는지로 구분합니다.
 */
const std::vector<Groove>& factoryGrooves();
const Groove* findFactoryGroove (const std::string& id);

/**
 * JSON { "name", "grid", "steps": [ { "offset", "velocity" } ] }에서 그루브를 읽습니다.
 *
 * 형식이 잘못되면 nullopt를 반환하고 error에 이유를 기록합니다.
 */
std::optional<Groove> grooveFromJson (const juce::var& json, std::string& error);
juce::var grooveJson (const Groove& groove);

/**
 * beat를 그루브에 맞춘 위치를 반환합니다.
 *
 * 가까운 격자 위치에 그 칸의 타이밍 차이를 더한 값입니다.
 */
double grooveTarget (const Groove& groove, double beat);

/**
 * beat에서 가까운 칸의 벨로시티 배율을 반환합니다.
 */
double grooveVelocity (const Groove& groove, double beat);

/**
 * 음표에서 그루브를 추출합니다.
 *
 * [from, to) 안에서 시작하는 음표를 가까운 격자 위치에 모아 칸마다 타이밍 차이(중앙값)와 벨로시티 배율(평균에 대한 배율)을 측정합니다.
 * 음표가 없는 칸은 0과 1입니다.
 */
Groove grooveFromNotes (const std::vector<Note>& notes, double from, double to, double grid, double lengthBeats);

/**
 * 어택의 곡 박과 크기(dB)에서 그루브를 추출합니다.
 *
 * 벨로시티 배율은 크기 차이의 절반인 10^(dB 차이/40)입니다.
 * 벨로시티의 제곱이 크기라고 간주하기 때문입니다.
 */
Groove grooveFromHits (const std::vector<double>& beats, const std::vector<double>& levelsDb, double grid, double lengthBeats);

/**
 * 선택한 음표에 그루브를 적용합니다.
 *
 * 선택이 비어 있으면 모든 음표에 적용합니다.
 * 시작은 그루브 위치 쪽으로 timing만큼, 벨로시티는 그 칸의 배율 쪽으로 velocity만큼 이동합니다.
 * 길이는 그대로 둡니다.
 */
NoteEditResult applyGroove (const std::vector<EditNote>& notes, const NoteSelection& selection, const Groove& groove, double timing, double velocity);

} // namespace mr
