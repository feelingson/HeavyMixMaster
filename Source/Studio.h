#pragma once
#include "InterfaceText.h"
#include <map>

class Studio final : public juce::Component
{
    using Unit = HeavyMixMasterProcessor;
    using Str = juce::String;
    using SliderLink = juce::AudioProcessorValueTreeState::SliderAttachment;
    Unit& p;
    std::array<juce::TextButton, 120> buttons;
    std::array<juce::Slider, 32> sliders;
    std::array<std::unique_ptr<SliderLink>, 32> links;
    std::array<Str, 32> names;
    int nb = 0, ns = 0, page = 0, offset = 0, section = -1;
    bool ru = false, preview = false, applied = false, scanning = false;
    unsigned lastFrame = 0;
    double elapsed = 0;
    float duckHz = 0, duckDb = 0;
    Str duckTrack;
    struct Row
    {
        Str id, name;
        bool mute = false, solo = false, delta = false, canDelta = false;
        juce::Colour colour;
        float meter = 0, trim = 0, duck = 0;
        float base = 0, goal = 0, level = -100, overlap = 0;
        double power = 0;
        int samples = 0, role = 0;
        bool lock = false, valid = false;
    };
    std::map<Str, Row> rows;
    std::vector<Str> order;
    struct Section
    {
        double power = 0, peak = 0, width = 0, low = 0, high = 0, seconds = 0;
        int n = 0;
    };
    Section sections[6];
    Str t(const char* en, const char* other) const { return Str::fromUTF8(ru ? other : en); }
    Str fmt(double v) const
    {
        auto s = Str(v, 1);
        return ru ? s.replaceCharacter('.', ',') : s;
    }
    template <class Fn> void visit(Fn fn)
    {
        const juce::ScopedLock lock(p.editors->guard);
        for (auto* u : p.editors->processors)
            if (u != &p)
                fn(*u);
    }
    bool member(Unit& u)
    {
        return p.value("role") == 0 && !p.duplicate && u.value("role") > 0 &&
               u.value("mixGroup") == p.value("mixGroup");
    }
    static void put(Unit& u, const char* id, float v)
    {
        auto* a = u.apvts.getParameter(id);
        a->beginChangeGesture();
        a->setValueNotifyingHost(a->convertTo0to1(v));
        a->endChangeGesture();
    }
    void cancel()
    {
        for (int i = 0; i < 4; ++i)
        {
            auto& bus = p.mixBus->group(i);
            if (bus.owner == &p)
                bus.clearListen();
        }
        endDrag();
        p.drivePreview = -1;
        p.listenMode = 0;
        p.previewEQ = 0;
        preview = false;
        visit(
            [&](Unit& u)
            {
                if (rows.count(u.channelId))
                    u.previewTrim = 0;
            });
    }
    void balance(int action)
    {
        cancel();
        preview = action == 1;
        visit(
            [&](Unit& u)
            {
                if (!member(u) || !rows.count(u.channelId))
                    return;
                auto& a = rows[u.channelId];
                if (!a.valid || a.lock || u.value("role") != a.role ||
                    std::abs(u.value("outputTrimDb") - (action == 3 ? a.goal : a.base)) > .001)
                    return;
                if (preview)
                {
                    u.previewGroup = int(p.value("mixGroup"));
                    u.previewRole = a.role;
                    u.previewBase = a.base;
                    u.previewTrim = a.goal - a.base;
                }
                else
                    put(u, "outputTrimDb", action == 3 ? a.base : a.goal);
            });
        applied = action == 2;
        layout();
    }
    void scan()
    {
        cancel();
        scanning = true;
        elapsed = 0;
        applied = false;
        for (auto& item : rows)
        {
            auto& a = item.second;
            a.samples = 0;
            a.power = 0;
            a.valid = false;
            a.overlap = 0;
        }
        layout();
    }
    void finish()
    {
        scanning = false;
        std::vector<float> levels;
        for (auto& id : order)
        {
            auto& a = rows[id];
            if (a.samples)
            {
                a.level = float(10 * std::log10(a.power / a.samples + 1e-12));
                a.valid = a.level > -60;
                if (a.valid)
                    levels.push_back(a.level + a.base);
            }
        }
        if (!levels.empty())
        {
            std::sort(levels.begin(), levels.end());
            auto mid = (levels[levels.size() / 2] + levels[(levels.size() - 1) / 2]) * .5f;
            for (auto& id : order)
            {
                auto& a = rows[id];
                if (a.valid)
                    a.goal = studio::trim(a.base, a.level + a.base, mid);
            }
        }
        layout();
    }
    juce::TextButton& btn(Str label, int x, int y, int w, std::function<void()> cb, bool on = false)
    {
        auto& b = buttons[nb++];
        b.setButtonText(label);
        b.setTitle(label);
        b.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        b.setBounds(x, y, w, 30);
        b.setVisible(true);
        b.setColour(juce::TextButton::buttonColourId, juce::Colour(on ? 0xffbf492a : 0xff303b4c));
        b.onClick = [cb]
        {
            auto run = cb;
            run();
        };
        b.setEnabled(true);
        b.setTooltip(label);
        return b;
    }
    juce::Slider& knob(const char* id, int x, int y, int w = 350)
    {
        auto& s = sliders[ns];
        s.setBounds(x + 110, y, w - 110, 30);
        s.setVisible(true);
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 67, 24);
        s.setNumDecimalPlacesToDisplay(1);
        names[ns] = hmmui::param(id, ru);
        s.setTooltip(names[ns] + t(" · drag to adjust", " · перетащите для настройки"));
        s.onDragStart = [this, id] { dragValue = p.value(id); };
        s.onDragEnd = [this, id] { remember(id, dragValue, p.value(id)); };
        links[ns++] = std::make_unique<SliderLink>(p.apvts, id, s);
        s.setTitle(names[ns - 1]);
        hmmui::numbers(s, ru, s.getMaximum() > 100 ? 0 : s.getMaximum() <= 2 ? 2 : 1);
        s.setDoubleClickReturnValue(
            true, p.apvts.getParameter(id)->convertFrom0to1(p.apvts.getParameter(id)->getDefaultValue()));
        return s;
    }
    bool advanced = false, drag = false;

    struct Change
    {
        Str key;
        float oldValue, newValue;
    };
    std::vector<Change> past, future;
    float dragValue = 0;
    void remember(Str key, float a, float b)
    {
        if (std::abs(a - b) < .00001f)
            return;
        if (past.size() >= 64)
            past.erase(past.begin());
        past.push_back({key, a, b});
        future.clear();
    }
    void history(bool redo)
    {
        auto& src = redo ? future : past;
        auto& dst = redo ? past : future;
        if (src.empty())
            return;
        auto c = src.back();
        src.pop_back();
        if (std::abs(p.value(c.key.toRawUTF8()) - (redo ? c.oldValue : c.newValue)) > .001f)
            return;
        put(p, c.key.toRawUTF8(), redo ? c.newValue : c.oldValue);
        dst.push_back(c);
    }
    std::map<Str, float> clipboard;
    void copy(Str id, bool paste)
    {
        visit(
            [&](Unit& u)
            {
                if (!member(u) || u.channelId != id)
                    return;
                auto field = [&](const char* k)
                {
                    if (!paste)
                        clipboard[k] = u.value(k);
                    else if (clipboard.count(k))
                        put(u, k, clipboard[k]);
                };
                for (auto* k : {"outputTrimDb", "duckTrim", "localPmTrim", "drumPunch", "drumTail", "fizz", "subLock",
                                "grit", "adaptive", "separation", "legacyGrit"})
                    field(k);
                for (auto* k : engine::ids)
                    field(k);
                for (auto* k : production::ids)
                    field(k);
            });
        layout();
    }
    void channel(Str id, int op)
    {
        visit(
            [&](Unit& u)
            {
                if (!member(u) || u.channelId != id)
                    return;
                auto& bus = p.mixBus->group(int(p.value("mixGroup")));
                if (op < 4)
                {
                    const char* key = op < 2 ? "outputTrimDb" : "duckTrim";
                    float v = u.value(key) + (op % 2 ? 1 : -1) * (op < 2 ? .5f : .1f);
                    put(u, key, std::clamp(v, op < 2 ? -6.f : 0.f, op < 2 ? 6.f : 1.5f));
                }
                else if (op == 4)
                    put(u, "channelMute", u.value("channelMute") > .5f ? 0 : 1);
                else if (bus.owner == &p)
                {
                    auto& target = op == 5 ? bus.soloUnit : bus.deltaUnit;
                    target.store(target.load() == &u ? nullptr : &u);
                }
            });
        tick();
        layout();
    }
    void mixer()
    {
        paging();
        btn(t("Clear Solo / Δ", "Снять соло и вырез"), 430, 70, 194,
            [this]
            {
                cancel();
                tick();
                layout();
            });
        for (int i = offset; i < std::min(offset + 10, int(order.size())); ++i)
        {
            auto id = order[i];
            int y = 151 + (i - offset) * 43;
            auto& a = rows[id];
            int xs[] = {192, 273, 308, 388, 430, 489, 547};
            Str labels[] = {"-", "+", "-", "+", t("Mute", "Выкл."), t("Solo", "Соло"), t("Cut", "Вырез")};
            for (int j = 0; j < 7; ++j)
            {
                auto& b = btn(
                    labels[j], xs[j], y, j < 4 ? 30 : 54, [this, id, j] { channel(id, j); },
                    j == 4   ? a.mute
                    : j == 5 ? a.solo
                    : j == 6 ? a.delta
                             : false);
                b.setEnabled(j != 6 || a.canDelta);
                if (j == 4)
                    b.setTooltip(t("Mute this track, including on export",
                                   "Отключить звук дорожки, в том числе при экспорте"));
                if (j == 5)
                    b.setTooltip(t("Solo only this track in the group", "Слушать только эту дорожку группы"));
                if (j == 6)
                    b.setTooltip(t("Hear only the frequencies removed on this track",
                                   "Слушать только вырезанные частоты дорожки"));
                if (j < 4)
                    b.setTooltip(j < 2 ? t("Output trim ±0.5 dB", "Выход ±0,5 дБ")
                                       : t("Duck ±0.1", "Подавление ±0,1"));
            }
            btn(t("Copy", "Копировать"), 610, y, 70, [this, id] { copy(id, false); });
            btn(t("Paste", "Вставить"), 685, y, 82, [this, id] { copy(id, true); }).setEnabled(!clipboard.empty());
        }
    }
    void extra()
    {
        if (page == 5)
        {
            btn(t("Scan balance", "Анализ баланса"), 26, 260, 226, [this] { open(0); });
            btn(t("Check spectrum", "Проверить спектр"), 278, 260, 226, [this] { open(1); });
            btn(t("Set loudness", "Громкость"), 530, 260, 226, [this] { open(4); });
            knob("conflictClear", 24, 362);
            knob("width", 404, 362);
            knob("masterPunch", 24, 416);
            knob("limiterDrive", 404, 416);
            if (advanced)
            {
                knob("sensitivityDb", 24, 470);
                knob("monoBassHz", 404, 470);
            }
        }
        if (page == 6)
            mixer();
        if (page == 7)
        {
            const char* ids[] = {"multi",         "masterPunch",   "resGuard",      "satMix",        "limiterDrive",
                                 "masterCeiling", "palmMuteTight", "conflictClear", "sensitivityDb", "separation"};
            for (int i = 0; i < (advanced ? 10 : 6); ++i)
                knob(ids[i], 22 + i % 2 * 380, 130 + 74 * (i / 2), 365);
        }
        if (page == 8)
        {
            btn(
                t("Simple", "Простой"), 24, 140, 170,
                [this]
                {
                    advanced = false;
                    layout();
                },
                !advanced);
            btn(
                t("Advanced", "Расширенный"), 204, 140, 170,
                [this]
                {
                    advanced = true;
                    layout();
                },
                advanced);
            btn(t("Russian", "Английский"), 384, 140, 170, [this] { p.mixBus->uiLanguage = ru ? 0 : 1; });
            int zoom[] = {85, 100, 120, 150, 200};
            for (int i = 0; i < 5; ++i)
                btn(
                    Str(zoom[i]) + "%", 24 + 145 * i, 230, 132,
                    [this, i]
                    {
                        p.mixBus->uiZoomIdx = i;
                        layout();
                    },
                    p.mixBus->uiZoomIdx == i);
        }
        btn(t("Undo", "Отменить"), 560, 628, 95, [this] { history(false); });
        btn(t("Redo", "Повторить"), 663, 628, 95, [this] { history(true); });
    }
    float proposal = -1;
    bool limited = false;
    void mastering()
    {
        const char* ids[] = {"toneOn", "widthOn", "monoOn", "glueOn", "clipOn", "limiterOn", "safeHits"};
        for (int i = 0; i < 7; ++i)
        {
            auto id = ids[i];
            btn(
                hmmui::param(id, ru), 18 + i * 108, 72, 102,
                [this, id]
                {
                    put(p, id, p.value(id) < .5f ? 1 : 0);
                    layout();
                },
                p.value(id) >= .5f);
        }
        Str modes[] = {t("Clean", "Чистый"),      t("Modern", "Современный"),     t("Aggressive", "Агрессивный"),
                       t("Analog", "Аналоговый"), t("Hard clip", "Жёсткий срез"), t("Soft clip", "Мягкий срез")};
        for (int i = 0; i < 6; ++i)
            btn(
                modes[i], 18 + 126 * i, 120, 119,
                [this, i]
                {
                    put(p, "character", float(i));
                    layout();
                },
                std::round(p.value("character")) == i);
        const char* keys[] = {"resGuard", "multi", "masterPunch",  "satMix",
                              "targetLU", "maxGR", "limiterDrive", "masterCeiling"};
        for (int i = 0; i < 8; ++i)
            knob(keys[i], 20 + (i % 2) * 380, 174 + i / 2 * 43, 365);
        btn(p.drivePreview >= 0 ? t("Reset", "Вернуть") : t("Preview", "Сравнить"), 20, 370, 116,
            [this]
            {
                if (p.drivePreview >= 0)
                {
                    cancel();
                    layout();
                    return;
                }
                float lu = p.masterShortTermLufs;
                if (lu < -60 || p.value("limiterOn") < .5f)
                    return;
                float goal = p.value("targetLU") - lu;
                float room = p.value("masterCeiling") - p.masterTruePeakDb;
                float budget =
                    std::max(0.f, room) +
                    std::max(0.f, p.value("maxGR") - std::abs(p.masterLimiterGrDb.load()) - p.value("safeHits"));
                float base = p.value("limiterDrive");
                proposal = std::clamp(base + std::min(goal, budget), 0.f, 12.f);
                limited = std::abs(proposal - base - goal) > .15f;
                p.driveBase = base;
                p.drivePreview = proposal;
                layout();
            });
        btn(t("Apply", "Применить"), 146, 370, 106,
            [this]
            {
                if (std::abs(p.driveBase - p.value("limiterDrive")) < .001)
                    put(p, "limiterDrive", proposal);
                cancel();
                layout();
            })
            .setEnabled(p.drivePreview >= 0);
        Str mon[] = {t("Off", "Выкл."),      t("Band", "Полоса"),   t("Mono", "Моно"),
                     t("Mid", "Центр"),      t("Side", "Края"),     t("Low end", "Низ"),
                     t("Small", "Малые АС"), t("Phone", "Телефон"), t("Dim", "Тише")};
        for (int i = 0; i < 9; ++i)
            btn(
                mon[i], 18 + i * 84, 501, 80,
                [this, i]
                {
                    p.listenMode = i;
                    layout();
                },
                p.listenMode == i);
    }
    void layout()
    {
        for (auto& l : links)
            l.reset();
        for (auto& b : buttons)
            b.setVisible(false);
        for (auto& s : sliders)
            s.setVisible(false);
        nb = ns = 0;
        start.setTextValueSuffix(t(" s", " с"));
        length.setTextValueSuffix(t(" s", " с"));
        extra();
        if (page == 4)
            mastering();
        btn(t("Home", "Главная"), 666, 14, 104, [this] { close(); })
            .setTooltip(t("Back to main controls (Esc)", "Вернуться на главную (Esc)"));
        if (page == 0)
        {
            bool ready = std::any_of(order.begin(), order.end(),
                                     [this](auto& id)
                                     {
                                         auto& a = rows.at(id);
                                         return a.valid && !a.lock;
                                     });
            btn(t("Scan 5 s", "Замер 5 с"), 18, 70, 120, [this] { scan(); }).setEnabled(!scanning && !order.empty());
            btn(
                preview ? "A / B" : t("Preview", "Сравнить"), 146, 70, 112,
                [this]
                {
                    if (preview)
                    {
                        cancel();
                        layout();
                    }
                    else
                        balance(1);
                },
                preview)
                .setEnabled(ready && !scanning && !applied);
            btn(t("Apply", "Применить"), 266, 70, 116, [this] { balance(2); })
                .setEnabled(ready && !scanning && !applied);
            btn(t("Undo", "Отменить"), 390, 70, 115, [this] { balance(3); }).setEnabled(applied);
            paging();
            for (int i = offset; i < std::min(offset + 10, int(order.size())); ++i)
            {
                auto id = order[i];
                btn(
                    rows[id].lock ? t("Locked", "Защита") : t("Lock", "Защитить"), 683, 157 + (i - offset) * 43, 75,
                    [this, id]
                    {
                        rows[id].lock = !rows[id].lock;
                        cancel();
                        layout();
                    },
                    rows[id].lock)
                    .setEnabled(!applied);
            }
        }
        if (page == 1)
        {
            btn(t("Find masking", "Маскировка"), 511, 414, 128,
                [this]
                {
                    if (duckHz > 0)
                    {
                        remember("focusHz", p.value("focusHz"), std::clamp(duckHz, 45.f, 8000.f));
                        put(p, "focusHz", std::clamp(duckHz, 45.f, 8000.f));
                    }
                });
            btn(t("Find peak", "Найти пик"), 649, 414, 113,
                [this]
                {
                    int k = 12;
                    for (int i = 13; i <= 15; ++i)
                        if (p.masterTonalRelDb[i] > p.masterTonalRelDb[k])
                            k = i;
                    remember("focusHz", p.value("focusHz"), kBandCentersHz[k]);
                    put(p, "focusHz", kBandCentersHz[k]);
                });
            knob("focusHz", 20, 363);
            knob("focusGain", 400, 363);
            btn(
                t("Band solo", "Слушать полосу"), 20, 414, 153,
                [this]
                {
                    p.listenMode = p.listenMode ? 0 : 1;
                    layout();
                },
                p.listenMode != 0);
            btn(
                t("Preview cut", "Пробный срез"), 185, 414, 158,
                [this]
                {
                    p.previewEQ = p.previewEQ.load() ? 0 : -1.5f;
                    layout();
                },
                p.previewEQ != 0);
            btn(t("Apply cut", "Применить"), 355, 414, 141,
                [this]
                {
                    put(p, "focusGain", std::max(-4.f, p.value("focusGain") - 1.5f));
                    cancel();
                    layout();
                });
        }
        if (page == 2)
        {
            start.setVisible(true);
            length.setVisible(true);
            btn(t("Load 1–8 files", "Выбрать 1–8 файлов"), 18, 365, 190, [this] { load(); });
            btn(t("Capture EQ", "Подобрать тембр"), 18, 430, 190,
                [this]
                {
                    if (!p.hasReference || p.masterShortTermLufs < -65)
                        return;
                    for (int i = 0; i < 16; ++i)
                        p.correction[i] = p.reference[i] - p.masterTonalRelDb[i];
                    p.updateHostDisplay(
                        juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
                });
            knob("refAmount", 245, 430, 500);
        }
        else
        {
            start.setVisible(false);
            length.setVisible(false);
        }
        if (page == 3)
        {
            Str parts[] = {t("Intro", "Вступление"),    t("Verse", "Куплет"), t("Chorus", "Припев"),
                           t("Breakdown", "Брейкдаун"), t("Solo", "Соло"),    t("Outro", "Финал")};
            for (int i = 0; i < 6; ++i)
                btn(
                    i == section ? t("STOP", "Стоп") : parts[i], 18, 147 + 64 * i, 126,
                    [this, i]
                    {
                        if (i == section)
                            section = -1;
                        else
                        {
                            sections[i] = {};
                            section = i;
                        }
                        layout();
                    },
                    section == i);
        }
        repaint();
    }
    void paging()
    {
        btn("<", 642, 70, 50,
            [this]
            {
                offset -= 10;
                layout();
            })
            .setEnabled(offset > 0);
        btn(">", 700, 70, 50,
            [this]
            {
                offset += 10;
                layout();
            })
            .setEnabled(offset + 10 < int(order.size()));
    }

  public:
    inline static constexpr int pages[] = {5, 6, 7, 1, 4, 2, 0, 3, 8};
    int selectedPage() const
    {
        for (int i = 0; i < 9; ++i)
            if (pages[i] == page)
                return i + 1;
        return 0;
    }
    bool keyPressed(const juce::KeyPress& key) override
    {
        int k = key.getKeyCode();
        if (k == juce::KeyPress::escapeKey)
        {
            close();
            return true;
        }
        if (key.getModifiers().isCommandDown() && (k == 'Z' || k == 'z'))
        {
            history(key.getModifiers().isShiftDown());
            return true;
        }
        if (k >= '1' && k <= '9')
        {
            open(pages[k - '1']);
            return true;
        }
        return false;
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (page != 1 || e.y < 100 || e.y > 330)
            return;
        drag = true;
        dragValue = p.value("focusHz");
        p.apvts.getParameter("focusHz")->beginChangeGesture();
        mouseDrag(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!drag)
            return;
        auto* a = p.apvts.getParameter("focusHz");
        a->setValueNotifyingHost(
            a->convertTo0to1(45.f * std::pow(8000.f / 45, std::clamp((e.x - 41) / 705.f, 0.f, 1.f))));
    }
    void endDrag()
    {
        if (drag)
        {
            drag = false;
            p.apvts.getParameter("focusHz")->endChangeGesture();
            remember("focusHz", dragValue, p.value("focusHz"));
        }
    }
    void mouseUp(const juce::MouseEvent&) override { endDrag(); }
    std::function<void()> load;
    juce::Slider start, length;
    explicit Studio(Unit& u) : p(u)
    {
        setWantsKeyboardFocus(true);
        for (auto& b : buttons)
            addChildComponent(b);
        for (auto& s : sliders)
            addChildComponent(s);
        for (auto* s : {&start, &length})
        {
            addChildComponent(*s);
            s->setSliderStyle(juce::Slider::LinearHorizontal);
            s->setTextBoxStyle(juce::Slider::TextBoxRight, false, 80, 24);
            s->setTextValueSuffix(" s");
        }
        start.setRange(0, 7200, .1);
        length.setRange(1, 300, .1);
        length.setValue(30);
        start.setBounds(226, 365, 245, 30);
        length.setBounds(504, 365, 245, 30);
    }
    ~Studio() override { cancel(); }
    void close()
    {
        cancel();
        section = -1;
        scanning = false;
        setVisible(false);
    }
    void open(int i)
    {
        cancel();
        section = -1;
        scanning = false;
        page = i;
        ru = p.mixBus->uiLanguage == 1;
        lastFrame = p.framesSeen;
        setVisible(true);
        toFront(false);
        if (isShowing() && getPeer())
            grabKeyboardFocus();
        layout();
    }
    void tick()
    {
        if (!isVisible())
            return;
        if (p.value("role") || p.duplicate)
        {
            close();
            return;
        }
        if (ru != (p.mixBus->uiLanguage == 1))
        {
            ru = !ru;
            layout();
        }
        auto now = p.framesSeen.load();
        double dt = (now - lastFrame) / std::max(8000., p.getSampleRate());
        lastFrame = now;
        duckHz = duckDb = 0;
        duckTrack.clear();
        bool changed = false;
        std::vector<Str> ids;
        visit(
            [&](Unit& u)
            {
                if (!member(u))
                    return;
                auto id = u.channelId;
                ids.push_back(id);
                auto& a = rows[id];
                a.id = id;
                auto& bus = p.mixBus->group(int(p.value("mixGroup")));
                bool mute = u.value("channelMute") > .5f, solo = bus.soloUnit == &u, delta = bus.deltaUnit == &u,
                     duckable = isDuckedRole(TrackRole(int(u.value("role"))));
                changed |= a.mute != mute || a.solo != solo || a.delta != delta || a.canDelta != duckable;
                a.mute = mute;
                a.solo = solo;
                a.delta = delta;
                a.canDelta = duckable;
                a.name =
                    (u.hostTrack.name.isNotEmpty() ? u.hostTrack.name : hmmui::roles[size_t(u.value("role"))].get(ru))
                        .substring(0, 18) +
                    "  " + id.substring(0, 4);
                a.colour = u.hostTrack.colour.isTransparent()
                               ? juce::Colour::fromHSV(float(u.value("role") / 14), .57f, .95f, 1.f)
                               : u.hostTrack.colour;
                a.meter = u.currentInputLevel;
                if (!mute && u.currentGainReductionDb.load() < duckDb && u.activeConflictFreqHz > 0)
                {
                    duckDb = u.currentGainReductionDb;
                    duckHz = u.activeConflictFreqHz;
                    duckTrack = a.name;
                }
                a.trim = u.value("outputTrimDb");
                a.duck = u.value("duckTrim");
                if (scanning && dt > 0)
                {
                    if (!a.samples)
                    {
                        a.base = u.value("outputTrimDb");
                        a.role = int(u.value("role"));
                    }
                    double x = u.currentInputLevel.load();
                    a.power += x * x;
                    ++a.samples;
                    a.overlap = std::max(a.overlap, std::abs(u.currentGainReductionDb.load()));
                }
            });
        if (page == 6 && changed)
            layout();
        if (ids != order)
        {
            cancel();
            for (auto it = rows.begin(); it != rows.end();)
                if (std::find(ids.begin(), ids.end(), it->first) == ids.end())
                    it = rows.erase(it);
                else
                    ++it;
            order = ids;
            offset = 0;
            layout();
        }
        if (scanning && (elapsed += dt) >= 5)
            finish();
        if (section >= 0 && dt > 0 && p.masterShortTermLufs > -65)
        {
            auto& a = sections[section];
            a.seconds += dt;
            a.n++;
            a.power += std::pow(10., p.masterShortTermLufs.load() / 10.);
            a.peak += p.masterTruePeakDb - p.masterShortTermLufs;
            a.width += 1 - p.masterPhaseFull;
            for (int i = 0; i < 5; ++i)
            {
                a.low += p.masterTonalRelDb[i] / 5;
                a.high += p.masterTonalRelDb[i + 11] / 5;
            }
        }
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff141922));
        auto line = [&](Str s, int x, int y, int w = 735, bool accent = false)
        {
            g.setColour(juce::Colour(accent ? 0xffffa16d : 0xffd0dbe7));
            g.setFont(juce::FontOptions(14.f));
            g.drawFittedText(s, x, y, w, 24, juce::Justification::centredLeft, 1);
        };
        int active = selectedPage();
        g.setColour(juce::Colour(0xff202b39));
        g.fillRect(0, 0, 788, 58);
        g.setColour(juce::Colour(0xffffaf82));
        g.setFont(juce::FontOptions(19.f, juce::Font::bold));
        g.drawText(hmmui::sections[active].get(ru), 20, 6, 620, 24, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xffbfd1df));
        g.setFont(juce::FontOptions(13.f));
        g.drawFittedText(hmmui::intro[active].get(ru), 20, 30, 632, 22, juce::Justification::centredLeft, 1);
        if (page == 0 || page == 6)
            for (int i = 0; i < 10 && i + offset < int(order.size()); ++i)
            {
                g.setColour(juce::Colour(i % 2 ? 0xff1a222e : 0xff202c38));
                g.fillRoundedRectangle(10.f, float((page == 6 ? 147 : 153) + 43 * i), 768, 38, 5);
            }
        if (page == 4 || page == 5 || page == 7)
            for (int j = 0; j < ns; ++j)
            {
                auto& r = sliders[j];
                g.setColour(juce::Colour(0xff1d2835));
                g.fillRoundedRectangle(float(r.getX() - 116), float(r.getY() - 4), float(r.getWidth() + 123), 38, 6);
            }
        for (int i = 0; i < ns; ++i)
            line(names[i], sliders[i].getX() - 108, sliders[i].getY() + 3, 108);
        g.setColour(juce::Colour(0xff293443));
        g.fillRect(18, 618, 750, 1);
        line(t("CPU  ", "ЦП  ") + fmt(p.cpu) + "%      " + t("Tracks  ", "Дорожек  ") + Str(int(order.size())) +
                 "     /     " + (advanced ? t("Advanced", "Расширенный") : t("Simple", "Простой")),
             20, 631, 530, true);
        if (page == 5)
        {
            Str labels[] = {"LUFS-S", t("Peak, dBTP", "Пик, дБТП"), t("Glue, dB", "Сжатие, дБ"),
                            t("Limiter, dB", "Лимитер, дБ")};
            float vals[] = {p.masterShortTermLufs, p.masterTruePeakDb, p.masterGlueGrDb, p.masterLimiterGrDb};
            for (int i = 0; i < 4; ++i)
            {
                int x = 22 + 189 * i;
                g.setColour(juce::Colour(0xff202c39));
                g.fillRoundedRectangle(float(x), 94, 174, 126, 9);
                line(labels[i], x + 16, 110, 145, true);
                g.setFont(juce::FontOptions(32.f));
                g.setColour(juce::Colours::white);
                g.drawText(fmt(vals[i]), x + 16, 150, 145, 46, juce::Justification::centredLeft);
            }
            line(t("Mix controls", "Управление миксом"), 24, 318, 700, true);
            line(t("Connect satellites in the same group. Press Esc to return to the main panel.",
                   "Подключите спутники в одной группе. Esc возвращает на главную панель."),
                 24, 555);
        }
        if (page == 6)
        {
            line(t("Satellite channels", "Каналы спутников"), 20, 74, 480, true);
            line(t("Level dB", "Выход, дБ"), 210, 115, 93, true);
            line(t("Duck", "Подавление"), 317, 115, 104, true);
            if (order.empty())
                line(t("No tracks. Add another instance and choose a role.",
                       "Нет дорожек. Добавьте ещё один экземпляр и выберите роль."),
                     24, 180);
            for (int i = offset; i < std::min(offset + 10, int(order.size())); ++i)
            {
                auto& a = rows[order[i]];
                int y = 154 + 43 * (i - offset);
                g.setColour(a.colour);
                g.fillRect(14, y, 4, 24);
                line(a.name, 25, y, 162);
                g.setColour(a.colour);
                g.fillRect(25, y + 24, int(std::clamp(120.f + 45.f * std::log10(a.meter + 1e-8f), 0.f, 120.f)), 3);
                line(fmt(a.trim), 228, y, 43);
                line(fmt(a.duck), 350, y, 36);
            }
        }
        if (page == 7 && !advanced)
            line(t("In Settings, choose Advanced to reveal the remaining controls.",
                   "Выберите «Расширенный» в настройках, чтобы увидеть остальные регуляторы."),
                 24, 392);
        if (page == 7)
            line(t("Dynamics and drive", "Динамика и перегруз"), 22, 74, 720, true);
        if (page == 8)
        {
            line(t("Workspace", "Рабочее пространство"), 24, 90, 700, true);
            line(t("Zoom", "Масштаб"), 24, 190);
            line(t("1–9   Pages     /     Esc   Close     /     Cmd Z   Undo slider     /     Cmd Shift Z   Redo",
                   "1–9   Вкладки     /     Esc   Выход     /     Cmd Z   Отмена ползунка     /     Cmd Shift Z   "
                   "Повтор"),
                 24, 334);
            line(t("CPU shows the processing time of this instance as a fraction of block time.",
                   "ЦП показывает время работы этого экземпляра в процентах от длительности блока."),
                 24, 382);
        }
        if (page == 1)
        {
            g.setColour(juce::Colour(0xffffa16d));
            g.fillRect(41 + int(705 * std::log(p.value("focusHz") / 45) / std::log(8000. / 45)), 103, 2, 196);
        }
        if (page == 4)
        {
            line("LUFS-S  " + fmt(p.masterShortTermLufs) + "" + t("     TP  ", "     Пик  ") +
                     fmt(p.masterTruePeakDb) + t("     GR  ", "     Сжатие  ") + fmt(p.masterLimiterGrDb),
                 275, 373, 465, true);
            line(p.drivePreview >= 0
                     ? t("Drive   ", "Усиление   ") + fmt(proposal) + t(" dB    ", " дБ    ") +
                           (limited ? t("Target outside budget", "Цель недостижима при этих ограничениях") : Str())
                     : t("Play audio with limiter enabled", "Включите лимитер и запустите воспроизведение"),
                 20, 420);
            line(t("Monitor   /   disable before live export",
                   "Мониторинг   /   отключите перед экспортом в реальном времени"),
                 20, 464, 728, true);
            line(t("Set Punch above zero for Glue and Clip. Select oversampling on the main panel.",
                   "Для компрессора и клиппера добавьте напор. Передискретизация — на главной."),
                 20, 572);
        }
        if (page == 0)
        {
            line(scanning ? fmt(elapsed) + t(" s", " с") : t("Tracks  ", "Дорожек  ") + Str(int(order.size())), 522,
                 72, 110, true);
            if (order.empty())
                line(t("Add another instance, choose an instrument and use the same group.",
                       "Добавьте плагин на дорожку, выберите инструмент и ту же группу, что на мастере."),
                     24, 185);
            else if (scanning)
            {
                g.setColour(juce::Colour(0xff71d6bd));
                g.fillRect(20, 105, int(740 * std::clamp(elapsed / 5., 0., 1.)), 3);
            }
            line(t("Track", "Дорожка"), 24, 116, 188, true);
            line(t("Input, dB", "Вход, дБ"), 220, 116, 88, true);
            line(t("Trim, dB", "Выход, дБ"), 312, 116, 90, true);
            line(t("Proposed", "Предложено"), 404, 116, 120, true);
            line(t("Duck, dB", "Срез, дБ"), 530, 116, 120, true);
            line(t("Exclude", "Защита"), 683, 116, 94, true);
            for (int i = offset; i < std::min(offset + 10, int(order.size())); ++i)
            {
                auto& a = rows[order[i]];
                int y = 160 + 43 * (i - offset);
                line(a.name, 24, y, 196);
                if (a.valid)
                {
                    line(fmt(a.level), 220, y, 80);
                    line(fmt(a.base), 312, y, 75);
                    line(fmt(a.goal), 404, y, 98, true);
                    line(fmt(a.overlap), 530, y, 100);
                }
            }
            line(t("Play the dense passage. Lock tracks to exclude them from Apply.",
                   "Включите плотный фрагмент и нажмите «Замер». Защищённые дорожки сохранят уровень."),
                 20, 593);
        }
        if (page == 1 || page == 2)
        {
            line(t("Relative spectrum   /   mix + reference", "Относительный спектр   /   микс и референс"), 20, 70,
                 708, true);
            for (int i = 0; i < 16; ++i)
            {
                int x = 24 + i * 47;
                int h = std::clamp(int(95 + 4 * p.masterTonalRelDb[i]), 2, 179);
                g.setColour(juce::Colour(page == 1 && std::abs(std::log(p.value("focusHz") / kBandCentersHz[i])) < .18
                                             ? 0xffe67444
                                             : 0xff448e98));
                g.fillRect(x, 300 - h, 34, h);
                if (p.hasReference)
                {
                    g.setColour(juce::Colour(0xffffb774));
                    g.fillRect(x, 205 - std::clamp(int(4 * p.reference[i]), -88, 88), 34, 3);
                }
                line(Str(int(kBandCentersHz[i])), x, 302, 46);
            }
            auto a = p.metrics.get(), b = p.refMetrics.get();
            if (page == 1)
            {
                int k = 12;
                for (int i = 13; i <= 15; ++i)
                    if (p.masterTonalRelDb[i] > p.masterTonalRelDb[k])
                        k = i;
                line(t("Presence peak   ", "Пик верхней середины   ") + Str(int(kBandCentersHz[k])) +
                         t(" Hz     Crest  ", " Гц     Пик-фактор  ") + fmt(a[2]) + t(" dB", " дБ"),
                     20, 477);
                line(a[2] < 7
                         ? t("Check transients. Reduce drive.", "Проверьте атаки. Уменьшите усиление.")
                         : t("Check masking in Assistant / Duck GR", "Проверьте срезы на странице «Баланс дорожек»."),
                     20, 512);
                line(duckHz > 0 ? duckTrack + "     " + fmt(duckHz) + t(" Hz     ", " Гц     ") + fmt(duckDb) +
                                      t(" dB", " дБ")
                                : t("No active ducking", "Нет активного подавления"),
                     20, 547, 717, true);
                line(t("Disable auditions before real-time export.",
                       "Перед экспортом в реальном времени отключите прослушивание."),
                     20, 594, 730, true);
            }
            else
            {
                line(t("Start, seconds", "Начало, с"), 242, 338, 210);
                line(t("Length, seconds", "Длина, с"), 510, 338, 210);
                line(p.hasReference ? t("Reference active", "Референс активен") : t("No reference", "Нет референса"),
                     20, 486, 730, true);
                if (p.refMeasured)
                {
                    line("LUFS   " + fmt(a[0]) + " / " + fmt(b[0]) +
                             t("      Ref gain   ", "      Поправка референса   ") + fmt(a[0] - b[0]) +
                             t(" dB", " дБ"),
                         20, 520);
                    line(t("Crest   ", "Пик-фактор   ") + fmt(a[2]) + " / " + fmt(b[2]) +
                             t(" dB       Mid width   ", " дБ       Ширина середины, %   ") + fmt(a[6]) + " / " +
                             fmt(b[6]),
                         20, 551);
                    line(t("TP   ", "Пик   ") + fmt(a[1]) + "   /   " + fmt(b[1] + a[0] - b[0]) +
                             t(" dBTP     ", " дБТП     ") + t("at equal LUFS", "при равной LUFS"),
                         20, 582);
                }
            }
        }
        if (page == 3)
        {
            line(t("Click a section at its start and stop at its end.",
                   "В начале фрагмента нажмите название части, в конце — «Стоп»."),
                 20, 65);
            Str column[] = {t("Time, s", "Время, с"), "LUFS-S",
                            t("TP – S", "Пик − S"),   t("1 – Corr", "Ширина¹"),
                            t("Low dB", "Низ, дБ"),   t("High dB", "Верх, дБ")};
            for (int i = 0; i < 6; ++i)
                line(column[i], 165 + 99 * i, 110, 95, true);
            line(t("¹ Width = 1 minus stereo correlation. Select a saved section to measure it again.",
                   "¹ Ширина равна единице минус корреляция. Повторный замер заменит строку."),
                 20, 565);
            for (int i = 0; i < 6; ++i)
            {
                auto& a = sections[i];
                if (!a.n)
                    continue;
                int j = 0;
                for (double v : {a.seconds, 10 * std::log10(a.power / a.n), a.peak / a.n, a.width / a.n, a.low / a.n,
                                 a.high / a.n})
                    line(fmt(v), 165 + j++ * 99, 150 + 64 * i, 90);
            }
        }
    }
};
