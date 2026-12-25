#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <algorithm>

static constexpr int kNumBands = 16;

// Центральные частоты 16 логарифмических полос (от саб-низа до щелчка/презенса)
static constexpr std::array<float, kNumBands> kBandCentersHz = {
    45.0f,  63.0f,  90.0f,  125.0f,
    180.0f, 250.0f, 350.0f, 500.0f,
    700.0f, 1000.0f, 1400.0f, 2000.0f,
    2800.0f, 4000.0f, 5600.0f, 8000.0f
};

// 1024-точечный FFT с 50% перекрытием (hop = 512), Parseval RMS и dB-шкалой
class SpectrumAnalyzer
{
public:
    static constexpr int kFftOrder = 10;              // 2^10 = 1024
    static constexpr int kFftSize  = 1 << kFftOrder;
    static constexpr int kHopSize  = kFftSize / 2;    // 512 сэмплов (~11.6 мс при 44.1 кГц)

    SpectrumAnalyzer()
        : fft(kFftOrder),
          window(kFftSize, juce::dsp::WindowingFunction<float>::hann)
    {
        reset();
    }

    void prepare(double newSampleRate)
    {
        sampleRate = std::max(8000.0, newSampleRate);
        reset();
    }

    void reset()
    {
        ringBuffer.fill(0.0f);
        fftData.fill(0.0f);
        bandEnergies.fill(0.0f);
        bandDbSmooth.fill(-70.0f);
        slowRms = 0.16f;
        writePos = 0;
        hopCounter = 0;
    }

    bool pushSample(float sample, bool autoRmsNorm) noexcept
    {
        ringBuffer[static_cast<size_t>(writePos)] = sample;
        writePos = (writePos + 1) & (kFftSize - 1);

        if (++hopCounter < kHopSize)
            return false;

        hopCounter = 0;

        float sumSq = 0.0f;
        for (int i = 0; i < kFftSize; ++i)
        {
            const float s = ringBuffer[static_cast<size_t>((writePos + i) & (kFftSize - 1))];
            fftData[static_cast<size_t>(i)] = s;
            sumSq += s * s;
        }

        const float frameRms = std::sqrt(sumSq / static_cast<float>(kFftSize));
        if (frameRms > 0.003f)
            slowRms += 0.06f * (frameRms - slowRms);

        std::fill(fftData.begin() + kFftSize, fftData.end(), 0.0f);

        window.multiplyWithWindowingTable(fftData.data(), kFftSize);
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        float normScale = 1.0f;
        if (autoRmsNorm && slowRms > 0.004f)
            normScale = std::clamp(0.16f / slowRms, 0.35f, 4.0f);

        computeBands(normScale);
        return true;
    }

    const std::array<float, kNumBands>& getBands()  const noexcept { return bandEnergies; }
    const std::array<float, kNumBands>& getBandDb() const noexcept { return bandDbSmooth; }

private:
    void computeBands(float normScale) noexcept
    {
        const float binHz = static_cast<float>(sampleRate) / static_cast<float>(kFftSize);
        constexpr float kParsevalDenom = static_cast<float>(kFftSize) * static_cast<float>(kFftSize) * 0.375f;

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            const float center = kBandCentersHz[b];
            const float lowHz  = center * 0.84f;
            const float highHz = center * 1.19f;

            const int startBin = std::clamp(static_cast<int>(lowHz / binHz),  1, kFftSize / 2 - 1);
            const int endBin   = std::clamp(static_cast<int>(highHz / binHz), startBin, kFftSize / 2 - 1);

            float powerSum = 0.0f;
            for (int bin = startBin; bin <= endBin; ++bin)
            {
                const float mag = fftData[static_cast<size_t>(bin)] * normScale;
                powerSum += mag * mag;
            }

            const float bandRms = std::sqrt((2.0f * powerSum) / kParsevalDenom);
            const float bandDb  = std::clamp(20.0f * std::log10(std::max(1.0e-6f, bandRms)), -72.0f, 6.0f);

            // Более плавное сглаживание для Tonal Balance dB-кривой
            const float dbCoeff = (bandDb > bandDbSmooth[b]) ? 0.28f : 0.14f;
            bandDbSmooth[b] += dbCoeff * (bandDb - bandDbSmooth[b]);

            // Быстрое отображение -48 dB .. -14 dB -> 0.0 .. 1.0 для детектора конфликтов
            const float norm  = std::clamp((bandDb + 48.0f) / 34.0f, 0.0f, 1.25f);
            const float coeff = (norm > bandEnergies[b]) ? 0.72f : 0.28f;
            bandEnergies[b] += coeff * (norm - bandEnergies[b]);
        }
    }

    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    double sampleRate = 44100.0;

    std::array<float, kFftSize>     ringBuffer {};
    std::array<float, kFftSize * 2> fftData {};
    std::array<float, kNumBands>    bandEnergies {};
    std::array<float, kNumBands>    bandDbSmooth {};
    float slowRms  = 0.16f;
    int writePos   = 0;
    int hopCounter = 0;
};
