#pragma once
#include "PluginProcessor.h"
#include "HeavyLookAndFeel.h"
#include <memory>

class HeavyMixMasterEditor : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit HeavyMixMasterEditor(HeavyMixMasterProcessor&);
    ~HeavyMixMasterEditor() override;

    void resized() override;

private:
    static constexpr int kBaseWidth  = 820;
    static constexpr int kBaseHeight = 610;

    // Внутренний холст с фиксированными логическими координатами (масштабируется целиком 85/100/120%)
    class ContentView : public juce::Component
    {
    public:
        explicit ContentView(HeavyMixMasterEditor& ownerRef) : owner(ownerRef) {}
        void paint(juce::Graphics& g) override { owner.paintContent(g); }
    private:
        HeavyMixMasterEditor& owner;
    };

    void paintContent(juce::Graphics& g);
    void layoutContent();
    void timerCallback() override;
    void setupSlider(juce::Slider& slider, juce::Label& label, const juce::String& text,
                     double defaultValue, const juce::String& suffix = "",
                     juce::Colour accent = juce::Colour(0xffe04f33));
    void applyPreset(int presetIndex);
    void updateVisibility();
    void updateLocalization();
    void applyZoom();
    void openSavePresetDialog();
    void openLoadPresetDialog();

    HeavyMixMasterProcessor& processorRef;
    HeavyLookAndFeel lookAndFeel;
    ContentView contentView;

    // Шапка
    juce::ComboBox     roleBox;
    juce::ComboBox     groupBox;
    juce::ComboBox     presetBox;
    juce::TextButton   savePresetBtn { "SAVE" };
    juce::TextButton   loadPresetBtn { "LOAD" };
    juce::TextButton   zoomBtn       { "100%" };
    juce::TextButton   langButton    { "EN" };
    juce::ToggleButton bypassToggle  { "A/B BYPASS" };

    // Переключатели Master Hub
    juce::ComboBox     osBox;
    juce::ToggleButton limiterToggle     { "TP Limiter" };
    juce::ToggleButton msToggle          { "M/S Guitars" };
    juce::ToggleButton cleanupToggle     { "Auto HPF/LPF" };
    juce::ToggleButton matchBypassToggle { "Match A/B" };
    juce::ToggleButton autoRmsToggle     { "Auto-RMS" };
    juce::ToggleButton autoLvlToggle     { "Auto-Level" };
    juce::TextButton   resetLufsBtn      { "RST" };
    juce::TextButton   analyzerModeBtn   { "TONAL BAL" };

    // Переключатели Satellite
    juce::ToggleButton localBypassToggle { "LOCAL BYPASS" };
    juce::ToggleButton deltaToggle       { "DELTA (Solo Cut)" };

    // Слайдеры Master Hub (левая колонка)
    juce::Slider clearSlider, sensSlider, palmMuteSlider;
    juce::Label  clearLabel,  sensLabel,  palmMuteLabel;

    juce::Slider drumsSlider, bassSlider, riff1Slider, riff2Slider, soloSlider, vocalsSlider, synthSlider;
    juce::Label  drumsLabel,  bassLabel,  riff1Label,  riff2Label,  soloLabel,  vocalsLabel,  synthLabel;

    // Слайдеры Master Hub (правая колонка)
    juce::Slider monoBassSlider, punchSlider, limDriveSlider, ceilingSlider;
    juce::Label  monoBassLabel,  punchLabel,  limDriveLabel,  ceilingLabel;

    // Слайдеры Satellite
    juce::Slider duckTrimSlider, pmTrimSlider, drumPunchSlider, drumTailSlider, outTrimSlider;
    juce::Label  duckTrimLabel,  pmTrimLabel,  drumPunchLabel,  drumTailLabel,  outTrimLabel;

    using ComboAttach  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttach = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<ComboAttach>  roleAttach, groupAttach, osAttach;
    std::unique_ptr<ButtonAttach> msAttach, cleanupAttach, matchBypassAttach, autoRmsAttach, autoLvlAttach, limiterAttach, bypassAttach;
    std::unique_ptr<ButtonAttach> localBypassAttach, deltaAttach;

    std::unique_ptr<SliderAttach> clearAttach, sensAttach, palmMuteAttach;
    std::unique_ptr<SliderAttach> drumsAttach, bassAttach, riff1Attach, riff2Attach, soloAttach, vocalsAttach, synthAttach;
    std::unique_ptr<SliderAttach> monoBassAttach, punchAttach, limDriveAttach, ceilingAttach;
    std::unique_ptr<SliderAttach> duckTrimAttach, pmTrimAttach, drumPunchAttach, drumTailAttach, outTrimAttach;

    std::unique_ptr<juce::FileChooser> fileChooser;

    TrackRole currentRole   = TrackRole::MasterHub;
    int       lastLang      = -1;
    int       lastZoomIdx   = -1;
    bool      showTonalBal  = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeavyMixMasterEditor)
};
