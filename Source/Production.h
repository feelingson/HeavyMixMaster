#pragma once
#include "MetalDSP.h"
#include "SharedMixBus.h"

namespace production
{
using R = TrackRole;
enum Tool
{
    smart,
    pocket,
    harmonics,
    wall,
    lowTune,
    mud,
    crack,
    cymbal,
    impact,
    preserve,
    tempo,
    toolCount
};
inline constexpr std::array<const char*, toolCount> ids{"smartKick", "pocket",   "harmonics",   "wall",
                                                        "lowTune",   "mud",      "crack",       "cymbal",
                                                        "impact",    "preserve", "tempoRelease"};
inline constexpr std::array<const char*, toolCount> names{"Smart Kick",  "Kick Pocket", "Harmonics",   "Guitar Wall",
                                                          "Low Tune",    "Mud Control", "Snare Crack", "Cymbal Soft",
                                                          "Drum Impact", "Preserve",    "Tempo Rel."};
inline bool applies(size_t i, R role)
{
    switch (i)
    {
    case smart:
        return role == R::FullDrums;
    case pocket:
    case harmonics:
        return role == R::Bass;
    case wall:
    case lowTune:
        return isRiffRole(role);
    case mud:
        return isGuitarRole(role) || role == R::Bass || role == R::Vocals || role == R::SynthFX;
    case crack:
        return role == R::FullDrums || role == R::Snare;
    case cymbal:
        return role == R::FullDrums || role == R::Overheads || role == R::Cymbals;
    default:
        return role == R::MasterHub;
    }
}
inline float timed(float base, double bpm, float amount, float divisor)
{
    if (bpm < 35 || bpm > 350 || !std::isfinite(bpm))
        return base;
    return base + amount * (std::clamp(float(60000 / bpm) / divisor, base * .45f, base * 2.5f) - base);
}
struct Kick
{
    metal::Filter low[2];
    float fast = 0, slow = 0, held = 0, up = 0, down = 0, decay = 0;
    void prepare(double sr)
    {
        fast = slow = held = 0;
        up = metal::rate(sr, 1.3);
        down = metal::rate(sr, 45);
        decay = 1 - metal::rate(sr, 34);
        for (auto& f : low)
        {
            f.reset();
            f.tune(sr, 84, metal::Filter::band, .85);
        }
    }
    float tick(float l, float r)
    {
        const float bass = std::max(std::abs(low[0].tick(l)), std::abs(low[1].tick(r)));
        fast += up * (bass - fast);
        slow += down * (bass - slow);
        held = std::max(held * decay, std::clamp(2.f * (fast - 1.6f * slow - .008f), 0.f, 1.f));
        return held;
    }
};
struct Tone
{
    struct Channel
    {
        metal::Filter sub, dc, upper, body, snap, air;
    };
    Channel ch[2];
    std::array<float, toolCount> smooth{};
    metal::Width stereo;
    float glide = 0, up = 0, down = 0, fast = 0, slow = 0, body = 0, air = 0;
    bool running = false;
    double rateHz = 48000;
    float lowWeight = 0;
    void prepare(double sr)
    {
        *this = Tone{};
        rateHz = sr;
        glide = metal::rate(sr, 6);
        up = metal::rate(sr, .9);
        down = metal::rate(sr, 35);
        stereo.prepare(sr);
        for (auto& c : ch)
        {
            c.sub.tune(sr, 115, metal::Filter::low);
            c.dc.tune(sr, 85, metal::Filter::high);
            c.upper.tune(sr, 650, metal::Filter::low);
            c.body.tune(sr, 285, metal::Filter::band, 1.08);
            c.snap.tune(sr, 3300, metal::Filter::band, 1.25);
            c.air.tune(sr, 7300, metal::Filter::band, 1.12);
        }
    }
    // Linked detectors keep left and right gains consistent. Delta is added to the dry path.
    void process(float* l, float* r, int n, R role, const std::array<float, toolCount>& knobs, int guitars,
                 const metal::LowBank& bank)
    {
        auto& p = bank.power;
        float bloom = p[2] + p[3] + p[4];
        lowWeight = std::clamp((p[0] + p[1] + bloom * .35f) / (.0001f + p[5] + bloom), 0.f, 1.f);
        bool active = false;
        for (auto k : {wall, lowTune, mud, crack, cymbal, harmonics})
            if (knobs[k] > 0 || smooth[k] > 1e-5f)
                active = true;
        if (!active)
        {
            if (running)
                prepare(rateHz);
            return;
        }
        running = true;
        const float density = std::clamp((guitars - 1) / 3.f, 0.f, 1.f);
        if (isRiffRole(role))
            stereo.process(l, r, n, 1 + knobs[wall] * (.36f - .15f * density));
        for (int i = 0; i < n; ++i)
        {
            for (auto k : {wall, lowTune, mud, crack, cymbal, harmonics})
                smooth[k] += glide * (knobs[k] - smooth[k]);
            float x[2] = {l[i], r ? r[i] : l[i]}, m[2]{}, h[2]{}, s[2]{}, o[2]{};
            for (int c = 0; c < (r ? 2 : 1); ++c)
            {
                auto& f = ch[c];
                if (isGuitarRole(role) || role == R::Vocals || role == R::SynthFX || role == R::Bass)
                    m[c] = f.body.tick(x[c]);
                if (applies(crack, role))
                    s[c] = f.snap.tick(x[c]);
                if (applies(cymbal, role))
                    h[c] = f.air.tick(x[c]);
                if (role == R::Bass)
                {
                    float a = f.sub.tick(x[c]);
                    o[c] = f.upper.tick(f.dc.tick(.5f * a * std::tanh(5 * a) + .08f * (std::tanh(6 * a) - 6 * a)));
                }
            }
            const float peak = std::max(std::abs(x[0]), std::abs(x[1]));
            fast += up * (peak - fast);
            slow += down * (peak - slow);
            body += down * (std::max(std::abs(m[0]), std::abs(m[1])) - body);
            air += down * (std::max(std::abs(h[0]), std::abs(h[1])) - air);
            const float rising = std::clamp((fast - slow) / (.03f + slow), 0.f, 1.f);
            const float mask = std::clamp((body - .33f * slow - .008f) * 9, 0.f, 1.f);
            const float harsh = std::clamp((air - .16f * slow - .005f) * 13, 0.f, 1.f);
            for (int c = 0; c < (r ? 2 : 1); ++c)
            {
                float out = x[c] - .52f * mask * smooth[mud] * m[c] + .68f * rising * smooth[crack] * s[c] -
                            .6f * harsh * (1 - .65f * rising) * smooth[cymbal] * h[c] + smooth[harmonics] * o[c];
                if (isRiffRole(role))
                    out = (out - .24f * mask * smooth[lowTune] * lowWeight * m[c]) *
                          (1 - .23f * density * smooth[wall]);
                (c ? r[i] : l[i]) = out;
            }
        }
    }
};
} // namespace production
