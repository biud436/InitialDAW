/**
 * 박과 초를 서로 변환합니다.
 *
 * 템포는 포인트에서 다음 포인트까지 고정되거나(ramp=false) bpm이 선형으로 변합니다(ramp=true).
 */
#pragma once

#include "composition/Composition.h"

#include <cstdint>
#include <vector>

namespace mr
{

class TempoMap
{
public:
    explicit TempoMap (const std::vector<TempoPoint>& points);

    double secondsAt (double beat) const;
    double beatAt (double seconds) const;
    double bpmAt (double beat) const;
    int64_t sampleAt (double beat, double sampleRate) const;

    /**
     * 곡 전체에서 가장 느린 템포를 반환합니다.
     *
     * 포인트 사이의 램프는 양 끝 가운데 하나가 가장 느립니다.
     */
    double slowestBpm() const;
    const std::vector<TempoPoint>& points() const noexcept { return points_; }

private:
    struct Segment
    {
        /**
         * 시작 박과 끝 박
         *
         * 마지막 segment의 beat1은 무한대입니다.
         */
        double beat0 = 0.0, beat1 = 0.0;
        double bpm0 = 120.0, bpm1 = 120.0;
        double sec0 = 0.0;
        bool ramp = false;
    };

    static double secondsInto (const Segment& s, double beat);
    static double beatsInto (const Segment& s, double seconds);
    const Segment& segmentForBeat (double beat) const;

    std::vector<Segment> segments_;
    std::vector<TempoPoint> points_;
};

} // namespace mr
