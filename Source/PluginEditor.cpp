#include "PluginEditor.h"
#include <cmath>

HeavyMixMasterEditor::HeavyMixMasterEditor(HeavyMixMasterProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p)
{
    setLookAndFeel(&lookAndFeel);
    setSize(760, 560);

    // Шапка: Role, Mix Group, Preset, Language, A/B Bypass
    roleBox.addItemList({
        "Master Hub", "Kick", "Snare", "Toms", "Overheads", "Bass",
        "Riff Guitar 1", "Riff Guitar 2", "Solo Guitar", "Vocals", "Synth / FX"
    }, 1);
    addAndMakeVisible(roleBox);
    roleAttach = std::make_unique<ComboAttach>(processorRef.apvts, "role", roleBox);

    groupBox.addItemList({ "Group A", "Group B", "Group C", "Group D" }, 1);
    addAndMakeVisible(groupBox);
    groupAttach = std::make_unique<ComboAttach>(processorRef.apvts, "mixGroup", groupBox);

    presetBox.addItemList({ "Modern Metal", "Djent", "Classic Rock", "Industrial" }, 1);
    const int initPreset = std::clamp(
        static_cast<int>(std::round(processorRef.apvts.getRawParameterValue("preset")->load())),
        0, static_cast<int>(kGenrePresets.size()) - 1);
    presetBox.setSelectedId(initPreset + 1, juce::dontSendNotification);
    addAndMakeVisible(presetBox);

    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx < static_cast<int>(kGenrePresets.size()))
            applyPreset(idx);
    };

    langButton.onClick = [this]
    {
        const int next = 1 - processorRef.mixBus->uiLanguage.load(std::memory_order_relaxed);
        processorRef.mixBus->uiLanguage.store(next, std::memory_order_relaxed);
        updateLocalization();
    };
    addAndMakeVisible(langButton);

    resetLufsBtn.onClick = [this] { processorRef.requestLufsReset(); };
    addAndMakeVisible(resetLufsBtn);

    auto styleToggle = [](juce::ToggleButton& btn, juce::Colour accent)
    {
        btn.setColour(juce::ToggleButton::tickColourId, accent);
    };

    styleToggle(msToggle,          juce::Colour(0xffe04f33));
    styleToggle(cleanupToggle,     juce::Colour(0xffe04f33));
    styleToggle(autoRmsToggle,     juce::Colour(0xff26a69a));
    styleToggle(autoLvlToggle,     juce::Colour(0xff26a69a));
    styleToggle(limiterToggle,     juce::Colour(0xffe04f33));
    styleToggle(bypassToggle,      juce::Colour(0xffffb300));
    styleToggle(localBypassToggle, juce::Colour(0xffffb300));
    styleToggle(deltaToggle,       juce::Colour(0xff29b6f6));

    for (auto* b : std::initializer_list<juce::ToggleButton*>{
        &msToggle, &cleanupToggle, &autoRmsToggle, &autoLvlToggle,
        &limiterToggle, &bypassToggle, &localBypassToggle, &deltaToggle })
    {
        addAndMakeVisible(b);
    }

    msAttach          = std::make_unique<ButtonAttach>(processorRef.apvts, "msDucking",    msToggle);
    cleanupAttach     = std::make_unique<ButtonAttach>(processorRef.apvts, "autoCleanup",  cleanupToggle);
    autoRmsAttach     = std::make_unique<ButtonAttach>(processorRef.apvts, "autoRmsNorm",  autoRmsToggle);
    autoLvlAttach     = std::make_unique<ButtonAttach>(processorRef.apvts, "autoLevel",    autoLvlToggle);
    limiterAttach     = std::make_unique<ButtonAttach>(processorRef.apvts, "limiterOn",    limiterToggle);
    bypassAttach      = std::make_unique<ButtonAttach>(processorRef.apvts, "globalBypass", bypassToggle);
    localBypassAttach = std::make_unique<ButtonAttach>(processorRef.apvts, "localBypass",  localBypassToggle);
    deltaAttach       = std::make_unique<ButtonAttach>(processorRef.apvts, "deltaSolo",    deltaToggle);

    // Слайдеры Master Hub
    setupSlider(clearSlider,    clearLabel,    "Conflict Clear", "",   juce::Colour(0xffe04f33));
    setupSlider(sensSlider,     sensLabel,     "Sensitivity",    " dB", juce::Colour(0xff26a69a));
    setupSlider(drumsSlider,    drumsLabel,    "Drums Focus",    "",   juce::Colour(0xffe04f33));
    setupSlider(bassSlider,     bassLabel,     "Bass Focus",     "",   juce::Colour(0xffe04f33));
    setupSlider(riff1Slider,    riff1Label,    "Riff Guitar 1",  "",   juce::Colour(0xffe04f33));
    setupSlider(riff2Slider,    riff2Label,    "Riff Guitar 2",  "",   juce::Colour(0xffe04f33));
    setupSlider(soloSlider,     soloLabel,     "Solo Guitar",    "",   juce::Colour(0xffe04f33));
    setupSlider(vocalsSlider,   vocalsLabel,   "Vocals Focus",   "",   juce::Colour(0xffe04f33));
    setupSlider(synthSlider,    synthLabel,    "Synth / FX",     "",   juce::Colour(0xffe04f33));

    setupSlider(monoBassSlider, monoBassLabel, "Mono Bass",      " Hz", juce::Colour(0xff29b6f6));
    setupSlider(punchSlider,    punchLabel,    "Master Punch",   "",    juce::Colour(0xffe04f33));
    setupSlider(limDriveSlider, limDriveLabel, "Limiter Drive",  " dB", juce::Colour(0xffe04f33));
    setupSlider(ceilingSlider,  ceilingLabel,  "Ceiling",        " dB", juce::Colour(0xffffb300));

    // Слайдеры Satellite
    setupSlider(duckTrimSlider, duckTrimLabel, "Duck Trim",      "x",   juce::Colour(0xffe04f33));
    setupSlider(outTrimSlider,  outTrimLabel,  "Output Trim",    " dB", juce::Colour(0xff26a69a));

    clearAttach    = std::make_unique<SliderAttach>(processorRef.apvts, "conflictClear", clearSlider);
    sensAttach     = std::make_unique<SliderAttach>(processorRef.apvts, "sensitivityDb", sensSlider);
    drumsAttach    = std::make_unique<SliderAttach>(processorRef.apvts, "drumsFocus",    drumsSlider);
    bassAttach     = std::make_unique<SliderAttach>(processorRef.apvts, "bassFocus",     bassSlider);
    riff1Attach    = std::make_unique<SliderAttach>(processorRef.apvts, "riff1Focus",    riff1Slider);
    riff2Attach    = std::make_unique<SliderAttach>(processorRef.apvts, "riff2Focus",    riff2Slider);
    soloAttach     = std::make_unique<SliderAttach>(processorRef.apvts, "soloFocus",     soloSlider);
    vocalsAttach   = std::make_unique<SliderAttach>(processorRef.apvts, "vocalsFocus",   vocalsSlider);
    synthAttach    = std::make_unique<SliderAttach>(processorRef.apvts, "synthFocus",    synthSlider);

    monoBassAttach = std::make_unique<SliderAttach>(processorRef.apvts, "monoBassHz",    monoBassSlider);
    punchAttach    = std::make_unique<SliderAttach>(processorRef.apvts, "masterPunch",   punchSlider);
    limDriveAttach = std::make_unique<SliderAttach>(processorRef.apvts, "limiterDrive",  limDriveSlider);
    ceilingAttach  = std::make_unique<SliderAttach>(processorRef.apvts, "masterCeiling", ceilingSlider);

    duckTrimAttach = std::make_unique<SliderAttach>(processorRef.apvts, "duckTrim",      duckTrimSlider);
    outTrimAttach  = std::make_unique<SliderAttach>(processorRef.apvts, "outputTrimDb",  outTrimSlider);

    currentRole = static_cast<TrackRole>(std::max(0, roleBox.getSelectedId() - 1));
    updateVisibility();
    updateLocalization();
    startTimerHz(30);
}

HeavyMixMasterEditor::~HeavyMixMasterEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void HeavyMixMasterEditor::setupSlider(juce::Slider& slider, juce::Label& label,
                                       const juce::String& text, const juce::String& suffix,
                                       juce::Colour accent)
{
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 20);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::thumbColourId, accent);
    addAndMakeVisible(slider);

    label.setText(text, juce::dontSendNotification);
    label.setFont(juce::FontOptions(12.5f));
    label.setColour(juce::Label::textColourId, juce::Colour(0xffd6dae0));
    addAndMakeVisible(label);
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

    setParam("preset",        static_cast<float>(presetIndex));
    setParam("conflictClear", p.conflictClear);
    setParam("sensitivityDb", p.sensitivityDb);
    setParam("drumsFocus",    p.drumsFocus);
    setParam("bassFocus",     p.bassFocus);
    setParam("riff1Focus",    p.riff1Focus);
    setParam("riff2Focus",    p.riff2Focus);
    setParam("soloFocus",     p.soloFocus);
    setParam("vocalsFocus",   p.vocalsFocus);
    setParam("synthFocus",    p.synthFocus);
    setParam("masterPunch",   p.masterPunch);
    setParam("monoBassHz",    p.monoBassHz);
}

void HeavyMixMasterEditor::updateLocalization()
{
    const int lang = processorRef.mixBus->uiLanguage.load(std::memory_order_relaxed);
    if (lang == lastLang)
        return;
    lastLang = lang;
    const bool ru = (lang == 1);

    langButton.setButtonText(ru ? "RU" : "EN");
    bypassToggle.setButtonText(ru ? "A/B БАЙПАС" : "A/B BYPASS");
    msToggle.setButtonText(ru ? "M/S Гитары" : "M/S Guitars");
    cleanupToggle.setButtonText(ru ? "Авто HPF/LPF" : "Auto HPF/LPF");
    autoRmsToggle.setButtonText(ru ? "Авто-RMS" : "Auto-RMS");
    autoLvlToggle.setButtonText(ru ? "Авто-Баланс" : "Auto-Level");
    limiterToggle.setButtonText(ru ? "TP Лимитер" : "TP Limiter");

    localBypassToggle.setButtonText(ru ? "ЛОК. БАЙПАС" : "LOCAL BYPASS");
    deltaToggle.setButtonText(ru ? "ДЕЛЬТА (Вырез)" : "DELTA (Solo Cut)");

    clearLabel.setText(ru ? "Очистка микса" : "Conflict Clear", juce::dontSendNotification);
    sensLabel.setText(ru ? "Чувствит." : "Sensitivity", juce::dontSendNotification);
    drumsLabel.setText(ru ? "Барабаны" : "Drums Focus", juce::dontSendNotification);
    bassLabel.setText(ru ? "Бас-гитара" : "Bass Focus", juce::dontSendNotification);
    riff1Label.setText(ru ? "Рифф-гитара 1" : "Riff Guitar 1", juce::dontSendNotification);
    riff2Label.setText(ru ? "Рифф-гитара 2" : "Riff Guitar 2", juce::dontSendNotification);
    soloLabel.setText(ru ? "Соло-гитара" : "Solo Guitar", juce::dontSendNotification);
    vocalsLabel.setText(ru ? "Вокал" : "Vocals Focus", juce::dontSendNotification);
    synthLabel.setText(ru ? "Синты / FX" : "Synth / FX", juce::dontSendNotification);

    monoBassLabel.setText(ru ? "Моно-бас" : "Mono Bass", juce::dontSendNotification);
    punchLabel.setText(ru ? "Панч / Склейка" : "Master Punch", juce::dontSendNotification);
    limDriveLabel.setText(ru ? "Разгон лимит." : "Limiter Drive", juce::dontSendNotification);
    ceilingLabel.setText(ru ? "Потолок (dBTP)" : "Ceiling", juce::dontSendNotification);

    duckTrimLabel.setText(ru ? "Глубина выреза" : "Duck Trim", juce::dontSendNotification);
    outTrimLabel.setText(ru ? "Выход (Trim)" : "Output Trim", juce::dontSendNotification);
}

void HeavyMixMasterEditor::updateVisibility()
{
    const bool isMaster = (currentRole == TrackRole::MasterHub);

    for (auto* c : std::initializer_list<juce::Component*>{
        &presetBox, &bypassToggle, &msToggle, &cleanupToggle, &autoRmsToggle, &autoLvlToggle, &limiterToggle, &resetLufsBtn,
        &clearSlider, &clearLabel, &sensSlider, &sensLabel,
        &drumsSlider, &drumsLabel, &bassSlider, &bassLabel,
        &riff1Slider, &riff1Label, &riff2Slider, &riff2Label,
        &soloSlider, &soloLabel, &vocalsSlider, &vocalsLabel, &synthSlider, &synthLabel,
        &monoBassSlider, &monoBassLabel, &punchSlider, &punchLabel,
        &limDriveSlider, &limDriveLabel, &ceilingSlider, &ceilingLabel })
    {
        c->setVisible(isMaster);
    }

    const bool ducked = (!isMaster && isDuckedRole(currentRole));
    localBypassToggle.setVisible(!isMaster);
    outTrimSlider.setVisible(!isMaster);
    outTrimLabel.setVisible(!isMaster);
    deltaToggle.setVisible(ducked);
    duckTrimSlider.setVisible(ducked);
    duckTrimLabel.setVisible(ducked);
}

void HeavyMixMasterEditor::timerCallback()
{
    const auto roleNow = static_cast<TrackRole>(std::max(0, roleBox.getSelectedId() - 1));
    if (roleNow != currentRole)
    {
        currentRole = roleNow;
        updateVisibility();
    }

    const int hostPreset = std::clamp(
        static_cast<int>(std::round(processorRef.apvts.getRawParameterValue("preset")->load())),
        0, static_cast<int>(kGenrePresets.size()) - 1);
    if (presetBox.getSelectedId() != hostPreset + 1)
        presetBox.setSelectedId(hostPreset + 1, juce::dontSendNotification);

    updateLocalization();
    repaint();
}

void HeavyMixMasterEditor::paint(juce::Graphics& g)
{
    const bool ru = (processorRef.mixBus->uiLanguage.load(std::memory_order_relaxed) == 1);
    const int groupIdx = std::clamp(
        static_cast<int>(std::round(processorRef.apvts.getRawParameterValue("mixGroup")->load())),
        0, static_cast<int>(kNumGroups) - 1);
    const auto& grp = processorRef.mixBus->group(groupIdx);
    const bool bypassed = grp.globalBypass.load(std::memory_order_relaxed);

    // Фон
    g.fillAll(juce::Colour(0xff14161a));

    // Верхняя панель (Header)
    g.setColour(juce::Colour(0xff1c1f26));
    g.fillRect(0, 0, getWidth(), 54);
    g.setColour(juce::Colour(0xff2c303a));
    g.drawHorizontalLine(54, 0.0f, static_cast<float>(getWidth()));

    g.setColour(juce::Colour(0xffe04f33));
    g.fillRoundedRectangle(16.0f, 14.0f, 5.0f, 26.0f, 2.0f);

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText("HEAVY MIX MASTER", 28, 12, 200, 20, juce::Justification::left);
    g.setColour(juce::Colour(0xff8a92a0));
    g.setFont(juce::FontOptions(10.5f));
    g.drawText("v1.0  |  METAL MIXING SUITE", 28, 31, 200, 14, juce::Justification::left);

    auto drawCard = [&g](juce::Rectangle<float> r, const juce::String& title)
    {
        g.setColour(juce::Colour(0xff1b1e24));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(juce::Colour(0xff2b303a));
        g.drawRoundedRectangle(r, 8.0f, 1.0f);

        g.setColour(juce::Colour(0xff8e97a8));
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(title, static_cast<int>(r.getX() + 12.0f), static_cast<int>(r.getY() + 8.0f),
                   static_cast<int>(r.getWidth() - 24.0f), 16, juce::Justification::left);
    };

    if (currentRole == TrackRole::MasterHub)
    {
        // Панель 1: Спутники (живой статус подключенных шин)
        drawCard({ 16.0f, 66.0f, 728.0f, 50.0f }, ru ? "ПОДКЛЮЧЕННЫЕ СПУТНИКИ" : "CONNECTED SATELLITES");

        static constexpr std::array<const char*, 10> kBadgeNames = {
            "KICK", "SNARE", "TOMS", "OH", "BASS", "RIFF 1", "RIFF 2", "SOLO", "VOCAL", "SYNTH"
        };

        const float badgeW = 66.0f;
        const float gap    = 4.8f;
        for (size_t i = 0; i < kBadgeNames.size(); ++i)
        {
            const auto& chData = grp.channels[i + 1];
            const bool active  = chData.active.load(std::memory_order_relaxed);
            const float gr     = std::abs(chData.duckGrDb.load(std::memory_order_relaxed));
            const float bx     = 28.0f + static_cast<float>(i) * (badgeW + gap);
            const float by     = 88.0f;

            const juce::Colour col = !active ? juce::Colour(0xff262a33)
                                   : (gr > 0.4f ? juce::Colour(0xffe04f33) : juce::Colour(0xff2e7d32));
            g.setColour(col.withAlpha(active ? 0.25f : 1.0f));
            g.fillRoundedRectangle(bx, by, badgeW, 20.0f, 4.0f);
            g.setColour(active ? col : juce::Colour(0xff383d49));
            g.drawRoundedRectangle(bx, by, badgeW, 20.0f, 4.0f, 1.0f);

            g.setColour(active ? juce::Colours::white : juce::Colour(0xff6b7280));
            g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            g.drawText(kBadgeNames[i], static_cast<int>(bx), static_cast<int>(by),
                       static_cast<int>(badgeW), 20, juce::Justification::centred);
        }

        // Панель 2 (Левая): Баланс микса и калибровка
        drawCard({ 16.0f, 126.0f, 376.0f, 314.0f },
                 ru ? "БАЛАНС ПРИОРИТЕТОВ И КАЛИБРОВКА" : "MIX DOMINANCE & CALIBRATION");

        // Панель 3 (Правая верх): Режимы и Мастер-шина
        drawCard({ 404.0f, 126.0f, 340.0f, 224.0f },
                 ru ? "МАСТЕР-ШИНА: МОНО-БАС / ПАНЧ / ЛИМИТЕР" : "MASTER BUS: MONO BASS / PUNCH / LIMITER");

        // Панель 4 (Правая низ): LUFS & True Peak метры
        drawCard({ 404.0f, 360.0f, 340.0f, 80.0f },
                 ru ? "ГРОМКОСТЬ (ITU-R BS.1770-4) И ПИКИ" : "LOUDNESS (BS.1770-4) & DYNAMICS");

        const float stLufs  = processorRef.masterShortTermLufs.load(std::memory_order_relaxed);
        const float intLufs = processorRef.masterIntegratedLufs.load(std::memory_order_relaxed);
        const float tpDb    = processorRef.masterTruePeakDb.load(std::memory_order_relaxed);
        const float glueGr  = processorRef.masterGlueGrDb.load(std::memory_order_relaxed);
        const float limGr   = processorRef.masterLimiterGrDb.load(std::memory_order_relaxed);

        auto drawMetric = [&g](float x, float y, float w, const juce::String& lbl,
                               const juce::String& val, juce::Colour col)
        {
            g.setColour(juce::Colour(0xff14161a));
            g.fillRoundedRectangle(x, y, w, 42.0f, 5.0f);
            g.setColour(juce::Colour(0xff8e97a8));
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText(lbl, static_cast<int>(x + 4), static_cast<int>(y + 4), static_cast<int>(w - 8), 12, juce::Justification::centred);
            g.setColour(col);
            g.setFont(juce::FontOptions(13.5f, juce::Font::bold));
            g.drawText(val, static_cast<int>(x + 4), static_cast<int>(y + 18), static_cast<int>(w - 8), 20, juce::Justification::centred);
        };

        auto fmtLufs = [](float v) { return (v <= -69.5f) ? "-inf" : juce::String(v, 1); };

        drawMetric(416.0f, 388.0f, 66.0f, "ST LUFS",  fmtLufs(stLufs),  stLufs > -7.0f ? juce::Colour(0xffe04f33) : juce::Colours::white);
        drawMetric(486.0f, 388.0f, 66.0f, "INT LUFS", fmtLufs(intLufs), juce::Colour(0xff29b6f6));
        drawMetric(556.0f, 388.0f, 64.0f, "TP dBTP",  fmtLufs(tpDb),    tpDb > -0.2f ? juce::Colour(0xffe04f33) : juce::Colour(0xff66bb6a));
        drawMetric(624.0f, 388.0f, 56.0f, "GLUE",     juce::String(glueGr, 1), juce::Colour(0xffffb300));
        drawMetric(684.0f, 388.0f, 50.0f, "LIM",      juce::String(limGr, 1),  juce::Colour(0xffe04f33));

        // Панель 5 (Низ): 16-полосная карта конфликтов
        drawCard({ 16.0f, 450.0f, 728.0f, 96.0f },
                 bypassed ? (ru ? "ГЛОБАЛЬНЫЙ БАЙПАС АКТИВЕН" : "GLOBAL A/B BYPASS ACTIVE")
                          : (ru ? "ЖИВАЯ КАРТА ЧАСТОТНЫХ КОНФЛИКТОВ (45 Гц – 8 кГц)"
                                : "LIVE FREQUENCY CONFLICT HEATMAP (45 Hz - 8 kHz)"));

        const float barAreaW = 704.0f;
        const float barW     = barAreaW / static_cast<float>(kNumBands) - 4.0f;
        static constexpr std::array<const char*, kNumBands> kFreqLabels = {
            "45", "63", "90", "125", "180", "250", "350", "500",
            "700", "1k", "1.4k", "2k", "2.8k", "4k", "5.6k", "8k"
        };

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            const float level = grp.conflictMap[b].load(std::memory_order_relaxed);
            const float x = 28.0f + static_cast<float>(b) * (barW + 4.0f);
            const float h = std::max(3.0f, level * 46.0f);

            g.setColour(juce::Colour(0xff252932));
            g.fillRoundedRectangle(x, 476.0f, barW, 46.0f, 2.5f);

            const auto barCol = bypassed ? juce::Colours::grey
                              : (level > 0.65f ? juce::Colour(0xffe04f33) : juce::Colour(0xffff8a3d));
            g.setColour(barCol.withAlpha(0.35f + 0.65f * level));
            g.fillRoundedRectangle(x, 476.0f + (46.0f - h), barW, h, 2.5f);

            g.setColour(juce::Colour(0xff7d8594));
            g.setFont(juce::FontOptions(9.5f));
            g.drawText(kFreqLabels[b], static_cast<int>(x - 2), 524, static_cast<int>(barW + 4), 14, juce::Justification::centred);
        }
    }
    else
    {
        // =====================================================================
        // РЕЖИМ SATELLITE (единый чистый 760x560 интерфейс без ресайза окна)
        // =====================================================================
        const auto spec     = getCleanupSpecForRole(currentRole);
        const bool clean    = grp.autoCleanup.load(std::memory_order_relaxed);
        const bool msOn     = grp.msDucking.load(std::memory_order_relaxed);
        const bool autoLvl  = grp.autoLevel.load(std::memory_order_relaxed);
        const bool locByp   = processorRef.apvts.getRawParameterValue("localBypass")->load() > 0.5f;
        const float gr      = processorRef.currentGainReductionDb.load(std::memory_order_relaxed);
        const float in      = processorRef.currentInputLevel.load(std::memory_order_relaxed);
        const float freq    = processorRef.activeConflictFreqHz.load(std::memory_order_relaxed);
        const float autoDb  = processorRef.currentAutoLevelDb.load(std::memory_order_relaxed);

        drawCard({ 16.0f, 68.0f, 360.0f, 226.0f },
                 ru ? "ЛОКАЛЬНОЕ УПРАВЛЕНИЕ СПУТНИКОМ" : "LOCAL SATELLITE CONTROLS");

        drawCard({ 388.0f, 68.0f, 356.0f, 226.0f },
                 ru ? "СТАТУС И ДИНАМИКА ДОРОЖКИ" : "TRACK STATUS & DYNAMICS");

        // Индикатор статуса
        g.setColour((bypassed || locByp) ? juce::Colour(0xffffb300) : juce::Colour(0xff66bb6a));
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        const juce::String statusStr = bypassed
            ? (ru ? "ГЛОБАЛЬНЫЙ БАЙПАС (Master Hub)" : "GLOBAL BYPASS ACTIVE")
            : (locByp ? (ru ? "ЛОКАЛЬНЫЙ БАЙПАС АКТИВЕН" : "LOCAL BYPASS ACTIVE")
                      : (isDuckedRole(currentRole)
                            ? (ru ? "АКТИВЕН: ДИНАМИЧЕСКИЙ ДАКИНГ" : "ACTIVE: DYNAMIC CONFLICT DUCKING")
                            : (ru ? "АКТИВЕН: ИСТОЧНИК САЙДЧЕЙНА" : "ACTIVE: SIDECHAIN TRIGGER SOURCE")));
        g.drawText(statusStr, 402, 98, 328, 20, juce::Justification::left);

        // Input Envelope
        g.setColour(juce::Colour(0xff252932));
        g.fillRoundedRectangle(402.0f, 128.0f, 328.0f, 22.0f, 4.0f);
        g.setColour(juce::Colour(0xff43a047));
        g.fillRoundedRectangle(402.0f, 128.0f, 328.0f * std::min(1.0f, in), 22.0f, 4.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText(ru ? "Входящий сигнал" : "Input Envelope", 410, 128, 200, 22, juce::Justification::left);

        // Gain Reduction
        g.setColour(juce::Colour(0xff252932));
        g.fillRoundedRectangle(402.0f, 160.0f, 328.0f, 22.0f, 4.0f);
        if (isDuckedRole(currentRole))
        {
            const float grNorm = std::min(1.0f, std::abs(gr) / 12.0f);
            g.setColour(juce::Colour(0xffe04f33));
            g.fillRoundedRectangle(402.0f, 160.0f, 328.0f * grNorm, 22.0f, 4.0f);
            g.setColour(juce::Colours::white);
            g.drawText((ru ? "Подавление: " : "Dynamic Ducking: ") + juce::String(gr, 1) + " dB",
                       410, 160, 260, 22, juce::Justification::left);
        }
        else
        {
            g.setColour(juce::Colour(0xff8e97a8));
            g.drawText(ru ? "Дакинг: не применяется (роль-источник)" : "Ducking: N/A (Trigger Source)",
                       410, 160, 300, 22, juce::Justification::left);
        }

        // Техническая сводка
        g.setColour(juce::Colour(0xffcfd6e2));
        g.setFont(juce::FontOptions(12.0f));
        int infoY = 196;
        if (isDuckedRole(currentRole))
        {
            g.drawText((ru ? "Целевая частота выреза: " : "Auto-Target Freq: ")
                       + juce::String(static_cast<int>(freq)) + " Hz",
                       402, infoY, 328, 18, juce::Justification::left);
            infoY += 20;
        }

        const juce::String cleanText = clean
            ? ((ru ? "Авто-очистка: HPF " : "Auto Cleanup: HPF ")
               + juce::String(static_cast<int>(spec.hpfHz)) + " Hz | LPF "
               + juce::String(spec.lpfHz / 1000.0f, 1) + " kHz")
            : (ru ? "Авто-очистка: ВЫКЛ" : "Auto Cleanup: OFF");
        g.drawText(cleanText, 402, infoY, 328, 18, juce::Justification::left);
        infoY += 20;

        if (isGuitarRole(currentRole) || currentRole == TrackRole::SynthFX)
        {
            g.drawText(msOn ? (ru ? "Режим: Mid/Side (Mid 100% / Side 25%)" : "Mode: Mid/Side (Mid 100% / Side 25%)")
                            : (ru ? "Режим: Стерео (L/R)" : "Mode: Linked Stereo (L/R)"),
                       402, infoY, 328, 18, juce::Justification::left);
            infoY += 20;
        }

        g.drawText((ru ? "Авто-Баланс (Master): " : "Auto-Level Trim: ")
                   + (autoLvl ? ((autoDb >= 0.0f ? "+" : "") + juce::String(autoDb, 1) + " dB")
                              : (ru ? "ВЫКЛ" : "OFF")),
                   402, infoY, 328, 18, juce::Justification::left);

        // Нижняя панель: Локальный 16-полосный спектр дорожки + маркер вырезаемой частоты
        drawCard({ 16.0f, 306.0f, 728.0f, 240.0f },
                 ru ? "СПЕКТР ДОРОЖКИ В РЕАЛЬНОМ ВРЕМЕНИ (45 Гц – 8 кГц)"
                    : "LIVE TRACK SPECTRUM (45 Hz - 8 kHz)");

        const float barAreaW = 704.0f;
        const float barW     = barAreaW / static_cast<float>(kNumBands) - 4.0f;
        static constexpr std::array<const char*, kNumBands> kFreqLabels = {
            "45", "63", "90", "125", "180", "250", "350", "500",
            "700", "1k", "1.4k", "2k", "2.8k", "4k", "5.6k", "8k"
        };

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            const float level = std::clamp(processorRef.localSpectrum[b].load(std::memory_order_relaxed), 0.0f, 1.0f);
            const float x = 28.0f + static_cast<float>(b) * (barW + 4.0f);
            const float h = std::max(4.0f, level * 176.0f);

            const bool isTargetBand = isDuckedRole(currentRole)
                && std::abs(kBandCentersHz[b] - freq) < (kBandCentersHz[b] * 0.22f)
                && std::abs(gr) > 0.5f;

            g.setColour(juce::Colour(0xff252932));
            g.fillRoundedRectangle(x, 338.0f, barW, 176.0f, 3.0f);

            const auto col = isTargetBand ? juce::Colour(0xffe04f33) : juce::Colour(0xff26a69a);
            g.setColour(col.withAlpha(0.35f + 0.65f * level));
            g.fillRoundedRectangle(x, 338.0f + (176.0f - h), barW, h, 3.0f);

            g.setColour(isTargetBand ? juce::Colour(0xffe04f33) : juce::Colour(0xff7d8594));
            g.setFont(juce::FontOptions(10.0f, isTargetBand ? juce::Font::bold : juce::Font::plain));
            g.drawText(kFreqLabels[b], static_cast<int>(x - 2), 518, static_cast<int>(barW + 4), 16, juce::Justification::centred);
        }
    }
}

void HeavyMixMasterEditor::resized()
{
    // Шапка
    roleBox.setBounds(224, 14, 138, 26);
    groupBox.setBounds(368, 14, 90, 26);
    presetBox.setBounds(464, 14, 132, 26);
    langButton.setBounds(602, 14, 34, 26);
    bypassToggle.setBounds(642, 14, 102, 26);

    // Master Hub: Левая колонка (Баланс и калибровка)
    auto placeLeft = [](int y, juce::Label& lbl, juce::Slider& sld)
    {
        lbl.setBounds(28, y, 102, 24);
        sld.setBounds(132, y, 248, 24);
    };

    placeLeft(156, clearLabel,  clearSlider);
    placeLeft(186, sensLabel,   sensSlider);
    placeLeft(224, drumsLabel,  drumsSlider);
    placeLeft(254, bassLabel,   bassSlider);
    placeLeft(284, riff1Label,  riff1Slider);
    placeLeft(314, riff2Label,  riff2Slider);
    placeLeft(344, soloLabel,   soloSlider);
    placeLeft(374, vocalsLabel, vocalsSlider);
    placeLeft(404, synthLabel,  synthSlider);

    // Master Hub: Правая колонка (Тумблеры + Мастер-шина)
    msToggle.setBounds(416, 154, 154, 24);
    cleanupToggle.setBounds(578, 154, 154, 24);
    autoRmsToggle.setBounds(416, 184, 154, 24);
    autoLvlToggle.setBounds(578, 184, 154, 24);

    auto placeRight = [](int y, juce::Label& lbl, juce::Slider& sld)
    {
        lbl.setBounds(416, y, 96, 24);
        sld.setBounds(514, y, 218, 24);
    };

    placeRight(218, monoBassLabel, monoBassSlider);
    placeRight(248, punchLabel,    punchSlider);
    placeRight(278, limDriveLabel, limDriveSlider);
    placeRight(308, ceilingLabel,  ceilingSlider);

    limiterToggle.setBounds(624, 128, 108, 22);
    resetLufsBtn.setBounds(696, 364, 38, 18);

    // Satellite: Локальное управление
    localBypassToggle.setBounds(28, 102, 162, 28);
    deltaToggle.setBounds(200, 102, 162, 28);

    duckTrimLabel.setBounds(28, 154, 106, 26);
    duckTrimSlider.setBounds(136, 154, 226, 26);

    outTrimLabel.setBounds(28, 198, 106, 26);
    outTrimSlider.setBounds(136, 198, 226, 26);
}
