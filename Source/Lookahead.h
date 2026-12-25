#pragma once
#include "SignalSafety.h"
#include "PeakDetector.h"
#include <vector>
#include <cstdint>

// Linked stereo. Sliding maximum with a bounded monotonic queue.
// The delay remains in circuit when limiting is off to keep PDC constant.
class Lookahead
{
    struct Entry
    {
        uint64_t time;
        float value;
    };
    std::vector<std::array<float, 2>> ring;
    std::vector<Entry> queue;
    size_t head = 0, tail = 0, pos = 0;
    uint64_t time = 0;
    float gain = 1, attack = 0, release = 0;
    PeakDetector detectors[2];

    safety::Ramp boostRamp, limitRamp;

  public:
    float reduction = 0;
    void prepare(double sr)
    {
        boostRamp.prepare(sr);
        limitRamp.prepare(sr);
        ring.resize(size_t(std::max(16., std::round(sr * .002))));
        queue.resize(ring.size() + 2);
        attack = float(-std::expm1(-8. / double(ring.size() - 12)));
        release = float(-std::expm1(-1. / (.065 * sr)));
        reset();
    }
    int delay() const { return int(ring.size()); }
    void reset()
    {
        for (auto& frame : ring)
            frame = {};
        for (auto& d : detectors)
            d.reset();
        head = tail = pos = 0;
        time = 0;
        gain = 1;
        boostRamp.reset();
        limitRamp.reset();
        reduction = 0;
    }
    void process(float* l, float* r, int n, float drive, float ceiling, bool enabled)
    {
        const float boostTarget = enabled ? std::pow(10.f, drive * .05f) : 1.f;
        const float limitTarget = std::pow(10.f, ceiling * .05f);
        boostRamp.set(boostTarget);
        limitRamp.set(limitTarget, true);
        const size_t cap = queue.size();
        float minimum = 1;
        for (int i = 0; i < n; ++i, ++time)
        {
            const float boost = boostRamp.tick(), limit = limitRamp.tick();
            const float a = l[i], b = r ? r[i] : a;
            float peak = detectors[0].push(a);
            if (r)
                peak = std::max(peak, detectors[1].push(b));
            while (head != tail && time - queue[head].time > ring.size())
                head = (head + 1) % cap;
            while (head != tail && queue[(tail + cap - 1) % cap].value <= peak)
                tail = (tail + cap - 1) % cap;
            queue[tail] = {time, peak};
            tail = (tail + 1) % cap;
            const float target = std::min(1.f, .995f * limit / std::max(1e-9f, boost * queue[head].value));
            gain += (target < gain ? attack : release) * (target - gain);
            const auto frame = ring[pos];
            ring[pos] = {a, b};
            pos = (pos + 1) % ring.size();
            minimum = std::min(minimum, gain);
            l[i] = enabled ? std::clamp(frame[0] * gain * boost, -limit, limit) : frame[0];
            if (r)
                r[i] = enabled ? std::clamp(frame[1] * gain * boost, -limit, limit) : frame[1];
        }
        reduction = enabled ? 20 * std::log10(std::max(minimum, .00001f)) : 0;
    }
};
