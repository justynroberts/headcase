// MIT License - Copyright (c) fintonlabs.com
// Renders the real editor to PNGs without a DAW: headcase_plugin_tests --snapshots <folder>
#include "Editor.h"
void writeSnapshots(const char* folder);
void writeSnapshots(const char* folder) {
    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile(folder);
    dir.createDirectory();
    struct Shot { const char* name; int preset; float seconds; int width; int state; };
    for (auto s : { Shot { "orbit", 0, 1.0f, 1080, 0 }, { "four-way", 1, 1.3f, 1080, 0 }, { "through", 3, 1.55f, 1080, 0 }, { "bees", 7, 2, 1080, 0 },
                    { "small", 1, .5f, 760, 0 }, { "drawing", 0, .3f, 1080, 1 }, { "about", 0, .3f, 1080, 2 } }) {
        HeadcaseProcessor p; p.setPlayConfigDetails(2, 2, 48000, 480); p.prepareToPlay(48000, 480); p.loadPreset(s.preset);
        juce::AudioBuffer<float> b(2, 480); juce::MidiBuffer m; juce::Random r(1);
        for (int i = 0; i < (int)(s.seconds * 100); ++i) { for (int c = 0; c < 2; ++c) for (int k = 0; k < 480; ++k) b.setSample(c, k, r.nextFloat() * .5f - .25f); p.processBlock(b, m); }
        p.editorWidth = s.width; std::unique_ptr<HeadcaseEditor> e(static_cast<HeadcaseEditor*>(p.createEditor()));
        e->content.ears[0] = p.ear[0]; e->content.ears[1] = p.ear[1];
        if (s.state == 1) e->content.setDrawing(true);
        if (s.state == 2) e->content.about.setVisible(true);
        const auto im = e->createComponentSnapshot(e->getLocalBounds(), false, 2.0f);
        const auto f = dir.getChildFile(juce::String(s.name) + ".png"); f.deleteFile(); juce::FileOutputStream out(f); juce::PNGImageFormat().writeImageToStream(im, out);
    }
}
