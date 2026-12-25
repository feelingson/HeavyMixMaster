#pragma once
#include "SharedMixBus.h"

class Calibration
{
  public:
    static constexpr std::array<const char*, 7> ids{"drumsFocus", "bassFocus",   "riff1Focus", "riff2Focus",
                                                    "soloFocus",  "vocalsFocus", "synthFocus"};
    // Only Focus fields use -1 for an inactive role. Sensitivity is signed.
    static bool hasValue(size_t index, float value) noexcept
    {
        if (!std::isfinite(value) || index >= 2 + ids.size())
            return false;
        return index == 0 ? (value >= -6.f && value <= 6.f) : (value >= 0.f && value <= 1.f);
    }
    enum State
    {
        idle,
        requested,
        recording,
        ready,
        noSignal
    };
    std::atomic<int> state{idle}, percent{0};
    std::array<float, 7> focus{};
    float sensitivity = 0, clear = 0;
    int group = 0, genre = 0;
    std::atomic<int> validMs{0}, live{0};
    void collect(MixGroupBus& bus, int g, int preset, double sr, int samples, float rms,
                 const std::array<std::atomic<float>, kNumBands>& spectrum)
    {
        if (state == requested)
        {
            group = g;
            genre = preset;
            live = 0;
            validMs = 0;
            elapsed = valid = 0;
            percent = 0;
            levels.fill(0);
            contour.fill(0);
            overlap = 0;
            state = recording;
        }
        if (state != recording)
            return;
        if (group != g || genre != preset)
        {
            state = noSignal;
            return;
        }
        const int n = std::min(samples, int(std::round(5 * sr)) - elapsed);
        elapsed += n;
        if (rms > .003f)
        {
            valid += n;
            validMs = int(1000. * valid / sr);
            for (size_t i = 1; i < kNumRoles; ++i)
            {
                const float v = bus.channels[i].env.load();
                if (v > .003f)
                    live.fetch_or(1 << i);
                levels[i <= 5 || i >= 12 ? 0 : i - 5] += double(v) * v * n;
            }
            for (size_t b = 0; b < kNumBands; ++b)
            {
                contour[b] += double(spectrum[b].load()) * n;
                overlap += double(bus.conflictMap[b].load()) * n;
            }
        }
        percent = int(20 * elapsed / sr);
        if (elapsed < int(std::round(5 * sr)))
            return;
        double total = 0;
        int active = 0;
        for (auto& x : levels)
        {
            x = std::sqrt(x / std::max(valid, 1));
            if (x > .003)
            {
                total += x;
                ++active;
            }
        }
        if (!active || valid < sr * 3.0)
        {
            state = noSignal;
            return;
        }
        const auto& target = kGenreTonalTargets[size_t(preset)];
        const auto& p = kGenrePresets[size_t(preset)];
        const double mean = total / active;
        std::array<double, kNumBands> error{};
        double excess = 0;
        for (size_t b = 0; b < kNumBands; ++b)
        {
            const double level = contour[b] / valid;
            error[b] =
                std::clamp(level - std::clamp(level, double(target.minDb[b]), double(target.maxDb[b])), -8., 8.);
            excess += std::max(0., error[b]);
        }
        sensitivity = std::clamp(p.sensitivityDb + float(10 * std::log10(.25 / mean) - excess / 32), -6.f, 6.f);
        clear = std::clamp(p.conflictClear + float(.32 * (overlap / (valid * 16.) - .35) + excess / 400), .15f, .92f);
        const float base[] = {p.drumsFocus, p.bassFocus,   p.riff1Focus, p.riff2Focus,
                              p.soloFocus,  p.vocalsFocus, p.synthFocus};
        const size_t bands[] = {3, 2, 6, 6, 11, 10, 9};
        for (size_t i = 0; i < 7; ++i)
        {
            const size_t b = bands[i];
            const double deviation = (error[b - 1] + error[b] + error[b + 1]) / 3;
            focus[i] =
                levels[i] > .003
                    ? std::clamp(base[i] + float(.12 * std::log10(mean / levels[i]) - .014 * deviation), .25f, .9f)
                    : -1;
        }
        state = ready;
    }

  private:
    int elapsed = 0, valid = 0;
    std::array<double, 7> levels{};
    std::array<double, kNumBands> contour{};
    double overlap = 0;
};
