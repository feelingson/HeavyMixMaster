#pragma once
#include <cmath>
#include <algorithm>
#include <array>

// Измеритель громкости ITU-R BS.1770-4 (K-weighting): Short-Term LUFS (3s), Integrated LUFS и True Peak (dBTP)
class LufsMeter
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = std::max(8000.0, newSampleRate);
        blockSize  = std::max(1, static_cast<int>(std::round(sampleRate * 0.1))); // 100 мс блок
        computeKWeightingCoeffs();
        reset();
    }

    void reset()
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            s1z1[ch] = s1z2[ch] = 0.0;
            s2z1[ch] = s2z2[ch] = 0.0;
            tpHist[ch].fill(0.0f);
        }
        ringBlocks.fill(0.0);
        ringIndex      = 0;
        ringCount      = 0;
        currentSumSq   = 0.0;
        sampleCounter  = 0;
        integratedSum  = 0.0;
        integratedCnt  = 0;
        shortTermLufs  = -70.0f;
        integratedLufs = -70.0f;
        truePeakDb     = -70.0f;
    }

    void resetIntegrated() noexcept
    {
        integratedSum  = 0.0;
        integratedCnt  = 0;
        integratedLufs = -70.0f;
        truePeakDb     = -70.0f;
    }

    void processStereo(const float* left, const float* right, int numSamples) noexcept
    {
        float blockPeak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = (right != nullptr) ? right[i] : inL;

            blockPeak = std::max(blockPeak, estimateTP(0, inL));
            if (right != nullptr)
                blockPeak = std::max(blockPeak, estimateTP(1, inR));

            const double kL = processKWeight(0, static_cast<double>(inL));
            const double kR = (right != nullptr) ? processKWeight(1, static_cast<double>(inR)) : kL;

            // Сумма квадратов по BS.1770-4 (стерео: G_L = 1.0, G_R = 1.0)
            currentSumSq += (kL * kL + kR * kR);

            if (++sampleCounter >= blockSize)
            {
                const double blockPower = currentSumSq / static_cast<double>(blockSize);
                currentSumSq  = 0.0;
                sampleCounter = 0;

                ringBlocks[ringIndex] = blockPower;
                ringIndex = (ringIndex + 1) % kShortTermBlocks;
                if (ringCount < kShortTermBlocks)
                    ++ringCount;

                // Short-Term LUFS (окно 3.0 сек)
                double stSum = 0.0;
                for (size_t k = 0; k < ringCount; ++k)
                    stSum += ringBlocks[k];
                const double stMean = stSum / static_cast<double>(ringCount);
                shortTermLufs = powerToLufs(stMean);

                // Integrated LUFS с абсолютным гейтом -70 LUFS (чтобы паузы не занижали результат)
                const float blockLufs = powerToLufs(blockPower);
                if (blockLufs > -70.0f)
                {
                    integratedSum += blockPower;
                    ++integratedCnt;
                    integratedLufs = powerToLufs(integratedSum / static_cast<double>(integratedCnt));
                }
            }
        }

        const float currentTpDb = 20.0f * std::log10(std::max(1.0e-4f, blockPeak));
        if (currentTpDb > truePeakDb)
            truePeakDb = currentTpDb;
    }

    float getShortTermLufs()  const noexcept { return shortTermLufs; }
    float getIntegratedLufs() const noexcept { return integratedLufs; }
    float getTruePeakDb()     const noexcept { return truePeakDb; }

private:
    static constexpr size_t kShortTermBlocks = 30; // 30 * 100 мс = 3.0 сек

    static float powerToLufs(double meanPower) noexcept
    {
        if (meanPower <= 1.0e-10)
            return -70.0f;
        return std::clamp(static_cast<float>(-0.691 + 10.0 * std::log10(meanPower)), -70.0f, 6.0f);
    }

    void computeKWeightingCoeffs()
    {
        // Stage 1: High-Shelf (+4.0 dB @ 1681.97 Hz, Q = 0.707175) по ITU-R BS.1770-4
        {
            const double db  = 3.999843853973347;
            const double f0  = 1681.974450955533;
            const double Q   = 0.7071752369554196;
            const double K   = std::tan(3.14159265358979323846 * f0 / sampleRate);
            const double Vh  = std::pow(10.0, db / 20.0);
            const double Vb  = std::pow(Vh, 0.4996667741545416);
            const double a0  = 1.0 + K / Q + K * K;

            hsB0 = (Vh + Vb * K / Q + K * K) / a0;
            hsB1 = 2.0 * (K * K - Vh) / a0;
            hsB2 = (Vh - Vb * K / Q + K * K) / a0;
            hsA1 = 2.0 * (K * K - 1.0) / a0;
            hsA2 = (1.0 - K / Q + K * K) / a0;
        }

        // Stage 2: RLB High-Pass (38.135 Hz, Q = 0.500327)
        {
            const double f0 = 38.13547087602444;
            const double Q  = 0.5003270373238773;
            const double K  = std::tan(3.14159265358979323846 * f0 / sampleRate);
            const double a0 = 1.0 + K / Q + K * K;

            hpB0 = 1.0 / a0;
            hpB1 = -2.0 / a0;
            hpB2 = 1.0 / a0;
            hpA1 = 2.0 * (K * K - 1.0) / a0;
            hpA2 = (1.0 - K / Q + K * K) / a0;
        }
    }

    inline double processKWeight(size_t ch, double x) noexcept
    {
        const double y1 = hsB0 * x + s1z1[ch];
        s1z1[ch] = hsB1 * x - hsA1 * y1 + s1z2[ch];
        s1z2[ch] = hsB2 * x - hsA2 * y1;

        const double y2 = hpB0 * y1 + s2z1[ch];
        s2z1[ch] = hpB1 * y1 - hpA1 * y2 + s2z2[ch];
        s2z2[ch] = hpB2 * y1 - hpA2 * y2;
        return y2;
    }

    inline float estimateTP(size_t ch, float x) noexcept
    {
        auto& h = tpHist[ch];
        h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = x;
        float peak = std::abs(h[2]);
        const float a = -0.5f * h[0] + 1.5f * h[1] - 1.5f * h[2] + 0.5f * h[3];
        const float b =         h[0] - 2.5f * h[1] + 2.0f * h[2] - 0.5f * h[3];
        const float c = -0.5f * h[0]               + 0.5f * h[2];
        const float d =         h[1];

        for (float t : { 0.25f, 0.50f, 0.75f })
            peak = std::max(peak, std::abs(((a * t + b) * t + c) * t + d));
        return std::max(peak, std::abs(x));
    }

    double sampleRate = 44100.0;
    int blockSize = 4410;

    double hsB0 = 1.0, hsB1 = 0.0, hsB2 = 0.0, hsA1 = 0.0, hsA2 = 0.0;
    double hpB0 = 1.0, hpB1 = 0.0, hpB2 = 0.0, hpA1 = 0.0, hpA2 = 0.0;
    std::array<double, 2> s1z1 {}, s1z2 {}, s2z1 {}, s2z2 {};
    std::array<std::array<float, 4>, 2> tpHist {};

    std::array<double, kShortTermBlocks> ringBlocks {};
    size_t ringIndex = 0;
    size_t ringCount = 0;
    double currentSumSq = 0.0;
    int sampleCounter = 0;
    double integratedSum = 0.0;
    uint64_t integratedCnt = 0;

    float shortTermLufs  = -70.0f;
    float integratedLufs = -70.0f;
    float truePeakDb     = -70.0f;
};
