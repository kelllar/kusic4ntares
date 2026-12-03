#pragma once

#include <vector>
#include <cstddef>

namespace k4
{

/**
    Minimal in-place radix-2 complex FFT.

    Deliberately dependency free: the DSP core has to be testable without a
    GUI, a host, or any third party library. All buffers are allocated in
    prepare() so that no allocation happens while audio is running.
*/
class Fft
{
public:
    void prepare (int order);              // size = 1 << order
    int  size() const noexcept { return n; }

    // Forward transform. re/im hold `size` samples each.
    void forward (float* re, float* im) const noexcept;
    // Inverse transform, scaled by 1/size.
    void inverse (float* re, float* im) const noexcept;

    static int nextOrder (int minimumSize) noexcept;

private:
    int n = 0;
    int order = 0;
    std::vector<float> cosTable, sinTable;
    std::vector<int>   bitReverse;
};

} // namespace k4
