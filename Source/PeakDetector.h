#pragma once
#include <array>
#include <cmath>
#include <algorithm>

// Four phases, 24-tap Blackman-windowed sinc. The integer phase is read directly.
class PeakDetector
{
  public:
    PeakDetector()
    {
        for (size_t p = 0; p < 3; ++p)
        {
            double total = 0;
            for (size_t i = 0; i < 24; ++i)
            {
                const double x = double(i) - 11 - .25 * double(p + 1), w = 3.141592653589793 * x;
                const double c = std::sin(w) / w * (.42 + .5 * std::cos(w / 12) + .08 * std::cos(w / 6));
                taps[p][i] = float(c);
                total += c;
            }
            for (float& c : taps[p])
                c /= float(total);
        }
    }
    void reset()
    {
        samples.fill(0);
        cursor = 0;
    }
    float push(float x)
    {
        cursor = cursor ? cursor - 1 : 23;
        samples[cursor] = samples[cursor + 24] = x;
        float peak = std::abs(x);
        for (const auto& phase : taps)
        {
            float y = 0;
            for (size_t i = 0; i < 24; ++i)
                y += phase[i] * samples[cursor + i];
            peak = std::max(peak, std::abs(y));
        }
        return peak;
    }

  private:
    size_t cursor = 0;
    std::array<float, 48> samples{};
    std::array<std::array<float, 24>, 3> taps{};
};
