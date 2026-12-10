/**
 * 효과 파라미터와 센드 크기의 오토메이션을 곡의 샘플 위치에서 읽습니다.
 *
 * 오토메이션 값은 곡 위치의 32 샘플 격자 위치에서 계산하고 그 사이는 직선으로 보간합니다.
 * 같은 위치는 늘 같은 값입니다.
 * 그래서 블록 크기, 실시간과 오프라인, 위치 이동과 상관없이 결과가 같습니다.
 */
#pragma once

#include "composition/Composition.h"
#include "timing/TempoMap.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>

namespace mr
{

constexpr int kAutomationGrid = 32;

/**
 * s가 든 격자 칸의 첫 샘플을 반환합니다.
 *
 * 음수는 아래로 내림합니다.
 */
inline int64_t automationGridStart (int64_t s) noexcept
{
    return s - (((s % kAutomationGrid) + kAutomationGrid) % kAutomationGrid);
}

/**
 * 블록의 첫 샘플이 곡의 몇 번째 샘플인지 나타냅니다.
 *
 * held이면 블록 안에서 위치가 나아가지 않습니다.
 * 재생을 멈춘 동안과 카운트인 동안이 이 경우입니다.
 */
struct BlockPosition
{
    int64_t start = 0;
    bool held = false;

    int64_t at (int i) const noexcept { return held ? start : start + i; }
};

/**
 * [position, position + n)을 격자 칸으로 나눠 fn(블록 안의 시작, 샘플 수, 칸의 첫 샘플)을 호출합니다.
 */
template <typename Fn>
void forEachGridStep (int64_t position, int n, Fn&& fn)
{
    for (int i = 0; i < n;)
    {
        const int64_t s = position + i;
        const int64_t grid = automationGridStart (s);
        const int count = (int) std::min<int64_t> (n - i, grid + kAutomationGrid - s);
        fn (i, count, grid);
        i += count;
    }
}

/**
 * BlockPosition의 블록을 격자 칸으로 나눠 fn을 호출합니다.
 *
 * held이면 블록 전체가 그 위치가 든 칸 하나입니다.
 */
template <typename Fn>
void forEachGridStep (BlockPosition position, int n, Fn&& fn)
{
    if (position.held)
    {
        if (n > 0)
            fn (0, n, automationGridStart (position.start));
        return;
    }
    forEachGridStep (position.start, n, std::forward<Fn> (fn));
}

/**
 * 격자 칸 안의 샘플(블록의 offset + j)이 칸의 첫 샘플에서 떨어진 비율을 반환합니다.
 *
 * 값은 0 이상 1 미만입니다.
 */
inline double gridFraction (BlockPosition position, int offset, int j, int64_t grid) noexcept
{
    return (double) (position.at (offset + j) - grid) * (1.0 / kAutomationGrid);
}

/**
 * 실시간 재생의 시계(처리한 샘플 수)를 곡 위치로 변환하는 기록입니다.
 *
 * 위치 이동, 반복 구간의 되돌아가기, 재생과 정지에서 위치가 끊깁니다.
 * 레이턴시가 있는 신호(트랙 정렬, 효과의 레이턴시)는 시계를 그만큼 거슬러 이 기록에서 자기 곡 위치를 찾습니다.
 * 할당하지 않습니다.
 */
class SongTimeline
{
public:
    /**
     * 시계 clock의 샘플부터 곡 위치가 song이라고 기록합니다.
     *
     * held이면 위치가 나아가지 않습니다.
     * 앞 기록에서 그대로 이어지면 기록하지 않습니다.
     * clock은 호출할 때마다 앞 값보다 커야 합니다.
     */
    void record (int64_t clock, int64_t song, bool held) noexcept
    {
        if (count_ > 0)
        {
            const auto& last = segments_[(size_t) newest_];
            if (last.held == held && (held ? last.song == song : last.song + (clock - last.clock) == song))
                return;
        }
        newest_ = (newest_ + 1) % kSegments;
        segments_[(size_t) newest_] = { clock, song, held };
        count_ = std::min (count_ + 1, kSegments);
    }

    void clear() noexcept { count_ = 0; newest_ = -1; }

    /**
     * 시계 [clock, clock + n)을 위치가 끊긴 지점에서 나눠 fn(블록 안의 시작, 샘플 수, 곡 위치)을 호출합니다.
     *
     * 가장 오래된 기록 앞은 그 기록을 거꾸로 연장합니다.
     * 처음 재생하는 곡의 늦어진 신호는 0번 샘플 앞이기 때문입니다.
     */
    template <typename Fn>
    void forEachSpan (int64_t clock, int n, Fn&& fn) const
    {
        if (count_ == 0)
        {
            fn (0, n, BlockPosition { clock, false });
            return;
        }
        int age = 0;   // 0이 가장 새 기록입니다.
        while (age < count_ - 1 && segment (age).clock > clock)
            ++age;
        for (int done = 0; done < n;)
        {
            const auto& s = segment (age);
            const int64_t at = clock + done;
            int count = n - done;
            if (age > 0)
                count = (int) std::min<int64_t> (count, segment (age - 1).clock - at);
            if (count > 0)
            {
                fn (done, count, BlockPosition { s.held ? s.song : s.song + (at - s.clock), s.held });
                done += count;
            }
            if (age == 0)
                break;
            --age;
        }
    }

private:
    struct Segment
    {
        int64_t clock = 0, song = 0;
        bool held = false;
    };
    static constexpr int kSegments = 128;

    const Segment& segment (int age) const noexcept { return segments_[(size_t) ((newest_ - age + kSegments) % kSegments)]; }

    std::array<Segment, kSegments> segments_ {};
    int newest_ = -1, count_ = 0;
};

class SampleLane
{
public:
    SampleLane() = default;

    /**
     * 오토메이션 하나를 샘플 위치에서 읽도록 준비합니다.
     *
     * logarithmic이면 포인트 사이를 값의 로그로 보간합니다. 주파수의 linear는 옥타브마다 같은 시간이 걸립니다.
     * 값은 0보다 커야 합니다.
     */
    SampleLane (const AutomationLane& lane, std::shared_ptr<const TempoMap> tempo, double sampleRate, bool logarithmic);

    bool empty() const noexcept { return lane_.empty(); }

    /**
     * 격자 위치의 오토메이션 값을 반환합니다.
     *
     * 첫 포인트 앞은 첫 값, 마지막 포인트 뒤는 마지막 값입니다.
     */
    double atGrid (int64_t grid) const;

    /**
     * 샘플 위치의 값을 반환합니다.
     *
     * 양쪽 격자 위치의 값 사이를 직선으로 보간합니다.
     */
    double at (int64_t sample) const;

private:
    AutomationLane lane_;
    std::shared_ptr<const TempoMap> tempo_;
    double sampleRate_ = 48000.0;
    bool log_ = false;
    mutable int64_t cachedGrid_[2] { std::numeric_limits<int64_t>::min(), std::numeric_limits<int64_t>::min() };
    mutable double cachedValue_[2] { 0.0, 0.0 };
};

} // namespace mr
