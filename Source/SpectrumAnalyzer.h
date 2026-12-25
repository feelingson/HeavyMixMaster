#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <complex>
#include <cmath>
#include <algorithm>

#include "Bands.h"
#include "MetalDSP.h"
// 1024-точечный FFT с 50% перекрытием (hop = 512), Parseval RMS и dB-шкалой
class SpectrumAnalyzer
{
  public:
    static constexpr int kFftOrder = 10; // 2^10 = 1024
    static constexpr int kFftSize = 1 << kFftOrder;
    static constexpr int kHopSize = kFftSize / 2; // 512 сэмплов (~11.6 мс при 44.1 кГц)

    SpectrumAnalyzer() : fft(kFftOrder), window{}
    {
        juce::dsp::WindowingFunction<float>::fillWindowingTables(window.data(), window.size(),
                                                                 juce::dsp::WindowingFunction<float>::hann, false);
        reset();
    }

    float slow = .06f, up = .72f, down = .28f, fall = .14f;
    void prepare(double newSampleRate)
    {
        sampleRate = std::max(8000.0, newSampleRate);
        auto scaled = [this](double c) { return float(1 - std::pow(1 - c, 48000. / sampleRate)); };
        slow = scaled(.06);
        up = scaled(.72);
        down = scaled(.28);
        fall = scaled(.14);
        lows.prepare(sampleRate);
        reset();
    }

    void reset()
    {
        lows.reset();
        linearPower.fill(0);
        ringBuffer.fill(0.0f);
        fftData.fill(0.0f);
        bandEnergies.fill(0.0f);
        bandDbSmooth.fill(-70.0f);
        slowRms = 0.16f;
        writePos = 0;
        hopCounter = 0;
    }

    bool pushSample(float left, float right, bool autoRmsNorm) noexcept
    {
        lows.push(left, right);
        ringBuffer[static_cast<size_t>(writePos)] = {left, right};
        writePos = (writePos + 1) & (kFftSize - 1);

        if (++hopCounter < kHopSize)
            return false;

        hopCounter = 0;

        float sumSq = 0.0f;
        for (int i = 0; i < kFftSize; ++i)
        {
            const auto s = ringBuffer[static_cast<size_t>((writePos + i) & (kFftSize - 1))];
            frame[static_cast<size_t>(i)] = s * window[static_cast<size_t>(i)];
            sumSq += 0.5f * std::norm(s);
        }

        const float frameRms = std::sqrt(sumSq / static_cast<float>(kFftSize));
        if (frameRms > 0.003f)
            slowRms += slow * (frameRms - slowRms);

        // A complex FFT packs L and R. Averaging mirrored bins cancels
        // cross terms and retains side energy even for opposite polarities.
        fft.perform(frame.data(), fftData.data(), false);

        float normScale = 1.0f;
        if (autoRmsNorm && slowRms > 0.004f)
            normScale = std::clamp(0.16f / slowRms, 0.35f, 4.0f);

        computeBands(normScale);
        return true;
    }

    const std::array<float, kNumBands>& getBands() const noexcept { return bandEnergies; }
    const std::array<float, kNumBands>& getBandDb() const noexcept { return bandDbSmooth; }

    metal::LowBank lows;
    std::array<float, kNumBands> linearPower{};

  private:
    void computeBands(float normScale) noexcept
    {
        const float binHz = static_cast<float>(sampleRate) / static_cast<float>(kFftSize);
        constexpr float kParsevalDenom = static_cast<float>(kFftSize) * static_cast<float>(kFftSize - 1) * 0.375f;

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            const float center = kBandCentersHz[b];
            const float lowHz = center * 0.84f;
            const float highHz = center * 1.19f;

            const int startBin = std::clamp(static_cast<int>(std::ceil(lowHz / binHz)), 1, kFftSize / 2 - 1);
            const int endBin = std::min(static_cast<int>(highHz / binHz), kFftSize / 2 - 1);
            // Narrow low bands may fall entirely between two FFT bins.
            const int first = startBin <= endBin
                                  ? startBin
                                  : std::clamp(static_cast<int>(std::round(center / binHz)), 1, kFftSize / 2 - 1);
            const int last = lowHz >= sampleRate * 0.5 ? 0 : std::max(first, endBin);

            float powerSum = 0.0f;
            for (int bin = first; bin <= last; ++bin)
            {
                powerSum += 0.25f * (std::norm(fftData[static_cast<size_t>(bin)]) +
                                     std::norm(fftData[static_cast<size_t>(kFftSize - bin)]));
            }

            const float power = b < lows.power.size() ? lows.power[b] : (2.0f * powerSum) / kParsevalDenom;
            const float bandRms = normScale * std::sqrt(std::max(0.f, power));
            linearPower[b] += (bandRms * bandRms - linearPower[b]) * (bandRms * bandRms > linearPower[b] ? up : down);
            const float bandDb = std::clamp(20.0f * std::log10(std::max(1.0e-6f, bandRms)), -72.0f, 6.0f);

            // Более плавное сглаживание для Tonal Balance dB-кривой
            const float dbCoeff = (bandDb > bandDbSmooth[b]) ? down : fall;
            bandDbSmooth[b] += dbCoeff * (bandDb - bandDbSmooth[b]);

            // Быстрое отображение -48 dB .. -14 dB -> 0.0 .. 1.0 для детектора конфликтов
            const float norm = std::clamp((bandDb + 48.0f) / 34.0f, 0.0f, 1.25f);
            const float coeff = (norm > bandEnergies[b]) ? up : down;
            bandEnergies[b] += coeff * (norm - bandEnergies[b]);
        }
    }

    juce::dsp::FFT fft;
    std::array<float, kFftSize> window;
    double sampleRate = 44100.0;

    std::array<std::complex<float>, kFftSize> ringBuffer{}, frame{}, fftData{};
    std::array<float, kNumBands> bandEnergies{};
    std::array<float, kNumBands> bandDbSmooth{};
    float slowRms = 0.16f;
    int writePos = 0;
    int hopCounter = 0;
};
