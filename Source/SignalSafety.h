#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace safety
{
inline float input(float x) noexcept
{
    return std::isfinite(x) ? std::clamp(x, -64.f, 64.f) : 0.f;
}
struct Ramp
{
    int length = 1, left = 0;
    float value = 0, target = 0, step = 0;
    bool initialized = false;
    void prepare(double rate)
    {
        length = std::max(1, int(std::round(rate * .005)));
        reset();
    }
    void reset()
    {
        initialized = false;
        left = 0;
    }
    void set(float next, bool instantDown = false)
    {
        if (!initialized || (instantDown && next < value))
        {
            initialized = true;
            target = value = next;
            left = 0;
        }
        else if (target != next)
        {
            target = next;
            left = length;
            step = (next - value) / float(length);
        }
    }
    float tick()
    {
        if (left > 0)
        {
            value += step;
            if (--left == 0)
                value = target;
        }
        return value;
    }
};
struct Transport
{
    bool valid = false;
    int64_t next = 0;
    bool jump(bool playing, int64_t pos, int count)
    {
        if (!playing)
            return false;
        const bool discontinuity = valid && pos != next;
        valid = true;
        next = pos + count;
        return discontinuity;
    }
};
} // namespace safety
