#pragma once
#include <cmath>
#include <algorithm>

// Low-End Mono Maker: 24 dB/oct HPF только на Side-канале (L-R)
// Схлопывает саб-низ ниже cutoffHz в идеальное моно без искажения Mid-канала
class MonoMaker
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = std::max(8000.0, newSampleRate);
        lastCutoffHz = -1.0f;
        reset();
    }

    void reset()
    {
        s1z1 = s1z2 = 0.0f;
        s2z1 = s2z2 = 0.0f;
    }

    void setCutoff(float cutoffHz)
    {
        if (std::abs(cutoffHz - lastCutoffHz) < 0.5f)
            return;

        lastCutoffHz = cutoffHz;
        active = (cutoffHz > 22.0f);
        if (!active)
            return;

        constexpr float kButterworthQ = 0.70710678f;
        const float f     = std::clamp(cutoffHz, 25.0f, 300.0f);
        const float w0    = 2.0f * 3.14159265359f * f / static_cast<float>(sampleRate);
        const float cosW0 = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * kButterworthQ);
        const float a0    = 1.0f + alpha;

        b0 = ((1.0f + cosW0) * 0.5f) / a0;
        b1 = (-(1.0f + cosW0)) / a0;
        b2 = ((1.0f + cosW0) * 0.5f) / a0;
        a1 = (-2.0f * cosW0) / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void processStereo(float* left, float* right, int numSamples) noexcept
    {
        if (!active || right == nullptr)
            return;

        for (int i = 0; i < numSamples; ++i)
        {
            const float m = 0.5f * (left[i] + right[i]);
            float s       = 0.5f * (left[i] - right[i]);

            // Каскад 1 (12 dB/oct)
            const float y1 = b0 * s + s1z1;
            s1z1 = b1 * s - a1 * y1 + s1z2;
            s1z2 = b2 * s - a2 * y1;

            // Каскад 2 (итого 24 dB/oct)
            const float y2 = b0 * y1 + s2z1;
            s2z1 = b1 * y1 - a1 * y2 + s2z2;
            s2z2 = b2 * y1 - a2 * y2;

            left[i]  = m + y2;
            right[i] = m - y2;
        }
    }

private:
    double sampleRate = 44100.0;
    float lastCutoffHz = -1.0f;
    bool active = false;

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float s1z1 = 0.0f, s1z2 = 0.0f;
    float s2z1 = 0.0f, s2z2 = 0.0f;
};
