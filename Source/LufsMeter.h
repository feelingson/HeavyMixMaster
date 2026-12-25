#pragma once
#include <cmath>
#include "PeakDetector.h"
#include <cstdint>
#include <algorithm>
#include <array>

// K-weighted LUFS, histogram-based integrated gate and FIR peak estimate.
class LufsMeter
{
  public:
    void prepare(double newSampleRate)
    {
        sampleRate = std::max(8000.0, newSampleRate);
        blockSize = std::max(1, static_cast<int>(std::round(sampleRate * 0.1)));
        computeKWeightingCoeffs();
        reset();
    }

    void reset()
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            s1z1[ch] = s1z2[ch] = 0.0;
            s2z1[ch] = s2z2[ch] = 0.0;
            tpHist[ch].reset();
        }
        ringBlocks.fill(0.0);
        ringIndex = 0;
        ringCount = 0;
        currentSumSq = 0.0;
        sampleCounter = 0;
        shortTermLufs = -70.0f;
        resetIntegrated();
    }

    void resetIntegrated() noexcept
    {
        histogram.fill({});
        gateBlocks = 0;
        currentSumSq = 0;
        sampleCounter = 0;
        for (auto& h : tpHist)
            h.reset();
        integratedSum = 0.0;
        integratedCnt = 0;
        integratedLufs = -70.0f;
        truePeakDb = -70.0f;
    }

    void processStereo(const float* left, const float* right, int numSamples) noexcept
    {
        float blockPeak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = (right != nullptr) ? right[i] : inL;

            blockPeak = std::max(blockPeak, tpHist[0].push(inL));
            if (right != nullptr)
                blockPeak = std::max(blockPeak, tpHist[1].push(inR));

            const double kL = processKWeight(0, static_cast<double>(inL));
            const double kR = (right != nullptr) ? processKWeight(1, static_cast<double>(inR)) : 0.0;

            currentSumSq += (kL * kL + kR * kR);

            if (++sampleCounter >= blockSize)
            {
                const double blockPower = currentSumSq / static_cast<double>(blockSize);
                currentSumSq = 0.0;
                sampleCounter = 0;

                ringBlocks[ringIndex] = blockPower;
                ringIndex = (ringIndex + 1) % kShortTermBlocks;
                if (ringCount < kShortTermBlocks)
                    ++ringCount;

                double stSum = 0.0;
                for (size_t k = 0; k < ringCount; ++k)
                    stSum += ringBlocks[k];
                const double stMean = stSum / static_cast<double>(ringCount);
                shortTermLufs = powerToLufs(stMean);

                if (gateBlocks < 4)
                    ++gateBlocks;
                if (gateBlocks == 4)
                {
                    double power = 0;
                    for (size_t j = 1; j <= 4; ++j)
                        power += ringBlocks[(ringIndex + kShortTermBlocks - j) % kShortTermBlocks];
                    integrate(power * 0.25);
                }
            }
        }

        const float currentTpDb = 20.0f * std::log10(std::max(1.0e-4f, blockPeak));
        if (currentTpDb > truePeakDb)
            truePeakDb = currentTpDb;
    }

    float getShortTermLufs() const noexcept { return shortTermLufs; }
    float getIntegratedLufs() const noexcept { return integratedLufs; }
    float getTruePeakDb() const noexcept { return truePeakDb; }

  private:
    static constexpr size_t kShortTermBlocks = 30;

    // 400 ms windows, 100 ms hop. Fixed storage, 0.1 LU bins.
    struct Bin
    {
        double sum;
        uint64_t count;
    };
    std::array<Bin, 1001> histogram{};
    int gateBlocks = 0;

    void integrate(double power) noexcept
    {
        const double level = -0.691 + 10 * std::log10(std::max(1e-12, power));
        if (!(level > -70.0) || !std::isfinite(level))
            return;
        auto& bin = histogram[static_cast<size_t>(std::min(1000.0, (level + 70) * 10))];
        bin.sum += power;
        ++bin.count;
        integratedSum += power;
        ++integratedCnt;
        const double gate = -10.691 + 10 * std::log10(integratedSum / static_cast<double>(integratedCnt));
        const auto first = static_cast<size_t>(std::clamp(std::round((gate + 70) * 10), 0.0, 1000.0));
        double sum = 0;
        uint64_t count = 0;
        for (size_t i = first; i < histogram.size(); ++i)
        {
            sum += histogram[i].sum;
            count += histogram[i].count;
        }
        if (count)
            integratedLufs = powerToLufs(sum / static_cast<double>(count));
    }

    static float powerToLufs(double meanPower) noexcept
    {
        if (meanPower <= 1.0e-10)
            return -70.0f;
        return std::clamp(static_cast<float>(-0.691 + 10.0 * std::log10(meanPower)), -70.0f, 6.0f);
    }

    void computeKWeightingCoeffs()
    {
        {
            const double db = 3.999843853973347;
            const double f0 = 1681.974450955533;
            const double Q = 0.7071752369554196;
            const double K = std::tan(3.14159265358979323846 * f0 / sampleRate);
            const double Vh = std::pow(10.0, db / 20.0);
            const double Vb = std::pow(Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;

            hsB0 = (Vh + Vb * K / Q + K * K) / a0;
            hsB1 = 2.0 * (K * K - Vh) / a0;
            hsB2 = (Vh - Vb * K / Q + K * K) / a0;
            hsA1 = 2.0 * (K * K - 1.0) / a0;
            hsA2 = (1.0 - K / Q + K * K) / a0;
        }
        {
            const double f0 = 38.13547087602444;
            const double Q = 0.5003270373238773;
            const double K = std::tan(3.14159265358979323846 * f0 / sampleRate);
            const double a0 = 1.0 + K / Q + K * K;

            hpB0 = 1.0;
            hpB1 = -2.0;
            hpB2 = 1.0;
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

    double sampleRate = 44100.0;
    int blockSize = 4410;

    double hsB0 = 1.0, hsB1 = 0.0, hsB2 = 0.0, hsA1 = 0.0, hsA2 = 0.0;
    double hpB0 = 1.0, hpB1 = 0.0, hpB2 = 0.0, hpA1 = 0.0, hpA2 = 0.0;
    std::array<double, 2> s1z1{}, s1z2{}, s2z1{}, s2z2{};
    std::array<PeakDetector, 2> tpHist{};

    std::array<double, kShortTermBlocks> ringBlocks{};
    size_t ringIndex = 0;
    size_t ringCount = 0;
    double currentSumSq = 0.0;
    int sampleCounter = 0;
    double integratedSum = 0.0;
    uint64_t integratedCnt = 0;

    float shortTermLufs = -70.0f;
    float integratedLufs = -70.0f;
    float truePeakDb = -70.0f;
};
