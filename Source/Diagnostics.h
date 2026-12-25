#pragma once
#include "MetalDSP.h"
#include <atomic>
#include <cstdint>
namespace diagnostic
{
enum Metric
{
    loudness,
    peak,
    crest,
    spread,
    low,
    lowWidth,
    midWidth,
    highWidth,
    count
};
using Values = std::array<float, count>;
struct Display
{
    std::array<std::atomic<float>, count> cells{};
    Display() { set({}); }
    void set(const Values& v)
    {
        for (size_t i = 0; i < v.size(); ++i)
            cells[i].store(v[i]);
    }
    Values get() const
    {
        Values v{};
        for (size_t i = 0; i < v.size(); ++i)
            v[i] = cells[i].load();
        return v;
    }
};
class Monitor
{
    metal::SplitLow bass[2], body[2];
    std::array<double, 3> energy{}, side{};
    std::array<uint64_t, 121> hist{};
    uint64_t frames = 0, active = 0;
    int size = 4800, pos = 0;
    double win = 0, total = 0;
    float maximum = 0;
    float percentile(double ratio) const
    {
        uint64_t n = 0;
        for (size_t i = 0; i < hist.size(); ++i)
        {
            n += hist[i];
            if (n >= ratio * active)
                return float(i);
        }
        return 120;
    }

  public:
    void prepare(double sr)
    {
        *this = Monitor{};
        size = std::max(1, int(.1 * sr + .5));
        for (auto& f : bass)
            f.tune(sr, 150);
        for (auto& f : body)
            f.tune(sr, 3000);
    }
    bool process(const float* l, const float* r, int n)
    {
        bool refresh = false;
        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = r ? r[i] : a;
            const float la = bass[0].tick(a), lb = bass[1].tick(b), ma = body[0].tick(a), mb = body[1].tick(b);
            float left[] = {la, ma - la, a - ma}, right[] = {lb, mb - lb, b - mb};
            for (int j = 0; j < 3; ++j)
            {
                double s = (left[j] - right[j]) * .5;
                energy[j] += .5 * (left[j] * left[j] + right[j] * right[j]);
                side[j] += s * s;
            }
            maximum = std::max({maximum, std::abs(a), std::abs(b)});
            double sq = .5 * (a * a + b * b);
            total += sq;
            win += sq;
            ++frames;
            if (++pos == size)
            {
                if (win / size > 1e-7)
                {
                    auto bin = size_t(std::clamp(std::round(100 + 10 * std::log10(win / size)), 0., 120.));
                    ++hist[bin];
                    ++active;
                }
                pos = 0;
                win = 0;
                refresh = true;
            }
        }
        return refresh;
    }
    Values values(float lu, float tp) const
    {
        Values result{lu, tp};
        if (total > 1e-12)
        {
            result[crest] = float(10 * std::log10(maximum * double(maximum) * frames / total));
            result[low] = float(100 * energy[0] / total);
        }
        if (active > 1)
            result[spread] = percentile(.9) - percentile(.1);
        for (size_t j = 0; j < 3; ++j)
            result[lowWidth + j] = float(100 * side[j] / std::max(energy[j], 1e-15));
        return result;
    }
};
} // namespace diagnostic
