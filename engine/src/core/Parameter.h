/**
 * 파라미터 하나의 설명입니다.
 *
 * 효과와 내장 신스가 같은 형식으로 제공합니다.
 * 검사와 앱 화면은 같은 표를 사용합니다.
 */
#pragma once

#include <string>
#include <vector>

namespace mr
{

struct ParameterInfo
{
    std::string key;
    double minimum = 0.0;
    double maximum = 1.0;
    double defaultValue = 0.0;

    /**
     * 단위
     *
     * dB, Hz, ms, s, cents, semitones, ratio, percent(0..1을 %로), pan(-1..1을 L, R로), dB/oct, beats(4분음표 박) 가운데 하나입니다.
     * 비어 있으면 숫자만 표시합니다.
     */
    std::string unit;

    /**
     * 로그 눈금 여부
     *
     * 주파수, 시간, 비율에 사용합니다.
     */
    bool logarithmic = false;

    /**
     * 화면 손잡이의 가운데 값
     *
     * 0이 아니면 손잡이 가운데가 이 값입니다.
     * 0을 포함하는 넓은 범위에 사용합니다.
     */
    double skewMid = 0.0;

    /**
     * 켜고 끄는 값 여부
     *
     * 값은 0 또는 1입니다.
     */
    bool toggle = false;

    /**
     * 허용하는 값 목록
     *
     * 이 값들만 허용합니다. eq의 기울기가 예입니다.
     */
    std::vector<double> choices;

    /**
     * choices의 이름
     *
     * 곡에는 이름으로 저장합니다. 내장 신스의 filterMode가 예입니다.
     */
    std::vector<std::string> choiceNames;

    /**
     * 생략 가능 여부
     *
     * 값이 없으면 eq의 차단처럼 꺼지거나 reverb의 dryDb, wetDb처럼 다른 값에서 결정됩니다.
     */
    bool optional = false;

    /**
     * 화면에서 숨기는지 여부
     *
     * reverb의 seed가 예입니다.
     */
    bool hidden = false;

    /**
     * reverb에서 이 파라미터를 사용하는 방식
     *
     * 비어 있으면 모든 방식에서 사용합니다.
     */
    std::string mode;

    /**
     * 내장 신스 패널의 영역
     *
     * oscillator, filter, amp, vibrato, pitch, output, decay 가운데 하나입니다.
     */
    std::string section;

    /**
     * 오토메이션 가능 여부
     *
     * 효과에서 true이면 효과 객체의 automation에 오토메이션을 둘 수 있습니다.
     */
    bool automatable = false;
};

} // namespace mr
