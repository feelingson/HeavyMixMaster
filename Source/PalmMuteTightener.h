#pragma once
#include <cmath>
#include <algorithm>
#include <array>
#include "DynamicPeakFilter.h"

// Динамический контроль «бубнежа» 110–250 Гц на палм-мьютах (Andy Sneap trick)
// Сравнивает энергию полосы 155 Гц с энергией выше 420 Гц, чтобы подсушивать чёткие чёсы,
// не истончая открытые аккорды.
class PalmMuteTightener
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = std::max(8000.0, newSampleRate);
        attCoeff = 1.0f - std::exp(-1.0f / (0.004f * static_cast<float>(sampleRate))); // 4 мс
        relCoeff = 1.0f - std::exp(-1.0f / (0.048f * static_cast<float>(sampleRate))); // 48 мс

        // Bandpass @ 160 Hz (Q = 0.85) — детектор палм-мьюта
        {
            const float w0    = 2.0f * 3.14159265359f * 160.0f / static_cast<float>(sampleRate);
            const float cosW0 = std::cos(w0);
            const float alpha = std::sin(w0) / (2.0f * 0.85f);
            const float a0    = 1.0f + alpha;
            bpB0 = alpha / a0;
            bpB1 = 0.0f;
            bpB2 = -alpha / a0;
            bpA1 = (-2.0f * cosW0) / a0;
            bpA2 = (1.0f - alpha) / a0;
        }

        // Highpass @ 420 Hz (Q = 0.707) — опорный детектор открытых струн/верхней середины
        {
            const float w0    = 2.0f * 3.14159265359f * 420.0f / static_cast<float>(sampleRate);
            const float cosW0 = std::cos(w0);
            const float alpha = std::sin(w0) / (2.0f * 0.70710678f);
            const float a0    = 1.0f + alpha;
            hpB0 = ((1.0f + cosW0) * 0.5f) / a0;
            hpB1 = (-(1.0f + cosW0)) / a0;
            hpB2 = ((1.0f + cosW0) * 0.5f) / a0;
            hpA1 = (-2.0f * cosW0) / a0;
            hpA2 = (1.0f - alpha) / a0;
        }

        for (auto& f : eqFilters)
            f.prepare(sampleRate);

        reset();
    }

    void reset()
    {
        bpZ1 = bpZ2 = 0.0f;
        hpZ1 = hpZ2 = 0.0f;
        pmEnv = 0.0f;
        hiEnv = 0.0f;
        smoothGrDb = 0.0f;
        for (auto& f : eqFilters)
            f.reset();
    }

    // amount: 0.0 .. 1.5 (Master Palm-Mute * Local PM Trim)
    void process(float* left, float* right, int numSamples, float amount, float sensScale) noexcept
    {
        if (amount <= 0.005f || numSamples <= 0)
        {
            smoothGrDb *= 0.8f;
            return;
        }

        float blockMaxGr = 0.0f;

        // Вычисляем огибающие за блок и обновляем коэффициенты фильтра каждые 32 сэмпла (без щелчков)
        constexpr int kControlStep = 32;
        int pos = 0;

        while (pos < numSamples)
        {
            const int end = std::min(numSamples, pos + kControlStep);
            for (int i = pos; i < end; ++i)
            {
                const float mono = (right != nullptr) ? 0.5f * (left[i] + right[i]) : left[i];

                const float bp = bpB0 * mono + bpZ1;
                bpZ1 = bpB1 * mono - bpA1 * bp + bpZ2;
                bpZ2 = bpB2 * mono - bpA2 * bp;

                const float hp = hpB0 * mono + hpZ1;
                hpZ1 = hpB1 * mono - hpA1 * hp + hpZ2;
                hpZ2 = hpB2 * mono - hpA2 * hp;

                const float absBp = std::abs(bp);
                const float absHp = std::abs(hp);

                pmEnv += ((absBp > pmEnv) ? attCoeff : relCoeff) * (absBp - pmEnv);
                hiEnv += ((absHp > hiEnv) ? attCoeff : relCoeff) * (absHp - hiEnv);
            }

            // Отношение бубнежа 160 Гц к верхней середине: на палм-мьютах высоко, на аккордах умеренно
            const float ratio      = pmEnv / std::max(0.015f, hiEnv * 0.72f + pmEnv * 0.35f);
            const float chugGate   = std::clamp((ratio - 0.38f) * 1.35f, 0.0f, 1.0f);
            const float levelDrive = std::clamp((pmEnv * sensScale - 0.035f) * 4.5f, 0.0f, 1.0f);

            const float targetGrDb = std::clamp(-9.0f * amount * chugGate * levelDrive, -11.0f, 0.0f);
            const float grCoeff    = (targetGrDb < smoothGrDb) ? 0.45f : 0.18f;
            smoothGrDb += grCoeff * (targetGrDb - smoothGrDb);
            blockMaxGr = std::min(blockMaxGr, smoothGrDb);

            eqFilters[0].setParameters(155.0f, 1.15f, smoothGrDb);
            if (right != nullptr)
                eqFilters[1].setParameters(155.0f, 1.15f, smoothGrDb);

            for (int i = pos; i < end; ++i)
            {
                left[i] = eqFilters[0].processSample(left[i]);
                if (right != nullptr)
                    right[i] = eqFilters[1].processSample(right[i]);
            }

            pos = end;
        }

        lastDisplayGrDb += 0.35f * (blockMaxGr - lastDisplayGrDb);
    }

    float getLastGrDb() const noexcept { return lastDisplayGrDb; }

private:
    double sampleRate = 44100.0;
    float attCoeff = 0.01f;
    float relCoeff = 0.001f;

    float bpB0 = 0.0f, bpB1 = 0.0f, bpB2 = 0.0f, bpA1 = 0.0f, bpA2 = 0.0f;
    float hpB0 = 1.0f, hpB1 = 0.0f, hpB2 = 0.0f, hpA1 = 0.0f, hpA2 = 0.0f;
    float bpZ1 = 0.0f, bpZ2 = 0.0f;
    float hpZ1 = 0.0f, hpZ2 = 0.0f;

    float pmEnv = 0.0f;
    float hiEnv = 0.0f;
    float smoothGrDb = 0.0f;
    float lastDisplayGrDb = 0.0f;

    std::array<DynamicPeakFilter, 2> eqFilters;
};
