#include "Engine.h"
#include "MasterGlueClipper.h"
#include "Scenes.h"
#include <vector>
#include <cstdio>
#include <cstdlib>
#define CHECK(x)                                                                                                     \
    do                                                                                                               \
    {                                                                                                                \
        if (!(x))                                                                                                    \
        {                                                                                                            \
            std::printf("Engine failed line %d: %s\n", __LINE__, #x);                                                \
            std::exit(1);                                                                                            \
        }                                                                                                            \
    } while (0)
using namespace engine;
int main()
{
    CHECK(studio::trim(0, -40, -10) == 3 && studio::trim(-5, -10, -20) == -6);
    CHECK(scenes::Part::decode("HMM3 bad").capture.empty());
    studio::Chain chain;
    chain.prepare(48000);
    float l[2] = {1, -1}, r[2] = {-1, 1};
    chain.listen(l, r, 2, 1000, 2);
    CHECK(l[0] == 0 && r[1] == 0);
    for (int mode = 0; mode < 6; ++mode)
    {
        MasterGlueClipper m;
        m.prepare(192000);
        m.style = mode;
        m.saturation = .5;
        for (int j = 0; j < 1024; ++j)
        {
            float x = 2 * std::sin(.1 * j);
            m.processStereo(&x, nullptr, 1, .5, -1);
            CHECK(std::isfinite(x) && std::abs(x) < 1.1);
        }
    }
    Series s;
    CHECK(s.update(1, 5) == 0);
    CHECK(s.update(.03f, 90) == 0);
    CHECK(s.update(1, 10) == 0);
    CHECK(s.update(.02f, 50) > .95);
    CHECK(s.update(.01f, 400) < .01f);
    std::string old = "HMM1 old 0 12 1 0";
    for (int i = 0; i < 52; ++i)
        old += " 0.5";
    auto scene = scenes::Part::decode(old);
    CHECK(scene.valid() && scene.values[51] == .5f && scene.values[52] == 0);
    scene.role = 13;
    scene.values.back() = .9f;
    CHECK(scenes::Part::decode(scene.encode()).values.back() == .9f);
    CHECK(!scenes::Part::decode(old + " 1").valid());
    CHECK(getCleanupSpecForRole(R::Room).hpfHz == 35);
    for (int rate : {44100, 48000, 96000, 192000})
    {
        metal::LowBank bank;
        bank.prepare(rate);
        bank.power[1] = .1f;
        for (R role : {R::Bass, R::Snare, R::Room, R::RiffGuitar1, R::Vocals})
        {
            const int n = rate / 4;
            std::vector<float> x(n), y(n);
            for (int i = 0; i < n; ++i)
            {
                double t = 6.28318530718 * i / rate;
                x[i] = float((.28 * std::sin(t * 63) + .25 * std::sin(t * 145) + .24 * std::sin(t * 680) +
                              .17 * std::sin(t * 4100)) *
                             std::exp(-5. * i / n));
                y[i] = x[i] * .3f;
            }
            auto l = x, r = y;
            Unit u;
            u.prepare(rate);
            Params p{};
            u.process(l.data(), r.data(), n, role, p, bank);
            CHECK(l == x && r == y);
            for (size_t j = 0; j < count; ++j)
            {
                if (!applies(j, role) || j == protect || (j > depth && j <= release))
                    continue;
                l = x;
                r = y;
                u.prepare(rate);
                p.fill(0);
                p[j] = 1;
                u.process(l.data(), r.data(), n, role, p, bank);
                double delta = 0;
                for (int i = 0; i < n; ++i)
                {
                    CHECK(std::isfinite(l[i]) && std::isfinite(r[i]));
                    delta += std::abs(l[i] - x[i]);
                }
                CHECK(delta > .01);
                if (j == depth || j == translate)
                {
                    auto dry = x, other = y;
                    u.prepare(rate);
                    u.process(dry.data(), other.data(), n, role, p, bank, j == depth ? 1 : 2);
                    for (int i = 0; i < n; ++i)
                        CHECK(std::abs(x[i] - l[i] + (j == depth ? -1 : 1) * dry[i]) < .00001f);
                }
            }
        }
        std::printf("Engine %d Hz OK\n", rate);
    }
}
