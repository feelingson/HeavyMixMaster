#pragma once
#include "PluginProcessor.h"
#include "HeavyLookAndFeel.h"
#include "ReferenceReader.h"
#include "Workbench.h"
#include "Studio.h"
#include <memory>

class HeavyMixMasterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
  public:
    explicit HeavyMixMasterEditor(HeavyMixMasterProcessor&);
    ~HeavyMixMasterEditor() override;

    void resized() override;
    friend struct InterfaceTests;

  private:
    static constexpr int kBaseWidth = 820;
    static constexpr int kBaseHeight = 752;

    // Внутренний холст с фиксированными логическими координатами (масштабируется целиком 85/100/120%)
    class ContentView : public juce::Component
    {
      public:
        explicit ContentView(HeavyMixMasterEditor& ownerRef) : owner(ownerRef) {}
        void mouseDown(const juce::MouseEvent& e) override { owner.badgeClick(e); }
        void paint(juce::Graphics& g) override { owner.paintContent(g); }

      private:
        HeavyMixMasterEditor& owner;
    };

    void paintContent(juce::Graphics& g);
    void layoutContent();
    void timerCallback() override;
    void setupSlider(juce::Slider& slider, juce::Label& label, const juce::String& text, double defaultValue,
                     const juce::String& suffix = "", juce::Colour accent = juce::Colour(0xffe04f33));
    void applyPreset(int presetIndex);
    void updateVisibility();
    void updateLocalization();
    void applyZoom();
    void openSavePresetDialog();
    void openLoadPresetDialog();
    void badgeClick(const juce::MouseEvent&);
    void loadReference();
    void updateTools();
    void paintInspector(juce::Graphics&, const MixGroupBus&, bool);

    HeavyMixMasterProcessor& processorRef;
    HeavyLookAndFeel lookAndFeel;
    ContentView contentView;
    struct Navigation : juce::Component
    {
        struct Item : juce::TextButton
        {
            int shortcut = 0;
            void paintButton(juce::Graphics& g, bool hover, bool down) override
            {
                bool on = getToggleState();
                auto rect = getLocalBounds().toFloat();
                if (on || hover || down)
                {
                    g.setColour(juce::Colour(on ? 0xff313c48 : 0xff222c39));
                    g.fillRoundedRectangle(rect, 6);
                }
                if (on)
                {
                    g.setColour(juce::Colour(0xffff935c));
                    g.fillRoundedRectangle(1, 7, 3, rect.getHeight() - 14, 1.5);
                }
                g.setColour(juce::Colour(on ? 0xffffbc96 : hover ? 0xffffffff : 0xffc7d2df));
                g.setFont(juce::FontOptions(14.f, on ? juce::Font::bold : juce::Font::plain));
                g.drawFittedText(getButtonText(), 12, 0, shortcut ? 129 : 147, getHeight(),
                                 juce::Justification::centredLeft, 1);
                if (shortcut)
                {
                    g.setColour(juce::Colour(0xff9aaec3));
                    g.setFont(juce::FontOptions(11.f));
                    g.drawText(juce::String(shortcut), 139, 0, 18, getHeight(), juce::Justification::centred);
                }
            }
        };
        std::array<Item, 14> items;
        bool ru = true, master = true;
        int page = -1;
        juce::String advice, groupInfo;
        Navigation()
        {
            for (int i = 0; i < 14; ++i)
            {
                auto& b = items[i];
                addAndMakeVisible(b);
                int y = i == 9 ? 605 : i >= 10 ? 423 + 39 * (i - 10) : 86 + i * 34;
                b.setBounds(9, y, 162, 32);
                b.shortcut = (i >= 1 && i <= 9) ? i : 0;
                b.setMouseCursor(juce::MouseCursor::PointingHandCursor);
            }
        }
        void sync(bool russian, TrackRole role, int index, int count, bool connected)
        {
            bool primary = role == TrackRole::MasterHub;
            if (ru != russian || master != primary || page != index || items[0].getButtonText().isEmpty())
            {
                ru = russian;
                master = primary;
                page = index;
                for (int i = 0; i < 14; ++i)
                {
                    auto& b = items[i];
                    b.setVisible(master || i < 2);
                    b.setToggleState(i == index, juce::dontSendNotification);
                    auto name = master ? hmmui::sections[i].get(ru)
                                       : hmmui::change(ru, i ? "Detailed controls" : "Track controls",
                                                       i ? "Детальная настройка" : "Дорожка");
                    b.setButtonText(name);
                    b.setTitle(name);
                    b.setTooltip(
                        master ? hmmui::intro[i].get(ru)
                               : hmmui::change(
                                     ru, i ? "Shape tone and remove resonances" : "Adjust the selected instrument",
                                     i ? "Управление тембром и резонансами" : "Настройки выбранного инструмента"));
                }
            }
            auto info = primary ? hmmui::change(ru, "Tracks   ", "Дорожек   ") + juce::String(count)
                                : hmmui::change(ru, connected ? "Master connected" : "No master",
                                                connected ? "Мастер на связи" : "Нет мастера");
            if (!primary)
            {
                advice = hmmui::change(ru, "Add a Master Hub to the output and select the same group.",
                                       "Поставьте мастер на выход и выберите ту же группу.");
                if (connected)
                    advice =
                        role == TrackRole::Bass
                            ? hmmui::change(
                                  ru, "For small speakers, open Detailed controls and adjust Bass Translation.",
                                  "Для малых динамиков откройте «Детальная настройка» и подберите «Слышимость баса».")
                            : hmmui::change(
                                  ru, "Check the level in the mix. Double-click a slider to restore its default.",
                                  "Проверьте уровень в миксе. Двойной щелчок по ползунку вернёт исходное значение.");
            }
            groupInfo = info;
            repaint();
        }
        void paint(juce::Graphics& g) override
        {
            using namespace juce;
            g.fillAll(Colour(0xff101720));
            g.setColour(Colour(0xff283344));
            g.fillRect(179, 0, 1, getHeight());
            auto line = [&](String s, int y, float size, uint32 colour)
            {
                g.setColour(Colour(colour));
                g.setFont(FontOptions(size, Font::bold));
                g.drawFittedText(s, 18, y, 151, 20, Justification::centredLeft, 1);
            };
            line("HeavyMixMaster", 12, 18, 0xffffa271);
            line("2.0.1    /    AU", 32, 11, 0xffa6b5c5);
            line(hmmui::change(ru, master ? "MIX" : "CHANNEL", master ? "СВЕДЕНИЕ" : "КАНАЛ"), 60, 11, 0xff8babc3);
            if (master)
            {
                line(hmmui::change(ru, "ANALYSIS", "АНАЛИЗ"), 396, 11, 0xff8babc3);
                line(hmmui::change(ru, "INTERFACE", "ИНТЕРФЕЙС"), 580, 11, 0xff8babc3);
            }
            else
            {
                line(hmmui::change(ru, "TIP", "ПОДСКАЗКА"), 193, 11, 0xff8babc3);
                g.setColour(Colour(0xffc4cedc));
                g.setFont(FontOptions(14.f));
                g.drawFittedText(advice, 18, 220, 145, 194, Justification::topLeft, 9, 1.f);
            }
            g.setColour(Colour(0xff2a3440));
            g.fillRect(16, 665, 148, 1);
            line(groupInfo, 683, 13, 0xff80d8ca);
            line(hmmui::change(ru, "Esc    Main controls", "Esc    На главную"), 710, 12, 0xffa6b5c5);
        }
    } navigation;
    juce::TooltipWindow tips{this, 500};
    void navigate(int);
    void updateNavigation();
    bool keyPressed(const juce::KeyPress&) override;

    Workbench panel;
    Studio studioView;

    juce::TextButton hearCut{"Hold: resonance delta"}, hearAdded{"Hold: harmonics"};
    struct EnginePanel : juce::GroupComponent
    {
        void paint(juce::Graphics& g) override
        {
            g.fillAll(juce::Colour(0xff171c24));
            juce::GroupComponent::paint(g);
        }
    } engineBox;
    std::array<juce::Slider, engine::count> fx;
    std::array<juce::Label, engine::count> fxNames;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, engine::count> fxLinks;
    void updateEngine();

    // Шапка
    juce::ComboBox roleBox;
    juce::ComboBox groupBox;
    juce::ComboBox presetBox;
    juce::TextButton savePresetBtn{"SAVE"};
    juce::TextButton loadPresetBtn{"LOAD"};
    juce::TextButton zoomBtn{"100%"};
    juce::TextButton langButton{"EN"};
    juce::ToggleButton bypassToggle{"A/B BYPASS"};

    // Переключатели Master Hub
    juce::ComboBox osBox;
    juce::ToggleButton limiterToggle{"TP Limiter"};
    juce::ToggleButton msToggle{"M/S Guitars"};
    juce::ToggleButton cleanupToggle{"Auto HPF/LPF"};
    juce::ToggleButton matchBypassToggle{"Match A/B"};
    juce::ToggleButton autoRmsToggle{"Auto-RMS"};
    juce::ToggleButton autoLvlToggle{"Auto-Level"};
    juce::TextButton resetLufsBtn{"RST"};
    juce::TextButton analyzerModeBtn{"TONAL BAL"};

    // Переключатели Satellite
    juce::ToggleButton localBypassToggle{"LOCAL BYPASS"};
    juce::ToggleButton deltaToggle{"DELTA (Solo Cut)"};

    // Слайдеры Master Hub (левая колонка)
    juce::Slider clearSlider, sensSlider, palmMuteSlider;
    juce::Label clearLabel, sensLabel, palmMuteLabel;

    juce::Slider drumsSlider, bassSlider, riff1Slider, riff2Slider, soloSlider, vocalsSlider, synthSlider;
    juce::Label drumsLabel, bassLabel, riff1Label, riff2Label, soloLabel, vocalsLabel, synthLabel;

    // Слайдеры Master Hub (правая колонка)
    juce::Slider monoBassSlider, punchSlider, limDriveSlider, ceilingSlider;
    juce::Label monoBassLabel, punchLabel, limDriveLabel, ceilingLabel;

    // Слайдеры Satellite
    juce::Slider duckTrimSlider, pmTrimSlider, drumPunchSlider, drumTailSlider, outTrimSlider;
    juce::Label duckTrimLabel, pmTrimLabel, drumPunchLabel, drumTailLabel, outTrimLabel;

    using ComboAttach = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttach = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<ComboAttach> roleAttach, groupAttach, osAttach;
    std::unique_ptr<ButtonAttach> msAttach, cleanupAttach, matchBypassAttach, autoRmsAttach, autoLvlAttach,
        limiterAttach, bypassAttach;
    std::unique_ptr<ButtonAttach> localBypassAttach, deltaAttach;

    std::unique_ptr<SliderAttach> clearAttach, sensAttach, palmMuteAttach;
    std::unique_ptr<SliderAttach> drumsAttach, bassAttach, riff1Attach, riff2Attach, soloAttach, vocalsAttach,
        synthAttach;
    std::unique_ptr<SliderAttach> monoBassAttach, punchAttach, limDriveAttach, ceilingAttach;
    std::unique_ptr<SliderAttach> duckTrimAttach, pmTrimAttach, drumPunchAttach, drumTailAttach, outTrimAttach;

    juce::ToggleButton scope{"Master only"}, classic{"Legacy Grit"};
    std::unique_ptr<ButtonAttach> scopeLink, classicLink;
    std::array<juce::Slider, production::toolCount> tools;
    std::array<juce::Label, production::toolCount> toolLabels;
    std::array<std::unique_ptr<SliderAttach>, production::toolCount> toolLinks;
    juce::ComboBox quality;
    juce::ToggleButton adaptive{"Adaptive PM"};
    juce::Slider widthKnob, fizzKnob, subKnob, gritKnob, sepKnob;
    juce::Label widthLabel, fizzLabel, subLabel, gritLabel, sepLabel;
    juce::TextButton calibrate{"AUTO-CALIBRATE"}, referenceBtn{"REF"}, clearRef{"X"};
    std::unique_ptr<SliderAttach> widthLink, fizzLink, subLink, gritLink, sepLink;
    std::unique_ptr<ButtonAttach> adaptiveLink;
    std::unique_ptr<ComboAttach> qualityLink;
    std::shared_ptr<ReferenceReader> refJob;
    juce::ThreadPool workers{1};
    std::unique_ptr<juce::FileChooser> fileChooser;

    TrackRole currentRole = TrackRole::MasterHub;
    int lastLang = -1;
    int lastZoomIdx = -1;
    bool showTonalBal = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeavyMixMasterEditor)
};
