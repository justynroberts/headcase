// MIT License - Copyright (c) fintonlabs.com
#include "Processor.h"
#include "Editor.h"
using namespace headcase;

namespace {
constexpr double kCycleBeats[] = { 1, 2, 4, 8, 16, 32, 64 };
const juce::StringArray kCycleNames { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" };
enum Cycle { Beat1, Beat2, Bar1, Bar2, Bar4, Bar8, Bar16 };

struct PresetSource { Vec3 at; Motion motion; int cycle; float amount = 1, width = 0.35f, level = 0; };
struct Preset { const char* name; Split split; float room, size, skull; std::vector<PresetSource> sources; };

const std::vector<Preset>& presets() {
    static const std::vector<Preset> list {
        { "Slow orbit", Whole, .25f, .4f, .5f, { { { 0, .7f, 0 }, Orbit, Bar4 } } },
        { "Four-way orbit", FourWay, .25f, .4f, .5f, { { { 0, .55f, 0 }, Still, Bar4 }, { { -.7f, 0, 0 }, Orbit, Bar4 },
                                                        { { .7f, 0, .1f }, OrbitBack, Bar4 }, { { 0, -.75f, .3f }, Orbit, Bar2 } } },
        { "Highs circle, lows stay", TwoWay, .2f, .35f, .5f, { { { 0, .55f, 0 }, Still, Bar4 }, { { 0, .65f, .1f }, Orbit, Bar2 } } },
        { "In one ear, out the other", Whole, .15f, .3f, .7f, { { { -.75f, 0, 0 }, Through, Bar2, 1, .1f } } },
        { "Voice in your head", Whole, 0, .3f, .55f, { { { 0, .04f, 0 }, Still, Bar4, 1, .2f } } },
        { "Whisper", Whole, .05f, .15f, .4f, { { { -.46f, -.06f, 0 }, Swing, Bar2, .15f, .05f, -3 } } },
        { "Pendulum", Whole, .25f, .4f, .5f, { { { 0, .65f, 0 }, Swing, Bar1, 1, .15f } } },
        { "Bees", FourWay, .15f, .3f, .4f, { { { 0, .5f, 0 }, Wander, Bar2, .5f }, { { -.5f, .1f, 0 }, Wander, Bar1, .8f },
                                              { { .5f, 0, .1f }, Wander, Bar1, .8f }, { { 0, -.5f, .2f }, Wander, Beat2, .8f } } },
        { "Figure of eight", Whole, .25f, .45f, .6f, { { { .75f, .1f, .15f }, FigureEight, Bar4, 1, .2f } } },
        { "Behind you, big room", Whole, .75f, .85f, .5f, { { { .25f, -.85f, .1f }, Swing, Bar4, .4f, .3f } } },
    };
    return list;
}

const PresetSource kDefaults[kSources] = { { { 0, .7f, 0 }, Orbit, Bar4 }, { { .7f, 0, 0 }, Orbit, Bar4 },
                                           { { 0, -.7f, 0 }, Orbit, Bar4 }, { { -.7f, 0, 0 }, Orbit, Bar4 } };
const char* kGlobals[] = { "split", "room", "size", "skull", "doppler", "bass", "mix", "output" };
}

juce::AudioProcessorValueTreeState::ParameterLayout HeadcaseProcessor::layout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout out;
    auto number = [&](const String& id, const String& name, NormalisableRange<float> range, float def, auto text) {
        out.add(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, range, def,
            AudioParameterFloatAttributes().withStringFromValueFunction([text](float v, int) { return String(text(v)); })));
    };
    auto percent = [](float v) { return String(roundToInt(v * 100)) + "%"; };
    auto decibels = [](float v) { return v <= -59.9f ? String("Off") : String(v, 1) + " dB"; };
    auto place = [](float v) { return String(v, 2); };
    const NormalisableRange<float> unit { 0, 1 }, map { -1, 1 };

    out.add(std::make_unique<AudioParameterChoice>(ParameterID { "split", 1 }, "Split", StringArray { "Whole sound", "Lows and highs", "Four bands" }, 0));
    number("room", "Room", unit, .25f, percent);
    number("size", "Room size", unit, .4f, percent);
    number("skull", "Skull", unit, .5f, percent);
    number("doppler", "Doppler", unit, .3f, percent);
    number("bass", "Centre bass below", { 20, 250, 1 }, 110, [](float v) { return v < 20.5f ? String("Off") : String(roundToInt(v)) + " Hz"; });
    number("mix", "Mix", unit, 1, percent);
    number("output", "Output", { -24, 12, .1f }, 0, decibels);

    StringArray motions; for (auto* m : kMotionNames) motions.add(m);
    for (int i = 0; i < kSources; ++i) {
        const auto& d = kDefaults[i]; const String n = "Source " + String(i + 1) + " ";
        number(id(i, "x"), n + "left-right", map, d.at.x, place);
        number(id(i, "y"), n + "front-back", map, d.at.y, place);
        number(id(i, "z"), n + "height", map, d.at.z, place);
        number(id(i, "level"), n + "level", { -60, 6, .1f, 2.5f }, 0, decibels);
        number(id(i, "width"), n + "width", unit, d.width, percent);
        out.add(std::make_unique<AudioParameterChoice>(ParameterID { id(i, "motion"), 1 }, n + "motion", motions, d.motion));
        number(id(i, "amount"), n + "amount", unit, 1, percent);
        out.add(std::make_unique<AudioParameterChoice>(ParameterID { id(i, "cycle"), 1 }, n + "cycle", kCycleNames, d.cycle));
    }
    return out;
}

HeadcaseProcessor::HeadcaseProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo()).withOutput("Output", juce::AudioChannelSet::stereo())),
      apvts(*this, nullptr, "Headcase", layout()) {
    for (int i = 0; i < kSources; ++i) {
        auto get = [&](const char* n) { return apvts.getRawParameterValue(id(i, n)); };
        raw[(size_t)i] = { get("x"), get("y"), get("z"), get("level"), get("width"), get("motion"), get("amount"), get("cycle") };
    }
    for (size_t i = 0; i < global.size(); ++i) global[i] = apvts.getRawParameterValue(kGlobals[i]);
}

bool HeadcaseProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void HeadcaseProcessor::prepareToPlay(double sampleRate, int) { engine.prepare(sampleRate); pathsChanged = true; }

SourceSettings HeadcaseProcessor::sourceSettings(int i) const {
    const auto& r = raw[(size_t)i]; SourceSettings s;
    s.base = keepOnMap({ r.x->load(), r.y->load(), r.z->load() });
    s.gain = juce::Decibels::decibelsToGain(r.level->load(), -59.9f);
    s.width = r.width->load(); s.amount = r.amount->load();
    s.motion = (Motion)(int)r.motion->load();
    s.cyclesPerBeat = 1.0 / kCycleBeats[(int)r.cycle->load()];
    return s;
}

void HeadcaseProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0) return;
    if (getTotalNumInputChannels() == 1) buffer.copyFrom(1, 0, buffer, 0, 0, n);

    if (pathsChanged.load()) {
        const juce::SpinLock::ScopedTryLockType lock(pathLock);
        if (lock.isLocked()) { for (int i = 0; i < kSources; ++i) engine.setPath(i, paths[(size_t)i]); pathsChanged = false; }
    }

    Settings s;
    s.split = (Split)(int)global[0]->load();
    s.room = *global[1]; s.size = *global[2]; s.skull = *global[3]; s.doppler = *global[4];
    s.bassHz = *global[5]; s.mix = *global[6]; s.output = juce::Decibels::decibelsToGain(global[7]->load());
    for (int i = 0; i < kSources; ++i) s.source[(size_t)i] = sourceSettings(i);
    if (auto* head = getPlayHead())
        if (auto p = head->getPosition()) {
            if (auto bpm = p->getBpm(); bpm && *bpm > 0) s.bpm = *bpm;
            if (auto ppq = p->getPpqPosition(); ppq && p->getIsPlaying()) { s.beat = *ppq; s.playing = true; }
        }

    auto *l = buffer.getWritePointer(0), *r = buffer.getWritePointer(1);
    engine.process(l, r, l, r, n, s);
    beat = engine.beatNow();
    ear[0] = engine.earLevel(0); ear[1] = engine.earLevel(1);
}

Path HeadcaseProcessor::path(int i) const { const juce::SpinLock::ScopedLockType lock(pathLock); return paths[(size_t)i]; }
void HeadcaseProcessor::setPath(int i, const Path& p) {
    { const juce::SpinLock::ScopedLockType lock(pathLock); paths[(size_t)i] = p; }
    pathsChanged = true;
}

void HeadcaseProcessor::setValue(const juce::String& pid, float plain) {
    if (auto* p = apvts.getParameter(pid)) p->setValueNotifyingHost(p->convertTo0to1(plain));
}

int HeadcaseProcessor::getNumPrograms() { return (int)presets().size(); }
const juce::String HeadcaseProcessor::getProgramName(int i) { return juce::isPositiveAndBelow(i, getNumPrograms()) ? presets()[(size_t)i].name : ""; }
// Hosts repeat the current program after restoring a session: that must not undo the user's edits.
void HeadcaseProcessor::setCurrentProgram(int i) { if (i != program) loadPreset(i); }

void HeadcaseProcessor::loadPreset(int index) {
    if (!juce::isPositiveAndBelow(index, getNumPrograms())) return;
    program = index; const auto& p = presets()[(size_t)index];
    setValue("split", (float)p.split); setValue("room", p.room); setValue("size", p.size); setValue("skull", p.skull);
    for (auto* same : { "doppler", "bass", "mix" }) { auto* q = apvts.getParameter(same); q->setValueNotifyingHost(q->getDefaultValue()); }
    for (int i = 0; i < kSources; ++i) {
        const auto& s = (size_t)i < p.sources.size() ? p.sources[(size_t)i] : kDefaults[i];
        setValue(id(i, "x"), s.at.x); setValue(id(i, "y"), s.at.y); setValue(id(i, "z"), s.at.z);
        setValue(id(i, "level"), s.level); setValue(id(i, "width"), s.width); setValue(id(i, "motion"), (float)s.motion);
        setValue(id(i, "amount"), s.amount); setValue(id(i, "cycle"), (float)s.cycle);
    }
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

void HeadcaseProcessor::getStateInformation(juce::MemoryBlock& out) {
    auto state = apvts.copyState();
    state.setProperty("version", 1, nullptr); state.setProperty("program", program, nullptr);
    state.setProperty("editorWidth", editorWidth.load(), nullptr);
    for (int i = 0; i < kSources; ++i) {
        const auto p = path(i); if (!p.valid) continue;
        juce::StringArray numbers;
        for (auto v : p.p) for (float f : { v.x, v.y, v.z }) numbers.add(juce::String(f, 4));
        juce::ValueTree t("Path"); t.setProperty("source", i, nullptr); t.setProperty("points", numbers.joinIntoString(" "), nullptr);
        state.appendChild(t, nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, out);
}

void HeadcaseProcessor::setStateInformation(const void* data, int size) {
    const auto xml = getXmlFromBinary(data, size);
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);
    std::array<Path, kSources> loaded;
    for (int c = state.getNumChildren(); --c >= 0;) {
        const auto t = state.getChild(c); if (!t.hasType("Path")) continue;
        const int i = t["source"]; const auto numbers = juce::StringArray::fromTokens(t["points"].toString(), " ", "");
        if (juce::isPositiveAndBelow(i, kSources) && numbers.size() == kPathPoints * 3) {
            auto& p = loaded[(size_t)i]; p.valid = true;
            auto num = [&](int k) { const float f = numbers[k].getFloatValue(); return std::isfinite(f) ? juce::jlimit(-2.0f, 2.0f, f) : 0.0f; };
            for (int k = 0; k < kPathPoints; ++k) p.p[(size_t)k] = { num(k * 3), num(k * 3 + 1), num(k * 3 + 2) };
        }
        state.removeChild(c, nullptr);
    }
    program = juce::jlimit(0, getNumPrograms() - 1, (int)state.getProperty("program", 0));
    editorWidth = juce::jlimit(760, 2160, (int)state.getProperty("editorWidth", 1080));
    apvts.replaceState(state);
    for (int i = 0; i < kSources; ++i) setPath(i, loaded[(size_t)i]);
}

juce::AudioProcessorEditor* HeadcaseProcessor::createEditor() { return new HeadcaseEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HeadcaseProcessor(); }
