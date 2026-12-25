#pragma once
#include "SignalSafety.h"
#include <cmath>
#include <algorithm>
#include <array>

// Brickwall True-Peak Limiter (4-точечная кубическая интерполяция Catmull-Rom, поддержка 1x/2x/4x OS)
class TruePeakLimiter
{
    safety::Ramp boostRamp, limitRamp;

  public:
    void prepare(double newSampleRate)
    {
        setSampleRate(newSampleRate);
        reset();
    }

    void setSampleRate(double newSampleRate) noexcept
    {
        sampleRate = std::max(8000.0, newSampleRate);
        boostRamp.prepare(sampleRate);
        limitRamp.prepare(sampleRate);
        relFastCoeff = 1.0f - std::exp(-1.0f / (0.045f * static_cast<float>(sampleRate)));
    }

    void reset()
    {
        gain = 1;
        boostRamp.reset();
        limitRamp.reset();
        lastGrDb = 0.0f;
        histL.fill(0.0f);
        histR.fill(0.0f);
    }

    void processStereo(float* left, float* right, int numSamples, float driveDb, float ceilingDb,
                       bool enabled) noexcept
    {
        if (!enabled)
        {
            reset();
            return;
        }

        const float driveTarget = std::pow(10.0f, std::clamp(driveDb, 0.0f, 12.0f) / 20.0f);
        const float limitTarget = std::pow(10.0f, std::clamp(ceilingDb, -6.0f, -0.05f) / 20.0f);

        auto estimateTruePeak = [](std::array<float, 4>& h, float x) noexcept -> float
        {
            h[0] = h[1];
            h[1] = h[2];
            h[2] = h[3];
            h[3] = x;
            float peak = std::abs(h[2]);
            const float a = -0.5f * h[0] + 1.5f * h[1] - 1.5f * h[2] + 0.5f * h[3];
            const float b = h[0] - 2.5f * h[1] + 2.0f * h[2] - 0.5f * h[3];
            const float c = -0.5f * h[0] + 0.5f * h[2];
            const float d = h[1];

            for (float t : {0.25f, 0.50f, 0.75f})
            {
                const float interp = ((a * t + b) * t + c) * t + d;
                peak = std::max(peak, std::abs(interp));
            }
            return std::max(peak, std::abs(x));
        };

        boostRamp.set(driveTarget);
        limitRamp.set(limitTarget, true);
        float minGain = 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inputGain = boostRamp.tick(), ceilingLin = limitRamp.tick();
            const float sL = left[i] * inputGain;
            const float sR = (right != nullptr) ? (right[i] * inputGain) : sL;

            const float tpL = estimateTruePeak(histL, sL);
            const float tpR = (right != nullptr) ? estimateTruePeak(histR, sR) : tpL;
            const float tp = std::max(tpL, tpR);

            const float desiredGain = (tp > ceilingLin) ? (ceilingLin / tp) : 1.0f;

            if (desiredGain < gain)
                gain = desiredGain;
            else
                gain += relFastCoeff * (desiredGain - gain);

            minGain = std::min(minGain, gain);

            left[i] = std::clamp(sL * gain, -ceilingLin, ceilingLin);
            if (right != nullptr)
                right[i] = std::clamp(sR * gain, -ceilingLin, ceilingLin);
        }

        const float blockGrDb = 20.0f * std::log10(std::max(1.0e-4f, minGain));
        lastGrDb += 0.35f * (blockGrDb - lastGrDb);
    }

    // Финальная страховка после downsample (ловит микровыбросы полифазного фильтра <= 0.15 дБ)
    static void clampSafetyCeiling(float* left, float* right, int numSamples, float ceilingDb) noexcept
    {
        const float lim = std::pow(10.0f, std::clamp(ceilingDb, -6.0f, -0.05f) / 20.0f);
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = std::clamp(left[i], -lim, lim);
            if (right != nullptr)
                right[i] = std::clamp(right[i], -lim, lim);
        }
    }

    float getLastLimiterGrDb() const noexcept { return lastGrDb; }

  private:
    double sampleRate = 44100.0;
    float relFastCoeff = 0.001f;
    float gain = 1.0f;
    float lastGrDb = 0.0f;
    std::array<float, 4> histL{};
    std::array<float, 4> histR{};
};
