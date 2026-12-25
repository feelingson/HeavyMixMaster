#pragma once
#include <cmath>
#include <algorithm>
#include <array>

// 2nd-order Butterworth HPF + LPF (12 dB/oct) для гигиены низа и песка по ролям
class CleanupFilter
{
  public:
    void prepare(double newSampleRate)
    {
        sampleRate = std::max(8000.0, newSampleRate);
        lastHpfHz = -1.0f;
        lastLpfHz = -1.0f;
        reset();
    }

    void reset()
    {
        hpfZ1.fill(0.0f);
        hpfZ2.fill(0.0f);
        lpfZ1.fill(0.0f);
        lpfZ2.fill(0.0f);
    }

    void setCutoffs(float hpfHz, float lpfHz)
    {
        if (std::abs(hpfHz - lastHpfHz) < 0.5f && std::abs(lpfHz - lastLpfHz) < 0.5f)
            return;

        lastHpfHz = hpfHz;
        lastLpfHz = lpfHz;
        constexpr float kButterworthQ = 0.70710678f;

        hpfActive = (hpfHz > 22.0f);
        if (hpfActive)
        {
            const float f = std::clamp(hpfHz, 20.0f, static_cast<float>(sampleRate * 0.42));
            const float w0 = 2.0f * 3.14159265359f * f / static_cast<float>(sampleRate);
            const float cosW0 = std::cos(w0);
            const float alpha = std::sin(w0) / (2.0f * kButterworthQ);
            const float a0 = 1.0f + alpha;

            hb0 = ((1.0f + cosW0) * 0.5f) / a0;
            hb1 = (-(1.0f + cosW0)) / a0;
            hb2 = ((1.0f + cosW0) * 0.5f) / a0;
            ha1 = (-2.0f * cosW0) / a0;
            ha2 = (1.0f - alpha) / a0;
        }

        lpfActive = (lpfHz < static_cast<float>(sampleRate * 0.42) && lpfHz < 19000.0f);
        if (lpfActive)
        {
            const float f = std::clamp(lpfHz, 500.0f, static_cast<float>(sampleRate * 0.44));
            const float w0 = 2.0f * 3.14159265359f * f / static_cast<float>(sampleRate);
            const float cosW0 = std::cos(w0);
            const float alpha = std::sin(w0) / (2.0f * kButterworthQ);
            const float a0 = 1.0f + alpha;

            lb0 = ((1.0f - cosW0) * 0.5f) / a0;
            lb1 = (1.0f - cosW0) / a0;
            lb2 = ((1.0f - cosW0) * 0.5f) / a0;
            la1 = (-2.0f * cosW0) / a0;
            la2 = (1.0f - alpha) / a0;
        }
    }

    inline float processSample(size_t ch, float x) noexcept
    {
        float s = x;
        if (hpfActive)
        {
            const float y = hb0 * s + hpfZ1[ch];
            hpfZ1[ch] = hb1 * s - ha1 * y + hpfZ2[ch];
            hpfZ2[ch] = hb2 * s - ha2 * y;
            s = y;
        }
        if (lpfActive)
        {
            const float y = lb0 * s + lpfZ1[ch];
            lpfZ1[ch] = lb1 * s - la1 * y + lpfZ2[ch];
            lpfZ2[ch] = lb2 * s - la2 * y;
            s = y;
        }
        return s;
    }

  private:
    double sampleRate = 44100.0;
    float lastHpfHz = -1.0f, lastLpfHz = -1.0f;
    bool hpfActive = false, lpfActive = false;

    float hb0 = 1.0f, hb1 = 0.0f, hb2 = 0.0f, ha1 = 0.0f, ha2 = 0.0f;
    float lb0 = 1.0f, lb1 = 0.0f, lb2 = 0.0f, la1 = 0.0f, la2 = 0.0f;
    std::array<float, 2> hpfZ1{}, hpfZ2{};
    std::array<float, 2> lpfZ1{}, lpfZ2{};
};
