#include "PluginEditor.h"
#include <cmath>

namespace
{
inline juce::String tr(bool ru, const char* en, const char* ruUtf8)
{
    return ru ? juce::String::fromUTF8(ruUtf8) : juce::String(en);
}

inline juce::File getUserPresetsFolder()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                   .getChildFile("HeavyMixMaster")
                   .getChildFile("Presets");
    dir.createDirectory();
    return dir;
}
} // namespace

HeavyMixMasterEditor::HeavyMixMasterEditor(HeavyMixMasterProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p), contentView(*this), panel(p), studioView(p)
{
    setLookAndFeel(&lookAndFeel);
    contentView.setLookAndFeel(&lookAndFeel);
    contentView.setBounds(0, 0, kBaseWidth, kBaseHeight);
    addAndMakeVisible(contentView);

    roleBox.addItemList({"Master Hub", "Full Drums", "Kick", "Snare", "Toms", "Overheads", "Bass", "Riff Guitar 1",
                         "Riff Guitar 2", "Solo Guitar", "Vocals", "Synth / FX", "Cymbals", "Room"},
                        1);
    contentView.addAndMakeVisible(roleBox);
    roleAttach = std::make_unique<ComboAttach>(processorRef.apvts, "role", roleBox);

    groupBox.addItemList({"Group A", "Group B", "Group C", "Group D"}, 1);
    contentView.addAndMakeVisible(groupBox);
    groupAttach = std::make_unique<ComboAttach>(processorRef.apvts, "mixGroup", groupBox);

    presetBox.addItemList({"Modern Metal", "Djent", "Classic Rock", "Industrial"}, 1);
    const int initPreset =
        std::clamp(static_cast<int>(std::round(processorRef.apvts.getRawParameterValue("preset")->load())), 0,
                   static_cast<int>(kGenrePresets.size()) - 1);
    presetBox.setSelectedId(initPreset + 1, juce::dontSendNotification);
    contentView.addAndMakeVisible(presetBox);

    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx < static_cast<int>(kGenrePresets.size()))
            applyPreset(idx);
    };

    osBox.addItemList({"1x OS", "2x OS", "4x OS"}, 1);
    contentView.addAndMakeVisible(osBox);
    osAttach = std::make_unique<ComboAttach>(processorRef.apvts, "oversampling", osBox);

    savePresetBtn.onClick = [this] { openSavePresetDialog(); };
    loadPresetBtn.onClick = [this] { openLoadPresetDialog(); };
    contentView.addAndMakeVisible(savePresetBtn);
    contentView.addAndMakeVisible(loadPresetBtn);

    zoomBtn.onClick = [this]
    {
        const int cur = processorRef.mixBus->uiZoomIdx.load(std::memory_order_relaxed);
        const int next = (cur + 1) % 5;
        processorRef.mixBus->uiZoomIdx.store(next, std::memory_order_relaxed);
        applyZoom();
    };
    contentView.addAndMakeVisible(zoomBtn);

    langButton.onClick = [this]
    {
        const int next = 1 - processorRef.mixBus->uiLanguage.load(std::memory_order_relaxed);
        processorRef.mixBus->uiLanguage.store(next, std::memory_order_relaxed);
        updateLocalization();
    };
    contentView.addAndMakeVisible(langButton);

    resetLufsBtn.onClick = [this] { processorRef.requestLufsReset(); };
    contentView.addAndMakeVisible(resetLufsBtn);

    analyzerModeBtn.onClick = [this]
    {
        showTonalBal = !showTonalBal;
        lastLang = -1; // обновить текст кнопки
        updateLocalization();
        contentView.repaint();
    };
    contentView.addAndMakeVisible(analyzerModeBtn);

    auto styleToggle = [](juce::ToggleButton& btn, juce::Colour accent)
    { btn.setColour(juce::ToggleButton::tickColourId, accent); };

    styleToggle(msToggle, juce::Colour(0xffe04f33));
    styleToggle(cleanupToggle, juce::Colour(0xffe04f33));
    styleToggle(matchBypassToggle, juce::Colour(0xffffb300));
    styleToggle(autoRmsToggle, juce::Colour(0xff26a69a));
    styleToggle(autoLvlToggle, juce::Colour(0xff26a69a));
    styleToggle(limiterToggle, juce::Colour(0xffe04f33));
    styleToggle(bypassToggle, juce::Colour(0xffffb300));
    styleToggle(localBypassToggle, juce::Colour(0xffffb300));
    styleToggle(deltaToggle, juce::Colour(0xff29b6f6));

    for (auto* b : std::initializer_list<juce::ToggleButton*>{&msToggle, &cleanupToggle, &matchBypassToggle,
                                                              &autoRmsToggle, &autoLvlToggle, &limiterToggle,
                                                              &bypassToggle, &localBypassToggle, &deltaToggle})
    {
        contentView.addAndMakeVisible(b);
    }

    msAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "msDucking", msToggle);
    cleanupAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "autoCleanup", cleanupToggle);
    matchBypassAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "matchBypass", matchBypassToggle);
    autoRmsAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "autoRmsNorm", autoRmsToggle);
    autoLvlAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "autoLevel", autoLvlToggle);
    limiterAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "limiterOn", limiterToggle);
    bypassAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "globalBypass", bypassToggle);
    localBypassAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "localBypass", localBypassToggle);
    deltaAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "deltaSolo", deltaToggle);

    setupSlider(clearSlider, clearLabel, "Conflict Clear", 0.65, "", juce::Colour(0xffe04f33));
    setupSlider(sensSlider, sensLabel, "Sensitivity", 0.0, " dB", juce::Colour(0xff26a69a));
    setupSlider(palmMuteSlider, palmMuteLabel, "Palm-Mute", 0.55, "", juce::Colour(0xffff8a3d));

    setupSlider(drumsSlider, drumsLabel, "Drums Focus", 0.72, "", juce::Colour(0xffe04f33));
    setupSlider(bassSlider, bassLabel, "Bass Focus", 0.55, "", juce::Colour(0xffe04f33));
    setupSlider(riff1Slider, riff1Label, "Riff Guitar 1", 0.60, "", juce::Colour(0xffe04f33));
    setupSlider(riff2Slider, riff2Label, "Riff Guitar 2", 0.60, "", juce::Colour(0xffe04f33));
    setupSlider(soloSlider, soloLabel, "Solo Guitar", 0.78, "", juce::Colour(0xffe04f33));
    setupSlider(vocalsSlider, vocalsLabel, "Vocals Focus", 0.72, "", juce::Colour(0xffe04f33));
    setupSlider(synthSlider, synthLabel, "Synth / FX", 0.45, "", juce::Colour(0xffe04f33));

    setupSlider(monoBassSlider, monoBassLabel, "Mono Bass", 115.0, " Hz", juce::Colour(0xff29b6f6));
    setupSlider(punchSlider, punchLabel, "Master Punch", 0.40, "", juce::Colour(0xffe04f33));
    setupSlider(limDriveSlider, limDriveLabel, "Limiter Drive", 0.0, " dB", juce::Colour(0xffe04f33));
    setupSlider(ceilingSlider, ceilingLabel, "Ceiling", -0.3, " dB", juce::Colour(0xffffb300));

    setupSlider(duckTrimSlider, duckTrimLabel, "Duck Trim", 1.0, "x", juce::Colour(0xffe04f33));
    setupSlider(pmTrimSlider, pmTrimLabel, "PM Trim", 1.0, "x", juce::Colour(0xffff8a3d));
    setupSlider(drumPunchSlider, drumPunchLabel, "Drum Punch", 0.0, "", juce::Colour(0xffe04f33));
    setupSlider(drumTailSlider, drumTailLabel, "Tail Control", 0.0, "", juce::Colour(0xff29b6f6));
    setupSlider(outTrimSlider, outTrimLabel, "Output Trim", 0.0, " dB", juce::Colour(0xff26a69a));

    clearAttach = std::make_unique<SliderAttach>(processorRef.apvts, "conflictClear", clearSlider);
    sensAttach = std::make_unique<SliderAttach>(processorRef.apvts, "sensitivityDb", sensSlider);
    palmMuteAttach = std::make_unique<SliderAttach>(processorRef.apvts, "palmMuteTight", palmMuteSlider);

    drumsAttach = std::make_unique<SliderAttach>(processorRef.apvts, "drumsFocus", drumsSlider);
    bassAttach = std::make_unique<SliderAttach>(processorRef.apvts, "bassFocus", bassSlider);
    riff1Attach = std::make_unique<SliderAttach>(processorRef.apvts, "riff1Focus", riff1Slider);
    riff2Attach = std::make_unique<SliderAttach>(processorRef.apvts, "riff2Focus", riff2Slider);
    soloAttach = std::make_unique<SliderAttach>(processorRef.apvts, "soloFocus", soloSlider);
    vocalsAttach = std::make_unique<SliderAttach>(processorRef.apvts, "vocalsFocus", vocalsSlider);
    synthAttach = std::make_unique<SliderAttach>(processorRef.apvts, "synthFocus", synthSlider);

    monoBassAttach = std::make_unique<SliderAttach>(processorRef.apvts, "monoBassHz", monoBassSlider);
    punchAttach = std::make_unique<SliderAttach>(processorRef.apvts, "masterPunch", punchSlider);
    limDriveAttach = std::make_unique<SliderAttach>(processorRef.apvts, "limiterDrive", limDriveSlider);
    ceilingAttach = std::make_unique<SliderAttach>(processorRef.apvts, "masterCeiling", ceilingSlider);

    duckTrimAttach = std::make_unique<SliderAttach>(processorRef.apvts, "duckTrim", duckTrimSlider);
    pmTrimAttach = std::make_unique<SliderAttach>(processorRef.apvts, "localPmTrim", pmTrimSlider);
    drumPunchAttach = std::make_unique<SliderAttach>(processorRef.apvts, "drumPunch", drumPunchSlider);
    drumTailAttach = std::make_unique<SliderAttach>(processorRef.apvts, "drumTail", drumTailSlider);
    outTrimAttach = std::make_unique<SliderAttach>(processorRef.apvts, "outputTrimDb", outTrimSlider);

    contentView.addAndMakeVisible(scope);
    contentView.addAndMakeVisible(classic);
    scopeLink = std::make_unique<ButtonAttach>(p.apvts, "masterOnly", scope);
    classicLink = std::make_unique<ButtonAttach>(p.apvts, "legacyGrit", classic);
    quality.addItemList({"Manual", "Low Latency", "Mixing", "Mastering"}, 1);
    for (auto* c : std::initializer_list<juce::Component*>{&quality, &adaptive, &calibrate, &referenceBtn, &clearRef})
        contentView.addAndMakeVisible(c);
    qualityLink = std::make_unique<ComboAttach>(p.apvts, "quality", quality);
    adaptiveLink = std::make_unique<ButtonAttach>(p.apvts, "adaptive", adaptive);
    auto bind = [&](juce::Slider& knob, juce::Label& label, const char* caption, const char* id, double initial)
    {
        setupSlider(knob, label, caption, initial, initial == 100 ? "%" : "", juce::Colour(0xff29b6f6));
        return std::make_unique<SliderAttach>(p.apvts, id, knob);
    };
    widthLink = bind(widthKnob, widthLabel, "Width", "width", 100);
    fizzLink = bind(fizzKnob, fizzLabel, "Fizz Tamer", "fizz", 0);
    subLink = bind(subKnob, subLabel, "Sub Lock", "subLock", 0);
    gritLink = bind(gritKnob, gritLabel, "Mid Grit", "grit", 0);
    sepLink = bind(sepKnob, sepLabel, "Kick Sep.", "separation", 0);
    for (size_t i = 0; i < tools.size(); ++i)
        toolLinks[i] = bind(tools[i], toolLabels[i], production::names[i], production::ids[i], 0);
    contentView.addChildComponent(engineBox);
    engineBox.setBounds(15, 62, 790, 666);
    engineBox.setText("METAL ENGINE");
    engineBox.setInterceptsMouseClicks(true, true);
    engineBox.addAndMakeVisible(hearCut);
    engineBox.addAndMakeVisible(hearAdded);
    hearCut.onStateChange = [this] { processorRef.auditionEngine = hearCut.isDown() ? 1 : 0; };
    hearAdded.onStateChange = [this] { processorRef.auditionEngine = hearAdded.isDown() ? 2 : 0; };
    for (size_t j = 0; j < engine::count; ++j)
    {
        fxLinks[j] = bind(fx[j], fxNames[j], engine::names[j], engine::ids[j], 0);
        engineBox.addAndMakeVisible(fx[j]);
        engineBox.addAndMakeVisible(fxNames[j]);
    }
    referenceBtn.onClick = [this] { loadReference(); };
    clearRef.onClick = [this]
    {
        processorRef.hasReference = false;
        processorRef.updateHostDisplay(
            juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    };
    addAndMakeVisible(navigation);
    navigation.setBounds(0, 0, 180, kBaseHeight);
    for (int i = 0; i < 14; ++i)
        navigation.items[i].onClick = [this, i] { navigate(i); };
    contentView.addChildComponent(panel);
    panel.setBounds(16, 60, 788, 672);
    contentView.addChildComponent(studioView);
    studioView.setBounds(16, 60, 788, 672);
    studioView.load = [this]
    {
        if (!refJob)
            loadReference();
    };

    panel.browse = [this]
    {
        if (!refJob)
            loadReference();
    };
    calibrate.onClick = [this]
    {
        navigate(11);
        processorRef.requestCalibration();
    };
    currentRole = static_cast<TrackRole>(std::max(0, roleBox.getSelectedId() - 1));
    layoutContent();
    updateVisibility();
    updateLocalization();
    applyZoom();
    updateNavigation();
    startTimerHz(24);
}

HeavyMixMasterEditor::~HeavyMixMasterEditor()
{
    stopTimer();
    processorRef.auditionEngine = 0;
    panel.dismiss();
    if (refJob)
        refJob->state = -2;
    contentView.setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void HeavyMixMasterEditor::setupSlider(juce::Slider& slider, juce::Label& label, const juce::String& text,
                                       double defaultValue, const juce::String& suffix, juce::Colour accent)
{
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 20);
    slider.setTextValueSuffix(suffix);
    slider.setDoubleClickReturnValue(true, defaultValue);
    slider.setColour(juce::Slider::thumbColourId, accent);
    contentView.addAndMakeVisible(slider);

    label.setText(text, juce::dontSendNotification);
    label.setFont(juce::FontOptions(12.0f));
    label.setColour(juce::Label::textColourId, juce::Colour(0xffd6dae0));
    contentView.addAndMakeVisible(label);
}

void HeavyMixMasterEditor::applyPreset(int presetIndex)
{
    const auto& p = kGenrePresets[static_cast<size_t>(presetIndex)];

    auto setParam = [this](const juce::String& id, float rawValue)
    {
        if (auto* param = processorRef.apvts.getParameter(id))
        {
            const float norm = param->convertTo0to1(rawValue);
            param->beginChangeGesture();
            param->setValueNotifyingHost(norm);
            param->endChangeGesture();
        }
    };

    setParam("preset", static_cast<float>(presetIndex));
    setParam("conflictClear", p.conflictClear);
    setParam("sensitivityDb", p.sensitivityDb);
    setParam("palmMuteTight", p.palmMuteTight);
    setParam("drumsFocus", p.drumsFocus);
    setParam("bassFocus", p.bassFocus);
    setParam("riff1Focus", p.riff1Focus);
    setParam("riff2Focus", p.riff2Focus);
    setParam("soloFocus", p.soloFocus);
    setParam("vocalsFocus", p.vocalsFocus);
    setParam("synthFocus", p.synthFocus);
    setParam("masterPunch", p.masterPunch);
    setParam("monoBassHz", p.monoBassHz);
}

void HeavyMixMasterEditor::openSavePresetDialog()
{
    const auto dir = getUserPresetsFolder();
    fileChooser = std::make_unique<juce::FileChooser>(
        tr(lastLang == 1, "Save HeavyMixMaster preset", "Сохранить пресет HeavyMixMaster"),
        dir.getChildFile("MyMetalMix.hmm"), "*.hmm");

    const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                       juce::FileBrowserComponent::warnAboutOverwriting;

    fileChooser->launchAsync(flags,
                             [this](const juce::FileChooser& fc)
                             {
                                 auto file = fc.getResult();
                                 if (file != juce::File{})
                                 {
                                     if (!file.hasFileExtension(".hmm"))
                                         file = file.withFileExtension(".hmm");
                                     if (!processorRef.saveUserPreset(file))
                                         juce::AlertWindow::showMessageBoxAsync(
                                             juce::MessageBoxIconType::WarningIcon, "HeavyMixMaster",
                                             tr(lastLang == 1, "Cannot save preset.", "Не удалось записать пресет."));
                                 }
                             });
}

void HeavyMixMasterEditor::openLoadPresetDialog()
{
    const auto dir = getUserPresetsFolder();
    fileChooser = std::make_unique<juce::FileChooser>(
        tr(lastLang == 1, "Load HeavyMixMaster preset", "Загрузить пресет HeavyMixMaster"), dir, "*.hmm");

    const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

    fileChooser->launchAsync(flags,
                             [this](const juce::FileChooser& fc)
                             {
                                 const auto file = fc.getResult();
                                 if (file != juce::File{} && !processorRef.loadUserPreset(file))
                                     juce::AlertWindow::showMessageBoxAsync(
                                         juce::MessageBoxIconType::WarningIcon, "HeavyMixMaster",
                                         tr(lastLang == 1, "Cannot read preset or invalid data.",
                                            "Пресет недоступен или содержит неверные данные."));
                             });
}

void HeavyMixMasterEditor::applyZoom()
{
    const int idx = std::clamp(processorRef.mixBus->uiZoomIdx.load(std::memory_order_relaxed), 0, 4);
    if (idx == lastZoomIdx)
        return;
    lastZoomIdx = idx;

    static constexpr std::array<float, 5> kScales = {0.85f, 1.00f, 1.20f, 1.5f, 2.f};
    static constexpr std::array<const char*, 5> kLabels = {"85%", "100%", "120%", "150%", "200%"};

    const float scale = kScales[static_cast<size_t>(idx)];
    zoomBtn.setButtonText(kLabels[static_cast<size_t>(idx)]);

    navigation.setTransform(juce::AffineTransform::scale(scale));
    contentView.setTransform(juce::AffineTransform::scale(scale).translated(180.f * scale, 0));
    setSize(static_cast<int>(std::round((kBaseWidth + 180) * scale)),
            static_cast<int>(std::round(kBaseHeight * scale)));
}

void HeavyMixMasterEditor::updateLocalization()
{
    const int lang = processorRef.mixBus->uiLanguage.load(std::memory_order_relaxed);
    if (lang == lastLang)
        return;
    lastLang = lang;
    const bool ru = (lang == 1);

    juce::StringArray roles;
    for (auto role : hmmui::roles)
        roles.add(role.get(ru));
    hmmui::items(roleBox, roles);
    auto translateItems = [ru](juce::ComboBox& box, std::initializer_list<hmmui::Pair> strings)
    {
        juce::StringArray values;
        for (auto item : strings)
            values.add(item.get(ru));
        hmmui::items(box, values);
    };
    translateItems(
        groupBox,
        {{"Group A", "Группа A"}, {"Group B", "Группа B"}, {"Group C", "Группа C"}, {"Group D", "Группа D"}});
    translateItems(presetBox, {{"Modern Metal", "Современный метал"},
                               {"Djent", "Джент"},
                               {"Classic Rock", "Классический рок"},
                               {"Industrial", "Индастриал"}});
    translateItems(quality, {{"Manual", "Вручную"},
                             {"Low latency", "Малая задержка"},
                             {"Mixing", "Сведение"},
                             {"Mastering", "Мастеринг"}});
    translateItems(osBox, {{"1x", "1×"}, {"2x", "2×"}, {"4x", "4×"}});
    roleBox.setTooltip(tr(ru, "Choose Master Hub on the output or an instrument on a track.",
                          "На выходе выберите «Мастер». На дорожке выберите инструмент."));
    groupBox.setTooltip(tr(ru, "Use the same group on the output and all tracks in this mix.",
                           "Выберите одну группу на мастере и всех дорожках этого микса."));
    presetBox.setTooltip(
        tr(ru, "Loads starting values for this genre.", "Установить начальные значения для выбранного жанра."));
    quality.setTooltip(
        tr(ru, "Stop playback before changing latency.", "Остановите воспроизведение перед сменой задержки."));
    osBox.setTooltip(tr(ru, "Oversampling in the master chain", "Передискретизация на мастер-шине"));
    zoomBtn.setTooltip(tr(ru, "Change window size, 85 to 200%", "Масштаб окна от 85 до 200%"));
    langButton.setTooltip(tr(ru, "Switch to Russian", "Переключить на английский"));
    bypassToggle.setTooltip(tr(ru, "Compare against the dry signal.",
                               "Сравнить с исходным сигналом. Область действия задаёт «Только мастер»."));
    scope.setButtonText(tr(ru, "Master only", "Только мастер"));
    classic.setButtonText(tr(ru, "Legacy grit", "Прежний перегруз"));
    adaptive.setButtonText(tr(ru, "Adaptive mute", "Автоподстройка"));
    clearRef.setButtonText(juce::String::fromUTF8("×"));
    clearRef.setTooltip(tr(ru, "Remove reference", "Убрать референс"));
    resetLufsBtn.setButtonText(tr(ru, "Reset", "Сброс"));
    resetLufsBtn.setTooltip(
        tr(ru, "Reset accumulated loudness and peaks", "Сбросить накопленные показания громкости и пиков"));
    engineBox.setText(tr(ru, "Tone and resonances", "Тембр и резонансы"));
    scope.setTooltip(tr(ru, "Limit bypass to the master bus, keeping track processing active.",
                        "При обходе мастера оставить обработку на дорожках."));
    matchBypassToggle.setTooltip(tr(ru, "Level match the dry signal during bypass.",
                                    "Выровнять громкость исходного и обработанного сигнала при сравнении."));
    autoRmsToggle.setTooltip(tr(ru, "Normalise detector levels.", "Выровнять уровни для анализа конфликтов."));
    autoLvlToggle.setTooltip(tr(ru, "Use instrument priorities to adjust output levels.",
                                "Учитывать приоритет инструментов при настройке громкости."));
    deltaToggle.setTooltip(tr(ru, "Listen only to the material removed by conflict processing.",
                              "Услышать только то, что вырезано при расчистке конфликтов."));
    auto control = [&](juce::Label& label, juce::Slider& slider, const char* en, const char* other, const char* hint,
                       const char* explanation)
    {
        auto name = tr(ru, en, other);
        label.setText(name, juce::dontSendNotification);
        slider.setTitle(name);
        slider.setTooltip(tr(ru, hint, explanation));
        label.setTooltip(slider.getTooltip());
    };
    control(widthLabel, widthKnob, "Width", "Ширина", "Stereo width above 250 Hz.",
            "Ширина стереобазы выше 250 Гц. 100% сохраняет исходную ширину.");
    control(fizzLabel, fizzKnob, "Fizz tamer", "Резкость", "Tame harsh upper mids.",
            "Убирает резкий призвук в диапазоне 3,5–6,5 кГц.");
    control(subLabel, subKnob, "Sub lock", "Низ", "Steady the bass below 150 Hz.", "Выровнять низ баса до 150 Гц.");
    control(gritLabel, gritKnob, "Mid grit", "Перегруз", "Add midrange bite.", "Добавить перегруз в середине баса.");
    control(sepLabel, sepKnob, "Kick sep.", "Разделение", "Separate the kick and bass.",
            "Освободить место для бочки.");
    for (size_t i = 0; i < tools.size(); ++i)
    {
        auto name = tr(ru, production::names[i], hmmui::russianTool[i]);
        toolLabels[i].setText(name, juce::dontSendNotification);
        tools[i].setTitle(name);
        tools[i].setTooltip(hmmui::toolHints[i].get(ru));
        toolLabels[i].setTooltip(tools[i].getTooltip());
        hmmui::numbers(tools[i], ru, 2);
    }
    for (size_t i = 0; i < fx.size(); ++i)
    {
        auto name = tr(ru, engine::names[i], hmmui::russianFx[i]);
        fxNames[i].setText(name, juce::dontSendNotification);
        fx[i].setTitle(name);
        fx[i].setTooltip(hmmui::fxHints[i].get(ru));
        fxNames[i].setTooltip(fx[i].getTooltip());
        hmmui::numbers(fx[i], ru, 2);
    }
    for (auto* s : {&punchSlider, &drumsSlider, &bassSlider, &riff1Slider, &riff2Slider, &soloSlider, &vocalsSlider,
                    &synthSlider, &clearSlider, &palmMuteSlider, &drumPunchSlider, &drumTailSlider, &fizzKnob,
                    &gritKnob, &subKnob, &sepKnob})
        hmmui::numbers(*s, ru, 2);
    for (auto* s : {&sensSlider, &limDriveSlider, &ceilingSlider, &outTrimSlider})
        hmmui::numbers(*s, ru, 1, ru ? " дБ" : " dB");
    for (auto* s : {&duckTrimSlider, &pmTrimSlider})
        hmmui::numbers(*s, ru, 2, "×");
    hmmui::numbers(monoBassSlider, ru, 0, ru ? " Гц" : " Hz");
    hmmui::numbers(widthKnob, ru, 0, "%");
    for (auto* s : {&drumsSlider, &bassSlider, &riff1Slider, &riff2Slider, &soloSlider, &vocalsSlider, &synthSlider})
        s->setTooltip(tr(ru, "Raise this instrument's priority when frequencies overlap.",
                         "Повысить приоритет инструмента при частотных конфликтах."));
    clearSlider.setTooltip(
        tr(ru, "Set the strength of conflict reduction.", "Насколько сильно ослаблять пересекающиеся частоты."));
    limDriveSlider.setTooltip(tr(ru, "Gain before the limiter.", "Усиление сигнала на входе лимитера."));
    ceilingSlider.setTooltip(tr(ru, "Set the target upper peak level.", "Выберите предельный уровень пиков."));
    palmMuteSlider.setTooltip(tr(ru, "Reduce low-mid buildup in muted riffs.", "Ослабить гул приглушённых риффов."));
    langButton.setButtonText(tr(ru, "EN", "РУ"));
    savePresetBtn.setButtonText(tr(ru, "Save", "Сохранить"));
    loadPresetBtn.setButtonText(tr(ru, "Load", "Загрузить"));
    bypassToggle.setButtonText(tr(ru, "Bypass", "Обход"));

    msToggle.setButtonText(tr(ru, "M/S Guitars", "Центр гитар"));
    cleanupToggle.setButtonText(tr(ru, "Auto HPF/LPF", "Автофильтры"));
    matchBypassToggle.setButtonText(tr(ru, "Match A/B", "Уровень A/B"));
    autoRmsToggle.setButtonText(tr(ru, "Auto-RMS", "Автокоррекция анализа"));
    autoLvlToggle.setButtonText(tr(ru, "Auto-Level", "Авто-Баланс"));
    limiterToggle.setButtonText(tr(ru, "Limiter", "Лимитер"));

    analyzerModeBtn.setButtonText(showTonalBal ? tr(ru, "VIEW: TONAL BAL", "ВИД: БАЛАНС АЧХ")
                                               : tr(ru, "VIEW: CONFLICTS", "ВИД: КОНФЛИКТЫ"));

    localBypassToggle.setButtonText(tr(ru, "LOCAL BYPASS", "Обход дорожки"));
    deltaToggle.setButtonText(tr(ru, "DELTA (Solo Cut)", "Слушать вырез"));

    clearLabel.setText(tr(ru, "Conflict Clear", "Расчистка"), juce::dontSendNotification);
    sensLabel.setText(tr(ru, "Sensitivity", "Чувствит."), juce::dontSendNotification);
    palmMuteLabel.setText(tr(ru, "Palm-Mute", "Палм-мьют"), juce::dontSendNotification);

    drumsLabel.setText(tr(ru, "Drums Focus", "Барабаны"), juce::dontSendNotification);
    bassLabel.setText(tr(ru, "Bass Focus", "Бас-гитара"), juce::dontSendNotification);
    riff1Label.setText(tr(ru, "Riff Guitar 1", "Рифф 1"), juce::dontSendNotification);
    riff2Label.setText(tr(ru, "Riff Guitar 2", "Рифф 2"), juce::dontSendNotification);
    soloLabel.setText(tr(ru, "Solo Guitar", "Соло"), juce::dontSendNotification);
    vocalsLabel.setText(tr(ru, "Vocals Focus", "Вокал"), juce::dontSendNotification);
    synthLabel.setText(tr(ru, "Synth / FX", "Синт. и эфф."), juce::dontSendNotification);

    monoBassLabel.setText(tr(ru, "Mono Bass", "Монониз"), juce::dontSendNotification);
    punchLabel.setText(tr(ru, "Master Punch", "Напор"), juce::dontSendNotification);
    limDriveLabel.setText(tr(ru, "Limiter Drive", "Усиление"), juce::dontSendNotification);
    ceilingLabel.setText(tr(ru, "Ceiling", "Потолок"), juce::dontSendNotification);

    duckTrimLabel.setText(tr(ru, "Duck Trim", "Глубина"), juce::dontSendNotification);
    pmTrimLabel.setText(tr(ru, "PM Trim", "Палм-мьют"), juce::dontSendNotification);
    drumPunchLabel.setText(tr(ru, "Drum Punch", "Атака"), juce::dontSendNotification);
    drumTailLabel.setText(tr(ru, "Tail Control", "Хвост"), juce::dontSendNotification);
    outTrimLabel.setText(tr(ru, "Output Trim", "Выход"), juce::dontSendNotification);
}

void HeavyMixMasterEditor::updateEngine()
{
    bool open = engineBox.isVisible() && currentRole != TrackRole::MasterHub;
    engineBox.setVisible(open);
    processorRef.auditionEngine = 0;
    if (open)
    {
        engineBox.toFront(false);
        int y = 55;
        for (size_t j = 0; j < engine::count; ++j)
        {
            bool on = engine::applies(j, currentRole);
            fxNames[j].setVisible(on);
            fx[j].setVisible(on);
            if (on)
            {
                fxNames[j].setBounds(42, y, 184, 30);
                fx[j].setBounds(232, y, 510, 30);
                y += 56;
            }
        }
        hearCut.setBounds(44, 562, 310, 38);
        hearAdded.setBounds(410, 562, 310, 38);
        hearAdded.setVisible(currentRole == TrackRole::Bass);
    }
}
void HeavyMixMasterEditor::updateVisibility()
{
    const bool isMaster = (currentRole == TrackRole::MasterHub);
    savePresetBtn.setVisible(true);
    loadPresetBtn.setVisible(true);
    engineBox.setVisible(false);
    updateEngine();
    if (!isMaster && studioView.isVisible())
        studioView.close();
    if (!isMaster)
        panel.dismiss();
    scope.setVisible(isMaster);
    classic.setVisible(currentRole == TrackRole::Bass);

    for (auto* c : std::initializer_list<juce::Component*>{
             &calibrate,         &quality,        &widthLabel,    &widthKnob,      &referenceBtn,    &clearRef,
             &presetBox,         &bypassToggle,   &osBox,         &limiterToggle,  &msToggle,        &cleanupToggle,
             &matchBypassToggle, &autoRmsToggle,  &autoLvlToggle, &resetLufsBtn,   &analyzerModeBtn, &clearSlider,
             &clearLabel,        &sensSlider,     &sensLabel,     &palmMuteSlider, &palmMuteLabel,   &drumsSlider,
             &drumsLabel,        &bassSlider,     &bassLabel,     &riff1Slider,    &riff1Label,      &riff2Slider,
             &riff2Label,        &soloSlider,     &soloLabel,     &vocalsSlider,   &vocalsLabel,     &synthSlider,
             &synthLabel,        &monoBassSlider, &monoBassLabel, &punchSlider,    &punchLabel,      &limDriveSlider,
             &limDriveLabel,     &ceilingSlider,  &ceilingLabel})
    {
        c->setVisible(isMaster);
    }

    const bool ducked = (!isMaster && isDuckedRole(currentRole));
    const bool riff = (!isMaster && isRiffRole(currentRole));
    const bool drumPunch = (!isMaster && isDrumPunchRole(currentRole));

    adaptive.setVisible(riff);
    const bool bassRole = currentRole == TrackRole::Bass;
    for (auto* c :
         std::initializer_list<juce::Component*>{&subKnob, &subLabel, &gritKnob, &gritLabel, &sepKnob, &sepLabel})
        c->setVisible(bassRole);
    const bool harsh = isGuitarRole(currentRole) || currentRole == TrackRole::Vocals;
    fizzLabel.setVisible(harsh);
    fizzKnob.setVisible(harsh);
    localBypassToggle.setVisible(!isMaster);
    deltaToggle.setVisible(ducked);

    duckTrimSlider.setVisible(ducked);
    duckTrimLabel.setVisible(ducked);

    pmTrimSlider.setVisible(riff);
    pmTrimLabel.setVisible(riff);

    drumPunchSlider.setVisible(drumPunch);
    drumPunchLabel.setVisible(drumPunch);
    drumTailSlider.setVisible(drumPunch);
    drumTailLabel.setVisible(drumPunch);

    outTrimSlider.setVisible(!isMaster);
    outTrimLabel.setVisible(!isMaster);

    layoutContent();
}

void HeavyMixMasterEditor::timerCallback()
{
    const auto roleNow = static_cast<TrackRole>(std::max(0, roleBox.getSelectedId() - 1));
    if (roleNow != currentRole)
    {
        currentRole = roleNow;
        updateVisibility();
    }

    const int hostPreset =
        std::clamp(static_cast<int>(std::round(processorRef.apvts.getRawParameterValue("preset")->load())), 0,
                   static_cast<int>(kGenrePresets.size()) - 1);
    if (presetBox.getSelectedId() != hostPreset + 1)
        presetBox.setSelectedId(hostPreset + 1, juce::dontSendNotification);

    applyZoom();
    updateLocalization();
    studioView.tick();
    updateNavigation();
    updateTools();
    contentView.repaint();
}

void HeavyMixMasterEditor::paintContent(juce::Graphics& g)
{
    const bool ru = (processorRef.mixBus->uiLanguage.load(std::memory_order_relaxed) == 1);
    const int groupIdx =
        std::clamp(static_cast<int>(std::round(processorRef.apvts.getRawParameterValue("mixGroup")->load())), 0,
                   static_cast<int>(kNumGroups) - 1);
    const auto& grp = processorRef.mixBus->group(groupIdx);
    const bool bypassed = grp.globalBypass.load(std::memory_order_relaxed);

    g.fillAll(juce::Colour(0xff14161a));

    // Верхняя панель (Header)
    g.setColour(juce::Colour(0xff1c1f26));
    g.fillRect(0, 0, kBaseWidth, 54);
    g.setColour(juce::Colour(0xff2c303a));
    g.drawHorizontalLine(54, 0.0f, static_cast<float>(kBaseWidth));

    g.setColour(juce::Colour(0xffaabed0));
    g.setFont(juce::FontOptions(11.f, juce::Font::bold));
    auto caption = [&](int x, int w, juce::String text)
    { g.drawText(text, x, 2, w, 16, juce::Justification::centredLeft); };
    caption(18, 162, tr(ru, "Track role", "Роль дорожки"));
    caption(193, 92, tr(ru, "Group", "Группа"));
    caption(295, 135,
            currentRole == TrackRole::MasterHub ? tr(ru, "Genre preset", "Жанр") : tr(ru, "Track", "Дорожка"));
    caption(442, 176, tr(ru, "Presets", "Пресеты"));
    caption(626, 105, tr(ru, "View", "Вид"));
    if (currentRole != TrackRole::MasterHub)
    {
        g.setColour(juce::Colour(0xff80d8ca));
        g.setFont(juce::FontOptions(13.f));
        g.drawFittedText(processorRef.hostTrack.name.isNotEmpty() ? processorRef.hostTrack.name
                                                                  : hmmui::roles[size_t(currentRole)].get(ru),
                         295, 20, 134, 28, juce::Justification::centredLeft, 1);
    }
    auto drawCard = [&g](juce::Rectangle<float> r, const juce::String& title)
    {
        g.setColour(juce::Colour(0xff1b1e24));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(juce::Colour(0xff2b303a));
        g.drawRoundedRectangle(r, 8.0f, 1.0f);

        g.setColour(juce::Colour(0xff8e97a8));
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(title, static_cast<int>(r.getX() + 12.0f), static_cast<int>(r.getY() + 7.0f),
                   static_cast<int>(r.getWidth() - 24.0f), 16, juce::Justification::left);
    };

    paintInspector(g, grp, ru);
    if (currentRole == TrackRole::MasterHub)
    {
        // Карточка 1: Спутники
        drawCard({16.0f, 64.0f, 788.0f, 48.0f}, processorRef.duplicate
                                                    ? tr(ru, "DUPLICATE HUB / BYPASSED", "ДУБЛЬ МАСТЕРА / БАЙПАС")
                                                    : tr(ru, "CONNECTED SATELLITES", "ПОДКЛЮЧЕННЫЕ СПУТНИКИ"));

        g.setColour(juce::Colour(0xffb5bcc7));
        g.setFont(juce::FontOptions(10.f));
        g.drawText(tr(ru, "Click: bypass role   /   Cmd + click: Delta",
                      "Щелчок — обход роли   /   ⌘ + щелчок — слушать вырез"),
                   365, 68, 425, 16, juce::Justification::right);
        for (size_t i = 1; i < kNumRoles; ++i)
        {
            const auto& c = grp.channels[i];
            const int cmd = c.command.load(), count = c.count.load();
            const auto colour = cmd == 1                   ? juce::Colour(0xffffb300)
                                : cmd == 2                 ? juce::Colour(0xff29b6f6)
                                : !count                   ? juce::Colour(0xff8290a4)
                                : c.duckGrDb.load() < -.5f ? juce::Colour(0xffff6843)
                                                           : juce::Colour(0xff59c482);
            const int x = 28 + 59 * (int(i) - 1);
            g.setColour(colour.withAlpha(.18f));
            g.fillRoundedRectangle(float(x), 86, 56, 20, 4);
            g.setColour(colour);
            g.drawRoundedRectangle(float(x), 86, 56, 20, 4, 1);
            g.setFont(juce::FontOptions(10.f, juce::Font::bold));
            auto label = hmmui::badge(i, ru);
            if (cmd)
                label += cmd == 1 ? tr(ru, " B", " О") : tr(ru, " D", " Δ");
            else if (count > 1)
                label += juce::String::fromUTF8(" ×") + juce::String(count);
            g.drawFittedText(label, x + 1, 86, 54, 20, juce::Justification::centred, 1);
        }
        // Карточка 2 (Левая): Баланс, калибровка и Palm-Mute
        drawCard({16.0f, 120.0f, 404.0f, 344.0f}, tr(ru, "MIX DOMINANCE & CALIBRATION", "ПРИОРИТЕТЫ ИНСТРУМЕНТОВ"));

        // Карточка 3 (Правая верх): Master Bus
        drawCard({432.0f, 120.0f, 372.0f, 224.0f}, tr(ru, "MASTER BUS", "МАСТЕР-ШИНА"));

        // Карточка 4 (Правая низ): Громкость и фаза
        drawCard({432.0f, 352.0f, 372.0f, 112.0f}, tr(ru, "LOUDNESS & PHASE", "ГРОМКОСТЬ И ФАЗА"));

        const float stLufs = processorRef.masterShortTermLufs.load(std::memory_order_relaxed);
        const float intLufs = processorRef.masterIntegratedLufs.load(std::memory_order_relaxed);
        const float tpDb = processorRef.masterTruePeakDb.load(std::memory_order_relaxed);
        const float glueGr = processorRef.masterGlueGrDb.load(std::memory_order_relaxed);
        const float limGr = processorRef.masterLimiterGrDb.load(std::memory_order_relaxed);
        const float matchDb = processorRef.masterMatchedGainDb.load(std::memory_order_relaxed);

        if (bypassed && std::abs(matchDb) > 0.1f)
        {
            g.setColour(juce::Colour(0xffffb300));
            g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            g.drawText("A/B " + juce::String(matchDb >= 0.0f ? "+" : "") + juce::String(matchDb, 1) +
                           tr(ru, " dB", " дБ"),
                       639, 358, 94, 16, juce::Justification::right);
        }

        auto drawMetric =
            [&g](float x, float y, float w, const juce::String& lbl, const juce::String& val, juce::Colour col)
        {
            g.setColour(juce::Colour(0xff14161a));
            g.fillRoundedRectangle(x, y, w, 38.0f, 5.0f);
            g.setColour(juce::Colour(0xff8e97a8));
            g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
            g.drawText(lbl, static_cast<int>(x + 3), static_cast<int>(y + 3), static_cast<int>(w - 6), 11,
                       juce::Justification::centred);
            g.setColour(col);
            g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
            g.drawText(val, static_cast<int>(x + 3), static_cast<int>(y + 15), static_cast<int>(w - 6), 19,
                       juce::Justification::centred);
        };

        auto fmtLufs = [](float v) { return (v <= -69.5f) ? juce::String::fromUTF8("−∞") : juce::String(v, 1); };

        drawMetric(444.0f, 380.0f, 68.0f, "LUFS-S", fmtLufs(stLufs),
                   stLufs > -7.0f ? juce::Colour(0xffe04f33) : juce::Colours::white);
        drawMetric(517.0f, 380.0f, 68.0f, "LUFS-I", fmtLufs(intLufs), juce::Colour(0xff29b6f6));
        drawMetric(590.0f, 380.0f, 68.0f, tr(ru, "Est. peak", "ПИК"), fmtLufs(tpDb),
                   tpDb > -0.2f ? juce::Colour(0xffe04f33) : juce::Colour(0xff66bb6a));
        drawMetric(663.0f, 380.0f, 63.0f, tr(ru, "GLUE", "СЖАТИЕ"), juce::String(glueGr, 1),
                   juce::Colour(0xffffb300));
        drawMetric(731.0f, 380.0f, 61.0f, tr(ru, "LIM", "ЛИМИТ"), juce::String(limGr, 1), juce::Colour(0xffe04f33));

        // Шкалы фазовой корреляции (-1 .. +1): Full Mix и Low-End (<150 Hz)
        auto drawPhaseBar = [&g](float x, float y, float w, const juce::String& label, float corr)
        {
            g.setColour(juce::Colour(0xff14161a));
            g.fillRoundedRectangle(x, y, w, 28.0f, 4.0f);

            g.setColour(juce::Colour(0xff8e97a8));
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText(label, static_cast<int>(x + 6), static_cast<int>(y + 2), 96, 12, juce::Justification::left);

            const juce::Colour col = (corr < 0.0f)
                                         ? juce::Colour(0xffe53935)
                                         : (corr < 0.30f ? juce::Colour(0xffffb300) : juce::Colour(0xff43a047));
            g.setColour(col);
            g.drawText((corr >= 0.0f ? "+" : "") + juce::String(corr, 2), static_cast<int>(x + w - 46),
                       static_cast<int>(y + 2), 40, 12, juce::Justification::right);

            const float trackX = x + 6.0f;
            const float trackY = y + 17.0f;
            const float trackW = w - 12.0f;
            const float midX = trackX + trackW * 0.5f;

            g.setColour(juce::Colour(0xff252932));
            g.fillRoundedRectangle(trackX, trackY, trackW, 6.0f, 2.0f);

            const float fillW = std::abs(corr) * (trackW * 0.5f);
            const float fillX = (corr >= 0.0f) ? midX : (midX - fillW);
            g.setColour(col);
            g.fillRoundedRectangle(fillX, trackY, std::max(2.0f, fillW), 6.0f, 2.0f);

            g.setColour(juce::Colour(0xff6b7280));
            g.fillRect(midX - 0.5f, trackY - 1.0f, 1.0f, 8.0f);
        };

        const float phFull = processorRef.masterPhaseFull.load(std::memory_order_relaxed);
        const float phLow = processorRef.masterPhaseLow.load(std::memory_order_relaxed);
        drawPhaseBar(444.0f, 426.0f, 170.0f, tr(ru, "PHASE FULL", "ФАЗА МИКСА"), phFull);
        drawPhaseBar(622.0f, 426.0f, 170.0f, tr(ru, "PHASE <150Hz", "ФАЗА <150Гц"), phLow);

        // Карточка 5 (Низ): Карта конфликтов ИЛИ Tonal Balance Overlay
        const juce::String bottomTitle =
            bypassed ? tr(ru, "GLOBAL A/B BYPASS ACTIVE", "ГЛОБАЛЬНЫЙ БАЙПАС АКТИВЕН")
                     : (showTonalBal ? tr(ru, "TONAL BALANCE OVERLAY (TARGET CORRIDOR vs MASTER MIX)",
                                          "ТОНАЛЬНЫЙ БАЛАНС   /   МИКС И ОРИЕНТИР ЖАНРА")
                                     : tr(ru, "LIVE FREQUENCY CONFLICT HEATMAP (45 Hz - 8 kHz)",
                                          "ЖИВАЯ КАРТА ЧАСТОТНЫХ КОНФЛИКТОВ (45 Гц - 8 кГц)"));
        drawCard({16.0f, 474.0f, 788.0f, 122.0f},
                 !bypassed && showTonalBal && processorRef.hasReference
                     ? tr(ru, "REFERENCE MATCH   /   +/- 2 dB", "СРАВНЕНИЕ С РЕФЕРЕНСОМ   /   +/- 2 дБ")
                     : bottomTitle);

        const float barAreaW = 764.0f;
        const float barW = barAreaW / static_cast<float>(kNumBands) - 4.0f;
        static constexpr std::array<const char*, kNumBands> kFreqLabels = {
            "45",  "63", "90",   "125", "180",  "250", "350",  "500",
            "700", "1k", "1.4k", "2k",  "2.8k", "4k",  "5.6k", "8k"};

        const int presetIdx =
            std::clamp(static_cast<int>(std::round(processorRef.apvts.getRawParameterValue("preset")->load())), 0,
                       static_cast<int>(kGenreTonalTargets.size()) - 1);
        auto target = kGenreTonalTargets[static_cast<size_t>(presetIdx)];
        if (processorRef.hasReference)
            for (size_t b = 0; b < kNumBands; ++b)
            {
                const float v = processorRef.reference[b].load();
                target.minDb[b] = v - 2.f;
                target.maxDb[b] = v + 2.f;
            }

        const float chartTop = 504.0f;
        const float chartH = 68.0f;

        if (showTonalBal)
        {
            // Ось 0 dB
            g.setColour(juce::Colour(0xff2c313d));
            g.drawHorizontalLine(static_cast<int>(chartTop + chartH * 0.5f), 28.0f, 792.0f);

            auto dbToY = [chartTop, chartH](float db) noexcept -> float
            {
                const float norm = std::clamp((db + 12.0f) / 24.0f, 0.0f, 1.0f);
                return chartTop + chartH * (1.0f - norm);
            };

            for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
            {
                const float x = 28.0f + static_cast<float>(b) * (barW + 4.0f);

                // Фон столбца
                g.setColour(juce::Colour(0xff222630));
                g.fillRoundedRectangle(x, chartTop, barW, chartH, 2.5f);

                // Референсный коридор жанра (полупрозрачная рамка)
                const float yMax = dbToY(target.maxDb[b]);
                const float yMin = dbToY(target.minDb[b]);
                g.setColour(juce::Colour(0xff29b6f6).withAlpha(0.18f));
                g.fillRoundedRectangle(x, yMax, barW, std::max(4.0f, yMin - yMax), 2.0f);
                g.setColour(juce::Colour(0xff29b6f6).withAlpha(0.55f));
                g.drawHorizontalLine(static_cast<int>(yMax), x + 1.0f, x + barW - 1.0f);
                g.drawHorizontalLine(static_cast<int>(yMin), x + 1.0f, x + barW - 1.0f);

                // Реальный уровень мастер-шины (относительно среднего по полосам)
                const float relDb = processorRef.masterTonalRelDb[b].load(std::memory_order_relaxed);
                if (relDb > -18.0f)
                {
                    const float yVal = dbToY(relDb);
                    const bool inZone = (relDb >= target.minDb[b] && relDb <= target.maxDb[b]);
                    const bool tooHot = (relDb > target.maxDb[b]);
                    const juce::Colour col = inZone ? juce::Colour(0xff43a047)
                                                    : (tooHot ? juce::Colour(0xffe04f33) : juce::Colour(0xffffb300));

                    const float h = std::max(3.0f, (chartTop + chartH) - yVal);
                    g.setColour(col.withAlpha(0.70f));
                    g.fillRoundedRectangle(x + 4.0f, yVal, barW - 8.0f, h, 2.0f);

                    g.setColour(col);
                    g.fillRoundedRectangle(x + 2.0f, yVal - 1.5f, barW - 4.0f, 3.0f, 1.0f);
                }

                g.setColour(juce::Colour(0xff7d8594));
                g.setFont(juce::FontOptions(9.5f));
                g.drawText((ru ? juce::String(int(kBandCentersHz[b])) : juce::String(kFreqLabels[b])),
                           static_cast<int>(x - 2), 575, static_cast<int>(barW + 4), 14,
                           juce::Justification::centred);
            }
        }
        else
        {
            for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
            {
                const float level = grp.conflictMap[b].load(std::memory_order_relaxed);
                const float x = 28.0f + static_cast<float>(b) * (barW + 4.0f);
                const float h = std::max(3.0f, level * chartH);

                g.setColour(juce::Colour(0xff252932));
                g.fillRoundedRectangle(x, chartTop, barW, chartH, 2.5f);

                const auto barCol = bypassed ? juce::Colours::grey
                                             : (level > 0.65f ? juce::Colour(0xffe04f33) : juce::Colour(0xffff8a3d));
                g.setColour(barCol.withAlpha(0.35f + 0.65f * level));
                g.fillRoundedRectangle(x, chartTop + (chartH - h), barW, h, 2.5f);

                g.setColour(juce::Colour(0xff7d8594));
                g.setFont(juce::FontOptions(9.5f));
                g.drawText((ru ? juce::String(int(kBandCentersHz[b])) : juce::String(kFreqLabels[b])),
                           static_cast<int>(x - 2), 575, static_cast<int>(barW + 4), 14,
                           juce::Justification::centred);
            }
        }
    }
    else
    {
        // =====================================================================
        // РЕЖИМ SATELLITE
        // =====================================================================
        const auto spec = getCleanupSpecForRole(currentRole);
        const bool clean = grp.autoCleanup.load(std::memory_order_relaxed);
        const bool msOn = grp.msDucking.load(std::memory_order_relaxed);
        const bool autoLvl = grp.autoLevel.load(std::memory_order_relaxed);
        const bool locByp = grp.channels[size_t(currentRole)].command.load() == 1 ||
                            processorRef.apvts.getRawParameterValue("localBypass")->load() > 0.5f;
        const float gr = processorRef.currentGainReductionDb.load(std::memory_order_relaxed);
        const float pmGr = processorRef.currentPalmMuteGrDb.load(std::memory_order_relaxed);
        const float drDelta = processorRef.currentDrumDeltaDb.load(std::memory_order_relaxed);
        const float in = processorRef.currentInputLevel.load(std::memory_order_relaxed);
        const float freq = processorRef.activeConflictFreqHz.load(std::memory_order_relaxed);
        const float autoDb = processorRef.currentAutoLevelDb.load(std::memory_order_relaxed);

        drawCard({16.0f, 68.0f, 392.0f, 236.0f},
                 tr(ru, "LOCAL SATELLITE CONTROLS", "ЛОКАЛЬНОЕ УПРАВЛЕНИЕ СПУТНИКОМ"));

        drawCard({420.0f, 68.0f, 384.0f, 236.0f}, tr(ru, "TRACK STATUS & DYNAMICS", "СТАТУС И ДИНАМИКА ДОРОЖКИ"));

        g.setColour((bypassed || locByp) ? juce::Colour(0xffffb300) : juce::Colour(0xff66bb6a));
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        const juce::String statusStr =
            bypassed ? tr(ru, "GLOBAL BYPASS ACTIVE", "МАСТЕР ОТКЛЮЧИЛ ОБРАБОТКУ")
                     : (locByp ? tr(ru, "LOCAL BYPASS ACTIVE", "ОБРАБОТКА ДОРОЖКИ ОТКЛЮЧЕНА")
                               : (isDuckedRole(currentRole)
                                      ? tr(ru, "ACTIVE: DYNAMIC CONFLICT DUCKING", "РАСЧИСТКА КОНФЛИКТОВ")
                                      : tr(ru, "ACTIVE: SIDECHAIN TRIGGER SOURCE", "УПРАВЛЯЕТ ДРУГИМИ ДОРОЖКАМИ")));
        g.drawText(statusStr, 434, 96, 356, 20, juce::Justification::left);

        // Input Envelope
        g.setColour(juce::Colour(0xff252932));
        g.fillRoundedRectangle(434.0f, 124.0f, 356.0f, 22.0f, 4.0f);
        g.setColour(juce::Colour(0xff43a047));
        g.fillRoundedRectangle(434.0f, 124.0f, 356.0f * std::min(1.0f, in), 22.0f, 4.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText(tr(ru, "Input Envelope", "Входящий сигнал"), 442, 124, 220, 22, juce::Justification::left);

        // Вторая шкала: Dynamic Ducking или Drum Transient
        g.setColour(juce::Colour(0xff252932));
        g.fillRoundedRectangle(434.0f, 154.0f, 356.0f, 22.0f, 4.0f);
        if (isDuckedRole(currentRole))
        {
            const float grNorm = std::min(1.0f, std::abs(gr) / 12.0f);
            g.setColour(juce::Colour(0xffe04f33));
            g.fillRoundedRectangle(434.0f, 154.0f, 356.0f * grNorm, 22.0f, 4.0f);
            g.setColour(juce::Colours::white);
            g.drawText(tr(ru, "Dynamic Ducking: ", "Подавление: ") + juce::String(gr, 1) + tr(ru, " dB", " дБ"), 442,
                       154, 280, 22, juce::Justification::left);
        }
        else if (isDrumPunchRole(currentRole))
        {
            const float norm = std::min(1.0f, std::abs(drDelta) / 10.0f);
            g.setColour(drDelta >= 0.0f ? juce::Colour(0xffff8a3d) : juce::Colour(0xff29b6f6));
            g.fillRoundedRectangle(434.0f, 154.0f, 356.0f * norm, 22.0f, 4.0f);
            g.setColour(juce::Colours::white);
            g.drawText(tr(ru, "Transient Shaper: ", "Транзиент-шейпер: ") + (drDelta >= 0.0f ? "+" : "") +
                           juce::String(drDelta, 1) + tr(ru, " dB", " дБ"),
                       442, 154, 280, 22, juce::Justification::left);
        }
        else
        {
            g.setColour(juce::Colour(0xff8e97a8));
            g.drawText(tr(ru, "Ducking: N/A (Trigger Source)", "Дорожка управляет подавлением"), 442, 154, 320, 22,
                       juce::Justification::left);
        }

        g.setColour(juce::Colour(0xffcfd6e2));
        g.setFont(juce::FontOptions(12.0f));
        int infoY = 188;
        if (isDuckedRole(currentRole))
        {
            g.drawText(
                tr(ru, "Auto-Target Freq: ", "Целевая частота: ") +
                    (freq > 0 ? juce::String(static_cast<int>(freq)) + tr(ru, " Hz", " Гц") : juce::String("--")),
                434, infoY, 356, 18, juce::Justification::left);
            infoY += 20;
        }
        if (isRiffRole(currentRole))
        {
            g.setColour(std::abs(pmGr) > 0.5f ? juce::Colour(0xffff8a3d) : juce::Colour(0xffcfd6e2));
            g.drawText(tr(ru, "Palm-Mute ", "Палм-мьют ") + juce::String(int(processorRef.palmCenter.load())) +
                           tr(ru, " Hz   ", " Гц   ") + juce::String(pmGr, 1) + tr(ru, " dB", " дБ"),
                       434, infoY, 356, 18, juce::Justification::left);
            g.setColour(juce::Colour(0xffcfd6e2));
            infoY += 20;
        }

        const juce::String cleanText =
            clean ? (tr(ru, "Auto Cleanup: HPF ", "Срез низа   ") + juce::String(static_cast<int>(spec.hpfHz)) +
                     tr(ru, " Hz | LPF ", " Гц   /   срез верха   ") + juce::String(spec.lpfHz / 1000.0f, 1) +
                     tr(ru, " kHz", " кГц"))
                  : tr(ru, "Auto Cleanup: OFF", "Авто-очистка: ВЫКЛ");
        g.drawText(cleanText, 434, infoY, 356, 18, juce::Justification::left);
        infoY += 20;

        if (isGuitarRole(currentRole) || currentRole == TrackRole::SynthFX)
        {
            g.drawText(processorRef.getTotalNumOutputChannels() == 1 ? tr(ru, "Mode: Mono", "Режим: Моно")
                       : msOn ? tr(ru, "Mode: Mid/Side (Mid 100% / Side 30%)", "Центр 100% / края 30%")
                              : tr(ru, "Mode: Linked Stereo (L/R)", "Связанное стерео"),
                       434, infoY, 356, 18, juce::Justification::left);
            infoY += 20;
        }

        g.drawText(tr(ru, "Auto-Level Trim: ", "Автоуровень мастера   ") +
                       (autoLvl ? ((autoDb >= 0.0f ? "+" : "") + juce::String(autoDb, 1) + tr(ru, " dB", " дБ"))
                                : tr(ru, "OFF", "ВЫКЛ")),
                   434, infoY, 356, 18, juce::Justification::left);

        drawCard({16.0f, 316.0f, 788.0f, 280.0f},
                 tr(ru, "LIVE TRACK SPECTRUM (45 Hz - 8 kHz)", "СПЕКТР ДОРОЖКИ В РЕАЛЬНОМ ВРЕМЕНИ (45 Гц - 8 кГц)"));

        const float barAreaW = 764.0f;
        const float barW = barAreaW / static_cast<float>(kNumBands) - 4.0f;
        static constexpr std::array<const char*, kNumBands> kFreqLabels = {
            "45",  "63", "90",   "125", "180",  "250", "350",  "500",
            "700", "1k", "1.4k", "2k",  "2.8k", "4k",  "5.6k", "8k"};

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            const float level = std::clamp(processorRef.localSpectrum[b].load(std::memory_order_relaxed), 0.0f, 1.0f);
            const float x = 28.0f + static_cast<float>(b) * (barW + 4.0f);
            const float h = std::max(4.0f, level * 212.0f);

            const bool isTargetBand = isDuckedRole(currentRole) &&
                                      std::abs(kBandCentersHz[b] - freq) < (kBandCentersHz[b] * 0.22f) &&
                                      std::abs(gr) > 0.5f;

            const bool isPmBand = isRiffRole(currentRole) && (b >= 3 && b <= 5) && std::abs(pmGr) > 0.8f;

            g.setColour(juce::Colour(0xff252932));
            g.fillRoundedRectangle(x, 348.0f, barW, 212.0f, 3.0f);

            const auto col = isTargetBand ? juce::Colour(0xffe04f33)
                                          : (isPmBand ? juce::Colour(0xffff8a3d) : juce::Colour(0xff26a69a));
            g.setColour(col.withAlpha(0.35f + 0.65f * level));
            g.fillRoundedRectangle(x, 348.0f + (212.0f - h), barW, h, 3.0f);

            g.setColour((isTargetBand || isPmBand) ? col : juce::Colour(0xff7d8594));
            g.setFont(juce::FontOptions(10.0f, (isTargetBand || isPmBand) ? juce::Font::bold : juce::Font::plain));
            g.drawText((ru ? juce::String(int(kBandCentersHz[b])) : juce::String(kFreqLabels[b])),
                       static_cast<int>(x - 2), 566, static_cast<int>(barW + 4), 16, juce::Justification::centred);
        }
    }
}

void HeavyMixMasterEditor::layoutContent()
{
    // Шапка (820 px)

    int xPos = 24;
    for (size_t i = 0; i < tools.size(); ++i)
    {
        bool on = production::applies(i, currentRole);
        tools[i].setVisible(on);
        toolLabels[i].setVisible(on);
        if (on)
        {
            toolLabels[i].setBounds(xPos, 703, 92, 28);
            tools[i].setBounds(xPos + 93, 703, 156, 28);
            xPos += 260;
        }
    }
    scope.setBounds(288, 124, 120, 21);
    classic.setBounds(28, 240, 154, 25);
    quality.setBounds(23, 614, 141, 25);
    widthLabel.setBounds(164, 614, 68, 25);
    widthKnob.setBounds(232, 614, 207, 25);
    calibrate.setBounds(451, 614, 159, 25);
    referenceBtn.setBounds(618, 614, 140, 25);
    clearRef.setBounds(764, 614, 30, 25);
    adaptive.setBounds(28, 614, 148, 25);
    fizzLabel.setBounds(188, 614, 100, 25);
    fizzKnob.setBounds(292, 614, 420, 25);
    subLabel.setBounds(26, 614, 68, 25);
    subKnob.setBounds(96, 614, 176, 25);
    gritLabel.setBounds(282, 614, 68, 25);
    gritKnob.setBounds(352, 614, 176, 25);
    sepLabel.setBounds(538, 614, 72, 25);
    sepKnob.setBounds(610, 614, 182, 25);
    roleBox.setBounds(16, 19, 170, 29);
    groupBox.setBounds(192, 19, 96, 29);
    presetBox.setBounds(294, 19, 137, 29);
    savePresetBtn.setBounds(438, 19, 88, 29);
    loadPresetBtn.setBounds(531, 19, 84, 29);
    zoomBtn.setBounds(622, 19, 56, 29);
    langButton.setBounds(683, 19, 40, 29);
    bypassToggle.setBounds(728, 19, 78, 29);
    // Master Hub: Левая колонка (10 слайдеров)
    auto placeLeft = [](int y, juce::Label& lbl, juce::Slider& sld)
    {
        lbl.setBounds(28, y, 98, 24);
        sld.setBounds(128, y, 280, 24);
    };

    placeLeft(148, clearLabel, clearSlider);
    placeLeft(178, sensLabel, sensSlider);
    placeLeft(208, palmMuteLabel, palmMuteSlider);

    placeLeft(242, drumsLabel, drumsSlider);
    placeLeft(272, bassLabel, bassSlider);
    placeLeft(302, riff1Label, riff1Slider);
    placeLeft(332, riff2Label, riff2Slider);
    placeLeft(362, soloLabel, soloSlider);
    placeLeft(392, vocalsLabel, vocalsSlider);
    placeLeft(422, synthLabel, synthSlider);

    // Master Hub: Правая колонка
    osBox.setBounds(618, 124, 68, 22);
    limiterToggle.setBounds(690, 124, 102, 22);

    msToggle.setBounds(444, 152, 112, 22);
    cleanupToggle.setBounds(560, 152, 114, 22);
    matchBypassToggle.setBounds(678, 152, 114, 22);

    autoRmsToggle.setBounds(444, 178, 172, 22);
    autoLvlToggle.setBounds(620, 178, 172, 22);

    auto placeRight = [](int y, juce::Label& lbl, juce::Slider& sld)
    {
        lbl.setBounds(444, y, 90, 24);
        sld.setBounds(536, y, 256, 24);
    };

    placeRight(210, monoBassLabel, monoBassSlider);
    placeRight(240, punchLabel, punchSlider);
    placeRight(270, limDriveLabel, limDriveSlider);
    placeRight(300, ceilingLabel, ceilingSlider);

    resetLufsBtn.setBounds(742, 356, 52, 21);
    analyzerModeBtn.setBounds(650, 479, 142, 20);

    // Satellite: Локальное управление
    localBypassToggle.setBounds(28, 100, 178, 28);
    deltaToggle.setBounds(216, 100, 178, 28);

    auto placeSat = [](int y, juce::Label& lbl, juce::Slider& sld)
    {
        lbl.setBounds(28, y, 98, 26);
        sld.setBounds(128, y, 266, 26);
    };

    int satY = 144;
    if (isDuckedRole(currentRole))
    {
        placeSat(satY, duckTrimLabel, duckTrimSlider);
        satY += 40;
    }
    if (isRiffRole(currentRole))
    {
        placeSat(satY, pmTrimLabel, pmTrimSlider);
        satY += 40;
    }
    if (isDrumPunchRole(currentRole))
    {
        placeSat(satY, drumPunchLabel, drumPunchSlider);
        satY += 40;
        placeSat(satY, drumTailLabel, drumTailSlider);
        satY += 40;
    }
    placeSat(satY, outTrimLabel, outTrimSlider);
}

void HeavyMixMasterEditor::resized()
{
    layoutContent();
}

void HeavyMixMasterEditor::badgeClick(const juce::MouseEvent& event)
{
    if (currentRole != TrackRole::MasterHub || event.y < 86 || event.y >= 106 || event.x < 28)
        return;
    const int idx = (event.x - 28) / 59 + 1;
    if (idx >= int(kNumRoles) || (event.x - 28) % 59 >= 56)
        return;
    const bool delta = event.mods.isCommandDown();
    if (delta && !isDuckedRole(TrackRole(idx)))
        return;
    auto& c = processorRef.mixBus->group(groupBox.getSelectedId() - 1).channels[size_t(idx)];
    const int cmd = delta ? 2 : 1;
    if (c.active || c.command)
        c.command = c.command == cmd ? 0 : cmd;
    contentView.repaint();
}

void HeavyMixMasterEditor::loadReference()
{
    fileChooser = std::make_unique<juce::FileChooser>(tr(lastLang == 1, "Reference", "Выберите референс"),
                                                      juce::File{}, "*.wav;*.aif;*.aiff;*.flac");
    fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles |
                                 juce::FileBrowserComponent::canSelectMultipleItems,
                             [this](const juce::FileChooser& fc)
                             {
                                 auto files = fc.getResults();
                                 if (files.isEmpty())
                                     return;
                                 double off = studioView.isVisible() ? studioView.start.getValue() : 0,
                                        duration = studioView.isVisible() ? studioView.length.getValue() : 300;
                                 refJob = std::make_shared<ReferenceReader>();
                                 workers.addJob([job = refJob, files, off, duration]
                                                { job->batch(files, off, duration); });
                             });
}

void HeavyMixMasterEditor::updateTools()
{
    const bool ru = lastLang == 1;
    if (panel.isVisible())
        panel.sync();
    hearCut.setButtonText(tr(ru, "Hold: removed resonances", "Удерживать · вырезы"));
    hearAdded.setButtonText(tr(ru, "Hold: added harmonics", "Удерживать · гармоники"));

    auto& cal = processorRef.calibration;
    const int status = cal.state.load();
    const bool busy = status == Calibration::recording || status == Calibration::requested;
    calibrate.setEnabled(!busy);
    calibrate.setButtonText(busy ? tr(ru, "Scan  ", "Замер  ") + juce::String(cal.percent.load()) + "%"
                            : status == Calibration::noSignal ? tr(ru, "RETRY / NO SIGNAL", "ПОВТОР / НЕТ СИГНАЛА")
                                                              : tr(ru, "AUTO-CALIBRATE", "АВТОКАЛИБРОВКА"));
    if (refJob && refJob->state.load() != 0)
    {
        if (refJob->state == 1)
        {
            processorRef.refMetrics.set(refJob->metrics);
            processorRef.refMeasured = true;
            processorRef.setReference(refJob->curve);
            showTonalBal = true;
            lastLang = -1;
        }
        else
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                                                   tr(ru, "Reference", "Референс"),
                                                   tr(ru, "No usable audio.", "Не удалось прочитать аудиосигнал."));
        refJob.reset();
    }
    referenceBtn.setEnabled(!refJob);
    referenceBtn.setButtonText(refJob                      ? "..."
                               : processorRef.hasReference ? tr(ru, "REPLACE REF", "ЗАМЕНИТЬ РЕФ.")
                                                           : tr(ru, "LOAD REF", "РЕФЕРЕНС"));
    clearRef.setEnabled(!refJob && processorRef.hasReference);
    const int mode = quality.getSelectedId() - 1;
    osBox.setVisible(currentRole == TrackRole::MasterHub && mode != 1 && mode != 3);
}

void HeavyMixMasterEditor::paintInspector(juce::Graphics& g, const MixGroupBus& bus, bool ru)
{
    g.setColour(juce::Colour(0xff1d2027));
    g.fillRoundedRectangle(16, 604, 788, 90, 8);
    g.setFont(juce::FontOptions(11.f, juce::Font::bold));
    g.setColour(juce::Colour(0xffd6dae0));
    if (currentRole == TrackRole::MasterHub)
    {
        if (quality.getSelectedId() == 2 || quality.getSelectedId() == 4)
            g.drawText(quality.getSelectedId() == 2 ? "1x" : "4x", 619, 124, 67, 22, juce::Justification::centred);
        int x = 26;
        for (auto role : {TrackRole::Bass, TrackRole::RiffGuitar1, TrackRole::RiffGuitar2, TrackRole::SoloGuitar,
                          TrackRole::SynthFX})
        {
            const auto& channel = bus.channels[size_t(role)];
            const auto src = size_t(channel.source.load());
            const bool cut = src > 0 && src < kNumRoles && channel.duckGrDb.load() < -.05f;
            g.setColour(juce::Colour(0xff2a2e37));
            g.fillRoundedRectangle(float(x), 648, 147, 37, 4);
            g.setColour(cut ? juce::Colour(0xffff8a3d) : juce::Colour(0xffa0a9b5));
            auto name = hmmui::badge(size_t(role), ru);
            if (cut)
                name += "  <  " + hmmui::badge(src, ru);
            g.drawText(name, x, 650, 147, 15, juce::Justification::centred);
            g.drawText(cut ? juce::String(int(channel.freq.load())) + tr(ru, " Hz   ", " Гц   ") +
                                 juce::String(channel.duckGrDb.load(), 1) + tr(ru, " dB", " дБ")
                           : "--",
                       x, 666, 147, 16, juce::Justification::centred);
            x += 155;
        }
        return;
    }
    const auto& channel = bus.channels[size_t(currentRole)];
    const int cmd = channel.command.load();
    const size_t src = size_t(processorRef.trigger.load());
    const bool bass = currentRole == TrackRole::Bass;
    if (!bass && !isGuitarRole(currentRole) && currentRole != TrackRole::Vocals)
        g.drawText(tr(ru, "SATELLITE  /  TRIGGER SOURCE", "СПУТНИК  /  ИСТОЧНИК"), 28, 615, 700, 25,
                   juce::Justification::left);
    juce::String status = hmmui::badge(size_t(currentRole), ru) + "   x" + juce::String(channel.count.load());
    if (cmd)
        status += cmd == 1 ? tr(ru, "   /   HUB BYPASS", "   /   ОБХОД С МАСТЕРА")
                           : tr(ru, "   /   HUB DELTA", "   /   ВЫРЕЗ С МАСТЕРА");
    if (src && src < kNumRoles)
        status += "   <   " + hmmui::badge(src, ru) + "   " +
                  juce::String(int(processorRef.activeConflictFreqHz.load())) + tr(ru, " Hz", " Гц");
    if (isGuitarRole(currentRole) || currentRole == TrackRole::Vocals)
        status += tr(ru, "    /    FIZZ  ", "    /    РЕЗКОСТЬ  ") + juce::String(processorRef.fizzCut.load(), 1) +
                  tr(ru, " dB", " дБ");
    if (!bus.owner.load())
        status += tr(ru, "  /  NO HUB", "  /  НЕТ МАСТЕРА");
    if (processorRef.slotFull)
        status = tr(ru, "GROUP FULL (64)", "ГРУППА ЗАПОЛНЕНА (64)");
    g.drawText(status, 28, 652, 764, 28, juce::Justification::left);
}

void HeavyMixMasterEditor::updateNavigation()
{
    auto& bus = processorRef.mixBus->group(std::clamp(groupBox.getSelectedId() - 1, 0, 3));
    int n = 0;
    for (auto& channel : bus.channels)
        n += channel.count.load();
    int page = engineBox.isVisible()    ? 1
               : studioView.isVisible() ? studioView.selectedPage()
               : panel.isVisible()      ? 10 + panel.selectedPage()
                                        : 0;
    navigation.sync(lastLang == 1, currentRole, page, n, bus.owner.load() != nullptr);
}
void HeavyMixMasterEditor::navigate(int page)
{
    updateNavigation();
    if (page == navigation.page)
        return;
    if (panel.isVisible())
        panel.dismiss();
    if (studioView.isVisible())
        studioView.close();
    const bool master = currentRole == TrackRole::MasterHub;
    engineBox.setVisible(!master && page == 1);
    updateEngine();
    if (master)
    {
        if (page > 0 && page <= 9)
            studioView.open(Studio::pages[page - 1]);
        if (page >= 10 && page <= 13)
            panel.open(page - 10);
    }
    updateNavigation();
    contentView.repaint();
}
bool HeavyMixMasterEditor::keyPressed(const juce::KeyPress& key)
{
    int k = key.getKeyCode();
    if (k == juce::KeyPress::escapeKey)
    {
        navigate(0);
        return true;
    }
    if (currentRole == TrackRole::MasterHub && k >= '1' && k <= '9' && !key.getModifiers().isAnyModifierKeyDown())
    {
        navigate(k - '0');
        return true;
    }
    return false;
}
