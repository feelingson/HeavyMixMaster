#include "Production.h"
#include "Scenes.h"
#include "Diagnostics.h"
#include "MasterGlueClipper.h"
#include "Lookahead.h"
#include "Calibration.h"
#include "PalmMuteTightener.h"
#include <cstdio>
#include <thread>
#include <cstdlib>
#include <vector>
#define CHECK(x)                                                                                                     \
    do                                                                                                               \
    {                                                                                                                \
        if (!(x))                                                                                                    \
        {                                                                                                            \
            std::printf("Failed line %d: %s\n", __LINE__, #x);                                                       \
            std::exit(1);                                                                                            \
        }                                                                                                            \
    } while (false)

static double rms(const std::vector<float>& x)
{
    double sum = 0;
    for (size_t i = x.size() / 2; i < x.size(); ++i)
    {
        CHECK(std::isfinite(x[i]));
        sum += x[i] * x[i];
    }
    return std::sqrt(2 * sum / double(x.size()));
}

static void testRate(int sr)
{
    auto tone = [sr](float hz)
    {
        std::vector<float> x(size_t(sr / 2));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = float(.5 * std::sin(6.283185307179586 * hz * double(i) / sr));
        return x;
    };
    diagnostic::Monitor mon;
    mon.prepare(sr);
    auto a = tone(70);
    auto b = a;
    mon.process(a.data(), b.data(), int(a.size()));
    const auto stats = mon.values(-17, -6);
    CHECK(stats[diagnostic::low] > 75 && stats[diagnostic::lowWidth] < .001 &&
          std::abs(stats[diagnostic::crest] - 3.01) < .03);
    mon.prepare(sr);
    for (auto& x : b)
        x = -x;
    mon.process(a.data(), b.data(), int(a.size()));
    CHECK(mon.values(-17, -6)[diagnostic::lowWidth] > 99);
    for (auto& x : a)
        x *= .1f;
    mon.process(a.data(), nullptr, int(a.size()));
    CHECK(mon.values(-17, -6)[diagnostic::spread] >= 19);
    metal::LowBank bank;
    bank.prepare(sr);
    for (size_t b = 0; b < 6; ++b)
    {
        bank.reset();
        for (float x : tone(bank.hz[b]))
            bank.push(x, -x);
        CHECK(std::max_element(bank.power.begin(), bank.power.end()) == bank.power.begin() + long(b));
    }
    CHECK(bank.palmHz() > 190);
    production::Kick k;
    auto detect = [&](int hz)
    {
        k.prepare(sr);
        float top = 0;
        for (float x : tone(hz))
            top = std::max(top, k.tick(x, x));
        return top;
    };
    CHECK(detect(75) > 4 * detect(6300));
    CHECK(production::timed(45, 150, 1, 8) == 50 && production::timed(45, 0, 1, 8) == 45);
    for (size_t id = production::pocket + 1; id <= production::cymbal; ++id)
    {
        const auto role = id == production::harmonics ? TrackRole::Bass
                          : id == production::crack   ? TrackRole::Snare
                          : id == production::cymbal  ? TrackRole::Cymbals
                                                      : TrackRole::RiffGuitar1;
        CHECK(production::applies(id, role));
        auto x = tone(id == production::harmonics ? 55
                      : id == production::crack   ? 3300
                      : id == production::cymbal  ? 7300
                                                  : 285);
        auto original = x;
        production::Tone t;
        t.prepare(sr);
        std::array<float, production::toolCount> knobs{};
        t.process(x.data(), nullptr, int(x.size()), role, knobs, 4, bank);
        CHECK(x == original);
        knobs[id] = 1;
        t.prepare(sr);
        t.process(x.data(), nullptr, int(x.size()), role, knobs, 4, bank);
        CHECK(std::isfinite(rms(x)) && x != original);
        if (id == production::mud || id == production::cymbal || id == production::wall)
            CHECK(rms(x) < rms(original));
    }
    MasterGlueClipper glue;
    glue.prepare(sr);
    float hit = 1.5f;
    glue.processStereo(&hit, nullptr, 1, .7f, -1);
    float protectedHit = 1.5f;
    glue.reset();
    glue.setPerformance(.6f, .8f, 85);
    glue.processStereo(&protectedHit, nullptr, 1, .7f, -1);
    CHECK(protectedHit > hit);
    PalmMuteTightener pm;
    pm.prepare(sr);
    auto palm = tone(180);
    pm.process(palm.data(), nullptr, int(palm.size()), 1, 1, 190);
    CHECK(pm.centerHz > 185 && pm.getLastGrDb() < 0);
    metal::Bass bass;
    bass.prepare(sr);
    auto sub = tone(55), mid = tone(1400);
    const auto original = sub;
    bass.process(sub.data(), nullptr, int(sub.size()), 0, 0);
    CHECK(sub == original);
    bass.process(sub.data(), nullptr, int(sub.size()), 1, 0);
    const double ratio = rms(sub) / rms(original);
    CHECK(ratio < .75);
    bass.reset();
    bass.process(mid.data(), nullptr, int(mid.size()), 0, 1);
    CHECK(rms(mid) > .39);
    for (int freq : {700, 1400, 3000})
    {
        auto x = tone(freq);
        for (auto& v : x)
            v *= .2f;
        const double before = rms(x);
        bass.reset();
        bass.process(x.data(), nullptr, int(x.size()), 0, 1);
        const auto db = 20 * std::log10(rms(x) / before);
        CHECK(db > -1 && db < 5);
        if (sr == 48000)
            std::printf("Grit %d Hz %.2f dB\n", freq, db);
    }
    metal::Width width;
    width.prepare(sr);
    double ratios[2]{};
    for (int k = 0; k < 2; ++k)
    {
        auto l = tone(k ? 4000 : 45), r = l;
        for (auto& x : r)
            x = -x;
        width.reset();
        width.process(l.data(), r.data(), int(l.size()), 1);
        CHECK(l == tone(k ? 4000 : 45));
        width.process(l.data(), r.data(), int(l.size()), 1.5f);
        ratios[k] = rms(l) / rms(original);
        for (size_t i = 0; i < l.size(); ++i)
            CHECK(l[i] + r[i] == 0);
    }
    CHECK(ratios[0] < 1.05 && ratios[1] > 1.4);
    metal::Fizz f;
    f.prepare(sr);
    auto harsh = tone(5100), clean = tone(900);
    f.process(harsh.data(), nullptr, int(harsh.size()), 1);
    CHECK(rms(harsh) < .25 && f.depth < -3);
    f.reset();
    f.process(clean.data(), nullptr, int(clean.size()), 1);
    CHECK(std::abs(rms(clean) - rms(original)) < .005);
    Lookahead limiter;
    limiter.prepare(sr);
    CHECK(limiter.delay() == int(std::round(.002 * sr)));
    std::vector<float> impulse(1800, 0);
    impulse[31] = 1.25f;
    limiter.process(impulse.data(), nullptr, 32, 12, -1, false);
    limiter.process(impulse.data() + 32, nullptr, 1768, 12, -1, false);
    for (int i = 0; i < 1800; ++i)
        CHECK(impulse[size_t(i)] == (i == 31 + limiter.delay() ? 1.25f : 0.f));
    limiter.reset();
    std::vector<float> l(1800, .1f), r(1800, .05f);
    l[750] = 3;
    r[750] = 1.5f;
    for (int i = 0; i < 1800; i += 17)
        limiter.process(l.data() + i, r.data() + i, std::min(17, 1800 - i), 0, -1, true);
    CHECK(l[size_t(750 + limiter.delay() / 2)] < .08f);
    for (int i = 0; i < 1800; ++i)
        CHECK(std::abs(l[size_t(i)]) <= .89126f && l[size_t(i)] == 2 * r[size_t(i)]);
    limiter.reset();
    auto isp = tone(float(sr) * .25f);
    for (size_t i = 0; i < isp.size(); ++i)
        isp[i] = (i % 4 < 2 ? .85f : -.85f);
    limiter.process(isp.data(), nullptr, int(isp.size()), 0, -1, true);
    PeakDetector meter;
    float peak = 0;
    for (float x : isp)
        peak = std::max(peak, meter.push(x));
    CHECK(peak < .899f);
    std::printf("%d Hz   Sub %.2f   Width %.2f/%.2f   Fizz %.2f   Delay %d   Peak %.3f dB\n", sr, ratio, ratios[0],
                ratios[1], rms(harsh) / rms(original), limiter.delay(), 20 * std::log10(peak));
}

static void testBus()
{
    MixGroupBus bus;
    int x = 1, y = 2;
    CHECK(bus.claim(&x));
    CHECK(!bus.claim(&y));
    bus.release(&y);
    CHECK(bus.owner.load() == &x);
    bus.release(&x);
    std::array<float, kNumBands> bands{};
    bands.fill(.001f);
    using R = TrackRole;
    uint32_t first = 0, second = 0;
    auto* a = bus.acquire(R::RiffGuitar1, first);
    auto* b = bus.acquire(R::RiffGuitar1, second);
    CHECK(a && b && a != b);
    a->publish(bands, .1f, -2, 500, int(R::Bass), 0, first);
    b->publish(bands, .2f, -4, 1200, int(R::Vocals), 0, second);
    bus.aggregate(1, 10);
    auto& riff = bus.roleData(R::RiffGuitar1);
    CHECK(riff.count == 2 && riff.source == int(R::Vocals));
    CHECK(std::abs(riff.env.load() - std::sqrt(.05f)) < .0001);
    CHECK(std::abs(riff.bands[2].load() - (48 + 10 * std::log10(.002)) / 34) < 1e-5);
    a->token = 0;
    bus.aggregate(2, 10);
    CHECK(riff.count == 1 && riff.env == .2f);
    std::array<std::atomic<float>, kNumBands> curve{};
    for (auto& v : curve)
        v = 0;
    CHECK(Calibration::hasValue(0, -6.f));
    CHECK(Calibration::hasValue(0, -1.f));
    CHECK(Calibration::hasValue(0, 0.f));
    CHECK(Calibration::hasValue(0, 6.f));
    CHECK(!Calibration::hasValue(0, NAN));
    CHECK(!Calibration::hasValue(0, INFINITY));
    CHECK(!Calibration::hasValue(0, -7.f));
    CHECK(!Calibration::hasValue(9, 0.f));
    for (size_t i = 1; i < 9; ++i)
    {
        CHECK(!Calibration::hasValue(i, -1.f));
        CHECK(Calibration::hasValue(i, 0.f));
        CHECK(Calibration::hasValue(i, 1.f));
    }
    Calibration c;
    c.state = Calibration::requested;
    for (int j = 0; j < 499; ++j)
        c.collect(bus, 0, 1, 48000, 480, .15f, curve);
    CHECK(c.state == Calibration::recording);
    c.collect(bus, 0, 1, 48000, 480, .15f, curve);
    CHECK(c.state == Calibration::ready && c.focus[2] > 0 && c.focus[1] < 0);
    CHECK(c.clear >= .15 && c.clear <= .92 && c.sensitivity > 0);
    c.state = Calibration::requested;
    c.collect(bus, 0, 1, 48000, 48000, .15f, curve);
    c.collect(bus, 0, 1, 48000, 192000, 0, curve);
    CHECK(c.state == Calibration::noSignal && c.validMs == 1000);
    b->publish(bands, .95f, 0, 0, 0, 3, second);
    bus.aggregate(3, 10);
    c.state = Calibration::requested;
    c.collect(bus, 0, 0, 48000, 240000, .35f, curve);
    CHECK(c.state == Calibration::ready && c.sensitivity < 0 && Calibration::hasValue(0, c.sensitivity));
    CHECK(!Calibration::hasValue(3, c.focus[1]) && Calibration::hasValue(4, c.focus[2]));
    std::printf("Signed sensitivity %.4f dB and inactive Focus OK\n", c.sensitivity);
    b->publish(bands, .2f, -1, 125, int(R::Bass), 4, second, 0, 7);
    bus.aggregate(4, 10);
    CHECK(riff.issues == 7 && bus.localFlags == 7);
    bus.aggregate(16, 10);
    CHECK(!riff.active && riff.bands[2] == 0);
    c.state = Calibration::requested;
    c.collect(bus, 0, 1, 48000, 240000, 0, curve);
    CHECK(c.state == Calibration::noSignal);
    CHECK(getCleanupSpecForRole(R::Cymbals).hpfHz == 550);
    uint32_t id = 0;
    for (int j = 0; j < 63; ++j)
        CHECK(bus.acquire(R::Toms, id));
    CHECK(!bus.acquire(R::Toms, id));
    std::puts("Bus, slot reuse, timeout, calibration OK");
}

static void testQuad()
{
    MixGroupBus bus;
    std::array<std::thread, 4> writers;
    std::array<SatelliteSlot*, 4> slots{};
    std::atomic<int> ready{0}, done{0};
    for (size_t i = 0; i < writers.size(); ++i)
        writers[i] = std::thread(
            [&, i]
            {
                uint32_t token = 0;
                auto* slot = bus.acquire(TrackRole::RiffGuitar1, token);
                CHECK(slot);
                slots[i] = slot;
                std::array<float, kNumBands> bands{};
                bands[i] = .01f;
                ++ready;
                while (ready < 4)
                    std::this_thread::yield();
                for (int j = 0; j < 10000; ++j)
                    slot->publish(bands, .2f, -float(i), 500, int(TrackRole::Snare), 0, token);
                ++done;
            });
    auto& role = bus.roleData(TrackRole::RiffGuitar1);
    while (done != 4)
    {
        bus.aggregate(0, 100);
        CHECK(role.count <= 4 && role.env <= .401f);
    }
    for (auto& thread : writers)
        thread.join();
    bus.aggregate(0, 100);
    CHECK(role.count == 4 && std::abs(role.env - .4f) < 1e-5f && role.duckGrDb == -3.f);
    slots[1]->token = 0;
    bus.aggregate(0, 100);
    CHECK(role.count == 3 && role.bands[1] == 0 && role.bands[0] > .8f && role.bands[2] > .8f && role.bands[3] > .8f);
    bus.resetControls();
    CHECK(role.count == 0 && role.bands[0] == 0 && role.source == 0);
    std::puts("Four concurrent writers and partial disconnect OK");
}

int main()
{
    for (int count : {16, 32, 64})
    {
        MixGroupBus bus;
        std::array<float, kNumBands> powers{};
        powers.fill(.002f);
        std::array<uint32_t, 64> ids{};
        for (int i = 0; i < count; ++i)
            CHECK(bus.acquire(TrackRole::Bass, ids[i]) == &bus.slots[i]);
        for (uint32_t n = 0; n < 1000; ++n)
        {
            for (int i = 0; i < count; ++i)
                bus.slots[i].publish(powers, .1f, 0, 0, 0, n, ids[i]);
            bus.aggregate(n, 3);
            CHECK(bus.roleData(TrackRole::Bass).count == count);
        }
        bus.aggregate(1005, 3);
        CHECK(!bus.roleData(TrackRole::Bass).active);
    }
    std::puts("16/32/64 slots OK");
    for (int rate : {44100, 48000, 96000, 192000})
        testRate(rate);
    std::vector<scenes::Part> parts(3);
    std::vector<int> roles{0, 7, 7};
    for (size_t i = 0; i < parts.size(); ++i)
    {
        auto& p = parts[i];
        p.members = 3;
        p.index = int(i);
        p.role = roles[i];
        p.capture = "group1";
        p.values[14] = float(.1 * i);
        auto loaded = scenes::Part::decode(p.encode());
        CHECK(loaded.valid() && loaded.values == p.values);
    }
    CHECK(scenes::complete(parts, 0, roles));
    std::swap(parts[1], parts[2]);
    CHECK(scenes::complete(parts, 0, roles));
    CHECK(!scenes::complete(parts, 1, roles));
    parts[1] = parts[2];
    CHECK(!scenes::complete(parts, 0, roles));
    CHECK(!scenes::Part::decode("HMM1 broken").valid());
    parts.pop_back();
    roles.pop_back();
    CHECK(!scenes::complete(parts, 0, roles));
    std::puts("Scene codec, role duplicates and missing members OK");
    testBus();
    testQuad();
    SatelliteSlot slot;
    std::atomic<bool> done{false};
    std::thread writer(
        [&]
        {
            std::array<float, kNumBands> p{};
            for (int i = 1; i <= 20000; ++i)
            {
                p.fill(float(i));
                slot.publish(p, float(i), -float(i), 0, 1, i, 1);
            }
            done = true;
        });
    SlotFrame frame;
    do
    {
        if (slot.read(frame) && frame.id)
            for (auto v : frame.power)
                CHECK(v == frame.env && -v == frame.gr);
    } while (!done);
    writer.join();
    CHECK(slot.read(frame) && frame.env == 20000);
    std::puts("Coherent frames OK");
}
