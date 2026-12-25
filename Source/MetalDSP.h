#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include "DynamicPeakFilter.h"

namespace metal
{
inline float rate(double sr, double ms)
{
    return float(-std::expm1(-1000.0 / (sr * ms)));
}

// Transposed biquad. Double precision keeps low bands stable at high sample rates.
struct Filter
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    enum Type
    {
        low,
        high,
        band
    };
    void tune(double sr, double hz, Type type, double q = 0.70710678)
    {
        const double w = 6.283185307179586 * std::min(hz, 0.45 * sr) / sr;
        const double c = std::cos(w), alpha = std::sin(w) / (2 * q), d = 1 / (1 + alpha);
        a1 = -2 * c * d;
        a2 = (1 - alpha) * d;
        if (type == band)
        {
            b0 = alpha * d;
            b1 = 0;
            b2 = -b0;
        }
        else
        {
            b0 = b2 = (1 + (type == high ? c : -c)) * 0.5 * d;
            b1 = (type == high ? -2 : 2) * b0;
        }
    }
    void reset() { z1 = z2 = 0; }
    float tick(float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return float(y);
    }
};

struct LowBank
{
    static constexpr std::array<float, 6> hz{45, 63, 90, 125, 180, 250};
    std::array<std::array<Filter, 2>, 6> bands{};
    std::array<float, 6> power{};
    float coeff = 0;
    void prepare(double sr)
    {
        coeff = rate(sr, 22);
        for (size_t i = 0; i < hz.size(); ++i)
            for (auto& f : bands[i])
                f.tune(sr, hz[i], Filter::band, 3.2);
        reset();
    }
    void reset()
    {
        power.fill(0);
        for (auto& pair : bands)
            for (auto& f : pair)
                f.reset();
    }
    void push(float l, float r)
    {
        for (size_t i = 0; i < hz.size(); ++i)
        {
            const float a = bands[i][0].tick(l), b = bands[i][1].tick(r);
            power[i] += coeff * (0.5f * (a * a + b * b) - power[i]);
        }
    }
    float palmHz() const
    {
        // Estimate the low-mid bloom, including the second harmonic of low strings.
        const float sum = power[2] + power[3] + power[4] + power[5];
        return sum < 1e-5f ? 155.f : (110 * power[2] + 125 * power[3] + 180 * power[4] + 240 * power[5]) / sum;
    }
};

// Complementary split. The unprocessed sum is exactly dry.
struct SplitLow
{
    float state = 0, coef = 0;
    void tune(double sr, double hz) { coef = float(-std::expm1(-6.283185307179586 * hz / sr)); }
    void reset() { state = 0; }
    float tick(float x)
    {
        state += coef * (x - state);
        return state;
    }
};

struct Width
{
    SplitLow low;
    float amount = 1, smoothing = 0;
    void prepare(double sr)
    {
        low.tune(sr, 250);
        smoothing = rate(sr, 10);
        reset();
    }
    void reset()
    {
        low.reset();
        amount = 1;
    }
    void process(float* l, float* r, int n, float width)
    {
        if (!r)
            return;
        for (int i = 0; i < n; ++i)
        {
            amount += smoothing * (width - amount);
            const float raw = (l[i] - r[i]) * .5f;
            const float side = (raw - low.tick(raw)) * (amount - 1);
            l[i] += side;
            r[i] -= side;
        }
    }
};

struct Bass
{
    struct Split
    {
        SplitLow low;
        Filter hp, lp, gritHP, gritLP;
    };
    std::array<Split, 2> filters{};
    float env = 0, att = 0, rel = 0, glide = 0, lock = 0, grit = 0;
    void reset()
    {
        env = lock = grit = 0;
        for (auto& f : filters)
        {
            f.low.reset();
            f.hp.reset();
            f.lp.reset();
            f.gritHP.reset();
            f.gritLP.reset();
        }
    }
    void prepare(double sr)
    {
        reset();
        att = rate(sr, 4);
        rel = rate(sr, 95);
        glide = rate(sr, 8);
        for (auto& f : filters)
        {
            f.low.tune(sr, 150);
            f.hp.tune(sr, 800, Filter::high);
            f.lp.tune(sr, 2500, Filter::low);
            f.gritHP = f.hp;
            f.gritLP = f.lp;
        }
    }
    void process(float* l, float* r, int n, float sub, float drive, bool legacy = false)
    {
        if (sub == 0 && drive == 0 && lock < 1e-5f && grit < 1e-5f)
        {
            if (lock || grit || env)
                reset();
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            const float lo[] = {filters[0].low.tick(l[i]), r ? filters[1].low.tick(r[i]) : 0};
            const float peak = std::max(std::abs(lo[0]), std::abs(lo[1]));
            env += (peak > env ? att : rel) * (peak - env);
            lock += glide * (sub - lock);
            grit += glide * (drive - grit);
            const float reduction = env > .14f ? std::pow(.14f / env, .75f) - 1 : 0;
            for (size_t ch = 0; ch < (r ? 2u : 1u); ++ch)
            {
                auto& f = filters[ch];
                float& x = ch ? r[i] : l[i];
                const float mid = f.lp.tick(f.hp.tick(x));
                // Single bandpass for presence. Only the nonlinear residual enters the second pass.
                const float sat = .25f * std::tanh(7 * mid);
                const float edge = legacy ? f.gritLP.tick(f.gritHP.tick(sat))
                                          : .65f * mid + .32f * f.gritLP.tick(f.gritHP.tick(sat - 1.75f * mid));
                x += lock * reduction * lo[ch] + grit * edge;
            }
        }
    }
};

struct Fizz
{
    static constexpr std::array<float, 6> centers{3500, 4000, 4500, 5100, 5800, 6500};
    struct Lane
    {
        Filter l, r;
        DynamicPeakFilter eq[2];
        float env = 0, cut = 0;
    };
    std::array<Lane, 6> lanes{};
    float attack = 0, release = 0, avg = 0, wide = 0, depth = 0;
    int clock = 0;
    void reset()
    {
        wide = depth = 0;
        clock = 0;
        for (auto& f : lanes)
        {
            f.l.reset();
            f.r.reset();
            f.env = f.cut = 0;
            for (auto& eq : f.eq)
            {
                eq.reset();
                eq.setParameters(4000, 5, 0);
            }
        }
    }
    void prepare(double sr)
    {
        attack = rate(sr, 12);
        release = rate(sr, 85);
        avg = rate(sr, 18);
        for (size_t j = 0; j < lanes.size(); ++j)
        {
            auto& f = lanes[j];
            f.l.tune(sr, centers[j], Filter::band, 7);
            f.r = f.l;
            for (auto& eq : f.eq)
                eq.prepare(sr);
        }
        reset();
    }
    void process(float* l, float* r, int n, float amount)
    {
        if (amount <= 0)
        {
            if (clock || depth || wide)
                reset();
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = r ? r[i] : a;
            wide += avg * (.5f * (a * a + b * b) - wide);
            float sum = 0;
            for (auto& f : lanes)
            {
                float x = f.l.tick(a), y = f.r.tick(b);
                f.env += avg * (.5f * (x * x + y * y) - f.env);
                sum += f.env;
            }
            depth = 0;
            for (size_t j = 0; j < lanes.size(); ++j)
            {
                auto& f = lanes[j];
                const float prominence = f.env / (.16f * sum + .035f * wide + .00006f);
                const float target = -6 * amount * std::clamp((prominence - 1.25f) * .65f, 0.f, 1.f);
                f.cut += (target < f.cut ? attack : release) * (target - f.cut);
                depth = std::min(depth, f.cut);
                if (clock == 0)
                    for (auto& eq : f.eq)
                        eq.setParameters(centers[j], 5.5f, f.cut);
                a = f.eq[0].processSample(a);
                if (r)
                    b = f.eq[1].processSample(b);
            }
            clock = (clock + 1) % 32;
            l[i] = a;
            if (r)
                r[i] = b;
        }
    }
};
} // namespace metal
