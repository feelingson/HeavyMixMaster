#pragma once
#include <atomic>
#include <array>
#include <cstdint>
#include "Bands.h"
#include <algorithm>
#include <cmath>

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
    Cymbals,
    Room,
    Count
};

inline constexpr size_t kNumRoles = static_cast<size_t>(TrackRole::Count);
inline constexpr size_t kNumGroups = 4; // Mix Groups: A, B, C, D

inline bool isDuckedRole(TrackRole role) noexcept
{
    return role == TrackRole::Bass || role == TrackRole::RiffGuitar1 || role == TrackRole::RiffGuitar2 ||
           role == TrackRole::SoloGuitar || role == TrackRole::SynthFX;
}

inline bool isGuitarRole(TrackRole role) noexcept
{
    return role == TrackRole::RiffGuitar1 || role == TrackRole::RiffGuitar2 || role == TrackRole::SoloGuitar;
}

inline bool isRiffRole(TrackRole role) noexcept
{
    return role == TrackRole::RiffGuitar1 || role == TrackRole::RiffGuitar2;
}

inline bool isDrumPunchRole(TrackRole role) noexcept
{
    return role == TrackRole::FullDrums || role == TrackRole::Kick || role == TrackRole::Snare ||
           role == TrackRole::Toms;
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
    case TrackRole::FullDrums:
        return {28.0f, 16500.0f};
    case TrackRole::Kick:
        return {30.0f, 12000.0f};
    case TrackRole::Snare:
        return {90.0f, 14000.0f};
    case TrackRole::Toms:
        return {65.0f, 10000.0f};
    case TrackRole::Room:
        return {35.f, 17500.f};
    case TrackRole::Cymbals:
        return {550.f, 18000.f};
    case TrackRole::Overheads:
        return {280.0f, 16500.0f};
    case TrackRole::Bass:
        return {35.0f, 6000.0f};
    case TrackRole::RiffGuitar1:
        return {85.0f, 9500.0f};
    case TrackRole::RiffGuitar2:
        return {85.0f, 9500.0f};
    case TrackRole::SoloGuitar:
        return {120.0f, 10500.0f};
    case TrackRole::Vocals:
        return {100.0f, 15000.0f};
    case TrackRole::SynthFX:
        return {120.0f, 14000.0f};
    case TrackRole::MasterHub:
    default:
        return {20.0f, 20000.0f};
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
    {0.65f, 0.0f, 0.55f, 0.72f, 0.55f, 0.60f, 0.60f, 0.78f, 0.72f, 0.45f, 0.40f, 115.0f, 2.5f, 45.0f,
     1.15f}, // Modern Metal
    {0.80f, 2.0f, 0.80f, 0.78f, 0.65f, 0.62f, 0.62f, 0.80f, 0.65f, 0.40f, 0.50f, 125.0f, 1.2f, 30.0f, 1.45f}, // Djent
    {0.40f, -1.5f, 0.15f, 0.55f, 0.50f, 0.62f, 0.58f, 0.75f, 0.70f, 0.45f, 0.25f, 90.0f, 6.0f, 80.0f,
     0.75f}, // Classic Rock
    {0.75f, 1.5f, 0.50f, 0.82f, 0.70f, 0.55f, 0.55f, 0.70f, 0.68f, 0.68f, 0.60f, 120.0f, 1.8f, 38.0f,
     1.30f} // Industrial
}};

// Референсные коридоры Tonal Balance (отклонение в дБ от среднего по 16 полосам: 45 Гц .. 8 кГц)
struct TonalTarget
{
    std::array<float, kNumBands> minDb;
    std::array<float, kNumBands> maxDb;
};

static constexpr std::array<TonalTarget, 4> kGenreTonalTargets = {
    {// 0: Modern Metal
     {{-5.5f, -1.5f, 0.0f, -0.5f, -2.5f, -4.0f, -4.0f, -3.5f, -3.0f, -2.5f, -2.0f, -1.5f, -1.0f, -1.5f, -3.5f, -6.0f},
      {1.0f, 4.5f, 5.5f, 4.5f, 2.5f, 1.0f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 3.5f, 2.0f, 0.5f}},
     // 1: Djent (более сухой низ-середина, яркая атака 1.4–4 кГц)
     {{-4.5f, -1.0f, 0.5f, 0.0f, -3.5f, -5.0f, -5.0f, -4.0f, -3.0f, -2.0f, -1.0f, -0.5f, 0.0f, -0.5f, -3.0f, -5.5f},
      {1.5f, 4.5f, 5.5f, 4.5f, 1.5f, 0.0f, 0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 4.5f, 5.0f, 4.5f, 2.5f, 1.0f}},
     // 2: Classic Rock (теплая середина, мягкий верх и аккуратный саб)
     {{-8.0f, -3.5f, -1.0f, 0.0f, -0.5f, -1.0f, -1.5f, -1.5f, -1.5f, -1.5f, -1.5f, -2.0f, -2.5f, -3.5f, -5.5f, -8.0f},
      {-1.0f, 2.5f, 4.5f, 5.0f, 4.5f, 4.0f, 3.5f, 3.5f, 3.5f, 3.5f, 3.5f, 3.0f, 2.5f, 1.5f, 0.0f, -1.5f}},
     // 3: Industrial (плотный саб-низ + провал 350–700 + яркий верх)
     {{-1.0f, 1.0f, 1.0f, -0.5f, -3.0f, -4.5f, -5.0f, -4.5f, -4.0f, -3.0f, -2.0f, -1.0f, -0.5f, 0.0f, -1.0f, -3.0f},
      {5.5f, 6.5f, 6.0f, 4.5f, 2.0f, 0.5f, 0.0f, 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 4.5f, 5.0f, 4.0f, 2.5f}}}};

inline constexpr std::array<const char*, kNumRoles> roleNames{"HUB",   "DRUMS", "KICK",   "SNARE",  "TOMS",
                                                              "OH",    "BASS",  "RIFF 1", "RIFF 2", "SOLO",
                                                              "VOCAL", "SYNTH", "CYMB",   "ROOM"};

static_assert(std::atomic<float>::is_always_lock_free && std::atomic<int>::is_always_lock_free &&
              std::atomic<uint32_t>::is_always_lock_free);

struct RoleChannelData
{
    std::atomic<float> env{0}, duckGrDb{0}, freq{0};
    std::atomic<int> issues{0};
    std::atomic<int> count{0}, source{0}, command{0}; // 0 normal, 1 bypass, 2 delta
    std::atomic<bool> active{false};
    std::array<std::atomic<float>, kNumBands> bands{};
    RoleChannelData()
    {
        for (auto& x : bands)
            x.store(0);
    }
};

struct SlotFrame
{
    uint32_t id = 0, stamp = 0;
    float env = 0, gr = 0, hz = 0, hit = 0;
    int source = 0, flags = 0;
    std::array<float, kNumBands> power{};
};
struct SatelliteSlot
{
    std::atomic<uint32_t> revision{0};
    std::atomic<float> attack{0};
    std::atomic<int> flags{0};
    // One writer owns a slot until release. A generation distinguishes reuse.
    std::atomic<uint32_t> token{0}, stamp{0};
    std::atomic<float> level{0}, gr{0}, freq{0};
    std::atomic<int> source{0};
    std::array<std::atomic<float>, kNumBands> power{};
    SatelliteSlot()
    {
        for (auto& x : power)
            x.store(0);
    }
    void publish(const std::array<float, kNumBands>& spectrum, float env, float reduction, float hz, int from,
                 uint32_t now, uint32_t id, float hit = 0, int status = 0)
    {
        revision.fetch_add(1);
        std::atomic_thread_fence(std::memory_order_release);
        attack = hit;
        flags = status;
        for (size_t b = 0; b < spectrum.size(); ++b)
            power[b].store(spectrum[b], std::memory_order_relaxed);
        level.store(env, std::memory_order_relaxed);
        gr.store(reduction, std::memory_order_relaxed);
        freq.store(hz, std::memory_order_relaxed);
        source.store(from, std::memory_order_relaxed);
        stamp.store(now, std::memory_order_relaxed);
        token.store(id, std::memory_order_release);
        revision.fetch_add(1, std::memory_order_release);
    }
    bool read(SlotFrame& out) const
    {
        const auto start = revision.load(std::memory_order_acquire);
        if (start & 1)
            return false;
        SlotFrame f;
        f.id = token.load();
        if (!f.id || f.id == UINT32_MAX)
        {
            out = {};
            return true;
        }
        f.env = level.load();
        f.gr = gr.load();
        f.source = source.load();
        f.hz = freq.load();
        f.stamp = stamp.load();
        f.hit = attack.load();
        f.flags = flags.load();
        for (size_t b = 0; b < kNumBands; ++b)
            f.power[b] = power[b].load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (revision.load() != start || token.load() != f.id)
            return false;
        out = f;
        return true;
    }
};

struct MixGroupBus
{
    std::array<RoleChannelData, kNumRoles> channels{};
    std::array<SatelliteSlot, 64> slots{};
    std::array<SlotFrame, 64> cache{};
    std::atomic<const void*> soloUnit{nullptr},deltaUnit{nullptr};
    void clearListen() noexcept {soloUnit=nullptr;deltaUnit=nullptr;}
    void forget(const void* unit) noexcept {
        auto* expected=unit;
        soloUnit.compare_exchange_strong(expected,nullptr);
        expected=unit;
        deltaUnit.compare_exchange_strong(expected,nullptr);
    }
    std::atomic<const void*> owner{nullptr};
    std::atomic<int> duplicates{0}, overflow{0};
    std::atomic<float> kickHit{0};
    std::atomic<int> localFlags{0};
    bool claim(const void* ptr)
    {
        const void* vacant = nullptr;
        return owner.compare_exchange_strong(vacant, ptr) || vacant == ptr;
    }
    void release(const void* ptr)
    {
        if (owner.load() != ptr)
            return;
        clearListen();
        resetControls();
        cache.fill({});
        owner.store(nullptr);
    }
    std::atomic<uint32_t> masterTick{0}, generation{0};
    SatelliteSlot* acquire(TrackRole role, uint32_t& id)
    {
        id = ((generation.fetch_add(1) + 1) << 8) | uint32_t(role);
        for (auto& slot : slots)
        {
            uint32_t empty = 0;
            if (slot.token.compare_exchange_strong(empty, UINT32_MAX))
                return &slot;
        }
        return nullptr;
    }
    void aggregate(uint32_t now, uint32_t expiry)
    {
        struct Sum
        {
            std::array<float, kNumBands> power{};
            float level = 0, gr = 0, freq = 0;
            int count = 0, from = 0, status = 0;
        };
        std::array<Sum, kNumRoles> sums{};
        float hit = 0;
        int flags = 0;
        for (size_t index = 0; index < slots.size(); ++index)
        {
            auto& f = cache[index];
            const auto& slot = slots[index];
            if (slot.token.load(std::memory_order_acquire) == 0)
                continue;
            if (!slot.read(f) && slot.token.load() != f.id)
                continue;
            const auto role = f.id & 255u;
            const uint32_t age = now - f.stamp;
            if (!role || role >= kNumRoles || (age > expiry && age < 0x80000000u))
                continue;
            auto& sum = sums[role];
            for (size_t b = 0; b < kNumBands; ++b)
                sum.power[b] += f.power[b];
            sum.level += f.env * f.env;
            if (f.gr < sum.gr)
            {
                sum.gr = f.gr;
                sum.freq = f.hz;
                sum.from = f.source;
            }
            sum.status |= f.flags;
            ++sum.count;
            hit = std::max(hit, f.hit);
            flags |= f.flags;
        }
        kickHit = hit;
        localFlags = flags;
        for (size_t i = 1; i < kNumRoles; ++i)
        {
            auto& out = channels[i];
            const auto& sum = sums[i];
            out.env = std::sqrt(sum.level);
            out.duckGrDb = sum.gr;
            out.freq = sum.freq;
            out.source = sum.from;
            out.issues = sum.status;
            out.count = sum.count;
            out.active = sum.count > 0;
            for (size_t b = 0; b < kNumBands; ++b)
            {
                const float p = sum.power[b];
                const float norm = p < 1.58489e-5f ? 0.f : std::clamp((10 * std::log10(p) + 48) / 34, 0.f, 1.25f);
                out.bands[b].store(norm, std::memory_order_relaxed);
            }
        }
    }

    std::array<std::atomic<float>, kNumBands> conflictMap{};

    std::atomic<float> conflictClear{0.65f};
    std::atomic<float> sensitivityDb{0.0f};
    std::atomic<float> palmMuteTight{0.55f};
    std::atomic<float> drumsFocus{0.72f};
    std::atomic<float> bassFocus{0.55f};
    std::atomic<float> riff1Focus{0.60f};
    std::atomic<float> riff2Focus{0.60f};
    std::atomic<float> soloFocus{0.78f};
    std::atomic<float> vocalsFocus{0.72f};
    std::atomic<float> synthFocus{0.45f};

    std::atomic<float> attackMs{2.5f};
    std::atomic<float> releaseMs{45.0f};
    std::atomic<float> qScale{1.15f};

    std::atomic<bool> msDucking{true};
    std::atomic<bool> autoCleanup{true};
    std::atomic<bool> autoRmsNorm{true};
    std::atomic<bool> autoLevel{false};
    std::atomic<bool> globalBypass{false};

    MixGroupBus()
    {
        for (auto& v : conflictMap)
            v.store(0);
    }

    void resetControls() noexcept
    {
        kickHit = 0;
        localFlags = 0;
        for (auto& channel : channels)
        {
            channel.command.store(0);
            channel.active = false;
            channel.issues = 0;
            channel.count = 0;
            channel.env = channel.freq = channel.duckGrDb = 0;
            channel.source = 0;
            for (auto& band : channel.bands)
                band.store(0);
        }
        const auto& p = kGenrePresets.front();
        conflictClear = p.conflictClear;
        sensitivityDb = p.sensitivityDb;
        palmMuteTight = p.palmMuteTight;
        drumsFocus = p.drumsFocus;
        bassFocus = p.bassFocus;
        riff1Focus = p.riff1Focus;
        riff2Focus = p.riff2Focus;
        soloFocus = p.soloFocus;
        vocalsFocus = p.vocalsFocus;
        synthFocus = p.synthFocus;
        attackMs = p.attackMs;
        releaseMs = p.releaseMs;
        qScale = p.qScale;
        msDucking = true;
        autoCleanup = true;
        autoRmsNorm = true;
        autoLevel = false;
        globalBypass = false;
        for (auto& b : conflictMap)
            b.store(0);
    }

    RoleChannelData& roleData(TrackRole role) noexcept { return channels[static_cast<size_t>(role)]; }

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
        case TrackRole::Cymbals:
        case TrackRole::Room:
        case TrackRole::Overheads:
            return drumsFocus.load(std::memory_order_relaxed);
        case TrackRole::Bass:
            return bassFocus.load(std::memory_order_relaxed);
        case TrackRole::RiffGuitar1:
            return riff1Focus.load(std::memory_order_relaxed);
        case TrackRole::RiffGuitar2:
            return riff2Focus.load(std::memory_order_relaxed);
        case TrackRole::SoloGuitar:
            return soloFocus.load(std::memory_order_relaxed);
        case TrackRole::Vocals:
            return vocalsFocus.load(std::memory_order_relaxed);
        case TrackRole::SynthFX:
            return synthFocus.load(std::memory_order_relaxed);
        case TrackRole::MasterHub:
        default:
            return 0.5f;
        }
    }
};

struct SharedMixBus
{
    std::array<MixGroupBus, kNumGroups> groups{};
    std::atomic<int> uiLanguage{1}; // 0 = EN, 1 = RU
    std::atomic<int> uiZoomIdx{1};  // 0 = 85%, 1 = 100%, 2 = 120%

    MixGroupBus& group(int idx) noexcept
    {
        const size_t safeIdx = static_cast<size_t>(std::clamp(idx, 0, static_cast<int>(kNumGroups) - 1));
        return groups[safeIdx];
    }
};
