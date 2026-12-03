#include "dsp/Fft.h"

#include <cmath>
#include <algorithm>

namespace k4
{

int Fft::nextOrder (int minimumSize) noexcept
{
    int o = 1;
    while ((1 << o) < minimumSize)
        ++o;
    return o;
}

void Fft::prepare (int requestedOrder)
{
    order = std::max (1, requestedOrder);
    n = 1 << order;

    cosTable.resize ((size_t) n / 2);
    sinTable.resize ((size_t) n / 2);
    for (int i = 0; i < n / 2; ++i)
    {
        const double a = -2.0 * 3.14159265358979323846 * (double) i / (double) n;
        cosTable[(size_t) i] = (float) std::cos (a);
        sinTable[(size_t) i] = (float) std::sin (a);
    }

    bitReverse.resize ((size_t) n);
    int bits = 0;
    while ((1 << bits) < n)
        ++bits;
    for (int i = 0; i < n; ++i)
    {
        int r = 0;
        for (int b = 0; b < bits; ++b)
            if ((i >> b) & 1)
                r |= 1 << (bits - 1 - b);
        bitReverse[(size_t) i] = r;
    }
}

void Fft::forward (float* re, float* im) const noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const int j = bitReverse[(size_t) i];
        if (j > i)
        {
            std::swap (re[i], re[j]);
            std::swap (im[i], im[j]);
        }
    }

    for (int len = 2; len <= n; len <<= 1)
    {
        const int half = len >> 1;
        const int step = n / len;
        for (int i = 0; i < n; i += len)
        {
            int k = 0;
            for (int j = 0; j < half; ++j, k += step)
            {
                const float wr = cosTable[(size_t) k];
                const float wi = sinTable[(size_t) k];
                const int a = i + j;
                const int b = a + half;
                const float tr = re[b] * wr - im[b] * wi;
                const float ti = re[b] * wi + im[b] * wr;
                re[b] = re[a] - tr;
                im[b] = im[a] - ti;
                re[a] += tr;
                im[a] += ti;
            }
        }
    }
}

void Fft::inverse (float* re, float* im) const noexcept
{
    for (int i = 0; i < n; ++i)
        im[i] = -im[i];

    forward (re, im);

    const float scale = 1.0f / (float) n;
    for (int i = 0; i < n; ++i)
    {
        re[i] *= scale;
        im[i] = -im[i] * scale;
    }
}

} // namespace k4
