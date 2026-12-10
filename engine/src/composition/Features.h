/**
 * 구현된 기능의 목록입니다.
 *
 * 아직 없는 기능을 JSON에 적으면 검증이 "not implemented" 오류로 알립니다.
 * 단계가 끝날 때마다 여기의 값을 켭니다(docs/plans/mu1-music-render.md 5절).
 */
#pragma once

namespace mr::features
{

/**
 * 3단계: gain, pan, mute, solo, buses, sends, stems
 */
constexpr bool mixer = true;

/**
 * 4단계: cc, pitchBend, aftertouch 오토메이션
 */
constexpr bool automation = true;

/**
 * 4단계: 악기 프로필의 아티큘레이션
 */
constexpr bool articulation = true;

/**
 * 5단계: eq, compressor, reverb, limiter
 */
constexpr bool effects = true;

/**
 * 5단계: master.targetLufs
 */
constexpr bool loudnessTarget = true;

} // namespace mr::features
