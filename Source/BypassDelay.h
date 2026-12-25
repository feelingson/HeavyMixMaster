#pragma once
#include <algorithm>
#include <array>
#include <vector>

// Storage is allocated only during prepareToPlay. The delay changes with OS mode.
class BypassDelay
{
  public:
    void prepare(int maxDelay)
    {
        for (auto& ring : history)
            ring.resize(static_cast<size_t>(maxDelay));
        reset();
    }

    void reset() noexcept
    {
        for (auto& ring : history)
            std::fill(ring.begin(), ring.end(), 0.f);
        cursor.fill(0);
    }

    void capture(int channel, const float* src, float* dst, int n, int delay) noexcept
    {
        auto& ring = history[static_cast<size_t>(channel)];
        if (delay <= 0 || static_cast<size_t>(delay) > ring.size())
        {
            std::copy_n(src, n, dst);
            return;
        }
        auto& pos = cursor[static_cast<size_t>(channel)];
        for (int i = 0; i < n; ++i)
        {
            dst[i] = ring[pos];
            ring[pos] = src[i];
            if (++pos >= static_cast<size_t>(delay))
                pos = 0;
        }
    }

  private:
    std::array<std::vector<float>, 2> history;
    std::array<size_t, 2> cursor{};
};
