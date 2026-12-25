#pragma once
#include <atomic>
#include <array>
#include <cstdint>
#include "SpectrumAnalyzer.h"

enum class TrackRole : int
{
    MasterHub = 0,
    FullDrums,
    Kick,
    Snare,
    Toms,
    Overheads,
    Bass,
    RiffGuitar1,
    RiffGuitar2,
    SoloGuitar,
    Vocals,
    SynthFX,
    Count
};

inline constexpr size_t kNumRoles  = static_cast<size_t>(TrackRole::Count);
inline constexpr size_t kNumGroups = 4; // Mix Groups: A, B, C, D

inline bool isDuckedRole(TrackRole role) noexcept
{
    return role == TrackRole::Bass
        || role == TrackRole::RiffGuitar1
        || role == TrackRole::RiffGuitar2
        || role == TrackRole::SoloGuitar
        || role == TrackRole::SynthFX;
}

inline bool isGuitarRole(TrackRole role) noexcept
{
    return role == TrackRole::RiffGuitar1
        || role == TrackRole::RiffGuitar2
        || role == TrackRole::SoloGuitar;
}

inline bool isRiffRole(TrackRole role) noexcept
{
    return role == TrackRole::RiffGuitar1 || role == TrackRole::RiffGuitar2;
}

inline bool isDrumPunchRole(TrackRole role) noexcept
{
    return role == TrackRole::FullDrums
        || role == TrackRole::Kick
        || role == TrackRole::Snare
        || role == TrackRole::Toms;
}

struct RoleCleanupSpec
{
    float hpfHz;
    float lpfHz;
};

inline RoleCleanupSpec getCleanupSpecForRole(TrackRole role) noexcept
{
    switch (role)
    {
        case TrackRole::FullDrums:   return {  28.0f, 16500.0f };
        case TrackRole::Kick:        return {  30.0f, 12000.0f };
        case TrackRole::Snare:       return {  90.0f, 14000.0f };
        case TrackRole::Toms:        return {  65.0f, 10000.0f };
        case TrackRole::Overheads:   return { 280.0f, 16500.0f };
        case TrackRole::Bass:        return {  35.0f,  6000.0f };
        case TrackRole::RiffGuitar1: return {  85.0f,  9500.0f };
        case TrackRole::RiffGuitar2: return {  85.0f,  9500.0f };
        case TrackRole::SoloGuitar:  return { 120.0f, 10500.0f };
        case TrackRole::Vocals:      return { 100.0f, 15000.0f };
        case TrackRole::SynthFX:     return { 120.0f, 14000.0f };
        case TrackRole::MasterHub:
        default:                     return {  20.0f, 20000.0f };
    }
}

struct GenrePreset
{
    float conflictClear;
    float sensitivityDb;
    float palmMuteTight;
    float drumsFocus;
    float bassFocus;
    float riff1Focus;
    float riff2Focus;
    float soloFocus;
    float vocalsFocus;
    float synthFocus;
    float masterPunch;
    float monoBassHz;
    float attackMs;
    float releaseMs;
    float qScale;
};

// Индексы: 0 = Modern Metal, 1 = Djent, 2 = Classic Rock, 3 = Industrial
static constexpr std::array<GenrePreset, 4> kGenrePresets = {{
    { 0.65f,  0.0f, 0.55f, 0.72f, 0.55f, 0.60f, 0.60f, 0.78f, 0.72f, 0.45f, 0.40f, 115.0f, 2.5f, 45.0f, 1.15f }, // Modern Metal
    { 0.80f,  2.0f, 0.80f, 0.78f, 0.65f, 0.62f, 0.62f, 0.80f, 0.65f, 0.40f, 0.50f, 125.0f, 1.2f, 30.0f, 1.45f }, // Djent
    { 0.40f, -1.5f, 0.15f, 0.55f, 0.50f, 0.62f, 0.58f, 0.75f, 0.70f, 0.45f, 0.25f,  90.0f, 6.0f, 80.0f, 0.75f }, // Classic Rock
    { 0.75f,  1.5f, 0.50f, 0.82f, 0.70f, 0.55f, 0.55f, 0.70f, 0.68f, 0.68f, 0.60f, 120.0f, 1.8f, 38.0f, 1.30f }  // Industrial
}};

// Референсные коридоры Tonal Balance (отклонение в дБ от среднего по 16 полосам: 45 Гц .. 8 кГц)
struct TonalTarget
{
    std::array<float, kNumBands> minDb;
    std::array<float, kNumBands> maxDb;
};

static constexpr std::array<TonalTarget, 4> kGenreTonalTargets = {{
    // 0: Modern Metal
    {{ -5.5f, -1.5f,  0.0f, -0.5f, -2.5f, -4.0f, -4.0f, -3.5f, -3.0f, -2.5f, -2.0f, -1.5f, -1.0f, -1.5f, -3.5f, -6.0f },
     {  1.0f,  4.5f,  5.5f,  4.5f,  2.5f,  1.0f,  1.0f,  1.5f,  2.0f,  2.5f,  3.0f,  3.5f,  4.0f,  3.5f,  2.0f,  0.5f }},
    // 1: Djent (более сухой низ-середина, яркая атака 1.4–4 кГц)
    {{ -4.5f, -1.0f,  0.5f,  0.0f, -3.5f, -5.0f, -5.0f, -4.0f, -3.0f, -2.0f, -1.0f, -0.5f,  0.0f, -0.5f, -3.0f, -5.5f },
     {  1.5f,  4.5f,  5.5f,  4.5f,  1.5f,  0.0f,  0.0f,  1.0f,  2.0f,  3.0f,  4.0f,  4.5f,  5.0f,  4.5f,  2.5f,  1.0f }},
    // 2: Classic Rock (теплая середина, мягкий верх и аккуратный саб)
    {{ -8.0f, -3.5f, -1.0f,  0.0f, -0.5f, -1.0f, -1.5f, -1.5f, -1.5f, -1.5f, -1.5f, -2.0f, -2.5f, -3.5f, -5.5f, -8.0f },
     { -1.0f,  2.5f,  4.5f,  5.0f,  4.5f,  4.0f,  3.5f,  3.5f,  3.5f,  3.5f,  3.5f,  3.0f,  2.5f,  1.5f,  0.0f, -1.5f }},
    // 3: Industrial (плотный саб-низ + провал 350–700 + яркий верх)
    {{ -1.0f,  1.0f,  1.0f, -0.5f, -3.0f, -4.5f, -5.0f, -4.5f, -4.0f, -3.0f, -2.0f, -1.0f, -0.5f,  0.0f, -1.0f, -3.0f },
     {  5.5f,  6.5f,  6.0f,  4.5f,  2.0f,  0.5f,  0.0f,  0.5f,  1.0f,  2.0f,  3.0f,  4.0f,  4.5f,  5.0f,  4.0f,  2.5f }}
}};

struct RoleChannelData
{
    std::atomic<float>    env       { 0.0f };
    std::atomic<float>    duckGrDb  { 0.0f };
    std::atomic<uint32_t> lastTick  { 0 };
    std::atomic<bool>     active    { false };
    std::array<std::atomic<float>, kNumBands> bands {};

    void clear() noexcept
    {
        env.store(0.0f, std::memory_order_relaxed);
        duckGrDb.store(0.0f, std::memory_order_relaxed);
        active.store(false, std::memory_order_relaxed);
        for (auto& b : bands)
            b.store(0.0f, std::memory_order_relaxed);
    }

    void decay(float factor) noexcept
    {
        const float e = env.load(std::memory_order_relaxed) * factor;
        env.store(e < 1.0e-4f ? 0.0f : e, std::memory_order_relaxed);
        const float g = duckGrDb.load(std::memory_order_relaxed) * factor;
        duckGrDb.store(std::abs(g) < 0.05f ? 0.0f : g, std::memory_order_relaxed);
        active.store(false, std::memory_order_relaxed);
        for (auto& b : bands)
        {
            const float v = b.load(std::memory_order_relaxed) * factor;
            b.store(v < 1.0e-4f ? 0.0f : v, std::memory_order_relaxed);
        }
    }
};

struct MixGroupBus
{
    std::array<RoleChannelData, kNumRoles> channels {};
    std::atomic<uint32_t> masterTick { 0 };
    std::array<std::atomic<float>, kNumBands> conflictMap {};

    std::atomic<float> conflictClear { 0.65f };
    std::atomic<float> sensitivityDb { 0.0f };
    std::atomic<float> palmMuteTight { 0.55f };
    std::atomic<float> drumsFocus    { 0.72f };
    std::atomic<float> bassFocus     { 0.55f };
    std::atomic<float> riff1Focus    { 0.60f };
    std::atomic<float> riff2Focus    { 0.60f };
    std::atomic<float> soloFocus     { 0.78f };
    std::atomic<float> vocalsFocus   { 0.72f };
    std::atomic<float> synthFocus    { 0.45f };

    std::atomic<float> attackMs      { 2.5f };
    std::atomic<float> releaseMs     { 45.0f };
    std::atomic<float> qScale        { 1.15f };

    std::atomic<bool>  msDucking     { true };
    std::atomic<bool>  autoCleanup   { true };
    std::atomic<bool>  autoRmsNorm   { true };
    std::atomic<bool>  autoLevel     { false };
    std::atomic<bool>  globalBypass  { false };

    RoleChannelData& roleData(TrackRole role) noexcept
    {
        return channels[static_cast<size_t>(role)];
    }

    const std::array<std::atomic<float>, kNumBands>& bandsFor(TrackRole role) const noexcept
    {
        return channels[static_cast<size_t>(role)].bands;
    }

    float focusForRole(TrackRole role) const noexcept
    {
        switch (role)
        {
            case TrackRole::FullDrums:
            case TrackRole::Kick:
            case TrackRole::Snare:
            case TrackRole::Toms:
            case TrackRole::Overheads:   return drumsFocus.load(std::memory_order_relaxed);
            case TrackRole::Bass:        return bassFocus.load(std::memory_order_relaxed);
            case TrackRole::RiffGuitar1: return riff1Focus.load(std::memory_order_relaxed);
            case TrackRole::RiffGuitar2: return riff2Focus.load(std::memory_order_relaxed);
            case TrackRole::SoloGuitar:  return soloFocus.load(std::memory_order_relaxed);
            case TrackRole::Vocals:      return vocalsFocus.load(std::memory_order_relaxed);
            case TrackRole::SynthFX:     return synthFocus.load(std::memory_order_relaxed);
            case TrackRole::MasterHub:
            default:                     return 0.5f;
        }
    }
};

struct SharedMixBus
{
    std::array<MixGroupBus, kNumGroups> groups {};
    std::atomic<int> uiLanguage { 0 }; // 0 = EN, 1 = RU
    std::atomic<int> uiZoomIdx  { 1 }; // 0 = 85%, 1 = 100%, 2 = 120%

    MixGroupBus& group(int idx) noexcept
    {
        const size_t safeIdx = static_cast<size_t>(std::clamp(idx, 0, static_cast<int>(kNumGroups) - 1));
        return groups[safeIdx];
    }
};
