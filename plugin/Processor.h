// MIT License - Copyright (c) fintonlabs.com
#pragma once
#include "Engine.h"
#include <juce_audio_utils/juce_audio_utils.h>

class HeadcaseProcessor : public juce::AudioProcessor {
public:
    HeadcaseProcessor();

    void prepareToPlay(double sampleRate, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Headcase"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override {}
    void loadPreset(int);

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::String id(int source, const char* name) { return "s" + juce::String(source + 1) + "_" + name; }
    float value(const juce::String& id) const { return apvts.getRawParameterValue(id)->load(); }
    void setValue(const juce::String& id, float plain);      // message thread

    headcase::SourceSettings sourceSettings(int) const;
    headcase::Split split() const { return (headcase::Split)(int)value("split"); }
    headcase::Path path(int source) const;
    void setPath(int source, const headcase::Path&);

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<double> beat { 0 };
    std::atomic<float> ear[2] { 0.0f, 0.0f };
    std::atomic<int> editorWidth { 1080 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    struct SourceIds { std::atomic<float>*x, *y, *z, *level, *width, *motion, *amount, *cycle; };
    std::array<SourceIds, headcase::kSources> raw;
    std::array<std::atomic<float>*, 8> global {};
    headcase::Engine engine;
    std::array<headcase::Path, headcase::kSources> paths;
    mutable juce::SpinLock pathLock;
    std::atomic<bool> pathsChanged { true };
    int program = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeadcaseProcessor)
};
