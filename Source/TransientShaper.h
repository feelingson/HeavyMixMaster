#pragma once
#include <cmath>
#include <algorithm>

// Двухогибающий транзиент-шейпер для барабанных спутников (Full Drums, Kick, Snare, Toms)
// punch (-1..+1): добавляет хлёсткость атаке или смягчает её
// tail  (-1..+1): подбирает гулкий хвост томов/бочки или вытягивает сустейн/комнату
class TransientShaper
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = std::max(8000.0, newSampleRate);
        fastAtt = 1.0f - std::exp(-1.0f / (0.0008f * static_cast<float>(sampleRate))); // 0.8 мс
        fastRel = 1.0f - std::exp(-1.0f / (0.022f  * static_cast<float>(sampleRate))); // 22 мс
        slowAtt = 1.0f - std::exp(-1.0f / (0.018f  * static_cast<float>(sampleRate))); // 18 мс
        slowRel = 1.0f - std::exp(-1.0f / (0.160f  * static_cast<float>(sampleRate))); // 160 мс
        gainSmoother = 1.0f - std::exp(-1.0f / (0.003f * static_cast<float>(sampleRate)));
        reset();
    }

    void reset()
    {
        fastEnv    = 0.0f;
        slowEnv    = 0.0f;
        smoothGain = 1.0f;
        lastDeltaDb = 0.0f;
    }

    void process(float* left, float* right, int numSamples, float punch, float tail) noexcept
    {
        if (std::abs(punch) < 0.01f && std::abs(tail) < 0.01f)
        {
            lastDeltaDb *= 0.8f;
            return;
        }

        float peakDeltaDb = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = (right != nullptr) ? right[i] : inL;
            const float det = std::max(std::abs(inL), std::abs(inR));

            fastEnv += ((det > fastEnv) ? fastAtt : fastRel) * (det - fastEnv);
            slowEnv += ((det > slowEnv) ? slowAtt : slowRel) * (det - slowEnv);

            const float denom = std::max(0.015f, slowEnv);
            float dbDelta = 0.0f;

            // Атака: быстрая огибающая опережает медленную
            if (fastEnv > slowEnv)
            {
                const float trans = std::clamp((fastEnv - slowEnv) / denom, 0.0f, 1.0f);
                dbDelta += punch * 8.5f * trans;
            }
            // Хвост / сустейн: медленная огибающая выше быстрой
            else
            {
                const float decay = std::clamp((slowEnv - fastEnv) / denom, 0.0f, 1.0f);
                dbDelta += (tail < 0.0f ? (tail * 12.0f) : (tail * 6.0f)) * decay;
            }

            const float targetGain = std::pow(10.0f, std::clamp(dbDelta, -14.0f, 9.0f) / 20.0f);
            smoothGain += gainSmoother * (targetGain - smoothGain);

            if (std::abs(dbDelta) > std::abs(peakDeltaDb))
                peakDeltaDb = dbDelta;

            // Мягкая защита от цифрового клиппинга на усиленных атаках
            auto safeOut = [](float x) noexcept -> float
            {
                const float ax = std::abs(x);
                if (ax <= 0.92f) return x;
                return std::copysign(0.92f + 0.08f * std::tanh((ax - 0.92f) / 0.08f), x);
            };

            left[i] = safeOut(inL * smoothGain);
            if (right != nullptr)
                right[i] = safeOut(inR * smoothGain);
        }

        lastDeltaDb += 0.35f * (peakDeltaDb - lastDeltaDb);
    }

    float getLastDeltaDb() const noexcept { return lastDeltaDb; }

private:
    double sampleRate = 44100.0;
    float fastAtt = 0.02f, fastRel = 0.001f;
    float slowAtt = 0.001f, slowRel = 0.0002f;
    float gainSmoother = 0.01f;

    float fastEnv     = 0.0f;
    float slowEnv     = 0.0f;
    float smoothGain  = 1.0f;
    float lastDeltaDb = 0.0f;
};
