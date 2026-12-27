// MIT License - Copyright (c) fintonlabs.com
#include "Editor.h"
#include <BinaryData.h>
using namespace juce;
using namespace headcase;

#if JUCE_MAC
bool systemReducesMotion();
#else
static bool systemReducesMotion() { return false; }
#endif

namespace {
const Colour kGround { 0xff0f0f0f }, kSurface { 0xff1a1a1a }, kRaised { 0xff262626 }, kLine { 0xff303030 },
             kText { 0xfff5f5f5 }, kSoft { 0xffa8a8a8 };
const Colour kSourceColours[kSources] { Colour(0xff00d4aa), Colour(0xffff6b9d), Colour(0xffffa726), Colour(0xff4fc3f7) };
constexpr float kHeadImageHalf = 17.0f / 8.75f * kSkull;     // tools/render_head.py: 34 units across, skull 8.75

Image image(const char* data, int size) { return ImageCache::getFromMemory(data, size); }
}

// ---- look ----------------------------------------------------------------------------------
Look::Look() : accent(kSourceColours[0]) {
    faces[0] = Typeface::createSystemTypefaceFor(BinaryData::BarlowRegular_ttf, BinaryData::BarlowRegular_ttfSize);
    faces[1] = Typeface::createSystemTypefaceFor(BinaryData::BarlowMedium_ttf, BinaryData::BarlowMedium_ttfSize);
    faces[2] = Typeface::createSystemTypefaceFor(BinaryData::BarlowSemiBold_ttf, BinaryData::BarlowSemiBold_ttfSize);
    setDefaultSansSerifTypeface(faces[0]);
    setColour(PopupMenu::backgroundColourId, kRaised); setColour(PopupMenu::textColourId, kText);
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xff3a3a3a)); setColour(PopupMenu::highlightedTextColourId, kText);
    setColour(ComboBox::textColourId, kText); setColour(Label::textColourId, kText);
    setColour(Slider::textBoxTextColourId, kText); setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour(TextEditor::backgroundColourId, kRaised); setColour(TextEditor::textColourId, kText);
    setColour(TextEditor::highlightColourId, Colour(0xff4a4a4a)); setColour(TextEditor::focusedOutlineColourId, kSoft);
    setColour(CaretComponent::caretColourId, kText); setColour(HyperlinkButton::textColourId, kText);
}
Font Look::font(float size, int weight) const { return Font(FontOptions(faces[weight]).withPointHeight(size * 0.86f)); }

Slider::SliderLayout Look::getSliderLayout(Slider& s) {
    auto r = s.getLocalBounds(); Slider::SliderLayout l;
    l.textBoxBounds = r.removeFromTop(20).removeFromRight(70); l.sliderBounds = r.reduced(6, 0);
    return l;
}
Label* Look::createSliderTextBox(Slider& s) {
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setJustificationType(Justification::centredRight); l->setBorderSize({}); l->setFont(font(14, 1));
    return l;
}
void Look::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s) {
    const float cy = (float)y + (float)h * 0.5f, x0 = (float)x, x1 = (float)(x + w);
    g.setColour(Colour(0xff3a3a3a)); g.fillRect(x0, cy - 1.5f, x1 - x0, 3.0f);
    const bool src = s.getProperties()["source"];
    const Colour c = src ? accent : kText;
    // fill from zero when the range crosses it
    const float zero = s.getMinimum() < 0 && s.getMaximum() > 0 && !src ? x0 + (float)s.valueToProportionOfLength(0) * (x1 - x0) : x0;
    g.setColour(c.withAlpha(0.75f)); g.fillRect(jmin(zero, pos), cy - 1.5f, std::abs(pos - zero), 3.0f);
    g.setColour(c); g.fillEllipse(pos - 6, cy - 6, 12, 12);
    if (s.hasKeyboardFocus(true) || s.isMouseOverOrDragging()) { g.setColour(kText.withAlpha(s.hasKeyboardFocus(true) ? 0.9f : 0.35f)); g.drawEllipse(pos - 9, cy - 9, 18, 18, 1.5f); }
}
void Look::drawComboBox(Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& b) {
    const auto r = Rectangle<int>(w, h).toFloat().reduced(0.5f);
    g.setColour(b.isMouseOver(true) ? kRaised : kSurface); g.fillRoundedRectangle(r, 5);
    g.setColour(b.hasKeyboardFocus(true) ? kText : kLine); g.drawRoundedRectangle(r, 5, 1);
    juce::Path p; const float cx = (float)w - 16, cy = (float)h * 0.5f; p.startNewSubPath(cx - 4, cy - 2); p.lineTo(cx, cy + 2.5f); p.lineTo(cx + 4, cy - 2);
    g.setColour(kSoft); g.strokePath(p, PathStrokeType(1.6f));
}
void Look::positionComboBoxText(ComboBox& b, Label& l) { l.setBounds(6, 0, b.getWidth() - 30, b.getHeight()); l.setFont(getComboBoxFont(b)); }
void Look::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) {
    const auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = b.getToggleState();
    g.setColour(down || on ? Colour(0xff333333) : over ? kRaised : kSurface); g.fillRoundedRectangle(r, 5);
    g.setColour(b.hasKeyboardFocus(true) ? kText : on ? b.findColour(TextButton::textColourOnId) : kLine); g.drawRoundedRectangle(r, 5, 1);
}
void Look::drawButtonText(Graphics& g, TextButton& b, bool, bool) {
    auto r = b.getLocalBounds();
    g.setFont(font(15, 1));
    if (b.getProperties().contains("dot")) {         // source tabs carry their source's colour
        const auto c = b.findColour(TextButton::textColourOnId);
        g.setColour(c); g.fillEllipse(r.removeFromLeft(26).toFloat().withSizeKeepingCentre(9, 9).translated(3, 0));
        g.setColour(b.getToggleState() ? kText : kSoft); g.drawText(b.getButtonText(), r, Justification::centredLeft); return;
    }
    if (b.getButtonText() == "<" || b.getButtonText() == ">") {
        const float s = b.getButtonText() == "<" ? -1.0f : 1.0f; const auto c = r.toFloat().getCentre(); juce::Path p;
        p.startNewSubPath(c.x - 2.5f * s, c.y - 4.5f); p.lineTo(c.x + 2.5f * s, c.y); p.lineTo(c.x - 2.5f * s, c.y + 4.5f);
        g.setColour(kText); g.strokePath(p, PathStrokeType(1.6f)); return;
    }
    g.setColour(kText); g.drawText(b.getButtonText(), r, Justification::centred);
}
void Look::drawCornerResizer(Graphics& g, int w, int h, bool over, bool) {
    g.setColour(over ? kText : Colour(0xff5a5a5a));
    for (float k : { 4.0f, 8.0f }) g.drawLine((float)w - 3 - k, (float)h - 3, (float)w - 3, (float)h - 3 - k, 1.2f);
}
void Look::drawPopupMenuBackground(Graphics& g, int w, int h) { g.fillAll(kRaised); g.setColour(kLine); g.drawRect(0, 0, w, h); }

// ---- controls ------------------------------------------------------------------------------
Dial::Dial(HeadcaseProcessor& p, const String& l) : slider(Slider::LinearHorizontal, Slider::TextBoxRight), proc(p), label(l) {
    slider.setTitle(l); slider.setWantsKeyboardFocus(true); slider.setMouseDragSensitivity(300); slider.setScrollWheelEnabled(true);
    addAndMakeVisible(slider);
}
void Dial::bind(const String& pid) {
    link.reset(); link = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, pid, slider);
    auto* p = proc.apvts.getParameter(pid); slider.setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));
}
void Dial::paintOverChildren(Graphics& g) {
    auto& look = static_cast<Look&>(getLookAndFeel());
    g.setFont(look.font(14)); g.setColour(kSoft); g.drawText(label, 0, 0, getWidth() - 62, 20, Justification::centredLeft);
}
Choice::Choice(HeadcaseProcessor& p, const String& l) : proc(p), label(l) { box.setTitle(l); box.setWantsKeyboardFocus(true); addAndMakeVisible(box); }
void Choice::bind(const String& pid) {
    link.reset();
    if (box.getNumItems() == 0) box.addItemList(proc.apvts.getParameter(pid)->getAllValueStrings(), 1);
    link = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, pid, box);
}
void Choice::paint(Graphics& g) {
    auto& look = static_cast<Look&>(getLookAndFeel());
    g.setFont(look.font(14)); g.setColour(kSoft); g.drawText(label, 0, 0, getWidth(), 18, Justification::centredLeft);
}

// ---- the head ------------------------------------------------------------------------------
HeadView::HeadView(Content& c, bool a) : content(c), above(a) {
    head = a ? image(BinaryData::headtop_png, BinaryData::headtop_pngSize) : image(BinaryData::headside_png, BinaryData::headside_pngSize);
    if (a) earLeft = image(BinaryData::eartopleft_png, BinaryData::eartopleft_pngSize);
    earRight = a ? image(BinaryData::eartopright_png, BinaryData::eartopright_pngSize) : image(BinaryData::earsideright_png, BinaryData::earsideright_pngSize);
    setWantsKeyboardFocus(true); setTitle(a ? "Head from above. Arrow keys move the selected source" : "Head from the right. Arrow keys move the selected source");
}
juce::Point<float> HeadView::toScreen(Vec3 v) const {
    const auto c = getLocalBounds().toFloat().getCentre(); const float u = unit();
    return above ? juce::Point<float>(c.x + v.x * u, c.y - v.y * u) : juce::Point<float>(c.x + v.y * u, c.y - v.z * u);
}
Vec3 HeadView::shifted(Vec3 v, juce::Point<float> px) const {
    const float dx = px.x / unit(), dy = -px.y / unit();
    if (above) { v.x += dx; v.y += dy; } else { v.y += dx; v.z += dy; }
    // hold the axis this view cannot show, and keep the rest inside the map
    float &a = above ? v.x : v.y, &b = above ? v.y : v.z; const float hidden = jlimit(-1.0f, 1.0f, above ? v.z : v.x);
    const float most = std::sqrt(jmax(0.0f, 1 - hidden * hidden)), r = std::sqrt(a * a + b * b);
    if (r > most) { a *= most / r; b *= most / r; }
    return v;
}

void HeadView::paint(Graphics& g) {
    auto& look = content.look; const float u = unit(); const auto c = getLocalBounds().toFloat().getCentre();
    // distances
    g.setFont(look.font(13));
    for (float metres : { 0.3f, 1.0f, kFarthest }) {
        float r = kSkull; while (r < 1 && mapToMetres(r) < metres) r += 0.001f;
        g.setColour(kLine); g.drawEllipse(c.x - r * u, c.y - r * u, 2 * r * u, 2 * r * u, 1);
        const float k = 0.7071f * r * u; const String t = metres < 1 ? "30 cm" : String(metres, metres < 2 ? 0 : 1) + " m";
        const Rectangle<float> box(c.x + k - 22, c.y - k - 9, 44, 18);
        g.setColour(kGround); g.fillRect(box); g.setColour(kSoft); g.drawText(t, box, Justification::centred);
    }
    const int n = content.count();
    for (int i = 0; i < n; ++i) paintSource(g, i, true);
    const float h = kHeadImageHalf * u; const Rectangle<float> where(c.x - h, c.y - h, 2 * h, 2 * h);
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.setOpacity(1); g.drawImage(head, where);
    // each ear lights up with what it is hearing
    for (int e = 0; e < 2; ++e) {
        const auto& im = e == 0 ? earLeft : earRight; if (!im.isValid()) continue;
        const float db = Decibels::gainToDecibels(content.ears[e], -60.0f);
        g.setOpacity(0.9f * square(jlimit(0.0f, 1.0f, (db + 36) / 36))); g.drawImage(im, where);
    }
    g.setOpacity(1);
    for (int i = 0; i < n; ++i) if (i != content.selected) paintSource(g, i, false);
    paintSource(g, content.selected, false);

    if (drawingStroke && stroke.size() > 1) {
        juce::Path p; for (size_t i = 0; i < stroke.size(); ++i) { const auto q = toScreen(stroke[i].second); if (i) p.lineTo(q); else p.startNewSubPath(q); }
        g.setColour(content.colour(content.selected)); g.strokePath(p, PathStrokeType(2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setFont(look.font(15, 1)); g.setColour(kText); g.drawText(above ? "From above" : "From the right", 20, 14, 200, 20, Justification::centredLeft);
    if (content.drawing) { g.setColour(content.colour(content.selected)); g.drawText("Drag a loop around the head. How you move is how it plays.", getLocalBounds().withTrimmedTop(getHeight() - 32), Justification::centred); }
    if (hasKeyboardFocus(false)) { g.setColour(kSoft); g.drawRect(getLocalBounds().reduced(4), 1); }
}

void HeadView::paintSource(Graphics& g, int i, bool behind) {
    auto& p = content.proc; const auto s = p.sourceSettings(i); const auto path = p.path(i); const auto col = content.colour(i);
    const bool sel = i == content.selected, moves = s.motion != Still && s.amount > 0 && !(s.motion == Drawn && !path.valid);
    const Vec3 live = motionPosition(s.motion, s.base, s.amount, p.beat.load() * s.cyclesPerBeat, path, i + 1);
    const float depth = above ? live.z : live.x;
    const auto at = toScreen(live); const float r = 9.0f + 3.0f * depth;
    const float quiet = s.gain <= 0 ? 0.35f : 1.0f;
    const auto drawPath = [&](float alpha) {         // wandering never repeats soon, so show only what comes next
        const double now = p.beat.load() * s.cyclesPerBeat, from = s.motion == Wander ? now : 0, cycles = s.motion == Wander ? 0.6 : 1;
        juce::Path line; for (int k = 0; k <= 160; ++k) { const auto q = toScreen(motionPosition(s.motion, s.base, s.amount, from + cycles * k / 160, path, i + 1)); if (k) line.lineTo(q); else line.startNewSubPath(q); }
        g.setColour(col.withAlpha(alpha)); g.strokePath(line, PathStrokeType(sel ? 1.6f : 1.2f, PathStrokeType::curved));
    };
    if (behind) {                                    // sources on the far side pass behind the head
        if (moves) drawPath(sel ? 0.8f : 0.35f);
        if (depth < 0) { g.setColour(col.withMultipliedAlpha(quiet)); g.fillEllipse(at.x - r, at.y - r, 2 * r, 2 * r); }
        return;
    }
    if (moves && sel) drawPath(0.3f);                // and faintly through it
    if (moves && sel) {                              // where you put it, when that is not where it is now
        const auto b = toScreen(s.base); g.setColour(col); g.drawEllipse(b.x - 7, b.y - 7, 14, 14, 1.5f);
    }
    const bool hidden = depth < 0 && length(live) > kSkull && length(above ? Vec3 { live.x, live.y, 0 } : Vec3 { 0, live.y, live.z }) < kSkull;
    if (hidden) { g.setColour(col.withMultipliedAlpha(0.8f * quiet)); g.drawEllipse(at.x - r, at.y - r, 2 * r, 2 * r, 1.5f); }
    else {
        g.setColour(kGround); g.fillEllipse(at.x - r - 2, at.y - r - 2, 2 * r + 4, 2 * r + 4);
        g.setColour(col.withMultipliedAlpha(quiet)); g.fillEllipse(at.x - r, at.y - r, 2 * r, 2 * r);
    }
    if (sel && content.count() > 1) { g.setColour(kText); g.drawEllipse(at.x - r - 3, at.y - r - 3, 2 * r + 6, 2 * r + 6, 1.5f); }
    bool room = true;
    for (int k = 0; k < content.count() && !sel; ++k) {
        if (k == i || (k > i && k != content.selected)) continue;
        const auto o = p.sourceSettings(k); const auto d = toScreen(motionPosition(o.motion, o.base, o.amount, p.beat.load() * o.cyclesPerBeat, p.path(k), k + 1)) - at;
        if (std::abs(d.y) < 15 && std::abs(d.x) < 60) room = false;
    }
    if (content.count() > 1 && room) {
        const auto name = content.sourceName(i); const float w = 64; const bool flip = at.x + r + 8 + w > (float)getWidth();
        g.setFont(content.look.font(13, 1)); const Rectangle<float> box(flip ? at.x - r - 8 - w : at.x + r + 8, at.y - 9, w, 18);
        const auto just = flip ? Justification::centredRight : Justification::centredLeft;
        g.setColour(kGround); for (auto o : { juce::Point<float>(-1, 0), { 1, 0 }, { 0, -1 }, { 0, 1 } }) g.drawText(name, box + o, just);
        g.setColour(col); g.drawText(name, box, just);
    }
}

int HeadView::hit(juce::Point<float> m) const {
    int best = -1; float nearest = 18;
    for (int i = 0; i < content.count(); ++i) {
        const auto s = content.proc.sourceSettings(i);
        const auto live = motionPosition(s.motion, s.base, s.amount, content.proc.beat.load() * s.cyclesPerBeat, content.proc.path(i), i + 1);
        float d = toScreen(live).getDistanceFrom(m);
        if (i == content.selected) d = jmin(d, toScreen(s.base).getDistanceFrom(m)) - 2;
        if (d < nearest) { nearest = d; best = i; }
    }
    return best;
}
void HeadView::mouseMove(const MouseEvent& e) {
    setMouseCursor(content.drawing ? MouseCursor::CrosshairCursor : hit(e.position) >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
}
void HeadView::mouseDown(const MouseEvent& e) {
    if (content.drawing) { drawingStroke = true; stroke.clear(); mouseDrag(e); return; }
    dragging = hit(e.position); if (dragging < 0) return;
    content.select(dragging); grabbed = content.proc.sourceSettings(dragging).base; grabPoint = e.position; content.gesture(dragging, true);
}
void HeadView::mouseDrag(const MouseEvent& e) {
    if (drawingStroke) {
        Vec3 v = content.proc.sourceSettings(content.selected).base; if (above) v.x = v.y = 0; else v.y = v.z = 0;
        stroke.push_back({ Time::getMillisecondCounterHiRes(), shifted(v, e.position - getLocalBounds().toFloat().getCentre()) }); repaint(); return;
    }
    if (dragging >= 0) content.moveSource(dragging, shifted(grabbed, e.position - grabPoint));
}
void HeadView::mouseUp(const MouseEvent&) {
    if (drawingStroke) { drawingStroke = false; finishPath(); }
    if (dragging >= 0) content.gesture(dragging, false);
    dragging = -1;
}
void HeadView::finishPath() {
    float travelled = 0; for (size_t i = 1; i < stroke.size(); ++i) travelled += length(stroke[i].second - stroke[i - 1].second);
    if (stroke.size() < 4 || travelled < 0.15f) { repaint(); return; }       // a stray click: keep waiting for a loop
    headcase::Path out; const double t0 = stroke.front().first, span = jmax(1.0, stroke.back().first - t0); size_t k = 0;
    const Vec3 gap = stroke.back().second - stroke.front().second;
    for (int i = 0; i < kPathPoints; ++i) {
        const double t = t0 + span * i / kPathPoints; while (k + 2 < stroke.size() && stroke[k + 1].first < t) ++k;
        const double len = jmax(1e-3, stroke[k + 1].first - stroke[k].first); const float f = (float)jlimit(0.0, 1.0, (t - stroke[k].first) / len);
        const float u = jmax(0.0f, ((float)i / kPathPoints - 0.7f) / 0.3f), close = u * u * (3 - 2 * u);   // bend the end round to meet the start
        out.p[(size_t)i] = stroke[k].second * (1 - f) + stroke[k + 1].second * f - gap * close;
    }
    for (int pass = 0; pass < 3; ++pass) { const auto q = out.p; for (int i = 0; i < kPathPoints; ++i) out.p[(size_t)i] = (q[(size_t)((i + kPathPoints - 1) % kPathPoints)] + q[(size_t)i] * 2 + q[(size_t)((i + 1) % kPathPoints)]) * 0.25f; }
    Vec3 mid; for (auto v : out.p) mid = mid + v * (1.0f / kPathPoints);
    for (auto& v : out.p) v = v - mid;
    out.valid = true; const int s = content.selected; auto& p = content.proc;
    p.setPath(s, out); content.gesture(s, true); content.moveSource(s, mid); content.gesture(s, false);
    p.setValue(HeadcaseProcessor::id(s, "motion"), (float)Drawn);
    if (p.value(HeadcaseProcessor::id(s, "amount")) < 0.05f) p.setValue(HeadcaseProcessor::id(s, "amount"), 1);
    content.setDrawing(false);
}
bool HeadView::keyPressed(const KeyPress& k) {
    juce::Point<float> d; const float step = (k.getModifiers().isShiftDown() ? 0.01f : 0.05f) * unit();
    if (k.isKeyCode(KeyPress::escapeKey) && content.drawing) { content.setDrawing(false); return true; }
    if (k.isKeyCode(KeyPress::leftKey)) d.x = -step; else if (k.isKeyCode(KeyPress::rightKey)) d.x = step;
    else if (k.isKeyCode(KeyPress::upKey)) d.y = -step; else if (k.isKeyCode(KeyPress::downKey)) d.y = step; else return false;
    const int s = content.selected; content.gesture(s, true); content.moveSource(s, shifted(content.proc.sourceSettings(s).base, d)); content.gesture(s, false);
    return true;
}

// ---- about ---------------------------------------------------------------------------------
About::About(Content& c) : content(c), link("Made by FintonLabs", URL("https://fintonlabs.com")) {
    link.setJustificationType(Justification::centredLeft); addAndMakeVisible(link); addAndMakeVisible(close);
    close.onClick = [this] { show(false); }; setWantsKeyboardFocus(true); setVisible(false); setTitle("About Headcase");
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
}
void About::show(bool on) { setVisible(on); if (on) { toFront(true); close.grabKeyboardFocus(); } else content.info.grabKeyboardFocus(); }
void About::paint(Graphics& g) {
    g.fillAll(Colours::black.withAlpha(0.6f)); const auto r = panel();
    g.setColour(kSurface); g.fillRoundedRectangle(r.toFloat(), 8); g.setColour(kLine); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 8, 1);
    auto t = r.reduced(24); g.setColour(kText); g.setFont(content.look.font(22, 2)); g.drawText("Headcase", t.removeFromTop(30), Justification::centredLeft);
    g.setFont(content.look.font(15)); g.setColour(kSoft); g.drawText("Version " JucePlugin_VersionString, t.removeFromTop(24), Justification::centredLeft);
    t.removeFromTop(6); g.drawText("Made for headphones.", t.removeFromTop(24), Justification::centredLeft);
}
void About::resized() {
    auto r = panel().reduced(24).removeFromBottom(34); close.setBounds(r.removeFromRight(84)); link.setBounds(r.removeFromLeft(170));
    link.setFont(content.look.font(16, 1), false, Justification::centredLeft);
}
void About::mouseDown(const MouseEvent& e) { if (!panel().contains(e.getPosition())) show(false); }
bool About::keyPressed(const KeyPress& k) { if (!k.isKeyCode(KeyPress::escapeKey)) return false; show(false); return true; }

// ---- content -------------------------------------------------------------------------------
Content::Content(HeadcaseProcessor& p) : proc(p) {
    setLookAndFeel(&look); LookAndFeel::setDefaultLookAndFeel(nullptr);
    for (int i = 0; i < p.getNumPrograms(); ++i) preset.addItem(p.getProgramName(i), i + 1);
    preset.setTitle("Preset"); preset.setWantsKeyboardFocus(true); preset.onChange = [this] { if (preset.getSelectedId() > 0) proc.loadPreset(preset.getSelectedId() - 1); };
    const auto step = [this](int d) { const int n = proc.getNumPrograms(); proc.loadPreset((proc.getCurrentProgram() + d + n) % n); };
    previous.onClick = [step] { step(-1); }; next.onClick = [step] { step(1); };
    previous.setTitle("Previous preset"); next.setTitle("Next preset"); info.setTitle("About this app"); info.setTooltip("About this app");
    info.onClick = [this] { about.show(true); };
    draw.onClick = [this] { setDrawing(!drawing); };
    for (int i = 0; i < kSources; ++i) {
        auto& t = tabs[(size_t)i]; t.getProperties().set("dot", true); t.setColour(TextButton::textColourOnId, kSourceColours[i]);
        t.onClick = [this, i] { select(i); }; addChildComponent(t);
    }
    split.bind("split"); room.bind("room"); size.bind("size"); skull.bind("skull"); doppler.bind("doppler"); bass.bind("bass"); mix.bind("mix"); output.bind("output");
    for (auto* d : { &amount, &width, &level }) d->slider.getProperties().set("source", true);
    for (Component* c : std::initializer_list<Component*> { &previous, &preset, &next, &info, &top, &side, &split, &motion, &cycle, &draw,
                                                            &amount, &width, &level, &room, &size, &skull, &doppler, &bass, &mix, &output }) addAndMakeVisible(c);
    addChildComponent(about);
    skull.slider.setTooltip("How muffled a source sounds once it is inside your head");
    sendLookAndFeelChange(); setSize(kWidth, kHeight); select(0); sync(); startTimerHz(systemReducesMotion() ? 4 : 30);
}
Content::~Content() { setLookAndFeel(nullptr); }
Colour Content::colour(int i) const { return kSourceColours[i]; }
String Content::sourceName(int i) const {
    static const char* two[] = { "Lows", "Highs" }; static const char* four[] = { "Bass", "Body", "Bite", "Air" };
    return proc.split() == Whole ? "Sound" : proc.split() == TwoWay ? two[jmin(i, 1)] : four[i];
}
void Content::select(int i) {
    selected = jlimit(0, count() - 1, i); look.accent = colour(selected); draw.setColour(TextButton::textColourOnId, look.accent);
    motion.bind(HeadcaseProcessor::id(selected, "motion")); cycle.bind(HeadcaseProcessor::id(selected, "cycle"));
    amount.bind(HeadcaseProcessor::id(selected, "amount")); width.bind(HeadcaseProcessor::id(selected, "width")); level.bind(HeadcaseProcessor::id(selected, "level"));
    for (int k = 0; k < kSources; ++k) tabs[(size_t)k].setToggleState(k == selected, dontSendNotification);
    shownMotion = (int)proc.value(HeadcaseProcessor::id(selected, "motion")); repaint();
}
void Content::setDrawing(bool on) { drawing = on; draw.setToggleState(on, dontSendNotification); draw.setButtonText(on ? "Cancel drawing" : "Draw a path"); repaint(); }
void Content::gesture(int i, bool begin) {
    for (auto* n : { "x", "y", "z" }) { auto* p = proc.apvts.getParameter(HeadcaseProcessor::id(i, n)); if (begin) p->beginChangeGesture(); else p->endChangeGesture(); }
}
void Content::moveSource(int i, Vec3 v) {
    proc.setValue(HeadcaseProcessor::id(i, "x"), v.x); proc.setValue(HeadcaseProcessor::id(i, "y"), v.y); proc.setValue(HeadcaseProcessor::id(i, "z"), v.z);
    top.repaint(); side.repaint();
}
void Content::sync() {
    if (shownProgram != proc.getCurrentProgram()) { shownProgram = proc.getCurrentProgram(); preset.setSelectedId(shownProgram + 1, dontSendNotification); }
    if (shownSplit != (int)proc.split()) {
        shownSplit = (int)proc.split();
        for (int i = 0; i < kSources; ++i) { tabs[(size_t)i].setVisible(count() > 1 && i < count()); tabs[(size_t)i].setButtonText(sourceName(i)); }
        select(selected); resized();
    }
    const auto s = proc.sourceSettings(selected);
    if (shownMotion != (int)s.motion) { shownMotion = (int)s.motion; if (s.motion == Drawn && !proc.path(selected).valid) setDrawing(true); }
    const bool moves = s.motion != Still; cycle.setEnabled(moves); amount.setEnabled(moves); cycle.setAlpha(moves ? 1.0f : 0.4f); amount.setAlpha(moves ? 1.0f : 0.4f);
}
void Content::timerCallback() {
    sync();
    // redraw the heads only when something in them has changed
    double state = proc.beat.load(); bool lit = false;
    for (int e = 0; e < 2; ++e) { const float v = proc.ear[e].load(); lit = lit || std::abs(v - ears[e]) > 0.002f; ears[e] = v; }
    for (int i = 0; i < count(); ++i) { const auto s = proc.sourceSettings(i); state += (i + 1) * (s.base.x * 3.1 + s.base.y * 7.3 + s.base.z * 11.9 + s.amount * 17.7 + (int)s.motion * 23.1 + s.gain * 0.37); }
    if (lit || std::abs(state - shownState) > 1e-7) { shownState = state; top.repaint(); side.repaint(); }
}
void Content::paint(Graphics& g) {
    g.fillAll(kGround); g.setColour(kText); g.setFont(look.font(21, 2)); g.drawText("Headcase", 20, 0, 160, 52, Justification::centredLeft);
    g.setColour(kLine); g.fillRect(0, 52, kWidth, 1); g.fillRect(kWidth / 2, 53, 1, kHeight - 53); g.fillRect(0, 524, kWidth, 1);
}
void Content::resized() {
    previous.setBounds(390, 11, 30, 30); preset.setBounds(426, 11, 228, 30); next.setBounds(660, 11, 30, 30); info.setBounds(kWidth - 50, 11, 30, 30);
    top.setBounds(0, 53, 540, 471); side.setBounds(541, 53, 539, 471);
    // the source on the left, the space it sits in on the right
    split.setBounds(20, 538, 154, 50);
    for (int i = 0; i < kSources; ++i) tabs[(size_t)i].setBounds(186 + i * 84, 558, 78, 30);
    motion.setBounds(20, 598, 154, 50); cycle.setBounds(186, 598, 162, 50); draw.setBounds(360, 618, 160, 30);
    amount.setBounds(20, 662, 154, 44); width.setBounds(193, 662, 154, 44); level.setBounds(366, 662, 154, 44);
    const int x[] = { 561, 734, 906 };
    room.setBounds(x[0], 540, 154, 44); size.setBounds(x[1], 540, 154, 44); skull.setBounds(x[2], 540, 154, 44);
    doppler.setBounds(x[0], 601, 154, 44); bass.setBounds(x[1], 601, 326, 44);
    mix.setBounds(x[0], 662, 154, 44); output.setBounds(x[1], 662, 326, 44);
    about.setBounds(getLocalBounds());
}

// ---- editor --------------------------------------------------------------------------------
HeadcaseEditor::HeadcaseEditor(HeadcaseProcessor& p) : AudioProcessorEditor(p), content(p), proc(p) {
    setLookAndFeel(&content.look);
    addAndMakeVisible(content); const int w = p.editorWidth.load();
    setResizable(true, true); getConstrainer()->setFixedAspectRatio((double)Content::kWidth / Content::kHeight);
    setResizeLimits(760, 507, 2160, 1440); setSize(w, roundToInt(w * (double)Content::kHeight / Content::kWidth));
}
void HeadcaseEditor::paint(Graphics& g) { g.fillAll(kGround); }
void HeadcaseEditor::resized() { content.setTransform(AffineTransform::scale((float)getWidth() / Content::kWidth)); proc.editorWidth = getWidth(); }
HeadcaseEditor::~HeadcaseEditor() { setLookAndFeel(nullptr); }
