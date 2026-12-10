/**
 * 연주 가능성을 검사합니다.
 *
 * 트랙 하나를 손 하나로 간주하고 건반 악기에서 칠 수 없는 위치를 찾습니다.
 * 함께 누르는 음의 벌림과 수, 손 위치 이동의 거리와 시간, 음 사이의 시간, 페달 없이 유지하는 음의 벌림, 두 손의 겹침을 검사합니다.
 */
#pragma once

#include "composition/Composition.h"

#include <string>
#include <vector>

namespace mr
{

struct PlayabilityOptions
{
    /**
     * 검사할 트랙(손마다 트랙 하나)
     *
     * 비어 있으면 scorePart가 있는 트랙을 사용합니다.
     * 그런 트랙도 없으면 음표가 있는 모든 트랙(오디오 제외)을 사용합니다.
     */
    std::vector<size_t> tracks;

    /**
     * 함께 치는 음의 벌림 한계(반음)
     *
     * 14는 장9도입니다.
     */
    int span = 14;

    /**
     * 굴려 치는 화음의 벌림 한계(반음)
     *
     * 17은 완전11도입니다.
     */
    int rolledSpan = 17;

    /**
     * 한 손이 함께 치는 음 수의 한계
     */
    int maxNotes = 5;

    /**
     * 이어 치는 음 사이의 최소 시간
     */
    double minGapSeconds = 0.085;

    /**
     * 같은 건반을 다시 치는 최소 시간
     */
    double repeatSeconds = 0.10;

    /**
     * 손 위치를 이동하는 데 드는 기본 시간
     *
     * 이동 시간은 shiftSeconds에 반음마다 shiftPerSemitone을 더한 값입니다.
     */
    double shiftSeconds = 0.09;
    double shiftPerSemitone = 0.010;

    /**
     * 페달을 밟은 것으로 간주하는 CC64 값
     *
     * CC64가 이 값 이상이면 페달이 음을 유지합니다. 반 페달을 포함합니다.
     */
    int pedalDown = 40;
};

struct PlayabilityIssue
{
    size_t track = 0;

    /**
     * 마디(1부터)
     */
    int bar = 1;

    /**
     * 마디 안의 박(1부터)
     */
    double beat = 1.0;
    double startBeat = 0.0;
    std::string kind;                    // span, notes, shift, fast, repeat, held, overlap
    std::vector<int> pitches;

    /**
     * 측정값과 한계
     *
     * span, held, notes는 반음과 음 수이고 shift, fast, repeat은 초입니다.
     */
    double value = 0.0, limit = 0.0;

    /**
     * shift에서 이동한 거리(반음)
     */
    int semitones = 0;
};

struct PlayabilityHand
{
    size_t track = 0;
    size_t notes = 0;

    /**
     * 함께 친 음의 가장 넓은 벌림
     */
    int widestSpan = 0;

    /**
     * 이어 친 음 사이의 가장 짧은 시간
     *
     * 없으면 0입니다.
     */
    double fastestSeconds = 0.0;
};

struct PlayabilityReport
{
    std::vector<PlayabilityHand> hands;

    /**
     * 발견한 문제(곡의 순서)
     */
    std::vector<PlayabilityIssue> issues;
};

PlayabilityReport checkPlayability (const Composition& composition, const PlayabilityOptions& options = {});

} // namespace mr
