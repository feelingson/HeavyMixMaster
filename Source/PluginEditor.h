#pragma once
#include "PluginProcessor.h"
#include "HeavyLookAndFeel.h"

class HeavyMixMasterEditor : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit HeavyMixMasterEditor(HeavyMixMasterProcessor&);
    ~HeavyMixMasterEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupSlider(juce::Slider& slider, juce::Label& label, const juce::String& text,
                     const juce::String& suffix = "", juce::Colour accent = juce::Colour(0xffe04f33));
    void applyPreset(int presetIndex);
    void updateVisibility();
    void updateLocalization();

    HeavyMixMasterProcessor& processorRef;
    HeavyLookAndFeel lookAndFeel;

    // Шапка
    juce::ComboBox   roleBox;
    juce::ComboBox   groupBox;
    juce::ComboBox   presetBox;
    juce::TextButton langButton      { "EN" };
    juce::ToggleButton bypassToggle  { "A/B BYPASS" };

    // Переключатели Master Hub
    juce::ToggleButton msToggle      { "M/S Guitars" };
    juce::ToggleButton cleanupToggle { "Auto HPF/LPF" };
    juce::ToggleButton autoRmsToggle { "Auto-RMS" };
    juce::ToggleButton autoLvlToggle { "Auto-Level" };
    juce::ToggleButton limiterToggle { "TP Limiter" };
    juce::TextButton   resetLufsBtn  { "RST" };

    // Переключатели Satellite
    juce::ToggleButton localBypassToggle { "LOCAL BYPASS" };
    juce::ToggleButton deltaToggle       { "DELTA (Solo Conflict)" };

    // Слайдеры Master Hub (Левая колонка — баланс и калибровка)
    juce::Slider clearSlider, sensSlider;
    juce::Label  clearLabel,  sensLabel;

    juce::Slider drumsSlider, bassSlider, riff1Slider, riff2Slider, soloSlider, vocalsSlider, synthSlider;
    juce::Label  drumsLabel,  bassLabel,  riff1Label,  riff2Label,  soloLabel,  vocalsLabel,  synthLabel;

    // Слайдеры Master Hub (Правая колонка — Master Bus)
    juce::Slider monoBassSlider, punchSlider, limDriveSlider, ceilingSlider;
    juce::Label  monoBassLabel,  punchLabel,  limDriveLabel,  ceilingLabel;

    // Слайдеры Satellite
    juce::Slider duckTrimSlider, outTrimSlider;
    juce::Label  duckTrimLabel,  outTrimLabel;

    using ComboAttach  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttach = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<ComboAttach>  roleAttach, groupAttach;
    std::unique_ptr<ButtonAttach> msAttach, cleanupAttach, autoRmsAttach, autoLvlAttach, limiterAttach, bypassAttach;
    std::unique_ptr<ButtonAttach> localBypassAttach, deltaAttach;

    std::unique_ptr<SliderAttach> clearAttach, sensAttach;
    std::unique_ptr<SliderAttach> drumsAttach, bassAttach, riff1Attach, riff2Attach, soloAttach, vocalsAttach, synthAttach;
    std::unique_ptr<SliderAttach> monoBassAttach, punchAttach, limDriveAttach, ceilingAttach;
    std::unique_ptr<SliderAttach> duckTrimAttach, outTrimAttach;

    TrackRole currentRole = TrackRole::MasterHub;
    int       lastLang    = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeavyMixMasterEditor)
};
