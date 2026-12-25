#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "SharedMixBus.h"
#include "DynamicPeakFilter.h"
#include "CleanupFilter.h"
#include "MonoMaker.h"
#include "MasterGlueClipper.h"
#include "TruePeakLimiter.h"
#include "LufsMeter.h"
#include "SpectrumAnalyzer.h"
#include <array>

class HeavyMixMasterProcessor : public juce::AudioProcessor
{
public:
    HeavyMixMasterProcessor();
    ~HeavyMixMasterProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "HeavyMixMaster"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void requestLufsReset() noexcept { lufsResetRequested.store(true, std::memory_order_relaxed); }

    juce::AudioProcessorValueTreeState apvts;
    juce::SharedResourcePointer<SharedMixBus> mixBus;

    std::atomic<float> currentGainReductionDb { 0.0f };
    std::atomic<float> currentInputLevel      { 0.0f };
    std::atomic<float> activeConflictFreqHz   { 0.0f };
    std::atomic<float> currentAutoLevelDb     { 0.0f };

    std::atomic<float> masterGlueGrDb         { 0.0f };
    std::atomic<float> masterLimiterGrDb      { 0.0f };
    std::atomic<float> masterShortTermLufs    { -70.0f };
    std::atomic<float> masterIntegratedLufs   { -70.0f };
    std::atomic<float> masterTruePeakDb       { -70.0f };

    std::array<std::atomic<float>, kNumBands> localSpectrum {};

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void resetAllFilters();

    double currentSampleRate = 44100.0;
    float envFollower   = 0.0f;
    float smoothGrDb    = 0.0f;
    float smoothOutGain = 1.0f;

    TrackRole lastRole        = TrackRole::MasterHub;
    int       lastGroupIdx    = 0;
    bool      lastAutoCleanup = false;
    bool      lastUseMidSide  = false;

    std::atomic<bool> lufsResetRequested { false };

    SpectrumAnalyzer  analyzer;
    CleanupFilter     cleanupFilter;
    MonoMaker         monoMaker;
    MasterGlueClipper masterClipper;
    TruePeakLimiter   truePeakLimiter;
    LufsMeter         lufsMeter;

    float smoothFreq1Hz = 210.0f;
    float smoothFreq2Hz = 1400.0f;
    float smoothFreq3Hz = 3200.0f;

    float smoothGr1Db = 0.0f;
    float smoothGr2Db = 0.0f;
    float smoothGr3Db = 0.0f;

    // 3 полосы динамического EQ на каждый канал (L/R или M/S)
    std::array<DynamicPeakFilter, 2> band1Filters;
    std::array<DynamicPeakFilter, 2> band2Filters;
    std::array<DynamicPeakFilter, 2> band3Filters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeavyMixMasterProcessor)
};
