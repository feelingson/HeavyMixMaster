#include "PluginProcessor.h"
#include "ReferenceReader.h"
#include "PluginEditor.h"
#include <cstdlib>
#include <cstdio>
#include <cmath>

static void checkParameter(HeavyMixMasterProcessor& unit, const char* id, float expected, int line)
{
    auto* raw = unit.apvts.getRawParameterValue(id);
    const float actual = raw ? raw->load() : NAN;
    // The host round-trip through a normalised float can round the last bits.
    constexpr float tolerance = 1.e-5f;
    if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance)
    {
        std::fprintf(stderr, "Processor.cpp:%d parameter %s: expected %.9g, actual %.9g, tolerance %.9g\n", line, id,
                     expected, actual, tolerance);
        std::exit(1);
    }
}
#define CHECK_PARAM(unit, id, expected) checkParameter(unit, id, expected, __LINE__)

#define CHECK(x)                                                                                                     \
    do                                                                                                               \
    {                                                                                                                \
        if (!(x))                                                                                                    \
        {                                                                                                            \
            std::printf("Failed line %d: %s\n", __LINE__, #x);                                                       \
            std::exit(1);                                                                                            \
        }                                                                                                            \
    } while (false)

struct InterfaceTests
{
    static void run(HeavyMixMasterEditor& e, HeavyMixMasterProcessor& u)
    {
        const auto render = [&](int role, int page, int language)
        {
            auto image = e.createComponentSnapshot(e.getLocalBounds());
            CHECK(image.isValid() && image.getWidth() == e.getWidth());
            auto dir = juce::SystemStats::getEnvironmentVariable("HMM_UI_DIR", {});
            if (dir.isNotEmpty() && language == 1 && (role == 0 || role == 6 || role == 7))
            {
                auto folder = juce::File(dir);
                CHECK(folder.createDirectory().wasOk());
                auto file = folder.getChildFile(juce::String(role) + "-" + juce::String(page) + ".png");
                juce::FileOutputStream stream(file);
                CHECK(stream.openedOk());
                CHECK(juce::PNGImageFormat().writeImageToStream(image, stream));
            }
        };
        for (int role = 0; role < 14; ++role)
        {
            auto* param = u.apvts.getParameter("role");
            param->setValueNotifyingHost(param->convertTo0to1(float(role)));
            e.timerCallback();
            std::vector<float> state;
            for (auto* a : u.getParameters())
                state.push_back(a->getValue());
            for (int language : {0, 1})
            {
                u.mixBus->uiLanguage = language;
                e.timerCallback();
                CHECK(e.roleBox.getSelectedId() == role + 1);
                CHECK(e.roleBox.getText() == hmmui::roles[role].get(language == 1));
                CHECK(std::abs(e.outTrimSlider.getValueFromText("-2,5") + 2.5) < .001);
                for (int page = 0; page < (role ? 2 : 14); ++page)
                {
                    e.navigate(page);
                    e.timerCallback();
                    CHECK(e.navigation.page == page);
                    auto& box = static_cast<juce::Component&>(e.contentView);
                    for (auto* c : box.getChildren())
                        if (c->isVisible())
                            CHECK(box.getLocalBounds().contains(c->getBounds()));
                    for (auto* b : e.navigation.getChildren())
                        if (b->isVisible())
                        {
                            CHECK(e.navigation.getLocalBounds().contains(b->getBounds()));
                            for (auto* c : e.navigation.getChildren())
                                if (b != c && c->isVisible())
                                    CHECK(!b->getBounds().intersects(c->getBounds()));
                        }
                    render(role, page, language);
                }
                e.navigate(0);
                size_t i = 0;
                for (auto* a : u.getParameters())
                    CHECK(a->getValue() == state[i++]);
            }
        }
        int widths[] = {850, 1000, 1200, 1500, 2000};
        for (int i = 0; i < 5; ++i)
        {
            u.mixBus->uiZoomIdx = i;
            e.timerCallback();
            CHECK(e.getWidth() == widths[i]);
        }
    }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    SpectrumAnalyzer spectrum;
    for (float polarity : {1.f, -1.f})
    {
        spectrum.prepare(48000);
        for (int i = 0; i < 48000; ++i)
        {
            const float sample = .1f * float(std::sin(6283.185307179586 * i / 48000));
            spectrum.pushSample(sample, polarity * sample, false);
        }
        CHECK(std::abs(spectrum.getBandDb()[9] + 23.01f) < .1f);
    }
    juce::TemporaryFile sample(".wav");
    {
        auto stream = sample.getFile().createOutputStream();
        CHECK(stream);
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.release(), 48000, 1, 16, {}, 0));
        CHECK(writer);
        juce::AudioBuffer<float> test(1, 48000);
        for (int i = 0; i < 48000; ++i)
            test.setSample(0, i, float(.2 * std::sin(6283.185307179586 * i / 48000)));
        CHECK(writer->writeFromAudioSampleBuffer(test, 0, 48000));
    }
    ReferenceReader reader;
    reader.batch({sample.getFile(), sample.getFile()}, 0, 1);
    CHECK(reader.metrics[diagnostic::loudness] > -30 && reader.metrics[diagnostic::lowWidth] == 0);
    CHECK(reader.state == 1 && reader.curve[9] > 10);
    HeavyMixMasterProcessor processor;
    auto set = [&](const char* id, float value)
    {
        auto* p = processor.apvts.getParameter(id);
        CHECK(p != nullptr);
        p->setValueNotifyingHost(p->convertTo0to1(value));
    };
    auto get = [&](const char* id) { return processor.apvts.getRawParameterValue(id)->load(); };
    set("sensitivityDb", 2);
    set("conflictClear", .3f);
    processor.requestCalibration();
    auto& cal = processor.calibration;
    cal.group = 0;
    cal.genre = 0;
    cal.sensitivity = -3;
    cal.clear = .8f;
    cal.focus.fill(-1);
    cal.state = Calibration::ready;
    processor.locked[0] = true;
    CHECK(processor.proposalValid());
    processor.applyProposal(true, false);
    CHECK_PARAM(processor, "sensitivityDb", 2.f);
    CHECK_PARAM(processor, "conflictClear", .8f);
    processor.applyProposal(false, false);
    CHECK_PARAM(processor, "conflictClear", .3f);
    processor.applyProposal(true, true);
    CHECK(processor.committed);
    processor.applyProposal(false, true);
    CHECK_PARAM(processor, "conflictClear", .3f);
    processor.cancelProposal();
    // A proposed -1 dB is a real correction even though -1 means "absent" for Focus.
    processor.locked[0] = false;
    set("bassFocus", .45f);
    set("sensitivityDb", -2.5f);
    for (float proposed : {-6.f, -3.f, -1.f, 0.f, 6.f})
    {
        processor.requestCalibration();
        cal.sensitivity = proposed;
        cal.clear = .8f;
        cal.focus.fill(-1.f);
        cal.focus[0] = .61f;
        cal.state = Calibration::ready;
        const float initialDrums = get("drumsFocus");
        processor.applyProposal(true, false);
        CHECK(processor.comparing);
        CHECK_PARAM(processor, "sensitivityDb", proposed);
        CHECK_PARAM(processor, "drumsFocus", .61f);
        CHECK_PARAM(processor, "bassFocus", .45f);
        processor.applyProposal(false, false);
        CHECK_PARAM(processor, "sensitivityDb", -2.5f);
        processor.applyProposal(true, true);
        CHECK_PARAM(processor, "sensitivityDb", proposed);
        processor.applyProposal(false, true);
        CHECK_PARAM(processor, "sensitivityDb", -2.5f);
        CHECK_PARAM(processor, "drumsFocus", initialDrums);
        CHECK_PARAM(processor, "conflictClear", .3f);
        processor.cancelProposal();
    }
    juce::MidiBuffer midi;
    set("quality", 0);
    for (int channels : {1, 2})
    {
        processor.setPlayConfigDetails(channels, channels, 48000, 32);
        juce::AudioBuffer<float> data(channels, 257);
        for (int os : {0, 1, 2})
        {
            set("role", 0);
            set("globalBypass", 1);
            set("matchBypass", 0);
            set("oversampling", float(os));
            processor.prepareToPlay(48000, 32);
            const int latency = processor.getLatencySamples();
            CHECK(os == 0 ? latency == 0 : latency > 0);
            data.clear();
            data.setSample(0, 31, 1.25f);
            processor.processBlock(data, midi);
            for (int i = 0; i < 257; ++i)
                CHECK(data.getSample(0, i) == (i == latency + 31 ? 1.25f : 0));
            set("role", 7);
            set("deltaSolo", 1);
            processor.processBlock(data, midi);
            CHECK(!processor.mixBus->group(0).globalBypass.load());
            set("role", 2);
            data.clear();
            data.setSample(0, 0, .5f);
            processor.processBlock(data, midi);
            CHECK(processor.getLatencySamples() == 0);
            CHECK(data.getMagnitude(0, 0, 257) > .01f);
            processor.releaseResources();
        }
    }

    processor.setPlayConfigDetails(2, 2, 48000, 32);
    juce::AudioBuffer<float> data(2, 32);
    set("globalBypass", 0);
    set("role", 7);
    set("deltaSolo", 0);
    processor.prepareToPlay(48000, 32);
    for (int k = 0; k < 200; ++k)
    {
        for (int i = 0; i < 32; ++i)
            for (int ch = 0; ch < 2; ++ch)
                data.setSample(ch, i, .25f * float(std::sin(6283.185307179586 * (32 * k + i) / 48000)));
        processor.processBlock(data, midi);
    }
    CHECK(processor.localSpectrum[9].load() > .5f);
    auto& cmd = processor.mixBus->group(0).roleData(TrackRole::RiffGuitar1).command;
    cmd = 1;
    data.clear();
    data.setSample(0, 0, 1.1f);
    processor.processBlock(data, midi);
    CHECK(data.getSample(0, 0) == 1.1f);
    cmd = 2;
    processor.processBlock(data, midi);
    CHECK(data.getMagnitude(0, 0, 32) < .00001f);
    cmd = 0;
    set("role", 0);
    set("globalBypass", 1);
    set("oversampling", 0);
    for (int mode : {1, 2, 3})
    {
        set("quality", float(mode));
        processor.prepareToPlay(48000, 32);
        const int delay = processor.getLatencySamples();
        CHECK(mode == 1 ? delay == 0 : mode == 2 ? delay == 96 : delay > 96);
        juce::AudioBuffer<float> pulse(2, 321);
        pulse.clear();
        pulse.setSample(1, 13, -1.2f);
        processor.processBlock(pulse, midi);
        CHECK(pulse.getSample(1, 13 + delay) == -1.2f);
    }
    processor.releaseResources();
    std::array<float, kNumBands> ref{};
    ref[5] = 3;
    processor.setReference(ref);
    juce::TemporaryFile preset(".hmm");
    set("mixGroup", 3);
    set("masterPunch", .75f);
    CHECK(processor.saveUserPreset(preset.getFile()));
    set("mixGroup", 1);
    set("role", 0);
    set("masterPunch", .25f);
    processor.hasReference = false;
    CHECK(processor.loadUserPreset(preset.getFile()));
    CHECK(processor.hasReference && processor.reference[5].load() == 3);
    set("role", 13);
    set("roomComp", .5f);
    CHECK(processor.saveUserPreset(preset.getFile()));
    set("roomComp", 0);
    CHECK(processor.loadUserPreset(preset.getFile()));
    CHECK_PARAM(processor, "roomComp", .5f);
    set("role", 0);
    auto legacy = processor.apvts.copyState();
    for (auto s : studio::specs)
        legacy.removeChild(legacy.getChildWithProperty("id", s.id), nullptr);
    CHECK(legacy.getNumChildren() == 66);
    CHECK(legacy.createXml()->writeTo(preset.getFile()));
    set("satMix", .6f);
    CHECK(processor.loadUserPreset(preset.getFile()));
    CHECK_PARAM(processor, "satMix", 0);
    CHECK_PARAM(processor, "glueOn", 1);
    for (auto id : engine::ids)
        legacy.removeChild(legacy.getChildWithProperty("id", id), nullptr);
    CHECK(legacy.getNumChildren() == 52);
    CHECK(legacy.createXml()->writeTo(preset.getFile()));
    set("resDepth", .6f);
    CHECK(processor.loadUserPreset(preset.getFile()));
    CHECK_PARAM(processor, "resDepth", 0);
    for (auto id :
         {"quality", "width", "fizz", "subLock", "grit", "adaptive", "separation", "legacyGrit", "masterOnly"})
        legacy.removeChild(legacy.getChildWithProperty("id", id), nullptr);
    for (auto id : production::ids)
        legacy.removeChild(legacy.getChildWithProperty("id", id), nullptr);
    CHECK(legacy.getNumChildren() == 32);
    CHECK(legacy.createXml()->writeTo(preset.getFile()));
    set("grit", 1);
    CHECK(processor.loadUserPreset(preset.getFile()));
    CHECK_PARAM(processor, "grit", 0);
    CHECK(get("quality") == 0);
    CHECK_PARAM(processor, "width", 100);
    CHECK(get("role") == 0 && get("mixGroup") == 1);
    CHECK_PARAM(processor, "masterPunch", .75f);
    CHECK(preset.getFile().replaceWithText("<PARAMETERS><PARAM id=\"role\" value=\"nan\"/></PARAMETERS>"));
    CHECK(!processor.loadUserPreset(preset.getFile()));
    CHECK_PARAM(processor, "masterPunch", .75f);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    set("role", 5);
    processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(get("role") == 0);

    HeavyMixMasterProcessor r1, r2;
    auto change = [](HeavyMixMasterProcessor& unit, const char* id, float v)
    {
        auto* p = unit.apvts.getParameter(id);
        p->setValueNotifyingHost(p->convertTo0to1(v));
    };
    for (auto* r : {&r1, &r2})
    {
        change(*r, "role", 7);
        change(*r, "mixGroup", 1);
    }
    change(r1, "tightness", .5f);
    change(r1, "fizz", .2f);
    change(r2, "fizz", .7f);
    CHECK(processor.groupScene(0, true) == 3);
    processor.getStateInformation(state);
    change(r1, "tightness", 0);
    change(r1, "fizz", 0);
    change(r2, "fizz", 0);
    set("masterPunch", 0);
    CHECK(processor.groupScene(0, false) == 3);
    CHECK_PARAM(r1, "tightness", .5f);
    CHECK_PARAM(r1, "fizz", .2f);
    CHECK_PARAM(r2, "fizz", .7f);
    change(r2, "mixGroup", 2);
    set("masterPunch", 0);
    CHECK(processor.groupScene(0, false) < 0);
    CHECK_PARAM(processor, "masterPunch", 0);
    change(r2, "mixGroup", 1);
    processor.setStateInformation(state.getData(), int(state.getSize()));
    CHECK(processor.storedCount(0) == 3 && processor.groupScene(0, false) == 3);
    CHECK(processor.getParameters().size() == int(scenes::parameterCount));
    juce::MemoryBlock channelState;
    r1.getStateInformation(channelState);
    r2.setStateInformation(channelState.getData(), int(channelState.getSize()));
    CHECK(r1.channelId != r2.channelId);
    auto savedId = r1.channelId;
    r1.setStateInformation(channelState.getData(), int(channelState.getSize()));
    CHECK(r1.channelId == savedId);
    for (auto* r : {&r1, &r2})
    {
        change(*r, "localBypass", 1);
        r->prepareToPlay(48000, 512);
    }
    auto signal = [&](HeavyMixMasterProcessor& unit)
    {
        juce::AudioBuffer<float> block(2, 512);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
                block.setSample(c, i, .25f);
        unit.processBlock(block, midi);
        return block.getSample(0, 511);
    };
    auto& group = processor.mixBus->group(1);
    group.soloUnit = &r1;
    CHECK(signal(r1) == .25f && signal(r2) == 0);
    r2.setNonRealtime(true);
    CHECK(signal(r2) == .25f);
    r2.setNonRealtime(false);
    change(r2, "mixGroup", 2);
    CHECK(signal(r2) == .25f);
    change(r2, "channelMute", 1);
    CHECK(signal(r2) == 0);
    auto& mutedBus = processor.mixBus->group(2);
    mutedBus.aggregate(mutedBus.masterTick.load(), 7200);
    auto& mutedRole = mutedBus.roleData(TrackRole::RiffGuitar1);
    CHECK(mutedRole.count == 1 && mutedRole.env == 0);
    change(r2, "channelMute", 0);
    CHECK(signal(r2) == .25f);
    mutedBus.aggregate(mutedBus.masterTick.load(), 7200);
    CHECK(mutedRole.env > 0);
    change(r1, "mixGroup", 2);
    signal(r1);
    CHECK(!group.soloUnit.load());
    {
        auto temp = std::make_unique<HeavyMixMasterProcessor>();
        group.soloUnit = temp.get();
        group.deltaUnit = temp.get();
    }
    CHECK(!group.soloUnit.load() && !group.deltaUnit.load());
    change(r1, "mixGroup", 1);
    change(r2, "mixGroup", 1);
    {
        auto view = std::make_unique<Studio>(processor);
        view->setBounds(0, 0, 788, 672);
        for (int language : {0, 1})
        {
            processor.mixBus->uiLanguage = language;
            for (int index : Studio::pages)
            {
                view->open(index);
                view->tick();
                auto frame = view->createComponentSnapshot(view->getLocalBounds(), true, 1.f);
                CHECK(frame.isValid() && frame.getWidth() == 788);
                for (auto* child : view->getChildren())
                    if (child->isVisible())
                        CHECK(view->getLocalBounds().contains(child->getBounds()));
            }
        }
        CHECK(view->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && !view->isVisible());
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    CHECK(editor && editor->getWidth() > 0 && editor->getHeight() > 0);
    InterfaceTests::run(*static_cast<HeavyMixMasterEditor*>(editor.get()), processor);
}
