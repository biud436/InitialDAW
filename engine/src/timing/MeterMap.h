/**
 * 박자 맵입니다. 곡의 처음 박자와 곡 중간의 박자 변경을 담습니다.
 *
 * 박(4분음표)과 마디(0부터)를 서로 변환합니다.
 * 박자 변경은 앞 박자의 마디선에 위치하고 파서가 이를 검사합니다.
 * 마지막 박자는 곡 끝 뒤로도 이어집니다.
 */
#pragma once

#include <vector>

namespace mr
{

struct MeterChange
{
    /**
     * 박자가 바뀌는 박
     *
     * 앞 박자의 마디선에 위치합니다.
     */
    double beat = 0.0;
    int beatsPerBar = 4;
    int beatUnit = 4;
};

class MeterMap
{
public:
    struct Segment
    {
        double startBeat = 0.0;

        /**
         * 이 박자의 첫 마디 번호(0부터)
         */
        int firstBar = 0;
        int beatsPerBar = 4;
        int beatUnit = 4;
        double barBeats() const noexcept { return beatsPerBar * 4.0 / beatUnit; }
    };

    MeterMap (int beatsPerBar = 4, int beatUnit = 4, const std::vector<MeterChange>& changes = {});

    const std::vector<Segment>& segments() const noexcept { return segments_; }
    const Segment& segmentAt (double beat) const;
    double barBeatsAt (double beat) const { return segmentAt (beat).barBeats(); }

    /**
     * beat가 속한 마디를 반환합니다(0부터).
     *
     * 0박 앞은 첫 박자로 거꾸로 셉니다.
     */
    int barAt (double beat) const;

    /**
     * 마디(0부터)가 시작하는 박을 반환합니다.
     */
    double barStart (int bar) const;

    /**
     * 마디 처음부터 센 박을 반환합니다.
     */
    double beatInBar (double beat) const;
    double floorToBar (double beat) const { return barStart (barAt (beat)); }
    double roundToBar (double beat) const;
    bool isBarLine (double beat) const;

    /**
     * [from, to) 범위에 있는 마디선의 박을 차례대로 반환합니다.
     */
    std::vector<double> barLines (double from, double to) const;
    bool constant() const noexcept { return segments_.size() == 1; }

private:
    std::vector<Segment> segments_;
};

} // namespace mr
