/**
 * 영상의 프레임 레이트와 타임코드(시:분:초:프레임)를 다룹니다.
 *
 * 29.97과 59.94는 드롭 프레임이고 프레임 앞의 구분자가 ;입니다.
 */
#pragma once

#include <cstdint>
#include <string>

namespace mr::media
{

/**
 * 분수로 나타낸 프레임 레이트입니다.
 *
 * 29.97은 30000/1001입니다.
 */
struct FrameRate
{
    int num = 30;
    int den = 1;

    double fps() const noexcept { return den > 0 ? (double) num / den : 0.0; }
    double frameSeconds() const noexcept { return num > 0 ? (double) den / num : 0.0; }

    /**
     * 타임코드의 1초당 프레임 수를 반환합니다.
     *
     * 29.97은 30입니다.
     */
    int nominal() const noexcept;

    /**
     * 드롭 프레임인지 반환합니다.
     *
     * 29.97과 59.94가 드롭 프레임이고 1분마다 프레임 번호를 건너뜁니다.
     */
    bool dropFrame() const noexcept;
    bool valid() const noexcept { return num > 0 && den > 0; }
};

/**
 * fps에 가까운 분수를 선택합니다.
 *
 * 23.976, 29.97, 59.94는 분모가 1001입니다.
 * 그 밖의 값은 정수나 분모 1000을 사용합니다.
 */
FrameRate frameRateFromFps (double fps);

/**
 * seconds에 보이는 프레임 번호(0부터)를 반환합니다.
 */
int64_t frameAtSeconds (double seconds, FrameRate rate);
double secondsAtFrame (int64_t frame, FrameRate rate);

/**
 * 프레임 번호의 타임코드를 반환합니다.
 *
 * 음수는 앞에 '-'를 붙입니다.
 * dropFrame이면 드롭 프레임으로 표기하고 rate가 29.97이나 59.94일 때만 적용합니다.
 */
std::string timecode (int64_t frame, FrameRate rate, bool dropFrame);

/**
 * seconds의 타임코드를 반환합니다.
 *
 * 29.97과 59.94는 드롭 프레임으로 표기합니다.
 */
std::string timecodeAt (double seconds, FrameRate rate);

} // namespace mr::media
