#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <locale>

HeavyMixMasterProcessor::HeavyMixMasterProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    for (size_t i = 0; i < toolParams.size(); ++i)
        toolParams[i] = apvts.getRawParameterValue(production::ids[i]);
    for (size_t j = 0; j < engine::count; ++j)
        engineParams[j] = apvts.getRawParameterValue(engine::ids[j]);
    for (auto& v : reference)
        v.store(0);
    for (auto& v : localSpectrum)
        v.store(0);
    for (auto& v : masterTonalRelDb)
        v.store(-20);
    const juce::ScopedLock lock(editors->guard);
    for (auto& x : correction)
        x = 0;
    editors->processors.push_back(this);
}

HeavyMixMasterProcessor::~HeavyMixMasterProcessor()
{
    const juce::ScopedLock lock(editors->guard);
    auto& list = editors->processors;
    list.erase(std::remove(list.begin(), list.end(), this), list.end());

    detachBus();
}

juce::AudioProcessorValueTreeState::ParameterLayout HeavyMixMasterProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "role", "Track Role",
        juce::StringArray{"Master Hub", "Full Drums", "Kick", "Snare", "Toms", "Overheads", "Bass", "Riff Guitar 1",
                          "Riff Guitar 2", "Solo Guitar", "Vocals", "Synth / FX", "Cymbals", "Room"},
        0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "mixGroup", "Mix Group", juce::StringArray{"Group A", "Group B", "Group C", "Group D"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "preset", "Genre Preset", juce::StringArray{"Modern Metal", "Djent", "Classic Rock", "Industrial"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>("oversampling", "Master Oversampling",
                                                                  juce::StringArray{"1x", "2x", "4x"}, 1));

    // Баланс, калибровка и Palm-Mute (Master Hub)
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("conflictClear", "Conflict Clear", 0.0f, 1.0f, 0.65f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("sensitivityDb", "Input Sensitivity (dB)", -12.0f, 12.0f, 0.0f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("palmMuteTight", "Palm-Mute Tight", 0.0f, 1.0f, 0.55f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>("drumsFocus", "Drums Focus", 0.0f, 1.0f, 0.72f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("bassFocus", "Bass Focus", 0.0f, 1.0f, 0.55f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("riff1Focus", "Riff Guitar 1 Focus", 0.0f, 1.0f, 0.60f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("riff2Focus", "Riff Guitar 2 Focus", 0.0f, 1.0f, 0.60f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("soloFocus", "Solo Guitar Focus", 0.0f, 1.0f, 0.78f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("vocalsFocus", "Vocals Focus", 0.0f, 1.0f, 0.72f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("synthFocus", "Synth / FX Focus", 0.0f, 1.0f, 0.45f));

    // Мастер-шина
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("monoBassHz", "Mono Bass (Hz)", 20.0f, 180.0f, 115.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("masterPunch", "Master Punch", 0.0f, 1.0f, 0.40f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("limiterDrive", "Limiter Drive (dB)", 0.0f, 12.0f, 0.0f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("masterCeiling", "True Peak Ceiling (dB)", -3.0f, -0.1f, -0.3f));

    // Глобальные переключатели
    params.push_back(std::make_unique<juce::AudioParameterBool>("msDucking", "Mid/Side Guitars", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>("autoCleanup", "Auto HPF/LPF", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>("autoRmsNorm", "Auto-RMS Calibration", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>("autoLevel", "Auto-Level Trim (+/-3dB)", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>("limiterOn", "True-Peak Limiter", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>("matchBypass", "Loudness-Matched A/B", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>("globalBypass", "A/B Bypass", false));

    // Локальные контролы спутника
    params.push_back(std::make_unique<juce::AudioParameterBool>("localBypass", "Local Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>("deltaSolo", "Delta Solo Conflict", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("duckTrim", "Local Duck Trim", 0.0f, 1.5f, 1.0f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("localPmTrim", "Local Palm-Mute Trim", 0.0f, 1.5f, 1.0f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("drumPunch", "Drum Attack Punch", -1.0f, 1.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("drumTail", "Drum Tail Control", -1.0f, 1.0f, 0.0f));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>("outputTrimDb", "Local Output Trim (dB)", -6.0f, 6.0f, 0.0f));

    using Id = juce::ParameterID;
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        Id{"quality", 2}, "Processing Mode", juce::StringArray{"Manual", "Low Latency", "Mixing", "Mastering"}, 2));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>(Id{"width", 2}, "Stereo Width (%)", 0.f, 160.f, 100.f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(Id{"fizz", 2}, "Fizz Tamer", 0.f, 1.f, 0.f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(Id{"subLock", 2}, "Sub Lock", 0.f, 1.f, 0.f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(Id{"grit", 2}, "Mid Grit", 0.f, 1.f, 0.f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(Id{"adaptive", 2}, "Adaptive Palm Mute", false));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>(Id{"separation", 2}, "Kick Separation", 0.f, 1.f, 0.f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(Id{"legacyGrit", 3}, "Legacy Grit", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(Id{"masterOnly", 3}, "Master Only A/B", false));
    for (size_t i = 0; i < production::toolCount; ++i)
        params.push_back(std::make_unique<juce::AudioParameterFloat>(Id{production::ids[i], 4}, production::names[i],
                                                                     0.f, 1.f, 0.f));
    for (size_t j = 0; j < engine::count; ++j)
        params.push_back(
            std::make_unique<juce::AudioParameterFloat>(Id{engine::ids[j], 5}, engine::names[j], 0.f, 1.f, 0.f));
    for (auto s : studio::specs)
        params.push_back(
            std::make_unique<juce::AudioParameterFloat>(Id{s.id, s.version}, s.label, s.lo, s.hi, s.init));
    return {params.begin(), params.end()};
}

bool HeavyMixMasterProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto outSet = layouts.getMainOutputChannelSet();
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == outSet;
}

void HeavyMixMasterProcessor::resetAllFilters()
{
    bypassDelay.reset();
    dryMix = -1;
    fastHit = 0;
    chain.prepare(currentSampleRate);
    kick.prepare(currentSampleRate);
    tone.prepare(currentSampleRate);
    engineUnit.prepare(currentSampleRate);
    width.reset();
    bass.reset();
    fizz.reset();
    ahead.reset();
    sources.fill(0);
    trigger = 0;
    fizzCut = 0;
    palmCenter = 155;
    if (calibration.state == Calibration::recording)
        calibration.state = Calibration::noSignal;
    satelliteBypassed = lastAutoCleanup = lastUseMidSide = false;
    envFollower = smoothGrDb = 0;
    smoothFreq1Hz = 210;
    smoothFreq2Hz = 1400;
    smoothFreq3Hz = 3200;
    smoothOutGain = matchedBypassGain = smoothBypassGain = 1;
    preMasterRms = postMasterRms = 0.1f;
    analyzer.reset();
    monitor.prepare(currentSampleRate);
    overloadHold = 0;
    lufsMeter.reset();
    for (auto& v : localSpectrum)
        v.store(0);
    for (auto& v : masterTonalRelDb)
        v.store(-20);
    cleanupFilter.reset();
    palmMuteTightener.reset();
    transientShaper.reset();
    phaseMeter.reset();
    monoMaker.reset();
    masterClipper.reset();
    truePeakLimiter.reset();
    if (os2x)
        os2x->reset();
    if (os4x)
        os4x->reset();
    smoothGr1Db = 0.0f;
    smoothGr2Db = 0.0f;
    smoothGr3Db = 0.0f;
    for (size_t ch = 0; ch < 2; ++ch)
    {
        band1Filters[ch].reset();
        band2Filters[ch].reset();
        band3Filters[ch].reset();
    }
}

void HeavyMixMasterProcessor::updateOversamplingState(TrackRole role, int osMode, int quality)
{
    const int clampedMode = std::clamp(osMode, 0, 2);
    const double factor = (clampedMode == 2) ? 4.0 : ((clampedMode == 1) ? 2.0 : 1.0);

    masterClipper.setSampleRate(currentSampleRate * factor);
    truePeakLimiter.setSampleRate(currentSampleRate * factor);

    int lat = 0;
    if (role == TrackRole::MasterHub)
    {
        if (clampedMode == 1 && os2x)
        {
            os2x->reset();
            lat = static_cast<int>(std::round(os2x->getLatencyInSamples()));
        }
        else if (clampedMode == 2 && os4x)
        {
            os4x->reset();
            lat = static_cast<int>(std::round(os4x->getLatencyInSamples()));
        }
    }

    lastQuality = quality;
    ahead.reset();
    if (role == TrackRole::MasterHub && quality >= 2)
        lat += ahead.delay();
    bypassDelay.reset();
    masterClipper.reset();
    truePeakLimiter.reset();
    if (lat != getLatencySamples())
        setLatencySamples(lat);
    lastOsMode = clampedMode;
}

void HeavyMixMasterProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    detachBus();
    transport = {};
    currentSampleRate = sampleRate;
    width.prepare(sampleRate);
    bass.prepare(sampleRate);
    fizz.prepare(sampleRate);
    ahead.prepare(sampleRate);
    analyzer.prepare(sampleRate);
    cleanupFilter.prepare(sampleRate);
    palmMuteTightener.prepare(sampleRate);
    transientShaper.prepare(sampleRate);
    phaseMeter.prepare(sampleRate);
    monoMaker.prepare(sampleRate);
    masterClipper.prepare(sampleRate);
    truePeakLimiter.prepare(sampleRate);
    lufsMeter.prepare(sampleRate);

    for (size_t ch = 0; ch < 2; ++ch)
    {
        band1Filters[ch].prepare(sampleRate);
        band2Filters[ch].prepare(sampleRate);
        band3Filters[ch].prepare(sampleRate);
    }

    osChannels = static_cast<size_t>(std::clamp(getTotalNumOutputChannels(), 1, 2));
    const size_t maxBlock = static_cast<size_t>(std::max(1, samplesPerBlock));

    os2x = std::make_unique<juce::dsp::Oversampling<float>>(
        osChannels, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    os4x = std::make_unique<juce::dsp::Oversampling<float>>(
        osChannels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);

    os2x->initProcessing(maxBlock);
    os4x->initProcessing(maxBlock);
    dry.setSize(2, static_cast<int>(maxBlock));
    bypassDelay.prepare(ahead.delay() + static_cast<int>(std::ceil(
                                            std::max(os2x->getLatencyInSamples(), os4x->getLatencyInSamples()))));
    resetAllFilters();
    lastGroupIdx = static_cast<int>(apvts.getRawParameterValue("mixGroup")->load());

    const int roleInt = std::clamp(static_cast<int>(std::round(apvts.getRawParameterValue("role")->load())), 0,
                                   static_cast<int>(TrackRole::Count) - 1);
    const int quality = int(apvts.getRawParameterValue("quality")->load());
    const int osMode = quality == 1 ? 0 : quality == 3 ? 2 : int(apvts.getRawParameterValue("oversampling")->load());
    lastRole = static_cast<TrackRole>(roleInt);
    updateOversamplingState(lastRole, osMode, quality);
}

void HeavyMixMasterProcessor::releaseResources()
{
    detachBus();
}

void HeavyMixMasterProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const auto beforeTicks = juce::Time::getHighResolutionTicks();
    processChunks(buffer, false);
    if (buffer.getNumSamples() > 0)
    {
        float load =
            float(100 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - beforeTicks) *
                  currentSampleRate / buffer.getNumSamples());
        cpu.store(cpu.load() * .95f + load * .05f);
    }
}

void HeavyMixMasterProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    processChunks(buffer, true);
}

void HeavyMixMasterProcessor::detachBus()
{
    for (int g = 0; g < 4; ++g)
        mixBus->group(g).forget(this);
    gate = 1;
    previewTrim = 0;
    if (!published)
        return;
    auto& group = mixBus->group(lastGroupIdx);
    if (lastRole == TrackRole::MasterHub)
        group.release(this);
    if (duplicate.exchange(false))
        --group.duplicates;
    if (slotFull.exchange(false))
        --group.overflow;
    if (slot)
        slot->token.store(0, std::memory_order_release);
    slot = nullptr;
    slotFull = false;
    published = false;
}

void HeavyMixMasterProcessor::processChunks(juce::AudioBuffer<float>& buffer, bool hostBypass)
{
    juce::ScopedNoDenormals noDenormals;
    hostTempo = 0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
                hostTempo = *bpm;
            if (auto sample = pos->getTimeInSamples())
            {
                bool cycle = false;
                if (pos->getIsLooping() && transport.valid && *sample < transport.next && hostTempo > 0)
                    if (auto loop = pos->getLoopPoints())
                        if (auto ppq = pos->getPpqPosition())
                        {
                            const double duration =
                                (loop->ppqEnd - loop->ppqStart) * 60 * currentSampleRate / hostTempo;
                            cycle = std::abs(*ppq - loop->ppqStart) < .001 &&
                                    std::abs(double(transport.next - *sample) - duration) < 2;
                        }
                if (transport.jump(pos->getIsPlaying(), *sample, buffer.getNumSamples()) && !cycle)
                {
                    resetAllFilters();
                    if (published && lastRole == TrackRole::MasterHub)
                    {
                        auto& bus = mixBus->group(lastGroupIdx);
                        if (bus.owner.load() == this)
                        {
                            bus.cache.fill({});
                            bus.masterTick.fetch_add(uint32_t(currentSampleRate));
                        }
                    }
                }
            }
        }
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* data = buffer.getWritePointer(ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            data[i] = safety::input(data[i]);
    }
    const int capacity = dry.getNumSamples();
    if (capacity <= 0 || !buffer.getNumChannels())
        return;
    if (buffer.getNumSamples() <= capacity)
        return processChunk(buffer, hostBypass);
    for (int offset = 0; offset < buffer.getNumSamples();)
    {
        const int n = std::min(capacity, buffer.getNumSamples() - offset);
        juce::AudioBuffer<float> part(buffer.getArrayOfWritePointers(), std::min(2, buffer.getNumChannels()), offset,
                                      n);
        processChunk(part, hostBypass);
        offset += n;
    }
}

void HeavyMixMasterProcessor::processChunk(juce::AudioBuffer<float>& buffer, bool hostBypass)
{
    const int numChannels = std::min(2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels == 0 || numSamples == 0)
        return;

    const int roleInt = std::clamp(static_cast<int>(std::round(apvts.getRawParameterValue("role")->load())), 0,
                                   static_cast<int>(TrackRole::Count) - 1);
    const auto role = static_cast<TrackRole>(roleInt);

    const int groupIdx = std::clamp(static_cast<int>(std::round(apvts.getRawParameterValue("mixGroup")->load())), 0,
                                    static_cast<int>(kNumGroups) - 1);

    const int quality = int(apvts.getRawParameterValue("quality")->load());
    const int osMode = quality == 1 ? 0 : quality == 3 ? 2 : int(apvts.getRawParameterValue("oversampling")->load());

    if (role != lastRole || groupIdx != lastGroupIdx)
    {
        detachBus();
        resetAllFilters();
        lastRole = role;
        lastGroupIdx = groupIdx;
        updateOversamplingState(role, osMode, quality);
    }
    else if (role == TrackRole::MasterHub && (osMode != lastOsMode || quality != lastQuality))
    {
        updateOversamplingState(role, osMode, quality);
    }

    if (role != TrackRole::MasterHub && calibration.state == Calibration::requested)
        calibration.state = Calibration::noSignal;
    framesSeen.fetch_add(numSamples, std::memory_order_relaxed);
    published = true;
    auto& grp = mixBus->group(groupIdx);
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i] = production::applies(i, role) ? toolParams[i]->load() : 0;
    const float dtMs =
        1000.0f * static_cast<float>(numSamples) / static_cast<float>(std::max(8000.0, currentSampleRate));

    // =========================================================================
    // 1. MASTER HUB
    // =========================================================================
    if (role == TrackRole::MasterHub)
    {
        if (!grp.claim(this))
        {
            if (!duplicate.exchange(true))
                ++grp.duplicates;
            if (calibration.state == Calibration::requested || calibration.state == Calibration::recording)
                calibration.state = Calibration::noSignal;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                bypassDelay.capture(ch, buffer.getReadPointer(ch), dry.getWritePointer(ch), numSamples,
                                    getLatencySamples());
                buffer.copyFrom(ch, 0, dry, ch, 0, numSamples);
            }
            return;
        }
        if (duplicate.exchange(false))
            --grp.duplicates;
        const uint32_t tick = grp.masterTick.fetch_add(uint32_t(numSamples));
        grp.aggregate(tick, uint32_t(currentSampleRate * .15));

        grp.conflictClear.store(apvts.getRawParameterValue("conflictClear")->load(), std::memory_order_relaxed);
        grp.sensitivityDb.store(apvts.getRawParameterValue("sensitivityDb")->load(), std::memory_order_relaxed);
        grp.palmMuteTight.store(apvts.getRawParameterValue("palmMuteTight")->load(), std::memory_order_relaxed);
        grp.drumsFocus.store(apvts.getRawParameterValue("drumsFocus")->load(), std::memory_order_relaxed);
        grp.bassFocus.store(apvts.getRawParameterValue("bassFocus")->load(), std::memory_order_relaxed);
        grp.riff1Focus.store(apvts.getRawParameterValue("riff1Focus")->load(), std::memory_order_relaxed);
        grp.riff2Focus.store(apvts.getRawParameterValue("riff2Focus")->load(), std::memory_order_relaxed);
        grp.soloFocus.store(apvts.getRawParameterValue("soloFocus")->load(), std::memory_order_relaxed);
        grp.vocalsFocus.store(apvts.getRawParameterValue("vocalsFocus")->load(), std::memory_order_relaxed);
        grp.synthFocus.store(apvts.getRawParameterValue("synthFocus")->load(), std::memory_order_relaxed);

        const bool msOn = apvts.getRawParameterValue("msDucking")->load() > 0.5f;
        const bool cleanOn = apvts.getRawParameterValue("autoCleanup")->load() > 0.5f;
        const bool autoRmsOn = apvts.getRawParameterValue("autoRmsNorm")->load() > 0.5f;
        const bool autoLvlOn = apvts.getRawParameterValue("autoLevel")->load() > 0.5f;
        const bool matchBypOn = !hostBypass && apvts.getRawParameterValue("matchBypass")->load() > 0.5f;
        const bool bypassOn = apvts.getRawParameterValue("globalBypass")->load() > 0.5f;

        grp.msDucking.store(msOn, std::memory_order_relaxed);
        grp.autoCleanup.store(cleanOn, std::memory_order_relaxed);
        grp.autoRmsNorm.store(autoRmsOn, std::memory_order_relaxed);
        grp.autoLevel.store(autoLvlOn, std::memory_order_relaxed);
        grp.globalBypass.store(!hostBypass && bypassOn && apvts.getRawParameterValue("masterOnly")->load() < .5f,
                               std::memory_order_relaxed);

        const int presetIdx = std::clamp(static_cast<int>(std::round(apvts.getRawParameterValue("preset")->load())),
                                         0, static_cast<int>(kGenrePresets.size()) - 1);
        const auto& preset = kGenrePresets[static_cast<size_t>(presetIdx)];

        grp.attackMs.store(preset.attackMs, std::memory_order_relaxed);
        grp.releaseMs.store(production::timed(preset.releaseMs, hostTempo, knobs[production::tempo], 8),
                            std::memory_order_relaxed);
        grp.qScale.store(preset.qScale, std::memory_order_relaxed);

        const auto& fullB = grp.bandsFor(TrackRole::FullDrums);
        const auto& kickB = grp.bandsFor(TrackRole::Kick);
        const auto& snareB = grp.bandsFor(TrackRole::Snare);
        const auto& tomsB = grp.bandsFor(TrackRole::Toms);
        const auto& ohB = grp.bandsFor(TrackRole::Overheads);
        const auto& bassB = grp.bandsFor(TrackRole::Bass);
        const auto& r1B = grp.bandsFor(TrackRole::RiffGuitar1);
        const auto& r2B = grp.bandsFor(TrackRole::RiffGuitar2);
        const auto& soloB = grp.bandsFor(TrackRole::SoloGuitar);
        const auto& vocB = grp.bandsFor(TrackRole::Vocals);
        const auto& synB = grp.bandsFor(TrackRole::SynthFX);

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            const float fd = fullB[b].load(std::memory_order_relaxed);
            const float k = std::max(kickB[b].load(std::memory_order_relaxed), fd);
            const float s = std::max(snareB[b].load(std::memory_order_relaxed), fd);
            const float tm = tomsB[b].load(std::memory_order_relaxed);
            const float oh = std::max({ohB[b].load(), grp.bandsFor(TrackRole::Cymbals)[b].load(),
                                       grp.bandsFor(TrackRole::Room)[b].load(), fd * .8f});
            const float bs = bassB[b].load(std::memory_order_relaxed);
            const float r1 = r1B[b].load(std::memory_order_relaxed);
            const float r2 = r2B[b].load(std::memory_order_relaxed);
            const float sl = soloB[b].load(std::memory_order_relaxed);
            const float v = vocB[b].load(std::memory_order_relaxed);
            const float sy = synB[b].load(std::memory_order_relaxed);

            const float riffs = std::max(r1, r2);
            const float clash = std::max({std::sqrt(k * bs), std::sqrt(s * riffs),
                                          std::sqrt(tm * std::max(riffs, bs)), std::sqrt(oh * riffs) * 0.85f,
                                          std::sqrt(bs * riffs), std::sqrt(r1 * r2) * 0.85f, std::sqrt(riffs * sl),
                                          std::sqrt(std::max({riffs, sl, sy}) * v), std::sqrt(riffs * sy) * 0.85f});
            grp.conflictMap[b].store(std::clamp(clash, 0.0f, 1.0f), std::memory_order_relaxed);
        }

        if (lufsResetRequested.exchange(false, std::memory_order_relaxed))
        {
            lufsMeter.resetIntegrated();
            monitor.prepare(currentSampleRate);
        }

        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        // Измеряем входной RMS до мастер-обработки для Loudness-Matched A/B
        float inSq = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const float l = chL[i];
            const float r = (chR != nullptr) ? chR[i] : l;
            inSq += 0.5f * (l * l + r * r);
        }
        const float inputLevel = std::sqrt(inSq / static_cast<float>(numSamples));

        const float ceiling = apvts.getRawParameterValue("masterCeiling")->load();

        // Keep both paths running so bypass retains the reported latency.
        for (int ch = 0; ch < numChannels; ++ch)
            bypassDelay.capture(ch, buffer.getReadPointer(ch), dry.getWritePointer(ch), numSamples,
                                getLatencySamples());

        {
            chain.guard.process(chL, chR, numSamples, value("resGuard"));
            if (value("toneOn") >= .5f)
                chain.process(chL, chR, numSamples, value("focusHz"),
                              std::clamp(value("focusGain") + (isNonRealtime() ? 0.f : previewEQ.load()), -4.f, 4.f),
                              hasReference ? value("refAmount") : 0.f, correction);
            // 1) Low-End Mono Maker (24 dB/oct Side HPF)
            const float monoHz = apvts.getRawParameterValue("monoBassHz")->load();
            masterClipper.setPerformance(
                knobs[production::preserve],
                knobs[production::impact] *
                    std::clamp(grp.kickHit.load() * 3 + grp.roleData(TrackRole::Snare).env.load() * 2, 0.f, 1.f),
                production::timed(85, hostTempo, knobs[production::tempo], 4));
            if (value("widthOn") >= .5f)
                width.process(chL, chR, numSamples, apvts.getRawParameterValue("width")->load() * .01f);
            monoMaker.setCutoff(monoHz);
            if (value("monoOn") >= .5f)
                monoMaker.processStereo(chL, chR, numSamples);
            chain.compress(chL, chR, numSamples, value("multi"));
            masterClipper.glue = value("glueOn") >= .5f;
            masterClipper.clip = value("clipOn") >= .5f;
            masterClipper.saturation = value("satMix");
            masterClipper.style = int(std::round(value("character")));

            // 2) Master Glue + Soft Clipper + True-Peak Limiter (с 1x / 2x / 4x Oversampling)
            const float punch = apvts.getRawParameterValue("masterPunch")->load();
            const bool limOn = apvts.getRawParameterValue("limiterOn")->load() > 0.5f;
            float limDrv = value("limiterDrive");
            float temp = drivePreview.load();
            if (!isNonRealtime() && temp >= 0 && std::abs(limDrv - driveBase.load()) < .001f)
                limDrv = temp;

            juce::dsp::Oversampling<float>* activeOs = nullptr;
            if (static_cast<size_t>(numChannels) == osChannels)
            {
                if (osMode == 1 && os2x)
                    activeOs = os2x.get();
                else if (osMode == 2 && os4x)
                    activeOs = os4x.get();
            }

            if (activeOs != nullptr)
            {
                juce::dsp::AudioBlock<float> fullBlock(buffer);
                auto ioBlock = fullBlock.getSubsetChannelBlock(0, osChannels);
                auto osBlock = activeOs->processSamplesUp(ioBlock);

                float* osL = osBlock.getChannelPointer(0);
                float* osR = (osBlock.getNumChannels() > 1) ? osBlock.getChannelPointer(1) : nullptr;
                const int osN = static_cast<int>(osBlock.getNumSamples());

                masterClipper.processStereo(osL, osR, osN, punch, ceiling);
                if (quality < 2)
                    truePeakLimiter.processStereo(osL, osR, osN, limDrv, ceiling, limOn);

                activeOs->processSamplesDown(ioBlock);

                if (limOn && quality < 2)
                    TruePeakLimiter::clampSafetyCeiling(chL, chR, numSamples, ceiling);
            }
            else
            {
                masterClipper.processStereo(chL, chR, numSamples, punch, ceiling);
                if (quality < 2)
                    truePeakLimiter.processStereo(chL, chR, numSamples, limDrv, ceiling, limOn);
            }

            if (quality >= 2)
                ahead.process(chL, chR, numSamples, limDrv, ceiling, limOn);
            masterGlueGrDb.store(masterClipper.getLastGlueGrDb(), std::memory_order_relaxed);
            masterLimiterGrDb.store(quality >= 2 ? ahead.reduction : truePeakLimiter.getLastLimiterGrDb(),
                                    std::memory_order_relaxed);

            const float blockInRms =
                std::sqrt(.5f * (std::pow(dry.getRMSLevel(0, 0, numSamples), 2.f) +
                                 std::pow(dry.getRMSLevel(numChannels - 1, 0, numSamples), 2.f)));
            // Обновляем коэффициент выравнивания громкости для Loudness-Matched A/B
            float outSq = 0.0f;
            for (int i = 0; i < numSamples; ++i)
            {
                const float l = chL[i];
                const float r = (chR != nullptr) ? chR[i] : l;
                outSq += 0.5f * (l * l + r * r);
            }
            const float blockOutRms = std::sqrt(outSq / static_cast<float>(numSamples));

            if (!hostBypass && !bypassOn && blockInRms > 0.005f && blockOutRms > 0.005f)
            {
                const float rmsCoeff = 1.0f - std::exp(-dtMs / 500.0f);
                preMasterRms += rmsCoeff * (blockInRms - preMasterRms);
                postMasterRms += rmsCoeff * (blockOutRms - postMasterRms);
                matchedBypassGain = std::clamp(postMasterRms / std::max(1.0e-4f, preMasterRms), 0.25f, 4.0f);
            }
        }
        const float target = (hostBypass || bypassOn) ? 1.f : 0.f;
        if (dryMix < 0 || hostBypass)
            dryMix = target;
        const float step = 1.f / float(currentSampleRate * .005);
        const float gainTarget = matchBypOn ? matchedBypassGain : 1.f;
        const float gainCoeff = metal::rate(currentSampleRate, 10);
        if (target > 0)
        {
            masterGlueGrDb = 0;
            masterLimiterGrDb = 0;
        }
        for (int i = 0; i < numSamples; ++i)
        {
            dryMix += std::clamp(target - dryMix, -step, step);
            smoothBypassGain += gainCoeff * (gainTarget - smoothBypassGain);
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& wet = buffer.getWritePointer(ch)[i];
                float d = dry.getSample(ch, i);
                if (matchBypOn)
                    d = std::clamp(d * smoothBypassGain, -.988553f, .988553f);
                wet = (1 - dryMix) * wet + dryMix * d;
            }
        }
        masterMatchedGainDb = matchBypOn ? 20 * std::log10(matchedBypassGain) : 0;
        // 3) Измерители Master Hub: LUFS, True Peak, Phase Correlation и Tonal Balance спектр
        lufsMeter.processStereo(chL, chR, numSamples);
        masterShortTermLufs.store(lufsMeter.getShortTermLufs(), std::memory_order_relaxed);
        masterIntegratedLufs.store(lufsMeter.getIntegratedLufs(), std::memory_order_relaxed);
        masterTruePeakDb.store(lufsMeter.getTruePeakDb(), std::memory_order_relaxed);

        if (monitor.process(chL, chR, numSamples))
            metrics.set(monitor.values(lufsMeter.getIntegratedLufs(), lufsMeter.getTruePeakDb()));
        phaseMeter.processStereo(chL, chR, numSamples);
        masterPhaseFull.store(phaseMeter.getFullCorrelation(), std::memory_order_relaxed);
        masterPhaseLow.store(phaseMeter.getLowCorrelation(), std::memory_order_relaxed);

        bool masterSpecUpd = false;
        for (int i = 0; i < numSamples; ++i)
        {
            if (analyzer.pushSample(chL[i], chR ? chR[i] : chL[i], false))
                masterSpecUpd = true;
        }
        if (masterSpecUpd)
        {
            const auto& dbBands = analyzer.getBandDb();
            float meanDb = 0.0f;
            for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
                meanDb += dbBands[b];
            meanDb /= static_cast<float>(kNumBands);
            const bool silent = *std::max_element(dbBands.begin(), dbBands.end()) < -60;

            for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
            {
                const float rel = silent ? -20.0f : (dbBands[b] - meanDb);
                masterTonalRelDb[b].store(rel, std::memory_order_relaxed);
            }
        }

        if (!isNonRealtime() && !hostBypass && !bypassOn)
            chain.listen(chL, chR, numSamples, value("focusHz"), listenMode.load());
        calibration.collect(grp, groupIdx, presetIdx, currentSampleRate, numSamples, inputLevel, masterTonalRelDb);
        currentGainReductionDb.store(0.0f, std::memory_order_relaxed);
        activeConflictFreqHz.store(0.0f, std::memory_order_relaxed);
        return;
    }

    // =========================================================================
    // 2. SATELLITE: Огибающая + Parseval dB FFT + публикация в шину группы
    // =========================================================================
    const float attMs = std::max(.5f, grp.attackMs.load()), relMs = std::max(5.f, grp.releaseMs.load());
    const float rise = metal::rate(currentSampleRate, attMs), fall = metal::rate(currentSampleRate, relMs);
    const float decay = 1 - metal::rate(currentSampleRate, 30);
    const auto* lIn = buffer.getReadPointer(0);
    const auto* rIn = buffer.getReadPointer(numChannels - 1);
    for (int i = 0; i < numSamples; ++i)
    {
        const float peak = std::max(std::abs(lIn[i]), std::abs(rIn[i]));
        envFollower += (peak > envFollower ? rise : fall) * (peak - envFollower);
        if (role == TrackRole::Kick)
            fastHit = std::max(peak, fastHit * decay);
        if (role == TrackRole::FullDrums)
        {
            const auto select = knobs[production::smart];
            const float event = kick.tick(lIn[i], rIn[i]);
            fastHit = std::max(fastHit * decay, .6f * peak * (1 - select) + event * select);
        }
    }
    currentInputLevel.store(envFollower, std::memory_order_relaxed);

    const bool autoRms = grp.autoRmsNorm.load(std::memory_order_relaxed);
    const float* r0 = buffer.getReadPointer(0);
    const float* r1 = (numChannels > 1) ? buffer.getReadPointer(1) : r0;
    bool spectrumUpdated = false;

    for (int i = 0; i < numSamples; ++i)
    {
        if (analyzer.pushSample(r0[i], r1[i], autoRms))
            spectrumUpdated = true;
    }

    if (!slot)
        slot = grp.acquire(role, slotId);
    if (slotFull.exchange(!slot) != (!slot))
        grp.overflow.fetch_add(slot ? -1 : 1);
    const bool localBypass = apvts.getRawParameterValue("localBypass")->load() > .5f;
    const bool audition = isDuckedRole(role) && apvts.getRawParameterValue("deltaSolo")->load() > .5f;
    const bool globalBypass = grp.globalBypass.load();
    auto solo = isNonRealtime() ? nullptr : grp.soloUnit.load();
    const bool muted = value("channelMute") > .5f && !hostBypass && !globalBypass;
    const bool gated = muted || (solo && solo != this);
    auto publish = [&](float gr)
    {
        overloadHold = std::max(0, overloadHold - numSamples);
        if (buffer.getMagnitude(0, numSamples) >= 1.f)
            overloadHold = int(currentSampleRate * 2);
        // A persistent mute must not drive another channel's sidechain.
        // Solo is monitor-only and deliberately preserves the full mix detector.
        if (slot && muted)
        {
            slot->publish({}, 0, 0, 0, 0, grp.masterTick.load(), slotId, 0, 1);
            return;
        }
        if (slot)
            slot->publish(analyzer.linearPower, envFollower, gr, activeConflictFreqHz.load(), trigger.load(),
                          grp.masterTick.load(), slotId, fastHit,
                          (localBypass || hostBypass ? 1 : 0) | (audition ? 2 : 0) | (overloadHold ? 4 : 0));
    };
    const int command = grp.roleData(role).command.load();

    if (spectrumUpdated)
    {
        const auto& bands = analyzer.getBands();
        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            localSpectrum[b].store(bands[b], std::memory_order_relaxed);
        }
    }

    if (hostBypass || globalBypass || localBypass || command == 1)
    {
        satelliteBypassed = true;
        activeConflictFreqHz.store(0);
        currentGainReductionDb.store(0.0f, std::memory_order_relaxed);
        currentPalmMuteGrDb.store(0.0f, std::memory_order_relaxed);
        currentDrumDeltaDb.store(0.0f, std::memory_order_relaxed);
        currentAutoLevelDb.store(0.0f, std::memory_order_relaxed);
        trigger = 0;
        fizzCut = 0;
        if (!hostBypass && !globalBypass)
            gateOutput(buffer, gated);
        else
            gate = 1;
        publish(0);
        return;
    }

    // =========================================================================
    // 3. Auto HPF / LPF (гигиена спектра по ролям)
    // =========================================================================
    if (satelliteBypassed)
    {
        tone.prepare(currentSampleRate);
        engineUnit.prepare(currentSampleRate);
        bass.reset();
        fizz.reset();
        satelliteBypassed = false;
        cleanupFilter.reset();
        transientShaper.reset();
        palmMuteTightener.reset();
        smoothGrDb = smoothGr1Db = smoothGr2Db = smoothGr3Db = 0;
        smoothOutGain = 1;
        for (auto* bank : {&band1Filters, &band2Filters, &band3Filters})
            for (auto& filter : *bank)
                filter.reset();
    }
    const bool cleanOn = grp.autoCleanup.load(std::memory_order_relaxed);
    if (cleanOn && !lastAutoCleanup)
        cleanupFilter.reset();
    lastAutoCleanup = cleanOn;

    if (cleanOn)
    {
        const auto spec = getCleanupSpecForRole(role);
        cleanupFilter.setCutoffs(spec.hpfHz, spec.lpfHz);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer(ch);
            const size_t c = static_cast<size_t>(ch);
            for (int i = 0; i < numSamples; ++i)
                data[i] = cleanupFilter.processSample(c, data[i]);
        }
    }

    const float sensDb = grp.sensitivityDb.load(std::memory_order_relaxed);
    const float sensScale = std::pow(10.0f, sensDb / 20.0f);

    // =========================================================================
    // 3B. Транзиент-шейпер (Punch / Tail) на барабанных спутниках
    // =========================================================================
    if (isDrumPunchRole(role))
    {
        const float punchVal = apvts.getRawParameterValue("drumPunch")->load();
        const float tailVal = apvts.getRawParameterValue("drumTail")->load();
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;
        transientShaper.process(chL, chR, numSamples, punchVal, tailVal);
        currentDrumDeltaDb.store(transientShaper.getLastDeltaDb(), std::memory_order_relaxed);
    }
    else
    {
        currentDrumDeltaDb.store(0.0f, std::memory_order_relaxed);
    }

    // =========================================================================
    // 3C. Palm-Mute Tightener на рифф-гитарах (110–250 Гц self-ducking)
    // =========================================================================
    const bool deltaSolo =
        isDuckedRole(role) && ((!isNonRealtime() && grp.deltaUnit.load() == this) || command == 2 ||
                               apvts.getRawParameterValue("deltaSolo")->load() > 0.5f);
    auto* left = buffer.getWritePointer(0);
    auto* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    const int guitars =
        grp.roleData(TrackRole::RiffGuitar1).count.load() + grp.roleData(TrackRole::RiffGuitar2).count.load();
    tone.process(left, right, numSamples, role, knobs, guitars, analyzer.lows);
    engine::Params extra{};
    for (size_t j = 0; j < engine::count; ++j)
        if (engine::applies(j, role))
            extra[j] = engineParams[j]->load();
    int listen = isNonRealtime() || deltaSolo ? 0 : auditionEngine.load();
    if (listen == 2 && role != TrackRole::Bass)
        listen = 0;
    engineUnit.process(left, right, numSamples, role, extra, analyzer.lows, listen);
    if (listen)
    {
        publish(0);
        return;
    }
    if (role == TrackRole::Bass)
        bass.process(left, right, numSamples, apvts.getRawParameterValue("subLock")->load(),
                     apvts.getRawParameterValue("grit")->load(),
                     apvts.getRawParameterValue("legacyGrit")->load() > .5f);
    if (isGuitarRole(role) || role == TrackRole::Vocals)
    {
        fizz.process(left, right, numSamples, apvts.getRawParameterValue("fizz")->load());
        fizzCut = fizz.depth;
    }

    if (isRiffRole(role))
    {
        const float pmAmount =
            grp.palmMuteTight.load(std::memory_order_relaxed) * apvts.getRawParameterValue("localPmTrim")->load();
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;
        palmMuteTightener.process(chL, chR, numSamples, pmAmount, sensScale,
                                  apvts.getRawParameterValue("adaptive")->load() > .5f ||
                                          knobs[production::lowTune] > .01f
                                      ? analyzer.lows.palmHz()
                                      : 155.f);
        palmCenter = palmMuteTightener.centerHz;
        currentPalmMuteGrDb.store(palmMuteTightener.getLastGrDb(), std::memory_order_relaxed);
    }
    else
    {
        currentPalmMuteGrDb.store(0.0f, std::memory_order_relaxed);
    }

    // =========================================================================
    // 4. Автопоиск конфликтных полос
    // =========================================================================
    auto findPeakClash = [](const std::array<std::atomic<float>, kNumBands>& aggressor,
                            const std::array<float, kNumBands>& victim, size_t minBand,
                            size_t maxBand) -> std::pair<float, float>
    {
        size_t bestBand = minBand;
        float maxScore = 0.0f;
        for (size_t b = minBand; b <= maxBand; ++b)
        {
            const float score = aggressor[b].load(std::memory_order_relaxed) * victim[b];
            if (score > maxScore)
            {
                maxScore = score;
                bestBand = b;
            }
        }
        return {kBandCentersHz[bestBand], std::sqrt(maxScore)};
    };

    auto findPeakClashDual = [](const std::array<std::atomic<float>, kNumBands>& aggA,
                                const std::array<std::atomic<float>, kNumBands>& aggB,
                                const std::array<float, kNumBands>& victim, size_t minBand,
                                size_t maxBand) -> std::pair<float, float>
    {
        size_t bestBand = minBand;
        float maxScore = 0.0f;
        for (size_t b = minBand; b <= maxBand; ++b)
        {
            const float a =
                std::max(aggA[b].load(std::memory_order_relaxed), aggB[b].load(std::memory_order_relaxed));
            const float score = a * victim[b];
            if (score > maxScore)
            {
                maxScore = score;
                bestBand = b;
            }
        }
        return {kBandCentersHz[bestBand], std::sqrt(maxScore)};
    };

    const float clearAmount = grp.conflictClear.load(std::memory_order_relaxed);
    const float duckTrim = apvts.getRawParameterValue("duckTrim")->load();
    const float effClear = clearAmount * duckTrim;

    const float drumsFoc = grp.drumsFocus.load(std::memory_order_relaxed);
    const float bassFoc = grp.bassFocus.load(std::memory_order_relaxed);
    const float riff1Foc = grp.riff1Focus.load(std::memory_order_relaxed);
    const float riff2Foc = grp.riff2Focus.load(std::memory_order_relaxed);
    const float soloFoc = grp.soloFocus.load(std::memory_order_relaxed);
    const float vocalsFoc = grp.vocalsFocus.load(std::memory_order_relaxed);
    const float synthFoc = grp.synthFocus.load(std::memory_order_relaxed);
    const float qScale = grp.qScale.load(std::memory_order_relaxed);
    const bool msEnabled = grp.msDucking.load(std::memory_order_relaxed);
    const auto& myBands = analyzer.getBands();
    const auto& fullDrumsB = grp.bandsFor(TrackRole::FullDrums);

    const float freqSmooth = 1.0f - std::exp(-dtMs / 35.0f);
    const float grAttCoeff = 1.0f - std::exp(-dtMs / attMs);
    const float grRelCoeff = 1.0f - std::exp(-dtMs / relMs);

    auto smoothGr = [grAttCoeff, grRelCoeff](float& current, float target) noexcept
    {
        const float c = (target < current) ? grAttCoeff : grRelCoeff;
        current += c * (target - current);
    };

    float targetGr1Db = 0.0f;
    float targetGr2Db = 0.0f;
    float targetGr3Db = 0.0f;
    int activeBands = 0;
    bool useMidSide = false;

    using R = TrackRole;
    auto strongest = [&](R primary, float hz, R other = R::FullDrums)
    {
        size_t b = 0;
        while (b + 1 < kNumBands && kBandCentersHz[b] < hz)
            ++b;
        return grp.bandsFor(primary)[b].load() >= grp.bandsFor(other)[b].load() ? primary : other;
    };
    R from1 = R::MasterHub, from2 = R::MasterHub, from3 = R::MasterHub;
    if (role == TrackRole::Bass)
    {
        auto [kickHz, kickE] = findPeakClashDual(grp.bandsFor(TrackRole::Kick), fullDrumsB, myBands, 0, 3);
        auto [tomsHz, tomsE] = findPeakClash(grp.bandsFor(TrackRole::Toms), myBands, 2, 5);
        const float dominance = std::clamp(drumsFoc - bassFoc + 0.55f, 0.0f, 1.0f);

        from1 = strongest(R::Kick, kickHz);
        from2 = R::Toms;
        const float sep = apvts.getRawParameterValue("separation")->load();
        const float hit = grp.kickHit.load();
        const float emphasis = std::max(sep, knobs[production::pocket]) * std::clamp(hit * 3, 0.f, 1.f);
        smoothFreq1Hz += (freqSmooth + (1 - freqSmooth) * emphasis) * (kickHz - smoothFreq1Hz);
        smoothFreq2Hz += freqSmooth * (tomsHz - smoothFreq2Hz);

        targetGr1Db = -(13.f + 5.f * emphasis) * effClear * dominance * std::min(1.0f, kickE * 1.35f * sensScale);
        targetGr2Db = -8.0f * effClear * dominance * std::min(1.0f, tomsE * 1.25f * sensScale);
        targetGr1Db -= knobs[production::pocket] * std::min(1.f, hit * 4) * effClear * 5;
        const float relief = extra[engine::protect] * engineUnit.series.update(hit, dtMs);
        targetGr1Db *= 1 - .65f * relief;
        smoothGr(smoothGr1Db, targetGr1Db);
        if (targetGr1Db > smoothGr1Db && relief > 0)
            smoothGr1Db += float(-std::expm1(-dtMs * relief / 14)) * (targetGr1Db - smoothGr1Db);
        smoothGr(smoothGr2Db, targetGr2Db);
        activeConflictFreqHz.store((smoothGr1Db <= smoothGr2Db) ? smoothFreq1Hz : smoothFreq2Hz,
                                   std::memory_order_relaxed);
        activeBands = 2;
        for (size_t ch = 0; ch < static_cast<size_t>(numChannels); ++ch)
        {
            band1Filters[ch].setParameters(smoothFreq1Hz, (1.15f + sep) * qScale, smoothGr1Db);
            band2Filters[ch].setParameters(smoothFreq2Hz, 1.50f * qScale, smoothGr2Db);
        }
    }
    else if (role == TrackRole::RiffGuitar1 || role == TrackRole::RiffGuitar2)
    {
        const bool isRiff1 = (role == TrackRole::RiffGuitar1);
        const float myFocus = isRiff1 ? riff1Foc : riff2Foc;
        const float otherFocus = isRiff1 ? riff2Foc : riff1Foc;
        const auto& otherRiff = grp.bandsFor(isRiff1 ? TrackRole::RiffGuitar2 : TrackRole::RiffGuitar1);

        const float drumDom = std::clamp(drumsFoc - myFocus + 0.55f, 0.0f, 1.0f);
        const float bassDom = std::clamp(bassFoc - myFocus + 0.50f, 0.0f, 1.0f);
        const float soloDom = std::clamp(soloFoc - myFocus + 0.55f, 0.0f, 1.0f);
        const float vocalDom = std::clamp(vocalsFoc - myFocus + 0.55f, 0.0f, 1.0f);
        const float riffDom = std::clamp((otherFocus - myFocus) * 1.4f, 0.0f, 1.0f);
        const float synthDom = std::clamp((synthFoc - myFocus) * 1.2f, 0.0f, 1.0f);

        auto [snareLowHz, snareLowE] = findPeakClashDual(grp.bandsFor(TrackRole::Snare), fullDrumsB, myBands, 4, 7);
        auto [tomsLowHz, tomsLowE] = findPeakClash(grp.bandsFor(TrackRole::Toms), myBands, 3, 6);
        auto [bassMidHz, bassMidE] = findPeakClash(grp.bandsFor(TrackRole::Bass), myBands, 4, 7);

        from1 = strongest(R::Snare, snareLowHz);
        from2 = from3 = R::SoloGuitar;
        float freq1 = snareLowHz;
        float energy1 = snareLowE * drumDom;
        if (tomsLowE * drumDom > energy1)
        {
            freq1 = tomsLowHz;
            from1 = R::Toms;
            energy1 = tomsLowE * drumDom;
        }
        if (bassMidE * bassDom > energy1)
        {
            freq1 = bassMidHz;
            from1 = R::Bass;
            energy1 = bassMidE * bassDom;
        }

        auto [soloHz, soloE] = findPeakClash(grp.bandsFor(TrackRole::SoloGuitar), myBands, 8, 12);
        auto [vocHz, vocE] = findPeakClash(grp.bandsFor(TrackRole::Vocals), myBands, 8, 12);
        auto [otherHz, otherE] = findPeakClash(otherRiff, myBands, 6, 12);
        auto [synHz, synE] = findPeakClash(grp.bandsFor(TrackRole::SynthFX), myBands, 8, 13);

        float freq2 = soloHz;
        float energy2 = soloE * soloDom;
        if (vocE * vocalDom > energy2)
        {
            freq2 = vocHz;
            from2 = R::Vocals;
            energy2 = vocE * vocalDom;
        }
        if (otherE * riffDom > energy2)
        {
            freq2 = otherHz;
            from2 = isRiff1 ? R::RiffGuitar2 : R::RiffGuitar1;
            energy2 = otherE * riffDom;
        }
        if (synE * synthDom > energy2)
        {
            freq2 = synHz;
            from2 = R::SynthFX;
            energy2 = synE * synthDom;
        }

        auto [snareHiHz, snareHiE] = findPeakClashDual(grp.bandsFor(TrackRole::Snare), fullDrumsB, myBands, 11, 14);
        auto [soloHiHz, soloHiE] = findPeakClash(grp.bandsFor(TrackRole::SoloGuitar), myBands, 11, 14);
        auto [ohHiHz, ohHiE] = findPeakClashDual(grp.bandsFor(TrackRole::Overheads), fullDrumsB, myBands, 13, 15);

        from3 = strongest(R::Snare, snareHiHz);
        auto [cymHz, cymE] = findPeakClash(grp.bandsFor(R::Cymbals), myBands, 12, 15);
        float freq3 = snareHiHz;
        float energy3 = snareHiE * drumDom;
        if (soloHiE * soloDom > energy3)
        {
            freq3 = soloHiHz;
            from3 = R::SoloGuitar;
            energy3 = soloHiE * soloDom;
        }
        if (ohHiE * drumDom * 0.85f > energy3)
        {
            freq3 = ohHiHz;
            from3 = strongest(R::Overheads, ohHiHz);
            energy3 = ohHiE * drumDom * 0.85f;
        }

        smoothFreq1Hz += freqSmooth * (freq1 - smoothFreq1Hz);
        smoothFreq2Hz += freqSmooth * (freq2 - smoothFreq2Hz);
        if (cymE * drumDom > energy3)
        {
            freq3 = cymHz;
            energy3 = cymE * drumDom;
            from3 = R::Cymbals;
        }
        smoothFreq3Hz += freqSmooth * (freq3 - smoothFreq3Hz);

        targetGr1Db = -10.5f * effClear * std::min(1.0f, energy1 * 1.40f * sensScale);
        targetGr2Db = -9.5f * effClear * std::min(1.0f, energy2 * 1.40f * sensScale);
        targetGr3Db = -8.5f * effClear * std::min(1.0f, energy3 * 1.35f * sensScale);

        smoothGr(smoothGr1Db, targetGr1Db);
        smoothGr(smoothGr2Db, targetGr2Db);
        smoothGr(smoothGr3Db, targetGr3Db);

        activeBands = 3;
        useMidSide = (msEnabled && numChannels == 2);

        if (useMidSide != lastUseMidSide)
        {
            for (size_t ch = 0; ch < 2; ++ch)
            {
                band1Filters[ch].reset();
                band2Filters[ch].reset();
                band3Filters[ch].reset();
            }
            lastUseMidSide = useMidSide;
        }

        float dominantFreq = smoothFreq1Hz;
        float deepestGr = smoothGr1Db;
        if (smoothGr2Db < deepestGr)
        {
            deepestGr = smoothGr2Db;
            dominantFreq = smoothFreq2Hz;
        }
        if (smoothGr3Db < deepestGr)
        {
            dominantFreq = smoothFreq3Hz;
        }
        activeConflictFreqHz.store(dominantFreq, std::memory_order_relaxed);

        if (useMidSide)
        {
            band1Filters[0].setParameters(smoothFreq1Hz, 1.8f * qScale, smoothGr1Db);
            band2Filters[0].setParameters(smoothFreq2Hz, 1.6f * qScale, smoothGr2Db);
            band3Filters[0].setParameters(smoothFreq3Hz, 2.2f * qScale, smoothGr3Db);

            band1Filters[1].setParameters(smoothFreq1Hz, 1.8f * qScale, smoothGr1Db * 0.30f);
            band2Filters[1].setParameters(smoothFreq2Hz, 1.6f * qScale, smoothGr2Db * 0.30f);
            band3Filters[1].setParameters(smoothFreq3Hz, 2.2f * qScale, smoothGr3Db * 0.30f);
        }
        else
        {
            for (size_t ch = 0; ch < static_cast<size_t>(numChannels); ++ch)
            {
                band1Filters[ch].setParameters(smoothFreq1Hz, 1.8f * qScale, smoothGr1Db);
                band2Filters[ch].setParameters(smoothFreq2Hz, 1.6f * qScale, smoothGr2Db);
                band3Filters[ch].setParameters(smoothFreq3Hz, 2.2f * qScale, smoothGr3Db);
            }
        }
    }
    else if (role == TrackRole::SoloGuitar)
    {
        const float vocalDom = std::clamp(vocalsFoc - soloFoc + 0.50f, 0.0f, 1.0f);
        const float drumDom = std::clamp(drumsFoc - soloFoc + 0.40f, 0.0f, 1.0f);

        auto [vocHz, vocE] = findPeakClash(grp.bandsFor(TrackRole::Vocals), myBands, 9, 13);
        auto [snareHz, snareE] = findPeakClashDual(grp.bandsFor(TrackRole::Snare), fullDrumsB, myBands, 10, 14);

        from1 = R::Vocals;
        from2 = strongest(R::Snare, snareHz);
        smoothFreq1Hz += freqSmooth * (vocHz - smoothFreq1Hz);
        smoothFreq2Hz += freqSmooth * (snareHz - smoothFreq2Hz);

        targetGr1Db = -8.0f * effClear * vocalDom * std::min(1.0f, vocE * 1.35f * sensScale);
        targetGr2Db = -6.0f * effClear * drumDom * std::min(1.0f, snareE * 1.25f * sensScale);
        smoothGr(smoothGr1Db, targetGr1Db);
        smoothGr(smoothGr2Db, targetGr2Db);

        activeBands = 2;
        useMidSide = (msEnabled && numChannels == 2);

        if (useMidSide != lastUseMidSide)
        {
            for (size_t ch = 0; ch < 2; ++ch)
            {
                band1Filters[ch].reset();
                band2Filters[ch].reset();
            }
            lastUseMidSide = useMidSide;
        }

        activeConflictFreqHz.store((smoothGr1Db <= smoothGr2Db) ? smoothFreq1Hz : smoothFreq2Hz,
                                   std::memory_order_relaxed);

        if (useMidSide)
        {
            band1Filters[0].setParameters(smoothFreq1Hz, 1.8f * qScale, smoothGr1Db);
            band2Filters[0].setParameters(smoothFreq2Hz, 2.2f * qScale, smoothGr2Db);
            band1Filters[1].setParameters(smoothFreq1Hz, 1.8f * qScale, smoothGr1Db * 0.30f);
            band2Filters[1].setParameters(smoothFreq2Hz, 2.2f * qScale, smoothGr2Db * 0.30f);
        }
        else
        {
            for (size_t ch = 0; ch < static_cast<size_t>(numChannels); ++ch)
            {
                band1Filters[ch].setParameters(smoothFreq1Hz, 1.8f * qScale, smoothGr1Db);
                band2Filters[ch].setParameters(smoothFreq2Hz, 2.2f * qScale, smoothGr2Db);
            }
        }
    }
    else if (role == TrackRole::SynthFX)
    {
        const float vocalDom = std::clamp(vocalsFoc - synthFoc + 0.55f, 0.0f, 1.0f);
        const float soloDom = std::clamp(soloFoc - synthFoc + 0.50f, 0.0f, 1.0f);
        const float riffDom = std::clamp(std::max(riff1Foc, riff2Foc) - synthFoc + 0.50f, 0.0f, 1.0f);
        const float drumDom = std::clamp(drumsFoc - synthFoc + 0.50f, 0.0f, 1.0f);

        auto [vocHz, vocE] = findPeakClash(grp.bandsFor(TrackRole::Vocals), myBands, 8, 13);
        auto [soloHz, soloE] = findPeakClash(grp.bandsFor(TrackRole::SoloGuitar), myBands, 8, 13);
        auto [r1Hz, r1E] = findPeakClashDual(grp.bandsFor(TrackRole::RiffGuitar1),
                                             grp.bandsFor(TrackRole::RiffGuitar2), myBands, 5, 11);
        auto [snareHz, snareE] = findPeakClashDual(grp.bandsFor(TrackRole::Snare), fullDrumsB, myBands, 4, 8);

        from1 = vocE * vocalDom >= soloE * soloDom ? R::Vocals : R::SoloGuitar;
        from2 = r1E * riffDom >= snareE * drumDom ? strongest(R::RiffGuitar1, r1Hz, R::RiffGuitar2)
                                                  : strongest(R::Snare, snareHz);
        const float freq1 = (vocE * vocalDom >= soloE * soloDom) ? vocHz : soloHz;
        const float energy1 = std::max(vocE * vocalDom, soloE * soloDom);
        const float freq2 = (r1E * riffDom >= snareE * drumDom) ? r1Hz : snareHz;
        const float energy2 = std::max(r1E * riffDom, snareE * drumDom);

        smoothFreq1Hz += freqSmooth * (freq1 - smoothFreq1Hz);
        smoothFreq2Hz += freqSmooth * (freq2 - smoothFreq2Hz);

        targetGr1Db = -10.0f * effClear * std::min(1.0f, energy1 * 1.40f * sensScale);
        targetGr2Db = -8.5f * effClear * std::min(1.0f, energy2 * 1.35f * sensScale);
        smoothGr(smoothGr1Db, targetGr1Db);
        smoothGr(smoothGr2Db, targetGr2Db);

        activeBands = 2;
        useMidSide = (msEnabled && numChannels == 2);

        if (useMidSide != lastUseMidSide)
        {
            for (auto* bank : {&band1Filters, &band2Filters})
                for (auto& filter : *bank)
                    filter.reset();
            lastUseMidSide = useMidSide;
        }
        activeConflictFreqHz.store((smoothGr1Db <= smoothGr2Db) ? smoothFreq1Hz : smoothFreq2Hz,
                                   std::memory_order_relaxed);

        if (useMidSide)
        {
            band1Filters[0].setParameters(smoothFreq1Hz, 1.6f * qScale, smoothGr1Db);
            band2Filters[0].setParameters(smoothFreq2Hz, 1.6f * qScale, smoothGr2Db);
            band1Filters[1].setParameters(smoothFreq1Hz, 1.6f * qScale, smoothGr1Db * 0.30f);
            band2Filters[1].setParameters(smoothFreq2Hz, 1.6f * qScale, smoothGr2Db * 0.30f);
        }
        else
        {
            for (size_t ch = 0; ch < static_cast<size_t>(numChannels); ++ch)
            {
                band1Filters[ch].setParameters(smoothFreq1Hz, 1.6f * qScale, smoothGr1Db);
                band2Filters[ch].setParameters(smoothFreq2Hz, 1.6f * qScale, smoothGr2Db);
            }
        }
    }
    else
    {
        activeConflictFreqHz.store(0.0f, std::memory_order_relaxed);
        smoothGr1Db = smoothGr2Db = smoothGr3Db = 0.0f;
    }

    // =========================================================================
    // 5. Применяем фильтры (L/R или M/S), Delta Solo + Auto-Level & Output Trim
    // =========================================================================
    const float autoLevelDb =
        grp.autoLevel.load(std::memory_order_relaxed) ? ((grp.focusForRole(role) - 0.5f) * 6.0f) : 0.0f;
    currentAutoLevelDb.store(autoLevelDb, std::memory_order_relaxed);

    float localTrimDb = value("outputTrimDb");
    if (!isNonRealtime() && previewGroup == groupIdx && previewRole == int(role) &&
        std::abs(localTrimDb - previewBase.load()) < .001f)
        localTrimDb += previewTrim.load();
    const float targetGain = deltaSolo ? 1.0f : std::pow(10.0f, (autoLevelDb + localTrimDb) / 20.0f);
    const float gainStep = (targetGain - smoothOutGain) / static_cast<float>(numSamples);

    if (activeBands > 0)
    {
        if (useMidSide)
        {
            auto* dataL = buffer.getWritePointer(0);
            auto* dataR = buffer.getWritePointer(1);
            float g = smoothOutGain;
            for (int i = 0; i < numSamples; ++i)
            {
                g += gainStep;
                const float dryL = dataL[i];
                const float dryR = dataR[i];
                float m = 0.5f * (dryL + dryR);
                float s = 0.5f * (dryL - dryR);

                m = band1Filters[0].processSample(m);
                s = band1Filters[1].processSample(s);
                if (activeBands >= 2)
                {
                    m = band2Filters[0].processSample(m);
                    s = band2Filters[1].processSample(s);
                }
                if (activeBands >= 3)
                {
                    m = band3Filters[0].processSample(m);
                    s = band3Filters[1].processSample(s);
                }

                const float wetL = m + s;
                const float wetR = m - s;
                dataL[i] = deltaSolo ? (dryL - wetL) : (wetL * g);
                dataR[i] = deltaSolo ? (dryR - wetR) : (wetR * g);
            }
            smoothOutGain = targetGain;
        }
        else
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* data = buffer.getWritePointer(ch);
                const size_t c = static_cast<size_t>(ch);
                float g = smoothOutGain;
                for (int i = 0; i < numSamples; ++i)
                {
                    g += gainStep;
                    const float dry = data[i];
                    float s = band1Filters[c].processSample(dry);
                    if (activeBands >= 2)
                        s = band2Filters[c].processSample(s);
                    if (activeBands >= 3)
                        s = band3Filters[c].processSample(s);
                    data[i] = deltaSolo ? (dry - s) : (s * g);
                }
            }
            smoothOutGain = targetGain;
        }
    }
    else if (deltaSolo)
    {
        buffer.clear();
    }
    else
    {
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer(ch);
            float g = smoothOutGain;
            for (int i = 0; i < numSamples; ++i)
            {
                g += gainStep;
                data[i] *= g;
            }
        }
        smoothOutGain = targetGain;
    }

    const float maxGr = std::min({smoothGr1Db, smoothGr2Db, smoothGr3Db});
    if (maxGr > -0.05f)
        activeConflictFreqHz.store(0);
    smoothGrDb += 0.35f * (maxGr - smoothGrDb);
    currentGainReductionDb.store(smoothGrDb, std::memory_order_relaxed);
    if (targetGr1Db < -.05f)
        sources[0] = int(from1);
    if (targetGr2Db < -.05f)
        sources[1] = int(from2);
    if (targetGr3Db < -.05f)
        sources[2] = int(from3);
    trigger = maxGr > -.05f ? 0 : sources[maxGr == smoothGr1Db ? 0 : maxGr == smoothGr2Db ? 1 : 2];
    gateOutput(buffer, gated);
    publish(maxGr);
}

bool HeavyMixMasterProcessor::saveUserPreset(const juce::File& targetFile)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (!xml)
        return false;
    writeReference(*xml);
    return xml->writeTo(targetFile);
}

bool HeavyMixMasterProcessor::restoreParameters(const juce::XmlElement& xml, bool keepRouting)
{
    if (!xml.hasTagName("PARAMETERS"))
        return false;
    auto next = apvts.copyState();
    juce::StringArray seen;
    for (auto* child : xml.getChildIterator())
    {
        const auto id = child->getStringAttribute("id");
        auto node = next.getChildWithProperty("id", id);
        if (!child->hasTagName("PARAM") || !node.isValid() || seen.contains(id))
            return false;
        seen.add(id);
        const auto raw = child->getStringAttribute("value").trim();
        std::istringstream input(raw.toStdString());
        input.imbue(std::locale::classic());
        float value = 0;
        if (!(input >> value) || !input.eof() || !std::isfinite(value))
            return false;
        const auto range = apvts.getParameterRange(id);
        if (value < range.start || value > range.end)
            return false;
        if (range.interval > 0 && std::abs(range.snapToLegalValue(value) - value) > 1e-5f)
            return false;
        if (keepRouting && (id == "role" || id == "mixGroup" || id == "channelMute"))
            continue;
        node.setProperty("value", value, nullptr);
    }
    if (seen.size() != next.getNumChildren())
    {
        if (seen.size() != 32 && seen.size() != 39 && seen.size() != 41 && seen.size() != 52 && seen.size() != 66 &&
            seen.size() != 69 && seen.size() != 81)
            return false;
        int idx = 0;
        for (auto* param : getParameters())
        {
            auto* p = dynamic_cast<juce::RangedAudioParameter*>(param);
            if (!p)
                return false;
            const auto id = p->getParameterID();
            if (idx++ < seen.size())
            {
                if (!seen.contains(id))
                    return false;
                continue;
            }
            if (keepRouting && id == "channelMute")
                continue;
            auto value = p->convertFrom0to1(p->getDefaultValue());
            if (id == "quality")
                value = 0;
            if (id == "legacyGrit" && seen.size() == 39)
                value = 1;
            next.getChildWithProperty("id", id).setProperty("value", value, nullptr);
        }
    }
    std::array<float, kNumBands> curve{};
    if (xml.hasAttribute("ref0"))
    {
        for (int i = 0; i < kNumBands; ++i)
        {
            const auto raw = xml.getStringAttribute("ref" + juce::String(i)).trim();
            std::istringstream input(raw.toStdString());
            input.imbue(std::locale::classic());
            double level = 0;
            if (!(input >> level) || !input.eof())
                return false;
            if (!std::isfinite(level) || std::abs(level) > 100)
                return false;
            curve[size_t(i)] = float(level);
        }
        for (size_t i = 0; i < curve.size(); ++i)
            reference[i] = curve[i];
        hasReference = true;
    }
    else
        hasReference = false;
    for (int i = 0; i < 16; ++i)
    {
        double v = xml.getDoubleAttribute("eq" + juce::String(i), 0);
        correction[i] = std::isfinite(v) ? float(std::clamp(v, -200., 200.)) : 0.f;
    }
    diagnostic::Values saved{};
    bool measured = xml.hasAttribute("metric0") && hasReference;
    if (measured)
        for (size_t i = 0; i < saved.size(); ++i)
        {
            double v = xml.getDoubleAttribute("metric" + juce::String(int(i)), 9999);
            if (!std::isfinite(v) || std::abs(v) > 500)
            {
                measured = false;
                break;
            }
            saved[i] = float(v);
        }
    refMetrics.set(saved);
    refMeasured = measured;
    ++stateVersion;
    apvts.replaceState(next);
    return true;
}

bool HeavyMixMasterProcessor::loadUserPreset(const juce::File& sourceFile)
{
    if (sourceFile.getSize() > 1024 * 1024)
        return false;
    const auto xml = juce::XmlDocument::parse(sourceFile);
    return xml && restoreParameters(*xml, true);
}

juce::AudioProcessorEditor* HeavyMixMasterProcessor::createEditor()
{
    return new HeavyMixMasterEditor(*this);
}

void HeavyMixMasterProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    writeReference(*xml);
    {
        const juce::ScopedLock lock(editors->guard);
        xml->setAttribute("channelUuid", channelId);
    }
    {
        const juce::ScopedLock lock(sceneGuard);
        for (int i = 0; i < 4; ++i)
            if (bank[size_t(i)].valid())
                xml->setAttribute("scene" + juce::String(i), juce::String(bank[size_t(i)].encode()));
    }
    copyXmlToBinary(*xml, destData);
}

void HeavyMixMasterProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml && restoreParameters(*xml, false))
    {
        {
            const juce::ScopedLock guard(editors->guard);
            auto id = xml->getStringAttribute("channelUuid");
            if (id.length() == 32 && id.containsOnly("0123456789abcdefABCDEF"))
            {
                bool used = false;
                for (auto* u : editors->processors)
                    if (u != this && u->channelId == id)
                        used = true;
                if (!used)
                    channelId = id;
            }
            for (int i = 0; i < 4; ++i)
            {
                auto& bus = mixBus->group(i);
                bus.forget(this);
                if (bus.owner == this)
                    bus.clearListen();
            }
            previewTrim = 0;
            listenMode = 0;
            drivePreview = -1;
            previewEQ = 0;
        }
        scenes::Bank restored{};
        for (int i = 0; i < 4; ++i)
            restored[size_t(i)] =
                scenes::Part::decode(xml->getStringAttribute("scene" + juce::String(i)).toStdString());
        const juce::ScopedLock lock(sceneGuard);
        bank = std::move(restored);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HeavyMixMasterProcessor();
}

void HeavyMixMasterProcessor::setReference(const std::array<float, kNumBands>& curve)
{
    for (size_t i = 0; i < curve.size(); ++i)
        reference[i] = curve[i];
    for (auto& x : correction)
        x = 0;
    hasReference = true;
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void HeavyMixMasterProcessor::writeReference(juce::XmlElement& xml) const
{
    if (hasReference)
        for (int i = 0; i < 16; ++i)
            xml.setAttribute("eq" + juce::String(i), double(correction[i].load()));
    if (hasReference && refMeasured)
    {
        const auto m = refMetrics.get();
        for (size_t i = 0; i < m.size(); ++i)
            xml.setAttribute("metric" + juce::String(int(i)), double(m[i]));
    }
    if (hasReference)
        for (int i = 0; i < kNumBands; ++i)
            xml.setAttribute("ref" + juce::String(i), double(reference[size_t(i)].load()));
}

// Proposal controls live on the message thread. The audio thread owns the
// accumulator until it publishes ready. No parameter edits in processBlock.
void HeavyMixMasterProcessor::requestCalibration()
{
    auto& c = calibration;
    if (c.state == Calibration::recording || c.state == Calibration::requested)
        return;
    cancelProposal();
    calVersion = stateVersion.load();
    c.percent = 0;
    c.validMs = 0;
    c.live = 0;
    c.state = Calibration::requested;
}
bool HeavyMixMasterProcessor::proposalValid()
{
    auto& c = calibration;
    if (c.state != Calibration::ready)
        return false;
    if (stateVersion.load() != calVersion || apvts.getRawParameterValue("role")->load() != 0 ||
        int(apvts.getRawParameterValue("mixGroup")->load()) != c.group ||
        int(apvts.getRawParameterValue("preset")->load()) != c.genre)
    {
        comparing = previewReady = committed = false;
        c.state = Calibration::idle;
        return false;
    }
    if (!previewReady)
    {
        for (size_t i = 0; i < before.size(); ++i)
        {
            before[i] = apvts.getRawParameterValue(calIds[i])->load();
            after[i] = i == 0 ? c.sensitivity : i == 1 ? c.clear : c.focus[i - 2];
        }
        previewReady = true;
    }
    return true;
}
void HeavyMixMasterProcessor::applyProposal(bool useNew, bool commit)
{
    if (!proposalValid())
        return;
    for (size_t i = 0; i < before.size(); ++i)
        if (!locked[i] && Calibration::hasValue(i, after[i]))
        {
            auto* p = apvts.getParameter(calIds[i]);
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(useNew ? after[i] : before[i]));
            p->endChangeGesture();
        }
    if (commit)
    {
        committed = useNew;
        comparing = false;
    }
    else
        comparing = useNew != committed;
}
void HeavyMixMasterProcessor::cancelProposal()
{
    if (comparing)
        applyProposal(committed, false);
    if (calibration.state == Calibration::ready)
        calibration.state = Calibration::idle;
    comparing = previewReady = committed = false;
}

int HeavyMixMasterProcessor::storedCount(size_t index) const
{
    const juce::ScopedLock lock(sceneGuard);
    return index < bank.size() ? bank[index].members : 0;
}

int HeavyMixMasterProcessor::groupScene(size_t index, bool store)
{
    if (index >= 4 || apvts.getRawParameterValue("role")->load() != 0)
        return -1;
    const auto group = int(apvts.getRawParameterValue("mixGroup")->load());
    const juce::ScopedLock registryLock(editors->guard);
    std::vector<HeavyMixMasterProcessor*> members;
    std::vector<int> roles;
    for (auto* unit : editors->processors)
    {
        if (int(unit->apvts.getRawParameterValue("mixGroup")->load()) != group)
            continue;
        if (unit->getParameters().size() != int(scenes::parameterCount))
            return -1;
        members.push_back(unit);
        roles.push_back(int(unit->apvts.getRawParameterValue("role")->load()));
    }
    if (members.size() > 65 || std::count(roles.begin(), roles.end(), 0) != 1)
        return -1;
    if (calibration.state == Calibration::recording || calibration.state == Calibration::requested)
        return -2;
    std::vector<scenes::Part> parts(members.size());
    const auto key = store ? juce::Uuid().toString().toStdString() : std::string{};
    for (size_t i = 0; i < members.size(); ++i)
    {
        auto& unit = *members[i];
        auto& part = parts[i];
        if (store)
        {
            part.capture = key;
            part.group = group;
            part.role = roles[i];
            part.members = int(members.size());
            part.index = int(i);
            size_t k = 0;
            for (auto* param : unit.getParameters())
                part.values[k++] = param->getValue();
        }
        else
        {
            const juce::ScopedLock lock(unit.sceneGuard);
            part = unit.bank[index];
        }
    }
    if (!scenes::complete(parts, group, roles))
        return -1;
    cancelProposal();
    for (size_t i = 0; i < members.size(); ++i)
    {
        auto& unit = *members[i];
        if (store)
        {
            const juce::ScopedLock lock(unit.sceneGuard);
            unit.bank[index] = parts[i];
        }
        else
        {
            size_t k = 0;
            for (auto* param : unit.getParameters())
            {
                const float value = parts[i].values[k++];
                auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param);
                if (!ranged)
                    continue;
                auto id = ranged->getParameterID();
                if (id == "role" || id == "mixGroup" || id == "deltaSolo" || id == "localBypass" ||
                    id == "globalBypass" || id == "channelMute")
                    continue;
                if (std::abs(param->getValue() - value) < 1e-7f)
                    continue;
                param->beginChangeGesture();
                param->setValueNotifyingHost(value);
                param->endChangeGesture();
            }
            ++unit.stateVersion;
        }
    }
    if (store)
        for (auto* unit : members)
            unit->updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    return int(members.size());
}
