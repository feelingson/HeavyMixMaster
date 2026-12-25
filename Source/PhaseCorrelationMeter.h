#pragma once
#include <cmath>
#include <algorithm>
#include <array>

// Измеритель фазовой корреляции (-1 .. +1) отдельно для всего микса и зоны низа (< 150 Гц)
class PhaseCorrelationMeter
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = std::max(8000.0, newSampleRate);
        envCoeff   = 1.0f - std::exp(-1.0f / (0.220f * static_cast<float>(sampleRate))); // 220 мс

        // 2nd-order Butterworth LPF @ 150 Hz для анализа фазы низа
        const float w0    = 2.0f * 3.14159265359f * 150.0f / static_cast<float>(sampleRate);
        const float cosW0 = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * 0.70710678f);
        const float a0    = 1.0f + alpha;

        b0 = ((1.0f - cosW0) * 0.5f) / a0;
        b1 = (1.0f - cosW0) / a0;
        b2 = ((1.0f - cosW0) * 0.5f) / a0;
        a1 = (-2.0f * cosW0) / a0;
        a2 = (1.0f - alpha) / a0;

        reset();
    }

    void reset()
    {
        z1.fill(0.0f);
        z2.fill(0.0f);
        fullLR = fullLL = fullRR = 0.0f;
        lowLR  = lowLL  = lowRR  = 0.0f;
        corrFull = 1.0f;
        corrLow  = 1.0f;
    }

    void processStereo(const float* left, const float* right, int numSamples) noexcept
    {
        if (right == nullptr)
        {
            corrFull = 1.0f;
            corrLow  = 1.0f;
            return;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            const float l = left[i];
            const float r = right[i];

            fullLR += envCoeff * (l * r - fullLR);
            fullLL += envCoeff * (l * l - fullLL);
            fullRR += envCoeff * (r * r - fullRR);

            const float loL = b0 * l + z1[0];
            z1[0] = b1 * l - a1 * loL + z2[0];
            z2[0] = b2 * l - a2 * loL;

            const float loR = b0 * r + z1[1];
            z1[1] = b1 * r - a1 * loR + z2[1];
            z2[1] = b2 * r - a2 * loR;

            lowLR += envCoeff * (loL * loR - lowLR);
            lowLL += envCoeff * (loL * loL - lowLL);
            lowRR += envCoeff * (loR * loR - lowRR);
        }

        const float denomFull = std::sqrt(std::max(0.0f, fullLL * fullRR));
        corrFull = (denomFull > 1.0e-6f) ? std::clamp(fullLR / denomFull, -1.0f, 1.0f) : 0.0f;

        const float denomLow = std::sqrt(std::max(0.0f, lowLL * lowRR));
        corrLow  = (denomLow > 1.0e-6f) ? std::clamp(lowLR / denomLow, -1.0f, 1.0f) : 0.0f;
    }

    float getFullCorrelation() const noexcept { return corrFull; }
    float getLowCorrelation()  const noexcept { return corrLow; }

private:
    double sampleRate = 44100.0;
    float envCoeff = 0.0001f;

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    std::array<float, 2> z1 {}, z2 {};

    float fullLR = 0.0f, fullLL = 0.0f, fullRR = 0.0f;
    float lowLR  = 0.0f, lowLL  = 0.0f, lowRR  = 0.0f;
    float corrFull = 1.0f;
    float corrLow  = 1.0f;
};
