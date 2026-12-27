// MIT License - Copyright (c) fintonlabs.com
#pragma once
#include "Processor.h"

class Look : public juce::LookAndFeel_V4 {
public:
    Look();
    juce::Font font(float size, int weight = 0) const;       // 0 regular, 1 medium, 2 semi-bold
    juce::Colour accent;

    juce::Font getLabelFont(juce::Label&) override { return font(14, 1); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(15, 1); }
    juce::Font getPopupMenuFont() override { return font(15); }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return font(15, 1); }
    juce::Slider::SliderLayout getSliderLayout(juce::Slider&) override;
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawCornerResizer(juce::Graphics&, int, int, bool, bool) override;
    void drawPopupMenuBackground(juce::Graphics&, int, int) override;
private:
    juce::Typeface::Ptr faces[3];
};

// One labelled slider bound to a parameter; can be re-pointed at another source.
class Dial : public juce::Component {
public:
    Dial(HeadcaseProcessor&, const juce::String& label);
    void bind(const juce::String& paramId);
    void resized() override { slider.setBounds(getLocalBounds()); }
    void paintOverChildren(juce::Graphics&) override;
    juce::Slider slider;
private:
    HeadcaseProcessor& proc; juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> link;
};

class Choice : public juce::Component {
public:
    Choice(HeadcaseProcessor&, const juce::String& label);
    void bind(const juce::String& paramId);
    void resized() override { box.setBounds(getLocalBounds().withTrimmedTop(20)); }
    void paint(juce::Graphics&) override;
    juce::ComboBox box;
private:
    HeadcaseProcessor& proc; juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> link;
};

class Content;

// The head from above, or from its right-hand side, with the sources around it.
class HeadView : public juce::Component {
public:
    HeadView(Content&, bool fromAbove);
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
private:
    float unit() const { return (float)juce::jmin(getWidth(), getHeight()) * 0.5f - 14.0f; }
    juce::Point<float> toScreen(headcase::Vec3) const;
    headcase::Vec3 shifted(headcase::Vec3 from, juce::Point<float> pixels) const;
    void paintSource(juce::Graphics&, int, bool behindHead);
    int hit(juce::Point<float>) const;
    void finishPath();
    Content& content; const bool above;
    juce::Image head, earLeft, earRight;
    int dragging = -1; headcase::Vec3 grabbed; juce::Point<float> grabPoint;
    std::vector<std::pair<double, headcase::Vec3>> stroke; bool drawingStroke = false;
};

class About : public juce::Component {
public:
    explicit About(Content&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void show(bool);
private:
    juce::Rectangle<int> panel() const { return getLocalBounds().withSizeKeepingCentre(380, 210); }
    Content& content; juce::HyperlinkButton link; juce::TextButton close { "Close" };
};

// Everything, laid out at a fixed 1080 x 720 and scaled as a whole by the editor.
class Content : public juce::Component, private juce::Timer {
public:
    static constexpr int kWidth = 1080, kHeight = 720;
    explicit Content(HeadcaseProcessor&);
    ~Content() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    void select(int source);
    void setDrawing(bool);
    int count() const { return headcase::sourcesIn(proc.split()); }
    juce::Colour colour(int source) const;
    juce::String sourceName(int source) const;
    void moveSource(int source, headcase::Vec3 to);
    void gesture(int source, bool begin);

    HeadcaseProcessor& proc; Look look;
    int selected = 0; bool drawing = false;
    float ears[2] {};
    juce::TextButton info { "i" };
    About about { *this };

private:
    void timerCallback() override;
    void sync();
    HeadView top { *this, true }, side { *this, false };
    juce::ComboBox preset;
    juce::TextButton previous { "<" }, next { ">" }, draw { "Draw a path" };
    std::array<juce::TextButton, headcase::kSources> tabs;
    Choice split { proc, "Split into" }, motion { proc, "Motion" }, cycle { proc, "One cycle takes" };
    Dial amount { proc, "Amount" }, width { proc, "Width" }, level { proc, "Level" };
    Dial room { proc, "Room" }, size { proc, "Room size" }, skull { proc, "Skull" }, doppler { proc, "Doppler" },
         bass { proc, "Centre bass below" }, mix { proc, "Mix" }, output { proc, "Output" };
    int shownProgram = -1, shownSplit = -1, shownMotion = -1; double shownState = -1;
};

class HeadcaseEditor : public juce::AudioProcessorEditor {
public:
    explicit HeadcaseEditor(HeadcaseProcessor&);
    ~HeadcaseEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    Content content;
private:
    HeadcaseProcessor& proc;
};
