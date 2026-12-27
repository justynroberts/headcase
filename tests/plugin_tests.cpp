// MIT License - Copyright (c) fintonlabs.com
// Drives the real processor and editor without a DAW.
#include "Editor.h"
#include <cstdio>
using namespace headcase;
static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { ++failures; std::printf("FAIL: %s\n", msg); } else std::printf("ok:   %s\n", msg); } while (0)

struct Transport : juce::AudioPlayHead {
    double ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm(120.0); i.setPpqPosition(ppq); i.setIsPlaying(playing); return i; }
};
static juce::MouseEvent mouse(juce::Component& c, juce::Point<float> at, juce::Point<float> down) {
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &c, &c, now, down, now, 1, at != down };
}
static float peak(HeadcaseProcessor& p, int blocks, Transport* t = nullptr) {
    juce::AudioBuffer<float> b(2, 512); juce::MidiBuffer m; juce::Random r(3); float top = 0;
    for (int i = 0; i < blocks; ++i) {
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 512; ++k) b.setSample(c, k, r.nextFloat() * .4f - .2f);
        p.processBlock(b, m); top = juce::jmax(top, b.getMagnitude(0, 512)); if (t) t->ppq += 512 / 48000.0 * 2;
    }
    return top;
}

void writeSnapshots(const char* folder);     // tools/snapshot.cpp

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && std::strcmp(argv[1], "--snapshots") == 0) { writeSnapshots(argv[2]); return 0; }
    HeadcaseProcessor p; p.setPlayConfigDetails(2, 2, 48000, 512); p.prepareToPlay(48000, 512);

    bool sane = true;
    for (int i = 0; i < p.getNumPrograms(); ++i) { p.loadPreset(i); peak(p, 40); const float v = peak(p, 150); std::printf("      %-28s peak %.2f\n", p.getProgramName(i).toRawUTF8(), v); sane = sane && v > .05f && v < 1; }
    CHECK(sane, "every preset makes sound and stays below clipping");

    Transport t; t.ppq = 4; p.loadPreset(0); p.setPlayHead(&t); peak(p, 1, &t);
    CHECK(std::abs(p.beat.load() - t.ppq) < 1e-6, "motion follows the host's position");
    t.playing = false; const double held = p.beat; peak(p, 10); CHECK(p.beat.load() > held, "and keeps moving when the host is stopped");
    p.setPlayHead(nullptr);

    // edits made through the editor
    std::unique_ptr<HeadcaseEditor> e(static_cast<HeadcaseEditor*>(p.createEditor()));
    HeadView* view[2] {}; int n = 0; for (auto* c : e->content.getChildren()) if (auto* v = dynamic_cast<HeadView*>(c)) view[n++] = v;
    p.setValue(HeadcaseProcessor::id(0, "motion"), Still); p.setValue(HeadcaseProcessor::id(0, "x"), 0); p.setValue(HeadcaseProcessor::id(0, "y"), .5f); p.setValue(HeadcaseProcessor::id(0, "z"), 0);
    const auto mid = view[0]->getLocalBounds().toFloat().getCentre(); const float u = (float)juce::jmin(view[0]->getWidth(), view[0]->getHeight()) * .5f - 14;
    auto drag = [&](HeadView& v, std::vector<juce::Point<float>> pts, int wait = 0) {
        v.mouseDown(mouse(v, pts[0], pts[0]));
        for (auto q : pts) { v.mouseDrag(mouse(v, q, pts[0])); if (wait) juce::Thread::sleep(wait); }
        v.mouseUp(mouse(v, pts.back(), pts[0]));
    };
    drag(*view[0], { mid + juce::Point<float>(0, -.5f * u), mid + juce::Point<float>(-.6f * u, 0) });
    CHECK(std::abs(p.value("s1_x") + .6f) < .01f && std::abs(p.value("s1_y")) < .01f, "dragging in the view from above moves left-right and front-back");
    drag(*view[1], { mid, mid + juce::Point<float>(.2f * u, -.4f * u) });
    CHECK(std::abs(p.value("s1_y") - .2f) < .01f && std::abs(p.value("s1_z") - .4f) < .01f && std::abs(p.value("s1_x") + .6f) < .01f, "dragging in the side view moves front-back and height only");
    drag(*view[0], { mid + juce::Point<float>(-.6f * u, -.2f * u), mid + juce::Point<float>(-3 * u, 0) });
    CHECK(length({ p.value("s1_x"), p.value("s1_y"), p.value("s1_z") }) < 1.001f && std::abs(p.value("s1_z") - .4f) < .01f, "a source cannot leave the map, and keeps its height at the edge");

    e->content.setDrawing(true); std::vector<juce::Point<float>> loop;
    for (int i = 0; i < 40; ++i) { const float a = 6.0f * (float)i / 39; loop.push_back(mid + juce::Point<float>(std::cos(a), std::sin(a)) * (.5f * u)); }
    drag(*view[0], loop, 3); const auto drawn = p.path(0);
    CHECK(drawn.valid && (int)p.value("s1_motion") == Drawn && !e->content.drawing, "drawing a loop sets a path and switches the motion to it");
    CHECK(length(drawn.p[0] - drawn.p[kPathPoints - 1]) < .08f, "and the loop is closed");

    juce::MemoryBlock saved; p.setValue("room", .61f); p.getStateInformation(saved);
    HeadcaseProcessor q; q.setStateInformation(saved.getData(), (int)saved.getSize());
    CHECK(std::abs(q.value("room") - .61f) < 1e-4f && std::abs(q.value("s1_x") - p.value("s1_x")) < 1e-4f, "a saved session restores the settings");
    CHECK(q.path(0).valid && length(q.path(0).p[40] - drawn.p[40]) < 1e-3f, "and the drawn path");
    q.setCurrentProgram(q.getCurrentProgram()); CHECK(std::abs(q.value("room") - .61f) < 1e-4f, "a host repeating the current program changes nothing");
    const char junk[] = "not a session"; q.setStateInformation(junk, sizeof junk); CHECK(std::abs(q.value("room") - .61f) < 1e-4f, "damaged state is ignored");

    HeadcaseProcessor mono; CHECK(mono.setBusesLayout({ { juce::AudioChannelSet::mono() }, { juce::AudioChannelSet::stereo() } }), "mono in, stereo out is accepted");
    mono.prepareToPlay(48000, 512); CHECK(peak(mono, 50) > .05f, "and makes sound");
    std::printf("%d failure(s)\n", failures); return failures != 0;
}
