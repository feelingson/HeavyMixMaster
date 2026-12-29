#pragma once
#include "InterfaceText.h"

class Workbench final : public juce::Component
{
    HeavyMixMasterProcessor& p;
    using S = juce::String;
    using C = juce::Colour;
    std::array<juce::TextButton, 4> write;
    S feedback;
    int confirm = -1, last = -1;
    S letter(size_t i) const { return S::charToString(int('A' + i)); }
    void scene(size_t index, bool store)
    {
        if (store && p.storedCount(index) > 0 && confirm != int(index))
        {
            confirm = int(index);
            feedback = t("Press again to replace ", "Повторите для перезаписи ") + letter(index);
            sync();
            return;
        }
        confirm = -1;
        const int n = p.groupScene(index, store);
        if (n < 0)
            feedback = n == -2 ? t("Finish calibration first", "Завершите калибровку")
                               : t("Check group, roles and membership. No changes made.",
                                   "Проверьте группу, роли и состав. Изменений нет.");
        else
        {
            last = int(index);
            feedback = letter(index) +
                       (store ? t(" saved  /  units: ", " сохранён  /  экземпляров: ")
                              : t(" recalled  /  units: ", " загружен  /  экземпляров: ")) +
                       S(n);
        }
        sync();
    }
    std::array<juce::TextButton, 4> actions;
    std::array<juce::ToggleButton, 9> locks;
    juce::TextButton close{"X"};
    int page = 0;
    bool ru() const { return p.mixBus->uiLanguage.load() == 1; }
    S t(const char* en, const char* other) const { return S::fromUTF8(ru() ? other : en); }
    MixGroupBus& bus() { return p.mixBus->group(int(p.apvts.getRawParameterValue("mixGroup")->load())); }
    void settle()
    {
        if (p.comparing)
            p.applyProposal(p.committed, false);
    }

  public:
    int selectedPage() const { return page; }
    std::function<void()> browse;
    explicit Workbench(HeavyMixMasterProcessor& proc) : p(proc)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            addChildComponent(write[i]);
            write[i].setBounds(33 + int(i) * 188, 316, 156, 32);
            write[i].onClick = [this, i] { scene(i, true); };
        }
        addAndMakeVisible(close);
        close.setBounds(666, 14, 104, 30);
        close.onClick = [this] { dismiss(); };
        for (size_t i = 0; i < actions.size(); ++i)
        {
            addAndMakeVisible(actions[i]);
            actions[i].setBounds(22 + int(i) * 188, 615, 179, 34);
            actions[i].onClick = [this, i] { act(i); };
        }
        for (size_t i = 0; i < locks.size(); ++i)
        {
            auto& b = locks[i];
            addAndMakeVisible(b);
            b.setBounds(640, 147 + int(i) * 44, 114, 31);
            b.onClick = [this, i] { p.locked[i] = locks[i].getToggleState(); };
        }
    }
    void dismiss()
    {
        settle();
        setVisible(false);
    }
    void open(int index)
    {
        if (page != index)
            settle();
        confirm = -1;
        page = index;
        setVisible(true);
        toFront(false);
        sync();
    }
    void act(size_t i)
    {
        if (page == 3)
        {
            scene(i, false);
            return;
        }
        if (page == 0)
        {
            if (i == 0)
                for (auto& channel : bus().channels)
                    channel.command = 0;
            if (i == 1)
                p.requestLufsReset();
        }
        else if (page == 1)
        {
            if (i == 0)
                p.requestCalibration();
            if (i == 1)
                p.applyProposal(true, true);
            if (i == 2)
                p.applyProposal(false, true);
            if (i == 3)
                p.applyProposal(p.comparing ? p.committed : !p.committed, false);
        }
        else if (page == 2)
        {
            if (i == 0 && browse)
                browse();
            if (i == 1)
                p.requestLufsReset();
        }
        sync();
    }
    void sync()
    {
        if (!isVisible())
            return;
        const bool ok = p.proposalValid();

        for (size_t j = 0; j < 4; ++j)
        {
            write[j].setVisible(page == 3);
            write[j].setButtonText((confirm == int(j) ? t("Replace ", "Заменить ") : t("Store ", "Сохранить ")) +
                                   letter(j));
        }
        close.setButtonText(t("Home", "Главная"));
        for (size_t i = 0; i < locks.size(); ++i)
        {
            auto& b = locks[i];
            b.setVisible(page == 1);
            b.setEnabled(!p.comparing && !p.committed);
            b.setButtonText(t("Lock", "Защита"));
            b.setToggleState(p.locked[i], juce::dontSendNotification);
        }
        std::array<S, 4> labels{};
        if (page == 0)
            labels = {t("Clear Hub B/D", "Снять обход и вырез"), t("Reset meters", "Сброс измерений"), "", ""};
        if (page == 1)
            labels = {t("Measure 5 s", "Замер 5 с"), t("Apply", "Применить"), t("Undo", "Вернуть"),
                      p.comparing ? t("End comparison", "Конец сравнения") : t("Compare", "Сравнить")};
        if (page == 2)
            labels = {t("Load reference", "Загрузить референс"), t("Reset mix", "Новый замер"), "", ""};
        if (page == 3)
            for (size_t i = 0; i < 4; ++i)
                labels[i] = t("Recall ", "Загрузить ") + letter(i);
        const auto status = p.calibration.state.load();
        for (size_t i = 0; i < actions.size(); ++i)
        {
            auto& b = actions[i];
            b.setVisible(labels[i].isNotEmpty());
            b.setButtonText(labels[i]);
            if (page == 3)
                b.setEnabled(p.storedCount(i) > 0);
            else
                b.setEnabled(page != 1 ||
                             (i == 0 ? status != Calibration::requested && status != Calibration::recording
                                     : ok && (i != 2 || p.committed || p.comparing)));
        }
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(C(0xff141820));
        g.setColour(C(0xff394452));
        g.drawRect(getLocalBounds());
        auto text = [&](int x, int y, int w, const S& value, C col = C(0xffe1e6ee), float size = 14)
        {
            g.setColour(col);
            g.setFont(juce::FontOptions(size));
            g.drawFittedText(value, x, y, w, 26, juce::Justification::centredLeft, 1);
        };
        const C blue(0xff63c7fa), amber(0xffffae56), muted(0xffa4afbd), green(0xff75d8aa);
        int active = 10 + page;
        g.setColour(C(0xff202b39));
        g.fillRect(0, 0, 788, 58);
        text(20, 5, 630, hmmui::sections[active].get(ru()), C(0xffffaf82), 19);
        text(20, 28, 633, hmmui::intro[active].get(ru()), C(0xffbfd1df), 13);
        auto& b = bus();
        if (page == 3)
        {
            text(24, 70, 740, t("Mix snapshots  /  current group", "Снимки микса  /  текущая группа"), blue, 19);
            text(24, 104, 740,
                 t("Store captures the master and each satellite. Recall uses their own settings.",
                   "Сохранение включает мастер и индивидуальные настройки спутников."),
                 muted);
            for (size_t i = 0; i < 4; ++i)
            {
                int x = 22 + 188 * int(i), n = p.storedCount(i);
                g.setColour(C(0xff202733));
                g.fillRoundedRectangle(float(x), 162, 179, 210, 8);
                g.setColour(int(i) == last ? green : blue);
                g.setFont(juce::FontOptions(44.f, juce::Font::bold));
                g.drawText(letter(i), x, 188, 179, 60, juce::Justification::centred);
                g.setFont(juce::FontOptions(13.f));
                g.drawText(n ? S(n) + t(" units", " экз.") : t("Empty", "Пусто"), x, 260, 179, 28,
                           juce::Justification::centred);
            }
            text(26, 398, 733, feedback, amber, 16);
            text(26, 458, 737,
                 t("Track roles, group, Delta and bypass are preserved.",
                   "Роли, группа, вырез и обход остаются без изменений."),
                 muted);
            text(26, 490, 737,
                 t("Stop playback before changing latency. Disable automation write.",
                   "Остановите воспроизведение при смене задержки. Отключите запись автоматизации."),
                 muted);
            text(26, 522, 737,
                 t("Save the DAW project to keep all four snapshots.", "Сохраните проект, чтобы не потерять снимки."),
                 muted);
            return;
        }
        for (int i = 0; i < 9; ++i)
        {
            g.setColour(C(i % 2 ? 0xff1a202a : 0xff202733));
            g.fillRoundedRectangle(20, 144 + 44.f * i, 748, 38, 5);
        }
        if (page == 0)
        {
            text(26, 64, 730,
                 t("Live checks   /   advisory thresholds", "Проверка сигнала   /   ориентировочные пороги"), blue,
                 18);
            int y = 150;
            auto row = [&](S label, S value, bool warn)
            {
                text(34, y, 270, label);
                text(308, y, 445, value, warn ? amber : green);
                y += 44;
            };
            auto list = [&](int flag)
            {
                S names;
                for (size_t i = 1; i < kNumRoles; ++i)
                {
                    auto& r = b.channels[i];
                    if ((r.issues.load() & flag) || (flag == 1 && r.command == 1) || (flag == 2 && r.command == 2))
                    {
                        if (names.isNotEmpty())
                            names += "  ";
                        names += hmmui::badge(i, ru());
                    }
                }
                return names;
            };
            S missing;
            for (auto role : {TrackRole::Bass, TrackRole::RiffGuitar1, TrackRole::RiffGuitar2})
                if (!b.roleData(role).active)
                    missing += hmmui::badge(size_t(role), ru()) + " ";
            if (!b.roleData(TrackRole::Kick).active && !b.roleData(TrackRole::FullDrums).active)
                missing += t("KICK / DRUMS", "БОЧКА / УДАРНЫЕ");
            const bool clash = b.duplicates > 0 || !b.owner.load() || b.overflow > 0;
            row(t("Master / capacity", "Мастер / слоты"),
                !b.owner.load()    ? t("No master", "Нет мастера")
                : b.duplicates > 0 ? t("Duplicate master", "Два мастера")
                : b.overflow > 0   ? t("Group full", "Группа заполнена")
                                   : t("OK", "В норме"),
                clash);
            row(t("Absent roles (optional)", "Отсутствуют (справочно)"),
                missing.isEmpty() ? t("OK", "В норме") : missing, missing.isNotEmpty());
            for (int flag : {4, 2, 1})
            {
                S value = list(flag);
                if (flag == 1 && b.globalBypass)
                    value += t("  HUB", "  МАСТЕР");
                row(flag == 4   ? t("Peak >= 0 dBFS / 2 s", "Пик от 0 дБ за 2 с")
                    : flag == 2 ? t("Delta", "Вырез")
                                : t("Bypass", "Обход"),
                    value.isEmpty() ? t("OK", "В норме") : value, value.isNotEmpty());
            }
            float gr = std::min(b.roleData(TrackRole::RiffGuitar1).duckGrDb.load(),
                                b.roleData(TrackRole::RiffGuitar2).duckGrDb.load());
            row(t("Guitar cut", "Срез гитар"), S(gr, 1) + t(" dB", " дБ"), gr < -6);
            float overlap = 0;
            for (size_t j = 0; j < 4; ++j)
                overlap = std::max(overlap, std::sqrt(b.bandsFor(TrackRole::Bass)[j].load() *
                                                      std::max(b.bandsFor(TrackRole::Kick)[j].load(),
                                                               b.bandsFor(TrackRole::FullDrums)[j].load())));
            row(t("Kick / bass overlap", "Бочка / бас"), S(overlap, 2), overlap > .8f);
            float phase = p.masterPhaseFull, lo = p.masterPhaseLow;
            row(t("Phase   full / low", "Фаза   микс / низ"), S(phase, 2) + "  /  " + S(lo, 2), phase < 0 || lo < 0);
            float lim = p.masterLimiterGrDb, tp = p.masterTruePeakDb;
            row(t("Limiter GR / peak", "Лимитер / пик"),
                S(lim, 1) + t(" dB   /   ", " дБ   /   ") + S(tp, 2) + " dBTP",
                lim < -5 || tp > p.apvts.getRawParameterValue("masterCeiling")->load() + .1f);
            text(26, 560, 736,
                 t("Clear only removes temporary Hub commands. Local controls stay unchanged.",
                   "Сброс снимает временные команды мастера. Локальные настройки сохраняются."),
                 muted);
        }
        else if (page == 1)
        {
            const char* calNames[] = {"Чувствительность, дБ", "Расчистка конфликтов", "Ударные",     "Бас",
                                      "Ритм-гитара 1",        "Ритм-гитара 2",        "Соло-гитара", "Вокал",
                                      "Синтезатор и эффекты"};
            auto& cal = p.calibration;
            const bool ok = p.previewReady && cal.state == Calibration::ready;
            text(25, 63, 730,
                 t("Signal ", "Сигнал ") + S(cal.validMs.load() * .001, 1) + t(" s   /   ", " с   /   ") +
                     S(cal.percent.load()) + "%   " +
                     (cal.state == Calibration::noSignal
                          ? t("Insufficient signal or context changed", "Мало сигнала или изменился проект")
                      : p.comparing ? t("Comparing", "Сравнение")
                      : p.committed ? t("Applied", "Применено")
                      : ok          ? t("Proposal ready", "Предложение готово")
                                    : ""),
                 blue, 17);
            text(32, 108, 300, t("Parameter", "Параметр"), muted);
            text(320, 108, 140, t("Before", "Было"), muted);
            text(476, 108, 150, t("Proposed", "Предложено"), muted);
            for (size_t i = 0; i < 9; ++i)
            {
                const int y = 150 + 44 * int(i);
                text(32, y, 281, ru() ? S::fromUTF8(calNames[i]) : p.apvts.getParameter(p.calIds[i])->getName(64));
                text(320, y, 137, S(ok ? p.before[i] : p.apvts.getRawParameterValue(p.calIds[i])->load(), 2));
                text(476, y, 130, ok && Calibration::hasValue(i, p.after[i]) ? S(p.after[i], 2) : "--",
                     p.locked[i] ? muted : green);
            }
            S live;
            for (size_t i = 1; i < kNumRoles; ++i)
                if (cal.live.load() & (1 << i))
                    live += hmmui::badge(i, ru()) + "  ";
            text(26, 550, 735, live, blue);
            text(26, 580, 735,
                 t("Compare changes host parameters temporarily. Turn off automation write first.",
                   "Сравнение временно меняет параметры. Выключите запись автоматизации."),
                 muted, 13);
        }
        else if (page == 2)
        {
            auto m = p.metrics.get(), r = p.refMetrics.get();
            bool valid = p.hasReference && p.refMeasured;
            text(25, 63, 735,
                 valid ? t("Mix vs reference", "Микс и референс")
                       : t("Load audio to measure the reference", "Загрузите файл для анализа референса"),
                 blue, 17);
            text(329, 108, 130, t("Mix", "Микс"), muted);
            text(462, 108, 150, t("Reference", "Референс"), muted);
            text(619, 108, 120, t("Difference", "Разница"), muted);
            const S labels[] = {t("Integrated LUFS", "Громкость за весь замер, LUFS"),
                                t("True Peak (dBTP)", "Истинный пик, дБТП"),
                                t("Peak / RMS (dB)", "Пик / RMS (дБ)"),
                                t("Dynamics P90-P10 (dB)", "Динамика P90-P10 (дБ)"),
                                t("Energy <150 Hz (%)", "Энергия <150 Гц (%)"),
                                t("Side <150 Hz (%)", "Боковой сигнал до 150 Гц (%)"),
                                t("Side 150 Hz - 3 kHz (%)", "Боковой сигнал 150 Гц – 3 кГц (%)"),
                                t("Side >3 kHz (%)", "Боковой сигнал от 3 кГц (%)")};
            for (size_t i = 0; i < m.size(); ++i)
            {
                int y = 150 + int(i) * 44;
                text(32, y, 282, labels[i]);
                text(329, y, 110, S(m[i], 1));
                text(462, y, 132, valid ? S(r[i], 1) : "--", blue);
                text(619, y, 117, valid ? S(m[i] - r[i], 1) : "--", green);
            }
            text(30, 510, 720,
                 t("Tonal overlay is available in Tonal Balance.",
                   "Сравнение спектров доступно на странице «Подбор звучания»."),
                 muted);
            text(26, 560, 735,
                 t("Measure comparable sections. Reset before transport starts.",
                   "Сравнивайте похожие участки. Перед воспроизведением сбросьте измерения."),
                 muted);
        }
    }
};
