#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

HeavyMixMasterProcessor::HeavyMixMasterProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

HeavyMixMasterProcessor::~HeavyMixMasterProcessor()
{
    if (lastRole != TrackRole::MasterHub && lastRole < TrackRole::Count)
        mixBus->group(lastGroupIdx).roleData(lastRole).clear();
}

juce::AudioProcessorValueTreeState::ParameterLayout HeavyMixMasterProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "role", "Track Role",
        juce::StringArray {
            "Master Hub", "Full Drums", "Kick", "Snare", "Toms", "Overheads", "Bass",
            "Riff Guitar 1", "Riff Guitar 2", "Solo Guitar", "Vocals", "Synth / FX"
        }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "mixGroup", "Mix Group",
        juce::StringArray { "Group A", "Group B", "Group C", "Group D" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "preset", "Genre Preset",
        juce::StringArray { "Modern Metal", "Djent", "Classic Rock", "Industrial" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "oversampling", "Master Oversampling",
        juce::StringArray { "1x", "2x", "4x" }, 1));

    // Баланс, калибровка и Palm-Mute (Master Hub)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "conflictClear", "Conflict Clear", 0.0f, 1.0f, 0.65f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "sensitivityDb", "Input Sensitivity (dB)", -12.0f, 12.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "palmMuteTight", "Palm-Mute Tight", 0.0f, 1.0f, 0.55f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "drumsFocus", "Drums Focus", 0.0f, 1.0f, 0.72f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "bassFocus", "Bass Focus", 0.0f, 1.0f, 0.55f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "riff1Focus", "Riff Guitar 1 Focus", 0.0f, 1.0f, 0.60f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "riff2Focus", "Riff Guitar 2 Focus", 0.0f, 1.0f, 0.60f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "soloFocus", "Solo Guitar Focus", 0.0f, 1.0f, 0.78f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocalsFocus", "Vocals Focus", 0.0f, 1.0f, 0.72f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "synthFocus", "Synth / FX Focus", 0.0f, 1.0f, 0.45f));

    // Мастер-шина
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "monoBassHz", "Mono Bass (Hz)", 20.0f, 180.0f, 115.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "masterPunch", "Master Punch", 0.0f, 1.0f, 0.40f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "limiterDrive", "Limiter Drive (dB)", 0.0f, 12.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "masterCeiling", "True Peak Ceiling (dB)", -3.0f, -0.1f, -0.3f));

    // Глобальные переключатели
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "msDucking", "Mid/Side Guitars", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "autoCleanup", "Auto HPF/LPF", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "autoRmsNorm", "Auto-RMS Calibration", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "autoLevel", "Auto-Level Trim (+/-3dB)", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "limiterOn", "True-Peak Limiter", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "matchBypass", "Loudness-Matched A/B", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "globalBypass", "A/B Bypass", false));

    // Локальные контролы спутника
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "localBypass", "Local Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "deltaSolo", "Delta Solo Conflict", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "duckTrim", "Local Duck Trim", 0.0f, 1.5f, 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "localPmTrim", "Local Palm-Mute Trim", 0.0f, 1.5f, 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "drumPunch", "Drum Attack Punch", -1.0f, 1.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "drumTail", "Drum Tail Control", -1.0f, 1.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "outputTrimDb", "Local Output Trim (dB)", -6.0f, 6.0f, 0.0f));

    return { params.begin(), params.end() };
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
    cleanupFilter.reset();
    palmMuteTightener.reset();
    transientShaper.reset();
    phaseMeter.reset();
    monoMaker.reset();
    masterClipper.reset();
    truePeakLimiter.reset();
    if (os2x) os2x->reset();
    if (os4x) os4x->reset();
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

void HeavyMixMasterProcessor::updateOversamplingState(TrackRole role, int osMode)
{
    const int clampedMode = std::clamp(osMode, 0, 2);
    const double factor   = (clampedMode == 2) ? 4.0 : ((clampedMode == 1) ? 2.0 : 1.0);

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

    setLatencySamples(lat);
    lastOsMode = clampedMode;
}

void HeavyMixMasterProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    envFollower       = 0.0f;
    smoothGrDb        = 0.0f;
    smoothOutGain     = 1.0f;
    preMasterRms      = 0.1f;
    postMasterRms     = 0.1f;
    matchedBypassGain = 1.0f;
    smoothBypassGain  = 1.0f;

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
        osChannels, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    os4x = std::make_unique<juce::dsp::Oversampling<float>>(
        osChannels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);

    os2x->initProcessing(maxBlock);
    os4x->initProcessing(maxBlock);
    os2x->reset();
    os4x->reset();

    const int roleInt = std::clamp(
        static_cast<int>(std::round(apvts.getRawParameterValue("role")->load())),
        0, static_cast<int>(TrackRole::Count) - 1);
    const int osMode = static_cast<int>(std::round(apvts.getRawParameterValue("oversampling")->load()));
    lastRole = static_cast<TrackRole>(roleInt);
    updateOversamplingState(lastRole, osMode);
}

void HeavyMixMasterProcessor::releaseResources()
{
    if (lastRole != TrackRole::MasterHub && lastRole < TrackRole::Count)
        mixBus->group(lastGroupIdx).roleData(lastRole).clear();
}

void HeavyMixMasterProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numChannels = std::min(2, buffer.getNumChannels());
    const int numSamples  = buffer.getNumSamples();
    if (numChannels == 0 || numSamples == 0) return;

    const int roleInt = std::clamp(
        static_cast<int>(std::round(apvts.getRawParameterValue("role")->load())),
        0, static_cast<int>(TrackRole::Count) - 1);
    const auto role = static_cast<TrackRole>(roleInt);

    const int groupIdx = std::clamp(
        static_cast<int>(std::round(apvts.getRawParameterValue("mixGroup")->load())),
        0, static_cast<int>(kNumGroups) - 1);

    const int osMode = std::clamp(
        static_cast<int>(std::round(apvts.getRawParameterValue("oversampling")->load())), 0, 2);

    if (role != lastRole || groupIdx != lastGroupIdx)
    {
        if (lastRole != TrackRole::MasterHub && lastRole < TrackRole::Count)
            mixBus->group(lastGroupIdx).roleData(lastRole).clear();
        resetAllFilters();
        lastRole     = role;
        lastGroupIdx = groupIdx;
        updateOversamplingState(role, osMode);
    }
    else if (role == TrackRole::MasterHub && osMode != lastOsMode)
    {
        updateOversamplingState(role, osMode);
    }

    auto& grp = mixBus->group(groupIdx);
    const float dtMs = 1000.0f * static_cast<float>(numSamples) / static_cast<float>(std::max(8000.0, currentSampleRate));

    // =========================================================================
    // 1. MASTER HUB
    // =========================================================================
    if (role == TrackRole::MasterHub)
    {
        const uint32_t tick = grp.masterTick.fetch_add(1, std::memory_order_relaxed) + 1;

        grp.conflictClear.store(apvts.getRawParameterValue("conflictClear")->load(), std::memory_order_relaxed);
        grp.sensitivityDb.store(apvts.getRawParameterValue("sensitivityDb")->load(), std::memory_order_relaxed);
        grp.palmMuteTight.store(apvts.getRawParameterValue("palmMuteTight")->load(), std::memory_order_relaxed);
        grp.drumsFocus.store(apvts.getRawParameterValue("drumsFocus")->load(),       std::memory_order_relaxed);
        grp.bassFocus.store(apvts.getRawParameterValue("bassFocus")->load(),         std::memory_order_relaxed);
        grp.riff1Focus.store(apvts.getRawParameterValue("riff1Focus")->load(),       std::memory_order_relaxed);
        grp.riff2Focus.store(apvts.getRawParameterValue("riff2Focus")->load(),       std::memory_order_relaxed);
        grp.soloFocus.store(apvts.getRawParameterValue("soloFocus")->load(),         std::memory_order_relaxed);
        grp.vocalsFocus.store(apvts.getRawParameterValue("vocalsFocus")->load(),     std::memory_order_relaxed);
        grp.synthFocus.store(apvts.getRawParameterValue("synthFocus")->load(),       std::memory_order_relaxed);

        const bool msOn       = apvts.getRawParameterValue("msDucking")->load() > 0.5f;
        const bool cleanOn    = apvts.getRawParameterValue("autoCleanup")->load() > 0.5f;
        const bool autoRmsOn  = apvts.getRawParameterValue("autoRmsNorm")->load() > 0.5f;
        const bool autoLvlOn  = apvts.getRawParameterValue("autoLevel")->load() > 0.5f;
        const bool matchBypOn = apvts.getRawParameterValue("matchBypass")->load() > 0.5f;
        const bool bypassOn   = apvts.getRawParameterValue("globalBypass")->load() > 0.5f;

        grp.msDucking.store(msOn,          std::memory_order_relaxed);
        grp.autoCleanup.store(cleanOn,     std::memory_order_relaxed);
        grp.autoRmsNorm.store(autoRmsOn,   std::memory_order_relaxed);
        grp.autoLevel.store(autoLvlOn,     std::memory_order_relaxed);
        grp.globalBypass.store(bypassOn,   std::memory_order_relaxed);

        const int presetIdx = std::clamp(
            static_cast<int>(std::round(apvts.getRawParameterValue("preset")->load())),
            0, static_cast<int>(kGenrePresets.size()) - 1);
        const auto& preset = kGenrePresets[static_cast<size_t>(presetIdx)];

        grp.attackMs.store(preset.attackMs,   std::memory_order_relaxed);
        grp.releaseMs.store(preset.releaseMs, std::memory_order_relaxed);
        grp.qScale.store(preset.qScale,       std::memory_order_relaxed);

        for (size_t r = 1; r < kNumRoles; ++r)
        {
            auto& chData = grp.channels[r];
            const uint32_t age = tick - chData.lastTick.load(std::memory_order_relaxed);
            if (age > 6)
                chData.decay(0.75f);
        }

        const auto& fullB  = grp.bandsFor(TrackRole::FullDrums);
        const auto& kickB  = grp.bandsFor(TrackRole::Kick);
        const auto& snareB = grp.bandsFor(TrackRole::Snare);
        const auto& tomsB  = grp.bandsFor(TrackRole::Toms);
        const auto& ohB    = grp.bandsFor(TrackRole::Overheads);
        const auto& bassB  = grp.bandsFor(TrackRole::Bass);
        const auto& r1B    = grp.bandsFor(TrackRole::RiffGuitar1);
        const auto& r2B    = grp.bandsFor(TrackRole::RiffGuitar2);
        const auto& soloB  = grp.bandsFor(TrackRole::SoloGuitar);
        const auto& vocB   = grp.bandsFor(TrackRole::Vocals);
        const auto& synB   = grp.bandsFor(TrackRole::SynthFX);

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            const float fd = fullB[b].load(std::memory_order_relaxed);
            const float k  = std::max(kickB[b].load(std::memory_order_relaxed),  fd);
            const float s  = std::max(snareB[b].load(std::memory_order_relaxed), fd);
            const float tm = tomsB[b].load(std::memory_order_relaxed);
            const float oh = std::max(ohB[b].load(std::memory_order_relaxed),    fd * 0.8f);
            const float bs = bassB[b].load(std::memory_order_relaxed);
            const float r1 = r1B[b].load(std::memory_order_relaxed);
            const float r2 = r2B[b].load(std::memory_order_relaxed);
            const float sl = soloB[b].load(std::memory_order_relaxed);
            const float v  = vocB[b].load(std::memory_order_relaxed);
            const float sy = synB[b].load(std::memory_order_relaxed);

            const float riffs = std::max(r1, r2);
            const float clash = std::max({
                std::sqrt(k * bs),
                std::sqrt(s * riffs),
                std::sqrt(tm * std::max(riffs, bs)),
                std::sqrt(oh * riffs) * 0.85f,
                std::sqrt(bs * riffs),
                std::sqrt(r1 * r2) * 0.85f,
                std::sqrt(riffs * sl),
                std::sqrt(std::max({ riffs, sl, sy }) * v),
                std::sqrt(riffs * sy) * 0.85f
            });
            grp.conflictMap[b].store(std::clamp(clash, 0.0f, 1.0f), std::memory_order_relaxed);
        }

        if (lufsResetRequested.exchange(false, std::memory_order_relaxed))
            lufsMeter.resetIntegrated();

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
        const float blockInRms = std::sqrt(inSq / static_cast<float>(numSamples));

        const float ceiling = apvts.getRawParameterValue("masterCeiling")->load();

        if (!bypassOn)
        {
            // 1) Low-End Mono Maker (24 dB/oct Side HPF)
            const float monoHz = apvts.getRawParameterValue("monoBassHz")->load();
            monoMaker.setCutoff(monoHz);
            monoMaker.processStereo(chL, chR, numSamples);

            // 2) Master Glue + Soft Clipper + True-Peak Limiter (с 1x / 2x / 4x Oversampling)
            const float punch  = apvts.getRawParameterValue("masterPunch")->load();
            const bool limOn   = apvts.getRawParameterValue("limiterOn")->load() > 0.5f;
            const float limDrv = apvts.getRawParameterValue("limiterDrive")->load();

            juce::dsp::Oversampling<float>* activeOs = nullptr;
            if (static_cast<size_t>(numChannels) == osChannels)
            {
                if (osMode == 1 && os2x) activeOs = os2x.get();
                else if (osMode == 2 && os4x) activeOs = os4x.get();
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
                truePeakLimiter.processStereo(osL, osR, osN, limDrv, ceiling, limOn);

                activeOs->processSamplesDown(ioBlock);

                if (limOn)
                    TruePeakLimiter::clampSafetyCeiling(chL, chR, numSamples, ceiling);
            }
            else
            {
                masterClipper.processStereo(chL, chR, numSamples, punch, ceiling);
                truePeakLimiter.processStereo(chL, chR, numSamples, limDrv, ceiling, limOn);
            }

            masterGlueGrDb.store(masterClipper.getLastGlueGrDb(), std::memory_order_relaxed);
            masterLimiterGrDb.store(truePeakLimiter.getLastLimiterGrDb(), std::memory_order_relaxed);

            // Обновляем коэффициент выравнивания громкости для Loudness-Matched A/B
            float outSq = 0.0f;
            for (int i = 0; i < numSamples; ++i)
            {
                const float l = chL[i];
                const float r = (chR != nullptr) ? chR[i] : l;
                outSq += 0.5f * (l * l + r * r);
            }
            const float blockOutRms = std::sqrt(outSq / static_cast<float>(numSamples));

            if (blockInRms > 0.005f && blockOutRms > 0.005f)
            {
                const float rmsCoeff = 1.0f - std::exp(-dtMs / 500.0f);
                preMasterRms  += rmsCoeff * (blockInRms  - preMasterRms);
                postMasterRms += rmsCoeff * (blockOutRms - postMasterRms);
                matchedBypassGain = std::clamp(postMasterRms / std::max(1.0e-4f, preMasterRms), 0.25f, 4.0f);
            }
            smoothBypassGain = 1.0f;
            masterMatchedGainDb.store(20.0f * std::log10(std::max(1.0e-4f, matchedBypassGain)), std::memory_order_relaxed);
        }
        else
        {
            masterGlueGrDb.store(0.0f, std::memory_order_relaxed);
            masterLimiterGrDb.store(0.0f, std::memory_order_relaxed);

            // Loudness-Matched A/B: выравниваем громкость сухого сигнала к громкости обработанного
            const float targetGain = matchBypOn ? matchedBypassGain : 1.0f;
            const float gainStep   = (targetGain - smoothBypassGain) / static_cast<float>(numSamples);
            const float safeLim    = std::pow(10.0f, -0.1f / 20.0f);

            float g = smoothBypassGain;
            for (int i = 0; i < numSamples; ++i)
            {
                g += gainStep;
                chL[i] = std::clamp(chL[i] * g, -safeLim, safeLim);
                if (chR != nullptr)
                    chR[i] = std::clamp(chR[i] * g, -safeLim, safeLim);
            }
            smoothBypassGain = targetGain;
            masterMatchedGainDb.store(matchBypOn ? (20.0f * std::log10(std::max(1.0e-4f, matchedBypassGain))) : 0.0f,
                                      std::memory_order_relaxed);
        }

        // 3) Измерители Master Hub: LUFS, True Peak, Phase Correlation и Tonal Balance спектр
        lufsMeter.processStereo(chL, chR, numSamples);
        masterShortTermLufs.store(lufsMeter.getShortTermLufs(),   std::memory_order_relaxed);
        masterIntegratedLufs.store(lufsMeter.getIntegratedLufs(), std::memory_order_relaxed);
        masterTruePeakDb.store(lufsMeter.getTruePeakDb(),         std::memory_order_relaxed);

        phaseMeter.processStereo(chL, chR, numSamples);
        masterPhaseFull.store(phaseMeter.getFullCorrelation(), std::memory_order_relaxed);
        masterPhaseLow.store(phaseMeter.getLowCorrelation(),   std::memory_order_relaxed);

        bool masterSpecUpd = false;
        for (int i = 0; i < numSamples; ++i)
        {
            const float mono = (chR != nullptr) ? 0.5f * (chL[i] + chR[i]) : chL[i];
            if (analyzer.pushSample(mono, false))
                masterSpecUpd = true;
        }
        if (masterSpecUpd)
        {
            const auto& dbBands = analyzer.getBandDb();
            float meanDb = 0.0f;
            for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
                meanDb += dbBands[b];
            meanDb /= static_cast<float>(kNumBands);

            for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
            {
                const float rel = (meanDb < -62.0f) ? -20.0f : (dbBands[b] - meanDb);
                masterTonalRelDb[b].store(rel, std::memory_order_relaxed);
            }
        }

        currentGainReductionDb.store(0.0f, std::memory_order_relaxed);
        activeConflictFreqHz.store(0.0f, std::memory_order_relaxed);
        return;
    }

    // =========================================================================
    // 2. SATELLITE: Огибающая + Parseval dB FFT + публикация в шину группы
    // =========================================================================
    float blockPeak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        blockPeak = std::max(blockPeak, buffer.getMagnitude(ch, 0, numSamples));

    const float attMs    = std::max(0.5f, grp.attackMs.load(std::memory_order_relaxed));
    const float relMs    = std::max(5.0f, grp.releaseMs.load(std::memory_order_relaxed));
    const float tauMs    = (blockPeak > envFollower) ? attMs : relMs;
    const float envCoeff = 1.0f - std::exp(-dtMs / tauMs);

    envFollower += envCoeff * (blockPeak - envFollower);
    currentInputLevel.store(envFollower, std::memory_order_relaxed);

    const bool autoRms = grp.autoRmsNorm.load(std::memory_order_relaxed);
    const float* r0 = buffer.getReadPointer(0);
    const float* r1 = (numChannels > 1) ? buffer.getReadPointer(1) : r0;
    bool spectrumUpdated = false;

    for (int i = 0; i < numSamples; ++i)
    {
        if (analyzer.pushSample(0.5f * (r0[i] + r1[i]), autoRms))
            spectrumUpdated = true;
    }

    auto& myChannel = grp.roleData(role);
    myChannel.lastTick.store(grp.masterTick.load(std::memory_order_relaxed), std::memory_order_relaxed);
    myChannel.active.store(true, std::memory_order_relaxed);
    myChannel.env.store(envFollower, std::memory_order_relaxed);

    if (spectrumUpdated)
    {
        const auto& bands = analyzer.getBands();
        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            myChannel.bands[b].store(bands[b], std::memory_order_relaxed);
            localSpectrum[b].store(bands[b], std::memory_order_relaxed);
        }
    }

    const bool localBypass  = apvts.getRawParameterValue("localBypass")->load() > 0.5f;
    const bool globalBypass = grp.globalBypass.load(std::memory_order_relaxed);

    if (globalBypass || localBypass)
    {
        currentGainReductionDb.store(0.0f, std::memory_order_relaxed);
        currentPalmMuteGrDb.store(0.0f, std::memory_order_relaxed);
        currentDrumDeltaDb.store(0.0f, std::memory_order_relaxed);
        currentAutoLevelDb.store(0.0f, std::memory_order_relaxed);
        myChannel.duckGrDb.store(0.0f, std::memory_order_relaxed);
        return;
    }

    // =========================================================================
    // 3. Auto HPF / LPF (гигиена спектра по ролям)
    // =========================================================================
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

    const float sensDb    = grp.sensitivityDb.load(std::memory_order_relaxed);
    const float sensScale = std::pow(10.0f, sensDb / 20.0f);

    // =========================================================================
    // 3B. Транзиент-шейпер (Punch / Tail) на барабанных спутниках
    // =========================================================================
    if (isDrumPunchRole(role))
    {
        const float punchVal = apvts.getRawParameterValue("drumPunch")->load();
        const float tailVal  = apvts.getRawParameterValue("drumTail")->load();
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
    const bool deltaSolo = apvts.getRawParameterValue("deltaSolo")->load() > 0.5f;

    if (isRiffRole(role) && !deltaSolo)
    {
        const float pmAmount = grp.palmMuteTight.load(std::memory_order_relaxed)
                             * apvts.getRawParameterValue("localPmTrim")->load();
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;
        palmMuteTightener.process(chL, chR, numSamples, pmAmount, sensScale);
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
                            const std::array<float, kNumBands>& victim,
                            size_t minBand, size_t maxBand) -> std::pair<float, float>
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
        return { kBandCentersHz[bestBand], std::sqrt(maxScore) };
    };

    auto findPeakClashDual = [](const std::array<std::atomic<float>, kNumBands>& aggA,
                                const std::array<std::atomic<float>, kNumBands>& aggB,
                                const std::array<float, kNumBands>& victim,
                                size_t minBand, size_t maxBand) -> std::pair<float, float>
    {
        size_t bestBand = minBand;
        float maxScore = 0.0f;
        for (size_t b = minBand; b <= maxBand; ++b)
        {
            const float a = std::max(aggA[b].load(std::memory_order_relaxed),
                                     aggB[b].load(std::memory_order_relaxed));
            const float score = a * victim[b];
            if (score > maxScore)
            {
                maxScore = score;
                bestBand = b;
            }
        }
        return { kBandCentersHz[bestBand], std::sqrt(maxScore) };
    };

    const float clearAmount = grp.conflictClear.load(std::memory_order_relaxed);
    const float duckTrim    = apvts.getRawParameterValue("duckTrim")->load();
    const float effClear    = clearAmount * duckTrim;

    const float drumsFoc    = grp.drumsFocus.load(std::memory_order_relaxed);
    const float bassFoc     = grp.bassFocus.load(std::memory_order_relaxed);
    const float riff1Foc    = grp.riff1Focus.load(std::memory_order_relaxed);
    const float riff2Foc    = grp.riff2Focus.load(std::memory_order_relaxed);
    const float soloFoc     = grp.soloFocus.load(std::memory_order_relaxed);
    const float vocalsFoc   = grp.vocalsFocus.load(std::memory_order_relaxed);
    const float synthFoc    = grp.synthFocus.load(std::memory_order_relaxed);
    const float qScale      = grp.qScale.load(std::memory_order_relaxed);
    const bool  msEnabled   = grp.msDucking.load(std::memory_order_relaxed);
    const auto& myBands     = analyzer.getBands();
    const auto& fullDrumsB  = grp.bandsFor(TrackRole::FullDrums);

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
    int activeBands   = 0;
    bool useMidSide   = false;

    if (role == TrackRole::Bass)
    {
        auto [kickHz, kickE] = findPeakClashDual(grp.bandsFor(TrackRole::Kick), fullDrumsB, myBands, 0, 3);
        auto [tomsHz, tomsE] = findPeakClash(grp.bandsFor(TrackRole::Toms), myBands, 2, 5);
        const float dominance = std::clamp(drumsFoc - bassFoc + 0.55f, 0.0f, 1.0f);

        smoothFreq1Hz += freqSmooth * (kickHz - smoothFreq1Hz);
        smoothFreq2Hz += freqSmooth * (tomsHz - smoothFreq2Hz);

        targetGr1Db = -13.0f * effClear * dominance * std::min(1.0f, kickE * 1.35f * sensScale);
        targetGr2Db =  -8.0f * effClear * dominance * std::min(1.0f, tomsE * 1.25f * sensScale);
        smoothGr(smoothGr1Db, targetGr1Db);
        smoothGr(smoothGr2Db, targetGr2Db);

        activeConflictFreqHz.store((smoothGr1Db <= smoothGr2Db) ? smoothFreq1Hz : smoothFreq2Hz, std::memory_order_relaxed);
        activeBands = 2;

        for (size_t ch = 0; ch < static_cast<size_t>(numChannels); ++ch)
        {
            band1Filters[ch].setParameters(smoothFreq1Hz, 1.15f * qScale, smoothGr1Db);
            band2Filters[ch].setParameters(smoothFreq2Hz, 1.50f * qScale, smoothGr2Db);
        }
    }
    else if (role == TrackRole::RiffGuitar1 || role == TrackRole::RiffGuitar2)
    {
        const bool isRiff1 = (role == TrackRole::RiffGuitar1);
        const float myFocus    = isRiff1 ? riff1Foc : riff2Foc;
        const float otherFocus = isRiff1 ? riff2Foc : riff1Foc;
        const auto& otherRiff  = grp.bandsFor(isRiff1 ? TrackRole::RiffGuitar2 : TrackRole::RiffGuitar1);

        const float drumDom  = std::clamp(drumsFoc   - myFocus + 0.55f, 0.0f, 1.0f);
        const float bassDom  = std::clamp(bassFoc    - myFocus + 0.50f, 0.0f, 1.0f);
        const float soloDom  = std::clamp(soloFoc    - myFocus + 0.55f, 0.0f, 1.0f);
        const float vocalDom = std::clamp(vocalsFoc  - myFocus + 0.55f, 0.0f, 1.0f);
        const float riffDom  = std::clamp((otherFocus - myFocus) * 1.4f, 0.0f, 1.0f);
        const float synthDom = std::clamp((synthFoc   - myFocus) * 1.2f, 0.0f, 1.0f);

        auto [snareLowHz, snareLowE] = findPeakClashDual(grp.bandsFor(TrackRole::Snare), fullDrumsB, myBands, 4, 7);
        auto [tomsLowHz,  tomsLowE]  = findPeakClash(grp.bandsFor(TrackRole::Toms), myBands, 3, 6);
        auto [bassMidHz,  bassMidE]  = findPeakClash(grp.bandsFor(TrackRole::Bass), myBands, 4, 7);

        float freq1   = snareLowHz;
        float energy1 = snareLowE * drumDom;
        if (tomsLowE * drumDom > energy1) { freq1 = tomsLowHz; energy1 = tomsLowE * drumDom; }
        if (bassMidE * bassDom > energy1) { freq1 = bassMidHz; energy1 = bassMidE * bassDom; }

        auto [soloHz,  soloE]  = findPeakClash(grp.bandsFor(TrackRole::SoloGuitar), myBands, 8, 12);
        auto [vocHz,   vocE]   = findPeakClash(grp.bandsFor(TrackRole::Vocals),     myBands, 8, 12);
        auto [otherHz, otherE] = findPeakClash(otherRiff,                           myBands, 6, 12);
        auto [synHz,   synE]   = findPeakClash(grp.bandsFor(TrackRole::SynthFX),    myBands, 8, 13);

        float freq2   = soloHz;
        float energy2 = soloE * soloDom;
        if (vocE * vocalDom  > energy2) { freq2 = vocHz;   energy2 = vocE * vocalDom; }
        if (otherE * riffDom > energy2) { freq2 = otherHz; energy2 = otherE * riffDom; }
        if (synE * synthDom  > energy2) { freq2 = synHz;   energy2 = synE * synthDom; }

        auto [snareHiHz, snareHiE] = findPeakClashDual(grp.bandsFor(TrackRole::Snare), fullDrumsB, myBands, 11, 14);
        auto [soloHiHz,  soloHiE]  = findPeakClash(grp.bandsFor(TrackRole::SoloGuitar), myBands, 11, 14);
        auto [ohHiHz,    ohHiE]    = findPeakClashDual(grp.bandsFor(TrackRole::Overheads), fullDrumsB, myBands, 13, 15);

        float freq3   = snareHiHz;
        float energy3 = snareHiE * drumDom;
        if (soloHiE * soloDom > energy3)        { freq3 = soloHiHz; energy3 = soloHiE * soloDom; }
        if (ohHiE * drumDom * 0.85f > energy3)  { freq3 = ohHiHz;   energy3 = ohHiE * drumDom * 0.85f; }

        smoothFreq1Hz += freqSmooth * (freq1 - smoothFreq1Hz);
        smoothFreq2Hz += freqSmooth * (freq2 - smoothFreq2Hz);
        smoothFreq3Hz += freqSmooth * (freq3 - smoothFreq3Hz);

        targetGr1Db = -10.5f * effClear * std::min(1.0f, energy1 * 1.40f * sensScale);
        targetGr2Db =  -9.5f * effClear * std::min(1.0f, energy2 * 1.40f * sensScale);
        targetGr3Db =  -8.5f * effClear * std::min(1.0f, energy3 * 1.35f * sensScale);

        smoothGr(smoothGr1Db, targetGr1Db);
        smoothGr(smoothGr2Db, targetGr2Db);
        smoothGr(smoothGr3Db, targetGr3Db);

        activeBands = 3;
        useMidSide  = (msEnabled && numChannels == 2);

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
        float deepestGr    = smoothGr1Db;
        if (smoothGr2Db < deepestGr) { deepestGr = smoothGr2Db; dominantFreq = smoothFreq2Hz; }
        if (smoothGr3Db < deepestGr) { dominantFreq = smoothFreq3Hz; }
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
        const float drumDom  = std::clamp(drumsFoc  - soloFoc + 0.40f, 0.0f, 1.0f);

        auto [vocHz,   vocE]   = findPeakClash(grp.bandsFor(TrackRole::Vocals), myBands, 9, 13);
        auto [snareHz, snareE] = findPeakClashDual(grp.bandsFor(TrackRole::Snare), fullDrumsB, myBands, 10, 14);

        smoothFreq1Hz += freqSmooth * (vocHz   - smoothFreq1Hz);
        smoothFreq2Hz += freqSmooth * (snareHz - smoothFreq2Hz);

        targetGr1Db = -8.0f * effClear * vocalDom * std::min(1.0f, vocE   * 1.35f * sensScale);
        targetGr2Db = -6.0f * effClear * drumDom  * std::min(1.0f, snareE * 1.25f * sensScale);
        smoothGr(smoothGr1Db, targetGr1Db);
        smoothGr(smoothGr2Db, targetGr2Db);

        activeBands = 2;
        useMidSide  = (msEnabled && numChannels == 2);

        if (useMidSide != lastUseMidSide)
        {
            for (size_t ch = 0; ch < 2; ++ch)
            {
                band1Filters[ch].reset();
                band2Filters[ch].reset();
            }
            lastUseMidSide = useMidSide;
        }

        activeConflictFreqHz.store((smoothGr1Db <= smoothGr2Db) ? smoothFreq1Hz : smoothFreq2Hz, std::memory_order_relaxed);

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
        const float soloDom  = std::clamp(soloFoc   - synthFoc + 0.50f, 0.0f, 1.0f);
        const float riffDom  = std::clamp(std::max(riff1Foc, riff2Foc) - synthFoc + 0.50f, 0.0f, 1.0f);
        const float drumDom  = std::clamp(drumsFoc  - synthFoc + 0.50f, 0.0f, 1.0f);

        auto [vocHz, vocE]     = findPeakClash(grp.bandsFor(TrackRole::Vocals),     myBands, 8, 13);
        auto [soloHz, soloE]   = findPeakClash(grp.bandsFor(TrackRole::SoloGuitar), myBands, 8, 13);
        auto [r1Hz, r1E]       = findPeakClashDual(grp.bandsFor(TrackRole::RiffGuitar1), grp.bandsFor(TrackRole::RiffGuitar2), myBands, 5, 11);
        auto [snareHz, snareE] = findPeakClashDual(grp.bandsFor(TrackRole::Snare), fullDrumsB, myBands, 4, 8);

        const float freq1   = (vocE * vocalDom >= soloE * soloDom) ? vocHz : soloHz;
        const float energy1 = std::max(vocE * vocalDom, soloE * soloDom);
        const float freq2   = (r1E * riffDom >= snareE * drumDom) ? r1Hz : snareHz;
        const float energy2 = std::max(r1E * riffDom, snareE * drumDom);

        smoothFreq1Hz += freqSmooth * (freq1 - smoothFreq1Hz);
        smoothFreq2Hz += freqSmooth * (freq2 - smoothFreq2Hz);

        targetGr1Db = -10.0f * effClear * std::min(1.0f, energy1 * 1.40f * sensScale);
        targetGr2Db =  -8.5f * effClear * std::min(1.0f, energy2 * 1.35f * sensScale);
        smoothGr(smoothGr1Db, targetGr1Db);
        smoothGr(smoothGr2Db, targetGr2Db);

        activeBands = 2;
        useMidSide  = (msEnabled && numChannels == 2);

        activeConflictFreqHz.store((smoothGr1Db <= smoothGr2Db) ? smoothFreq1Hz : smoothFreq2Hz, std::memory_order_relaxed);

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
    const float autoLevelDb = grp.autoLevel.load(std::memory_order_relaxed)
        ? ((grp.focusForRole(role) - 0.5f) * 6.0f)
        : 0.0f;
    currentAutoLevelDb.store(autoLevelDb, std::memory_order_relaxed);

    const float localTrimDb = apvts.getRawParameterValue("outputTrimDb")->load();
    const float targetGain  = deltaSolo ? 1.0f : std::pow(10.0f, (autoLevelDb + localTrimDb) / 20.0f);
    const float gainStep    = (targetGain - smoothOutGain) / static_cast<float>(numSamples);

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
                    if (activeBands >= 2) s = band2Filters[c].processSample(s);
                    if (activeBands >= 3) s = band3Filters[c].processSample(s);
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

    const float maxGr = std::min({ smoothGr1Db, smoothGr2Db, smoothGr3Db });
    smoothGrDb += 0.35f * (maxGr - smoothGrDb);
    currentGainReductionDb.store(smoothGrDb, std::memory_order_relaxed);
    myChannel.duckGrDb.store(smoothGrDb, std::memory_order_relaxed);
}

bool HeavyMixMasterProcessor::saveUserPreset(const juce::File& targetFile) const
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (!xml) return false;
    return xml->writeTo(targetFile);
}

bool HeavyMixMasterProcessor::loadUserPreset(const juce::File& sourceFile)
{
    std::unique_ptr<juce::XmlElement> xml(juce::XmlDocument::parse(sourceFile));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return false;

    // Сохраняем текущие роль и группу, чтобы пресет не сбивал назначение дорожки
    const float curRole  = apvts.getRawParameterValue("role")->load();
    const float curGroup = apvts.getRawParameterValue("mixGroup")->load();

    apvts.replaceState(juce::ValueTree::fromXml(*xml));

    if (auto* p = apvts.getParameter("role"))
        p->setValueNotifyingHost(p->convertTo0to1(curRole));
    if (auto* p = apvts.getParameter("mixGroup"))
        p->setValueNotifyingHost(p->convertTo0to1(curGroup));

    return true;
}

juce::AudioProcessorEditor* HeavyMixMasterProcessor::createEditor()
{
    return new HeavyMixMasterEditor(*this);
}

void HeavyMixMasterProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void HeavyMixMasterProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HeavyMixMasterProcessor();
}
