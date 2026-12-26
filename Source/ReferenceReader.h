#pragma once
#include "SpectrumAnalyzer.h"
#include "Diagnostics.h"
#include "LufsMeter.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>

// Owned by the editor and its worker. No audio files, paths or PCM in plug-in state.
struct ReferenceReader
{
    diagnostic::Values metrics{};
    std::array<float, kNumBands> curve{};
    std::atomic<int> state{0}; // 0 running, 1 complete, -1 invalid, -2 cancelled
    void batch(juce::Array<juce::File> files, double offset, double duration)
    {
        if (files.isEmpty() || files.size() > 8)
        {
            state = -1;
            return;
        }
        for (auto file : files)
        {
            if (state == -2)
                return;
            ReferenceReader one;
            one.read(file, offset, duration, state);
            if (one.state != 1)
            {
                state = -1;
                return;
            }
            for (size_t b = 0; b < curve.size(); ++b)
                curve[b] += one.curve[b] / files.size();
            for (size_t b = 0; b < metrics.size(); ++b)
                metrics[b] += one.metrics[b] / files.size();
        }
        state = 1;
    }
    void read(const juce::File& file, double offset, double duration, std::atomic<int>& cancel)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
        if (!reader || reader->sampleRate < 8000 || reader->sampleRate > 384000 || reader->numChannels < 1 ||
            reader->numChannels > 2)
        {
            state = -1;
            return;
        }
        diagnostic::Monitor analysis;
        LufsMeter meter;
        meter.prepare(reader->sampleRate);
        analysis.prepare(reader->sampleRate);
        SpectrumAnalyzer spectrum;
        spectrum.prepare(reader->sampleRate);
        juce::AudioBuffer<float> audio(2, 4096);
        std::array<double, kNumBands> sum{};
        int count = 0;
        const auto begin = juce::int64(offset * reader->sampleRate);
        const auto limit = std::min(reader->lengthInSamples, begin + juce::int64(duration * reader->sampleRate));
        for (juce::int64 start = begin; start < limit; start += 4096)
        {
            if (cancel == -2)
                return;
            const int n = int(std::min<juce::int64>(4096, limit - start));
            if (!reader->read(&audio, 0, n, start, true, true))
            {
                state = -1;
                return;
            }
            const auto* l = audio.getReadPointer(0);
            const auto* r = audio.getReadPointer(reader->numChannels == 1 ? 0 : 1);
            for (int i = 0; i < n; ++i)
            {
                if (!std::isfinite(l[i]) || !std::isfinite(r[i]))
                {
                    state = -1;
                    return;
                }
                if (!spectrum.pushSample(l[i], r[i], false))
                    continue;
                auto& bands = spectrum.getBandDb();
                float mean = 0;
                for (auto x : bands)
                    mean += x / kNumBands;
                if (*std::max_element(bands.begin(), bands.end()) < -60)
                    continue;
                ++count;
                for (size_t b = 0; b < sum.size(); ++b)
                    sum[b] += bands[b] - mean;
            }
            const float* second = reader->numChannels == 1 ? nullptr : r;
            analysis.process(l, second, n);
            meter.processStereo(l, second, n);
        }
        if (!count)
        {
            state = -1;
            return;
        }
        for (size_t b = 0; b < sum.size(); ++b)
            curve[b] = float(sum[b] / count);
        metrics = analysis.values(meter.getIntegratedLufs(), meter.getTruePeakDb());
        state = 1;
    }
};
