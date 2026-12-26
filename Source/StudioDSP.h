#pragma once
#include "Bands.h"
#include "DynamicPeakFilter.h"
#include "MetalDSP.h"
namespace studio
{
struct Spec
{
    const char* id;
    const char* label;
    float lo, hi, init;
    int version;
};
inline constexpr Spec specs[] = {{"focusHz", "Band Hz", 45, 8000, 4000, 6},
                                 {"focusGain", "Band dB", -4, 4, 0, 6},
                                 {"refAmount", "Match %", 0, 100, 0, 6},
                                 {"resGuard", "Resonance", 0, 1, 0, 7},
                                 {"toneOn", "EQ", 0, 1, 1, 7},
                                 {"widthOn", "Width", 0, 1, 1, 7},
                                 {"monoOn", "Mono Bass", 0, 1, 1, 7},
                                 {"multi", "Multiband", 0, 1, 0, 7},
                                 {"glueOn", "Glue", 0, 1, 1, 7},
                                 {"satMix", "Saturation", 0, 1, 0, 7},
                                 {"clipOn", "Clip", 0, 1, 1, 7},
                                 {"character", "Character", 0, 5, 1, 7},
                                 {"targetLU", "Target LUFS", -24, -6, -12, 7},
                                 {"maxGR", "GR budget", 0, 8, 3, 7},
                                 {"safeHits", "Protect", 0, 1, 1, 7},
                                 {"channelMute", "Channel Mute", 0, 1, 0, 8}};
constexpr size_t count = sizeof(specs) / sizeof(Spec);
inline float trim(float start, float level, float median)
{
    return std::clamp(start + std::clamp((median - level) * .4f, -3.f, 3.f), -6.f, 6.f);
}
struct Chain
{
    metal::Fizz guard;
    metal::SplitLow cross[2][2];
    float env[3]{};
    void compress(float* l, float* r, int n, float amount)
    {
        const float att = metal::rate(rate, 14), rel = metal::rate(rate, 115);
        for (int i = 0; i < n; ++i)
        {
            float bands[2][3]{};
            for (int c = 0; c < (r ? 2 : 1); ++c)
            {
                float x = (c ? r : l)[i];
                auto* b = bands[c];
                b[0] = cross[c][0].tick(x);
                b[1] = cross[c][1].tick(x) - b[0];
                b[2] = x - b[0] - b[1];
            }
            for (int j = 0; j < 3; ++j)
            {
                float level = std::max(std::abs(bands[0][j]), std::abs(bands[1][j]));
                env[j] += (level - env[j]) * (level > env[j] ? att : rel);
                float threshold = j == 2 ? .07f : .14f;
                float reduction = amount * .48f * std::max(0.f, 1 - threshold / (env[j] + 1e-8f));
                l[i] -= reduction * bands[0][j];
                if (r)
                    r[i] -= reduction * bands[1][j];
            }
        }
    }
    DynamicPeakFilter eq[2][5];
    metal::SplitLow band[2][2];
    double rate = 48000;
    float gain[5]{};
    void prepare(double sr)
    {
        *this = Chain{};
        rate = sr;
        guard.prepare(sr);
        for (auto& f : cross)
        {
            f[0].tune(sr, 150);
            f[1].tune(sr, 2500);
        }
        for (auto& channel : eq)
            for (auto& f : channel)
                f.prepare(sr);
    }
    template <class A> void process(float* l, float* r, int n, float hz, float db, float match, const A& ref)
    {
        float w = 1 - float(std::exp(-n / (.065 * rate)));
        for (int j = 0; j < 5; ++j)
        {
            float goal = db;
            if (j)
            {
                float diff = 0;
                for (int b = 4 * j - 4; b < 4 * j; ++b)
                    diff += ref[b].load() * .25f;
                goal = std::clamp(diff, -2.f, 2.f) * match * .01f;
            }
            gain[j] += w * (goal - gain[j]);
            for (int c = 0; c < (r ? 2 : 1); ++c)
            {
                auto& f = eq[c][j];
                f.setParameters(j ? kBandCentersHz[4 * j - 2] : hz, j ? .85f : 2.f, gain[j]);
                if (std::abs(gain[j]) < .05f)
                    continue;
                auto* x = c ? r : l;
                for (int i = 0; i < n; ++i)
                    x[i] = f.processSample(x[i]);
            }
        }
    }
    void listen(float* l, float* r, int n, float hz, int mode)
    {
        if (!mode)
            return;
        if (mode == 2 || mode == 3 || mode == 4 || mode == 8)
        {
            for (int i = 0; i < n; ++i)
            {
                auto a = l[i], b = r ? r[i] : a;
                float v = mode == 4 ? (a - b) * .5f : (a + b) * .5f;
                l[i] = mode == 8 ? a * .25f : v;
                if (r)
                    r[i] = mode == 8 ? b * .25f : (mode == 4 ? -v : v);
            }
            return;
        }
        for (int c = 0; c < (r ? 2 : 1); ++c)
        {
            auto* x = c ? r : l;
            auto& f = band[c];
            f[0].tune(rate, mode == 6 ? 180 : mode == 7 ? 340 : hz * .7);
            f[1].tune(rate, mode == 5 ? 150 : mode == 6 ? 6500 : mode == 7 ? 3200 : hz * 1.4);
            for (int i = 0; i < n; ++i)
                x[i] = mode == 5 ? f[1].tick(x[i]) : (mode == 1 ? 2.f : 1.f) * (f[1].tick(x[i]) - f[0].tick(x[i]));
        }
    }
};
} // namespace studio
