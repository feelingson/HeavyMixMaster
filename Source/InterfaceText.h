#pragma once
#include <string_view>
#include "PluginProcessor.h"

// Display strings only. Leave AU parameter names, IDs, values and host track names untouched.
namespace hmmui
{
using Text = juce::String;
struct Pair
{
    const char* en;
    const char* ru;
    Text get(bool russian) const { return Text::fromUTF8(russian ? ru : en); }
};
inline constexpr Pair sections[] = {{"Main controls", "Главная"},
                                    {"Overview", "Обзор"},
                                    {"Mixer", "Микшер"},
                                    {"Dynamics", "Динамика"},
                                    {"Spectrum", "Спектр"},
                                    {"Mastering", "Мастеринг"},
                                    {"Reference EQ", "Подбор звучания"},
                                    {"Balance assistant", "Баланс дорожек"},
                                    {"Song sections", "Части песни"},
                                    {"Settings", "Настройки"},
                                    {"Mix health", "Проверка микса"},
                                    {"Calibration", "Калибровка"},
                                    {"Compare levels", "Сравнение"},
                                    {"Snapshots", "Снимки микса"}};
inline constexpr Pair intro[] = {
    {"Select a role and the same group on every track in this mix.",
     "Выберите роль и одну группу для всех дорожек микса."},
    {"Play your mix to check levels and choose a starting point.",
     "Запустите микс, проверьте уровни и выберите, с чего начать."},
    {"Adjust individual plug-ins in this group. Solo and cut are temporary.",
     "Здесь меняются настройки каждой дорожки. Соло и вырез действуют до выхода."},
    {"Shape the attack and control peaks. More controls are in Settings.",
     "Настройте атаку и пики. Дополнительные регуляторы доступны в настройках."},
    {"Drag on the graph to choose a frequency. Preview before applying.",
     "Потяните по графику, чтобы выбрать частоту. Сравните срез перед применением."},
    {"Choose the stages and character, then check loudness.",
     "Включите нужные ступени, выберите характер звука и проверьте громкость."},
    {"Choose a passage, load files, then calculate the correction during playback.",
     "Задайте отрезок, загрузите файлы и рассчитайте коррекцию во время воспроизведения."},
    {"Measure a loud passage, compare the proposed levels and apply.",
     "Измерьте громкий фрагмент, сравните предложенные уровни и примените их."},
    {"Measure each part separately to compare loudness, width and tone.",
     "Сравните громкость, ширину и тембр разных частей песни."},
    {"Choose the detail level, language and window size.", "Выберите набор регуляторов, язык и размер окна."},
    {"Check overloaded inputs, masking and stereo compatibility.",
     "Проверьте перегрузку входов, маскировку и совместимость с моно."},
    {"Measure five seconds to suggest priorities and sensitivity.",
     "Замер за пять секунд подберёт приоритеты инструментов и чувствительность."},
    {"Compare the measured mix against local reference files.", "Сравните показатели микса с загруженными записями."},
    {"Store four versions of this group and recall one to compare.",
     "Сохраните до четырёх вариантов микса и переключайтесь между ними."}};
inline constexpr Pair roles[] = {{"Master Hub", "Мастер"},
                                 {"Full Drums", "Все ударные"},
                                 {"Kick", "Бочка"},
                                 {"Snare", "Малый барабан"},
                                 {"Toms", "Томы"},
                                 {"Overheads", "Общие микрофоны"},
                                 {"Bass", "Бас"},
                                 {"Riff Guitar 1", "Ритм-гитара 1"},
                                 {"Riff Guitar 2", "Ритм-гитара 2"},
                                 {"Solo Guitar", "Соло-гитара"},
                                 {"Vocals", "Вокал"},
                                 {"Synth / FX", "Синтезатор и эффекты"},
                                 {"Cymbals", "Тарелки"},
                                 {"Room", "Комната"}};
inline Text badge(size_t i, bool ru)
{
    static const char* names[] = {"МАСТЕР", "УДАРН.", "БОЧКА", "МАЛЫЙ", "ТОМЫ", "ОБЩ.",   "БАС",
                                  "РИФФ 1", "РИФФ 2", "СОЛО",  "ВОКАЛ", "СИНТ", "ТАРЕЛ.", "КОМН."};
    return Text::fromUTF8(ru ? names[i] : roleNames[i]);
}
inline const char* russianTool[] = {"Бочка",  "Место бочке", "Гармоники", "Плотность", "Низкий строй", "Муть",
                                    "Щелчок", "Тарелки",     "Удар",      "Атака",     "По темпу"};
inline constexpr Pair toolHints[] = {
    {"Detect the kick inside a drum bus.", "Выделить удары бочки из общей дорожки ударных."},
    {"Make room for the kick in the bass track.", "Освободить место для бочки в партии баса."},
    {"Blend in overtones for small speakers.", "Добавить басовые обертоны для небольших динамиков."},
    {"Shape the combined rhythm guitars.", "Сделать партию ритм-гитар плотнее."},
    {"Control low-tuned guitar energy.", "Удержать низ гитар в пониженном строе под контролем."},
    {"Reduce cloudy low mids.", "Уменьшить гул в нижней середине."},
    {"Emphasise the snare attack.", "Подчеркнуть щелчок малого барабана."},
    {"Smooth harsh cymbals.", "Смягчить резкие тарелки."},
    {"Preserve the impact of the drums.", "Сохранить удар бочки и малого при сжатии микса."},
    {"Protect transients during compression.", "Сохранить начало ударов при сжатии."},
    {"Adapt release to the host tempo.", "Подстроить восстановление компрессора под темп проекта."}};
inline const char* russianFx[] = {"Глубина подавления", "Избирательность",   "Атака",           "Восстановление",
                                  "Двойная бочка",      "Собранность риффа", "Слышимость баса", "Тело малого",
                                  "Подавление звона",   "Атака малого",      "Длительность",    "Сжатие комнаты",
                                  "Срез гула",          "Объём комнаты"};
inline constexpr Pair fxHints[] = {
    {"Reduce narrow resonances.", "Ослабляет резонансы. Удерживайте кнопку внизу, чтобы услышать вырез."},
    {"Adjust resonance selectivity.", "Определяет, насколько узко выделяются резонансы."},
    {"Set the reaction time.", "Скорость реакции на резонанс."},
    {"Set the recovery time.", "Время возврата после подавления."},
    {"Keep bass audible under rapid kicks.", "Сохраняет бас слышимым при частых ударах бочки."},
    {"Tame low guitar tails.", "Укорачивает гул после приглушённых нот."},
    {"Add harmonics for small speakers.",
     "Добавляет обертоны для небольших динамиков. Кнопка внизу позволяет услышать добавку."},
    {"Bring out the snare body.", "Подчёркивает основной тон малого барабана."},
    {"Reduce ringing.", "Убирает затяжной звон."},
    {"Emphasise the first hit.", "Подчёркивает начало удара."},
    {"Shape the tail.", "Регулирует затухание малого барабана."},
    {"Blend in compressed room sound.", "Подмешивает сжатый сигнал микрофонов комнаты."},
    {"Reduce rumble.", "Ослабляет низкочастотный гул."},
    {"Adjust room width.", "Регулирует ширину стереосигнала комнаты."}};
static_assert(std::size(roles) == kNumRoles && std::size(russianTool) == production::toolCount &&
              std::size(russianFx) == engine::count);
struct Label
{
    const char* id;
    Pair name;
};
inline constexpr Label controls[] = {{"focusHz", {"Frequency, Hz", "Частота, Гц"}},
                                     {"focusGain", {"Gain, dB", "Уровень, дБ"}},
                                     {"refAmount", {"Match, %", "Коррекция, %"}},
                                     {"resGuard", {"Resonances", "Резонансы"}},
                                     {"toneOn", {"EQ", "Эквалайзер"}},
                                     {"widthOn", {"Width", "Ширина"}},
                                     {"monoOn", {"Mono bass", "Монониз"}},
                                     {"multi", {"Multiband", "Три полосы"}},
                                     {"glueOn", {"Glue", "Компрессор"}},
                                     {"satMix", {"Saturation", "Насыщение"}},
                                     {"clipOn", {"Clipper", "Клиппер"}},
                                     {"targetLU", {"Target LUFS", "Цель LUFS"}},
                                     {"maxGR", {"Max GR, dB", "Сжатие, дБ"}},
                                     {"safeHits", {"Protect hits", "Защита атак"}},
                                     {"limiterOn", {"Limiter", "Лимитер"}},
                                     {"masterPunch", {"Punch", "Напор"}},
                                     {"limiterDrive", {"Drive, dB", "Усиление, дБ"}},
                                     {"masterCeiling", {"Ceiling, dB", "Потолок, дБ"}},
                                     {"palmMuteTight", {"Palm mute", "Глушение"}},
                                     {"conflictClear", {"Clear clashes", "Расчистка"}},
                                     {"sensitivityDb", {"Sensitivity", "Чувствит., дБ"}},
                                     {"separation", {"Kick space", "Место бочке"}},
                                     {"width", {"Width, %", "Ширина, %"}},
                                     {"monoBassHz", {"Mono bass, Hz", "Монониз, Гц"}}};
inline Text param(const char* id, bool ru)
{
    for (auto& x : controls)
        if (std::string_view(id) == x.id)
            return x.name.get(ru);
    return id;
}
inline Text change(bool ru, const char* en, const char* other)
{
    return Text::fromUTF8(ru ? other : en);
}
inline void numbers(juce::Slider& s, bool ru, int digits, const char* unit = "")
{
    s.setTextValueSuffix({});
    s.textFromValueFunction = [ru, digits, suffix = Text::fromUTF8(unit)](double v)
    {
        auto text = Text(v, digits);
        if (ru)
            text = text.replaceCharacter('.', ',');
        return text + suffix;
    };
    s.valueFromTextFunction = [](Text text) { return text.replaceCharacter(',', '.').getDoubleValue(); };
    s.updateText();
}
inline void items(juce::ComboBox& box, const juce::StringArray& values)
{
    int selected = box.getSelectedId();
    for (int i = 0; i < values.size(); ++i)
        box.changeItemText(i + 1, values[i]);
    if (selected > 0)
        box.setSelectedId(selected, juce::dontSendNotification);
}
} // namespace hmmui
