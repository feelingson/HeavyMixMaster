#pragma once
#include "MetalDSP.h"
#include "SharedMixBus.h"

namespace engine
{
using R = TrackRole;
enum Field
{
    depth,
    sharp,
    attack,
    release,
    protect,
    tight,
    translate,
    body,
    ring,
    snap,
    sustain,
    compress,
    rumble,
    space,
    count
};
using Params = std::array<float, count>;
constexpr std::array<const char*, count> ids = {
    "resDepth",  "resSharp",  "resAttack", "resRelease",   "doubleKick", "tightness",  "translation",
    "snareBody", "snareRing", "snareSnap", "snareSustain", "roomComp",   "roomRumble", "roomSpace"};
constexpr std::array<const char*, count> names = {
    "Resonance Depth",  "Sharpness",        "Attack",     "Release",       "Double Kick",
    "Guitar Tightness", "Bass Translation", "Snare Body", "Ring Suppress", "Snare Snap",
    "Sustain",          "Room Comp",        "Rumble Cut", "Room Space"};
inline bool applies(size_t i, R r)
{
    if (r == R::MasterHub)
        return false;
    if (i < protect)
        return true;
    if (i == protect || i == translate)
        return r == R::Bass;
    if (i == tight)
        return isRiffRole(r);
    if (i <= sustain)
        return r == R::Snare;
    return r == R::Room;
}
struct Series
{
    float last = 0, age = 999, density = 0;
    float update(float hit, float ms)
    {
        age += ms;
        if (hit > .015f && hit > last * 1.35f && age >= 38)
        {
            density = age <= 185 ? 1.f : 0.f;
            age = 0;
        }
        if (age > 185)
            density *= std::exp(-ms / 45);
        last = hit;
        return density * std::clamp((age - 10) / 30, 0.f, 1.f);
    }
};
struct Band
{
    std::array<metal::Filter, 2> f;
    float power = 0, cut = 0;
};
struct Unit
{
    double sr = 48000;
    static constexpr std::array<float, 15> hz{95,   145,  220,  330,  500,  750,  1100, 1600,
                                              2300, 3200, 4100, 5200, 6500, 8200, 10500};
    std::array<Band, hz.size()> bands{};
    std::array<std::array<metal::Filter, 4>, 2> local{};
    float fast = 0, slow = 0, lo = 0, shortEnv = 0, baseHz = 0, glide = 0, up = 0, down = 0, rel = 0;
    Params smooth{};
    Series series;
    bool running = false, resonating = false;
    void prepare(double rate)
    {
        *this = Unit{};
        sr = rate;
        up = metal::rate(sr, .75);
        down = metal::rate(sr, 45);
        rel = metal::rate(sr, 120);
        glide = metal::rate(sr, 5);
        for (size_t j = 0; j < hz.size(); ++j)
            for (auto& f : bands[j].f)
                f.tune(sr, hz[j], metal::Filter::band, 5);
        for (auto& c : local)
        {
            c[0].tune(sr, 195, metal::Filter::band, 1.3);
            c[1].tune(sr, 680, metal::Filter::band, 4);
            c[2].tune(sr, 85, metal::Filter::low);
            c[3].tune(sr, 100, metal::Filter::high);
        }
    }
    void process(float* l, float* r, int n, R role, Params p, const metal::LowBank& low, int solo = 0)
    {
        bool active = solo != 0;
        for (size_t j = 0; j < count; ++j)
        {
            if (!applies(j, role))
                p[j] = 0;
            if ((j == depth || j >= tight) && (p[j] > 0 || smooth[j] > .00001f))
                active = true;
        }
        if (!active)
        {
            if (running)
            {
                auto keep = series;
                prepare(sr);
                series = keep;
            }
            return;
        }
        running = true;
        if (p[depth] == 0 && smooth[depth] < .00001f && resonating)
        {
            for (auto& band : bands)
            {
                band.power = band.cut = 0;
                for (auto& filter : band.f)
                    filter.reset();
            }
            smooth[depth] = 0;
            resonating = false;
        }
        if (p[depth] > 0)
            resonating = true;
        if (role == R::Bass || isRiffRole(role))
        {
            float freq = low.palmHz();
            if (role == R::Bass)
            {
                const auto end = low.power.begin() + 4;
                auto it = std::max_element(low.power.begin(), end);
                freq = metal::LowBank::hz[size_t(it - low.power.begin())];
            }
            if (baseHz == 0)
                baseHz = freq;
            baseHz += float(-std::expm1(-n / (.035 * sr))) * (freq - baseHz);
            for (auto& c : local)
                c[0].tune(sr, baseHz, metal::Filter::band, role == R::Bass ? 2.2 : 1.15);
        }
        const float a = metal::rate(sr, 2 + 38 * p[attack]), b = metal::rate(sr, 45 + 355 * p[release]);
        const float follow = metal::rate(sr, 8);
        for (int i = 0; i < n; ++i)
        {
            for (size_t j = 0; j < count; ++j)
                smooth[j] += glide * (p[j] - smooth[j]);
            const float x[2] = {l[i], r ? r[i] : l[i]};
            const float peak = std::max(std::abs(x[0]), std::abs(x[1]));
            fast += (peak > fast ? up : down) * (peak - fast);
            slow += rel * (peak - slow);
            shortEnv += down * (peak - shortEnv);
            const float onset = std::clamp((fast - shortEnv * 1.7f) / (.01f + fast), 0.f, 1.f);
            float removed[2]{}, wet[2]{}, added[2]{};
            if (resonating)
            {
                float y[hz.size()][2]{};
                for (size_t j = 0; j < hz.size(); ++j)
                {
                    auto& band = bands[j];
                    if (hz[j] > .44 * sr)
                        continue;
                    for (int k = 0; k < 2; k++)
                        y[j][k] = band.f[k].tick(x[k]);
                    band.power += follow * (.5f * (y[j][0] * y[j][0] + y[j][1] * y[j][1]) - band.power);
                }
                for (size_t j = 0; j < hz.size(); ++j)
                {
                    auto& band = bands[j];
                    const float nearPower =
                        .5f * (bands[j ? j - 1 : 1].power + bands[j + 1 < hz.size() ? j + 1 : j - 1].power);
                    const float excess = std::clamp(
                        1 - (1.4f + 5 * p[sharp]) * (nearPower + 1.e-6f) / (band.power + 1.e-7f), 0.f, 1.f);
                    const float target = .62f * smooth[depth] * excess;
                    band.cut += (target > band.cut ? a : b) * (target - band.cut);
                    for (int k = 0; k < 2; ++k)
                        removed[k] += y[j][k] * band.cut * (1 - .65f * onset);
                }
            }
            float mid[2]{};
            if (isRiffRole(role))
            {
                mid[0] = local[0][0].tick(x[0]);
                mid[1] = local[1][0].tick(x[1]);
                lo += down * (std::max(std::abs(mid[0]), std::abs(mid[1])) - lo);
            }
            for (int k = 0; k < (r ? 2 : 1); ++k)
            {
                auto& f = local[k];
                const float in = x[k];
                float out = in - removed[k];
                if (role == R::Bass)
                {
                    const float root = f[0].tick(in);
                    added[k] = smooth[translate] * .38f * f[3].tick(std::tanh(5 * root) - 5 * root);
                    out += added[k];
                }
                else if (isRiffRole(role))
                {
                    const float bloom = std::clamp(lo / (.005f + shortEnv) * 1.6f - .3f, 0.f, 1.f);
                    const float tail = std::clamp(1.6f - fast / (.001f + shortEnv), 0.f, 1.f);
                    out -= smooth[tight] * .78f * bloom * tail * (1 - onset) * mid[k];
                }
                else if (role == R::Snare)
                {
                    out += .65f * smooth[body] * f[0].tick(in) - .82f * smooth[ring] * (1 - onset) * f[1].tick(in);
                    out += in * (.65f * onset * smooth[snap] +
                                 .38f * smooth[sustain] * (1 - onset) * std::min(1.f, slow * 35));
                }
                else if (role == R::Room)
                {
                    out -= .9f * smooth[rumble] * f[2].tick(in);
                    const float compressed = out * 1.9f / (1 + 4 * fast);
                    out += smooth[compress] * (compressed - out);
                }
                wet[k] = out;
            }
            const float side = r ? (wet[0] - wet[1]) * .25f * smooth[space] : 0;
            l[i] = solo == 1 ? removed[0] : solo == 2 ? added[0] : wet[0] + side;
            if (r)
                r[i] = solo == 1 ? removed[1] : solo == 2 ? added[1] : wet[1] - side;
        }
    }
};
} // namespace engine
