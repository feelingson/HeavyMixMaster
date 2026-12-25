#include "Lookahead.h"
#include "TruePeakLimiter.h"
#include "BypassDelay.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
#define CHECK(x)                                                                                                     \
    do                                                                                                               \
    {                                                                                                                \
        if (!(x))                                                                                                    \
        {                                                                                                            \
            std::printf("Safety failed line %d: %s\n", __LINE__, #x);                                                \
            std::exit(1);                                                                                            \
        }                                                                                                            \
    } while (0)

// Separate 16x interpolator with a 64-point Hann window, independent of the detector.
double reference(const std::vector<float>& data)
{
    constexpr double pi = 3.141592653589793;
    double peak = 0;
    for (int phase = 0; phase < 16; ++phase)
    {
        double h[64]{}, total = 0;
        for (int k = 0; k < 64; ++k)
        {
            const double x = pi * (k - 31 - phase / 16.);
            total += h[k] = (x == 0 ? 1 : std::sin(x) / x) * (.5 + .5 * std::cos(x / 32));
        }
        for (size_t i = 256; i + 64 < data.size(); ++i)
        {
            double y = 0;
            for (int k = 0; k < 64; ++k)
                y += data[i + k] * h[k];
            peak = std::max(peak, std::abs(y / total));
        }
    }
    return peak;
}
int main()
{
    safety::Transport t;
    CHECK(!t.jump(true, -1, 64) && !t.jump(true, 63, 512) && t.jump(true, 3, 7));
    CHECK(!t.jump(false, 0, 128) && t.jump(true, 0, 128));
    CHECK(safety::input(NAN) == 0 && safety::input(INFINITY) == 0 && safety::input(-1.25f) == -1.25f);
    for (int sr : {44100, 48000, 88200, 96000, 176400, 192000})
    {
        safety::Ramp r;
        r.prepare(sr);
        r.set(1);
        r.set(4);
        CHECK(r.tick() > 1 && r.value < 1.02f);
        for (int i = 1; i < r.length; i++)
            r.tick();
        CHECK(r.value == 4);
        r.set(.5f, true);
        CHECK(r.tick() == .5f);
        Lookahead ahead;
        ahead.prepare(sr);
        std::vector<float> signal(8192), out;
        for (int i = 0; i < 8192; ++i)
            signal[i] = .8f * float(std::sin(i * .39) + .3 * std::sin(i * 1.17));
        for (int size : {1, 7, 32, 257, 1024, 8192})
        {
            ahead.reset();
            auto x = signal;
            for (int i = 0; i < 8192; i += size)
                ahead.process(x.data() + i, nullptr, std::min(size, 8192 - i), 6, -1, true);
            if (out.empty())
                out = x;
            CHECK(out == x);
            for (float v : x)
                CHECK(std::isfinite(v) && std::abs(v) < .89126f);
        }
        auto peak = 20 * std::log10(reference(out));
        std::printf("%d Hz: independent 16x estimate %.3f dBTP\n", sr, peak);
        CHECK(peak <= -1.0 && peak > -2);
        std::fill(out.begin(), out.end(), 0);
        ahead.reset();
        ahead.process(out.data(), nullptr, 8192, 0, -1, false);
        for (float v : out)
            CHECK(v == 0);
        for (bool delayed : {true, false})
        {
            TruePeakLimiter fast;
            fast.prepare(sr);
            ahead.reset();
            std::fill(out.begin(), out.end(), .05f);
            auto run = [&](float* ptr, int n, float db)
            {
                if (delayed)
                    ahead.process(ptr, nullptr, n, db, -1, true);
                else
                    fast.processStereo(ptr, nullptr, n, db, -1, true);
            };
            run(out.data(), 4096, 0);
            run(out.data() + 4096, 4096, 12);
            CHECK(out[4096] > .05f && out[4096] < .052f && out.back() > .19f);
        }
    }
}
