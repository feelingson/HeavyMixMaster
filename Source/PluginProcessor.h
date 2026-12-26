#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Calibration.h"
#include "Scenes.h"
#include "Diagnostics.h"
#include "Production.h"
#include "Engine.h"
#include "Lookahead.h"
#include "BypassDelay.h"
#include "DynamicPeakFilter.h"
#include "PalmMuteTightener.h"
#include "TransientShaper.h"
#include "PhaseCorrelationMeter.h"
#include "CleanupFilter.h"
#include "MonoMaker.h"
#include "MasterGlueClipper.h"
#include "TruePeakLimiter.h"
#include "LufsMeter.h"
#include "SpectrumAnalyzer.h"
#include <array>
#include <memory>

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
    double getTailLengthSeconds() const override { return .15; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void requestLufsReset() noexcept { lufsResetRequested.store(true, std::memory_order_relaxed); }

    // Пользовательские пресеты (XML): сохраняют баланс и мастер-настройки, не ломая роль и группу
    bool saveUserPreset(const juce::File& targetFile);
    bool loadUserPreset(const juce::File& sourceFile);

    std::atomic<int> auditionEngine{0};
    std::atomic<bool> duplicate{false};
    float gate = 1;
    void gateOutput(juce::AudioBuffer<float>& b, bool silent) noexcept
    {
        float target = silent ? 0.f : 1.f;
        if (gate == target)
        {
            if (silent)
                b.clear();
            return;
        }
        float step = float(1. / (.004 * currentSampleRate));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            gate += std::clamp(target - gate, -step, step);
            for (int c = 0; c < b.getNumChannels(); ++c)
                b.getWritePointer(c)[i] *= gate;
        }
    }
    TrackProperties hostTrack;
    void updateTrackProperties(const TrackProperties& props) override { hostTrack = props; }
    std::atomic<float> cpu{0};
    friend class Studio;
    std::atomic<int> previewGroup{-1}, previewRole{-1};
    std::atomic<float> previewTrim{0}, previewBase{0}, previewEQ{0};
    std::atomic<float> drivePreview{-1}, driveBase{0};
    std::atomic<int> listenMode{0};
    std::atomic<unsigned> framesSeen{0};
    juce::String channelId = juce::Uuid().toString();
    std::array<std::atomic<float>, 16> correction{};
    studio::Chain chain;
    float value(const char* id) { return apvts.getRawParameterValue(id)->load(); }
    Calibration calibration;
    diagnostic::Display metrics, refMetrics;
    std::atomic<bool> refMeasured{false};
    std::atomic<uint32_t> stateVersion{0};
    static constexpr std::array<const char*, 9> calIds{"sensitivityDb", "conflictClear", "drumsFocus",
                                                       "bassFocus",     "riff1Focus",    "riff2Focus",
                                                       "soloFocus",     "vocalsFocus",   "synthFocus"};
    std::array<float, 9> before{}, after{};
    std::array<bool, 9> locked{};
    uint32_t calVersion = 0;
    bool comparing = false, committed = false, previewReady = false;
    // Called only by the editor / host-state path, never by processBlock.
    int groupScene(size_t index, bool store);
    int storedCount(size_t index) const;
    void requestCalibration();
    bool proposalValid();
    void applyProposal(bool useNew, bool commit);
    void cancelProposal();
    std::atomic<float> palmCenter{155}, fizzCut{0};
    std::atomic<int> trigger{0};
    std::atomic<bool> slotFull{false};
    std::array<std::atomic<float>, kNumBands> reference{};
    std::atomic<bool> hasReference{false};
    void setReference(const std::array<float, kNumBands>&);
    void writeReference(juce::XmlElement&) const;
    juce::AudioProcessorValueTreeState apvts;
    juce::SharedResourcePointer<SharedMixBus> mixBus;

    std::atomic<float> currentGainReductionDb{0.0f};
    std::atomic<float> currentPalmMuteGrDb{0.0f};
    std::atomic<float> currentDrumDeltaDb{0.0f};
    std::atomic<float> currentInputLevel{0.0f};
    std::atomic<float> activeConflictFreqHz{0.0f};
    std::atomic<float> currentAutoLevelDb{0.0f};

    std::atomic<float> masterGlueGrDb{0.0f};
    std::atomic<float> masterLimiterGrDb{0.0f};
    std::atomic<float> masterShortTermLufs{-70.0f};
    std::atomic<float> masterIntegratedLufs{-70.0f};
    std::atomic<float> masterTruePeakDb{-70.0f};
    std::atomic<float> masterPhaseFull{1.0f};
    std::atomic<float> masterPhaseLow{1.0f};
    std::atomic<float> masterMatchedGainDb{0.0f};

    std::array<std::atomic<float>, kNumBands> localSpectrum{};
    std::array<std::atomic<float>, kNumBands> masterTonalRelDb{};

  private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    struct GroupEditors
    {
        juce::CriticalSection guard;
        std::vector<HeavyMixMasterProcessor*> processors;
    };
    juce::SharedResourcePointer<GroupEditors> editors;
    mutable juce::CriticalSection sceneGuard;
    scenes::Bank bank;
    diagnostic::Monitor monitor;
    int overloadHold = 0;
    void resetAllFilters();
    bool restoreParameters(const juce::XmlElement&, bool keepRouting);
    void detachBus();
    void processChunks(juce::AudioBuffer<float>&, bool);
    void processChunk(juce::AudioBuffer<float>&, bool);
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioBuffer<float> dry;
    BypassDelay bypassDelay;
    bool published = false;
    float dryMix = -1, fastHit = 0;
    safety::Transport transport;
    bool satelliteBypassed = false;
    void updateOversamplingState(TrackRole role, int osMode, int quality);
    SatelliteSlot* slot = nullptr;
    uint32_t slotId = 0;
    int lastQuality = -1;
    Lookahead ahead;
    production::Kick kick;
    production::Tone tone;
    engine::Unit engineUnit;
    std::array<std::atomic<float>*, engine::count> engineParams{};
    double hostTempo = 0;
    std::array<std::atomic<float>*, production::toolCount> toolParams{};
    std::array<float, production::toolCount> knobs{};
    metal::Bass bass;
    metal::Fizz fizz;
    metal::Width width;
    std::array<int, 3> sources{};

    double currentSampleRate = 44100.0;
    float envFollower = 0.0f;
    float smoothGrDb = 0.0f;
    float smoothOutGain = 1.0f;

    // Loudness-Matched A/B Bypass
    float preMasterRms = 0.1f;
    float postMasterRms = 0.1f;
    float matchedBypassGain = 1.0f;
    float smoothBypassGain = 1.0f;

    TrackRole lastRole = TrackRole::MasterHub;
    int lastGroupIdx = 0;
    int lastOsMode = -1;
    bool lastAutoCleanup = false;
    bool lastUseMidSide = false;

    std::atomic<bool> lufsResetRequested{false};

    SpectrumAnalyzer analyzer;
    CleanupFilter cleanupFilter;
    PalmMuteTightener palmMuteTightener;
    TransientShaper transientShaper;
    PhaseCorrelationMeter phaseMeter;
    MonoMaker monoMaker;
    MasterGlueClipper masterClipper;
    TruePeakLimiter truePeakLimiter;
    LufsMeter lufsMeter;

    size_t osChannels = 2;
    std::unique_ptr<juce::dsp::Oversampling<float>> os2x;
    std::unique_ptr<juce::dsp::Oversampling<float>> os4x;

    float smoothFreq1Hz = 210.0f;
    float smoothFreq2Hz = 1400.0f;
    float smoothFreq3Hz = 3200.0f;

    float smoothGr1Db = 0.0f;
    float smoothGr2Db = 0.0f;
    float smoothGr3Db = 0.0f;

    std::array<DynamicPeakFilter, 2> band1Filters;
    std::array<DynamicPeakFilter, 2> band2Filters;
    std::array<DynamicPeakFilter, 2> band3Filters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeavyMixMasterProcessor)
};
