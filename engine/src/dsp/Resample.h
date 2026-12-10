/**
 * 창을 씌운 sinc로 샘플레이트를 변환합니다.
 *
 * 샘플레이트를 낮출 때는 차단 주파수도 함께 낮춥니다.
 * 오디오 클립과 리버브의 IR 파일이 사용합니다.
 */
#pragma once

#include <cstdint>

namespace mr::dsp
{

/**
 * in을 리샘플해 out에 저장합니다.
 *
 * ratio는 입력 샘플레이트 / 출력 샘플레이트입니다.
 * out의 j번 샘플은 입력의 j * ratio 위치입니다.
 */
void resample (const float* in, int64_t inFrames, double ratio, float* out, int64_t outFrames);

} // namespace mr::dsp
