#pragma once
#include <cmath>
#include <algorithm>

// Склеечный VCA-компрессор с автокомпенсацией + мягкий клиппер (поддерживает 1x / 2x / 4x Oversampling)
class MasterGlueClipper
{
  public:
    bool glue = true, clip = true;
    float saturation = 0;
    int style = 1;
    void prepare(double newSampleRate)
    {
        setSampleRate(newSampleRate);
        reset();
    }

    void setSampleRate(double newSampleRate) noexcept
    {
        sampleRate = std::max(8000.0, newSampleRate);
        attCoeff = 1.0f - std::exp(-1.0f / (0.012f * static_cast<float>(sampleRate))); // 12 мс
        relCoeff = 1.0f - std::exp(-1.0f / (0.085f * static_cast<float>(sampleRate))); // 85 мс
    }

    void setPerformance(float preserve, float drum, float releaseMs)
    {
        protection = std::clamp(preserve * .7f + drum * .7f, 0.f, 1.f);
        relCoeff = float(-std::expm1(-1000 / (sampleRate * releaseMs)));
    }
    void reset()
    {
        env = 0.0f;
        lastGrDb = 0.0f;
    }

    void processStereo(float* left, float* right, int numSamples, float punchAmount, float ceilingDb) noexcept
    {
        if (punchAmount <= 0.001f && saturation <= 0)
        {
            reset();
            return;
        }

        const float threshDb = -8.0f - 12.0f * punchAmount;
        const float ratio = 2.8f;
        const float driveGain = std::pow(10.0f, (punchAmount * 6.0f) / 20.0f);
        const float ceilingLin = std::pow(10.0f, std::clamp(ceilingDb, -6.0f, -0.05f) / 20.0f);
        const float wetMix = saturation > 0 ? 1.f : std::clamp(punchAmount * 10.0f, 0.0f, 1.0f);

        const float kneeStart = ceilingLin * 0.72f;
        const float kneeSpan = ceilingLin - kneeStart;

        auto softClip = [ceilingLin, kneeStart, kneeSpan](float x) noexcept -> float
        {
            const float ax = std::abs(x);
            if (ax <= kneeStart)
                return x;
            const float excess = (ax - kneeStart) / kneeSpan;
            const float clipped = kneeStart + kneeSpan * std::tanh(excess);
            return std::copysign(std::min(ceilingLin, clipped), x);
        };

        float maxGrDb = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = (right != nullptr) ? right[i] : inL;
            const float det = std::max(std::abs(inL), std::abs(inR));

            const float c = (det > env) ? attCoeff : relCoeff;
            env += c * (det - env);

            const float envDb = 20.0f * std::log10(std::max(1.0e-5f, env));
            float grDb = 0.0f;
            if (glue && envDb > threshDb)
                grDb = (threshDb - envDb) * (1.0f - 1.0f / ratio);

            maxGrDb = std::min(maxGrDb, grDb);

            const float onset = protection * std::clamp((det - env) / (.04f + env), 0.f, 1.f);
            grDb *= 1 - .8f * onset;
            const float compGain = std::pow(10.0f, (grDb * 0.65f) / 20.0f) * driveGain;

            auto shape = [&](float x)
            {
                float y = glue ? x * compGain : x;
                if (saturation > 0)
                {
                    float d = style == 2 ? 3.f : style == 0 ? .7f : 1.55f;
                    float bias = style == 3 ? .18f : 0.f;
                    float sat = (std::tanh(d * y + bias) - std::tanh(bias)) / d;
                    y += saturation * (sat - y);
                }
                if (!clip)
                    return y;
                if (style == 4)
                    return std::clamp(y, -ceilingLin, ceilingLin);
                if (style == 5)
                    return ceilingLin * std::tanh(y / ceilingLin);
                if (style == 0)
                    return softClip(y * .96f) / .96f;
                if (style == 2)
                    return softClip(y * 1.35f) / 1.16f;
                if (style == 3)
                    return softClip(y + .06f * y * y / (1 + std::abs(y)));
                return softClip(y);
            };
            const float wetL = shape(inL) * (1 - onset * .45f) + inL * (onset * .45f);
            left[i] = inL + wetMix * (wetL - inL);

            if (right != nullptr)
            {
                const float wetR = shape(inR) * (1 - onset * .45f) + inR * (onset * .45f);
                right[i] = inR + wetMix * (wetR - inR);
            }
        }

        lastGrDb += 0.3f * (maxGrDb - lastGrDb);
    }

    float getLastGlueGrDb() const noexcept { return lastGrDb; }

  private:
    float protection = 0;
    double sampleRate = 44100.0;
    float attCoeff = 0.01f;
    float relCoeff = 0.001f;
    float env = 0.0f;
    float lastGrDb = 0.0f;
};
