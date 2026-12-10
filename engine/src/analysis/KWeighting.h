/**
 * BS.1770의 K 가중 필터(두 단의 바이쿼드)입니다.
 *
 * 오프라인 분석과 실시간 라우드니스 미터가 함께 사용합니다.
 */
#pragma once

#include <cmath>

namespace mr
{

struct KBiquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

/**
 * BS.1770의 K 가중 필터 두 단의 계수를 계산합니다.
 *
 * 임의의 샘플레이트에 맞는 계수식을 사용합니다.
 */
inline void kWeighting (double fs, KBiquad& shelf, KBiquad& highpass)
{
    {
        const double f0 = 1681.974450955533, g = 3.999843853973347, q = 0.7071752369554196;
        const double k = std::tan (3.141592653589793 * f0 / fs);
        const double vh = std::pow (10.0, g / 20.0);
        const double vb = std::pow (vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;
        shelf.b0 = (vh + vb * k / q + k * k) / a0;
        shelf.b1 = 2.0 * (k * k - vh) / a0;
        shelf.b2 = (vh - vb * k / q + k * k) / a0;
        shelf.a1 = 2.0 * (k * k - 1.0) / a0;
        shelf.a2 = (1.0 - k / q + k * k) / a0;
    }
    {
        const double f0 = 38.13547087602444, q = 0.5003270373238773;
        const double k = std::tan (3.141592653589793 * f0 / fs);
        const double a0 = 1.0 + k / q + k * k;
        highpass.b0 = 1.0;
        highpass.b1 = -2.0;
        highpass.b2 = 1.0;
        highpass.a1 = 2.0 * (k * k - 1.0) / a0;
        highpass.a2 = (1.0 - k / q + k * k) / a0;
    }
}


} // namespace mr
