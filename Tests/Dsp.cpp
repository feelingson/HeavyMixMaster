#include "BypassDelay.h"
#include "LufsMeter.h"
#include "MasterGlueClipper.h"
#include "TruePeakLimiter.h"
#include "TransientShaper.h"
#include "PalmMuteTightener.h"
#include "PhaseCorrelationMeter.h"
#include "CleanupFilter.h"
#include "MonoMaker.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x)                                                                                                     \
    do                                                                                                               \
    {                                                                                                                \
        if (!(x))                                                                                                    \
        {                                                                                                            \
            std::printf("Failed line %d: %s\n", __LINE__, #x);                                                       \
            std::exit(1);                                                                                            \
        }                                                                                                            \
    } while (false)

int main()
{
    BypassDelay path;
    path.prepare(64);
    for (int latency : {0, 7, 11, 64})
    {
        path.reset();
        for (int ch = 0; ch < 2; ++ch)
        {
            std::array<float, 257> input{}, output{};
            input[31] = ch ? -1.5f : 1.25f;
            for (int i = 0; i < 257; i += 32)
                path.capture(ch, input.data() + i, output.data() + i, std::min(32, 257 - i), latency);
            for (int i = 0; i < 257; ++i)
                CHECK(output[i] == (i == 31 + latency ? input[31] : 0));
        }
    }
    for (int sr : {44100, 48000, 96000, 192000})
    {
        LufsMeter mono, stereo;
        mono.prepare(sr);
        stereo.prepare(sr);
        PhaseCorrelationMeter phase;
        phase.prepare(sr);
        std::array<float, 257> l{}, r{};
        for (int i = 0; i < sr * 7;)
        {
            int n = std::min(257, sr * 7 - i);
            for (int j = 0; j < n; ++j, ++i)
            {
                l[j] = float(std::sin(6283.185307179586 * i / sr)) * (i < sr * 3 ? 0.1f : 0.001f);
                r[j] = -l[j];
            }
            mono.processStereo(l.data(), nullptr, n);
            stereo.processStereo(l.data(), r.data(), n);
            phase.processStereo(l.data(), r.data(), n);
            if (i < sr * 0.4)
                CHECK(mono.getIntegratedLufs() == -70);
            if (i < sr && i > sr / 2)
                CHECK(phase.getFullCorrelation() < -0.999f);
        }
        std::printf("%d Mono %.3f Stereo %.3f ST %.3f\n", sr, mono.getIntegratedLufs(), stereo.getIntegratedLufs(),
                    mono.getShortTermLufs());
        CHECK(std::abs(mono.getIntegratedLufs() + 23.25f) < 0.2f);
        CHECK(std::abs(stereo.getIntegratedLufs() - mono.getIntegratedLufs() - 3.0103f) < .001f);
        CHECK(std::abs(mono.getShortTermLufs() + 63.0f) < .2f);
        mono.resetIntegrated();
        // The last block above can be partial. Start a continuous sine at zero
        // rather than splicing its unused tail into the true-peak measurement.
        for (int j = 0; j < 257; ++j)
            l[j] = .001f * float(std::sin(6283.185307179586 * j / sr));
        mono.processStereo(l.data(), nullptr, 257);
        CHECK(mono.getIntegratedLufs() == -70);
        CHECK(std::abs(mono.getTruePeakDb() + 60) < .1f);
        MonoMaker maker;
        maker.prepare(sr);
        maker.setCutoff(115);
        l.fill(.25f);
        r.fill(.25f);
        maker.processStereo(l.data(), r.data(), 257);
        CHECK(l == r && l[0] == .25f && l[256] == .25f);
        CleanupFilter cleanup;
        cleanup.prepare(sr);
        cleanup.setCutoffs(85, 9500);
        float dc = 0;
        for (int j = 0; j < sr; ++j)
            dc = cleanup.processSample(0, .1f);
        CHECK(std::abs(dc) < .005f);
        MasterGlueClipper glue;
        glue.prepare(sr);
        l.fill(3.f);
        glue.processStereo(l.data(), nullptr, 257, 1, -3);
        CHECK(l[0] <= .70795f);
        TruePeakLimiter lim;
        lim.prepare(sr);
        l.fill(3);
        r.fill(-1);
        lim.processStereo(l.data(), r.data(), 257, 12, -3, true);
        for (int j = 0; j < 257; ++j)
        {
            CHECK(std::abs(l[j]) <= 0.70795f);
            CHECK(std::abs(l[j] + 3 * r[j]) < 1e-5f);
        }
        lim.processStereo(l.data(), nullptr, 257, 0, -3, false);
        CHECK(lim.getLastLimiterGrDb() == 0);
        l.fill(.1f);
        lim.processStereo(l.data(), nullptr, 257, 0, -3, true);
        CHECK(l[0] == .1f);
        DynamicPeakFilter eq;
        eq.prepare(sr);
        eq.setParameters(110, 1, -9);
        eq.processSample(1);
        eq.setParameters(110, 1, 0);
        CHECK(eq.processSample(0) == 0);
        PalmMuteTightener pm;
        pm.prepare(sr);
        for (int j = 0; j < 257; ++j)
            l[j] = float(std::sin(1005.31 * j / sr));
        pm.process(l.data(), nullptr, 257, 1, 2);
        pm.process(l.data(), nullptr, 257, 0, 2);
        CHECK(pm.getLastGrDb() == 0);
        TransientShaper shaper;
        shaper.prepare(sr);
        shaper.process(l.data(), nullptr, 257, 1, 0);
        CHECK(shaper.getLastDeltaDb() > 0);
        shaper.process(l.data(), nullptr, 257, 0, 0);
        CHECK(shaper.getLastDeltaDb() == 0);
    }
}
