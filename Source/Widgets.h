// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <BinaryData.h>

// The look of the plugin: colours, Inter, and the custom controls. All sizes are in layout pixels (1120 x 800).
namespace Look
{
    inline const juce::Colour cream { 0xfff1e6cd }, dim { 0xffc9bfa9 }, accent { 0xffe8a63a }, knob { 0xff26221e },
                              dark { 0xff0d0b09 }, menu { 0xff1c1a18 }, ink { 0xff1b1712 };

    enum Weight { regular, medium, semibold };

    inline juce::Font font (float px, Weight w = regular, float spacing = 0.0f)
    {
        static const juce::Typeface::Ptr faces[] {
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize) };
        return juce::Font (juce::FontOptions (faces[w]).withPointHeight (px)).withExtraKerningFactor (spacing / px);
    }

    inline juce::Path chevron (float cx, float cy, float w, float h)   // right when w > 0, left when w < 0, down when 0
    {
        juce::Path p;
        if (std::abs (w) > 0.0f) { p.startNewSubPath (cx - w / 2, cy - h); p.lineTo (cx + w / 2, cy); p.lineTo (cx - w / 2, cy + h); }
        else           { p.startNewSubPath (cx - h, cy - h / 2); p.lineTo (cx, cy + h / 2); p.lineTo (cx + h, cy - h / 2); }
        return p;
    }
    inline juce::PathStrokeType stroke (float w) { return { w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded }; }

    inline void focusRing (juce::Graphics& g, const juce::Component& c, float radius = 4.0f)
    {
        if (! c.hasKeyboardFocus (false)) return;
        g.setColour (cream.withAlpha (0.8f));
        g.drawRoundedRectangle (c.getLocalBounds().toFloat().reduced (1.0f), radius, 1.2f);
    }
}

class CabFeverLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CabFeverLookAndFeel()
    {
        using namespace juce;
        setColour (PopupMenu::backgroundColourId, Look::menu);
        setColour (PopupMenu::textColourId, Look::cream);
        setColour (PopupMenu::highlightedBackgroundColourId, Look::accent);
        setColour (PopupMenu::highlightedTextColourId, Look::ink);
        setColour (AlertWindow::backgroundColourId, Look::menu);
        setColour (AlertWindow::textColourId, Look::cream);
        setColour (AlertWindow::outlineColourId, Look::cream.withAlpha (0.3f));
        setColour (TextButton::buttonColourId, Look::knob);
        setColour (TextButton::textColourOffId, Look::cream);
        setColour (ComboBox::outlineColourId, Look::cream.withAlpha (0.3f));
        setColour (TextEditor::backgroundColourId, Look::dark);
        setColour (TextEditor::textColourId, Look::cream);
        setColour (TextEditor::outlineColourId, Look::cream.withAlpha (0.3f));
        setColour (TextEditor::focusedOutlineColourId, Look::accent);
        setColour (CaretComponent::caretColourId, Look::accent);
    }
    void drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging) override
    {
        g.setColour (Look::cream.withAlpha (over || dragging ? 0.7f : 0.3f));
        for (float i : { 0.35f, 0.65f }) g.drawLine ((float) w * i, (float) h - 2.0f, (float) w - 2.0f, (float) h * i, 1.0f);
    }
    juce::Font getPopupMenuFont() override { return Look::font (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return Look::font (13.0f, Look::medium); }
    juce::Font getAlertWindowTitleFont() override { return Look::font (16.0f, Look::semibold); }
    juce::Font getAlertWindowMessageFont() override { return Look::font (13.0f); }
    juce::Font getAlertWindowFont() override { return Look::font (13.0f); }
};

// Knob with its name and value, below or at the right.
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& label, float size, bool textAtRight = false)
        : name (label), diameter (size), right (textAtRight), dial (*this)
    {
        auto* p = state.getParameter (id);
        bipolar = p->getNormalisableRange().start < 0.0f;
        dial.setTitle (p->getName (64));
        dial.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        addAndMakeVisible (dial);
        attachment = std::make_unique<juce::SliderParameterAttachment> (*p, dial);
        setInterceptsMouseClicks (false, true);
    }

    // Centre of the dial, in layout pixels.
    void place (float cx, float cy)
    {
        const float s = diameter;
        if (right) setBounds (juce::Rectangle<float> (cx - s / 2, cy - s / 2, s + 62.0f, s).toNearestInt());
        else       setBounds (juce::Rectangle<float> (cx - 50.0f, cy - s / 2, 100.0f, s + 38.0f).toNearestInt());
    }

    void resized() override
    {
        const int s = juce::roundToInt (diameter);
        dial.setBounds (right ? 0 : (getWidth() - s) / 2, 0, s, s);
    }

    void paint (juce::Graphics& g) override
    {
        const auto just = right ? juce::Justification::centredLeft : juce::Justification::centred;
        auto text = right ? getLocalBounds().withTrimmedLeft ((int) diameter + 7).withSizeKeepingCentre (getWidth() - (int) diameter - 7, 30)
                          : getLocalBounds().withTop ((int) diameter + 5).withHeight (30);
        g.setColour (Look::cream);
        g.setFont (Look::font (11.0f, Look::semibold, 0.5f));
        g.drawText (name, text.removeFromTop (15), just, false);
        g.setColour (Look::dim);
        g.setFont (Look::font (11.5f));
        g.drawText (dial.getTextFromValue (dial.getValue()), text, just, false);
    }

private:
    struct Dial : juce::Slider
    {
        explicit Dial (Knob& k) : juce::Slider (RotaryVerticalDrag, NoTextBox), owner (k)
        {
            setMouseDragSensitivity (190);
            setWantsKeyboardFocus (true);
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        }
        void valueChanged() override { owner.repaint(); }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            const float k = (float) getWidth() / 64.0f, c = (float) getWidth() / 2.0f, limit = MathConstants<float>::pi * 0.75f;
            const float a = limit * (2.0f * (float) valueToProportionOfLength (getValue()) - 1.0f);
            const float thin = owner.right ? 1.3f : 1.0f;      // keeps lines readable on the small dials
            auto arc = [&] (float from, float to, Colour col)
            {
                Path p;
                p.addCentredArc (c, c, 29.0f * k, 29.0f * k, 0.0f, from, to, true);
                g.setColour (col);
                g.strokePath (p, Look::stroke (3.0f * k * thin));
            };
            arc (-limit, limit, Look::cream.withAlpha (0.22f));
            const float zero = owner.bipolar ? 0.0f : -limit;
            if (std::abs (a - zero) > 0.01f) arc (jmin (zero, a), jmax (zero, a), Look::accent);

            g.setColour (Look::knob);
            g.fillEllipse (c - 24 * k, c - 24 * k, 48 * k, 48 * k);
            g.setColour (Look::cream);
            g.drawEllipse (c - 24 * k, c - 24 * k, 48 * k, 48 * k, (hasKeyboardFocus (false) ? 2.6f : 1.6f) * k * thin);
            Path p;
            p.startNewSubPath (0, -8.5f * k);
            p.lineTo (0, -21.0f * k);
            g.strokePath (p, Look::stroke (2.6f * k * thin), AffineTransform::rotation (a).translated (c, c));
        }
        Knob& owner;
    };

    juce::String name;
    float diameter;
    bool right, bipolar = false;
    Dial dial;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

// Pill switch bound to an on/off parameter.
class Switch : public juce::Button
{
public:
    Switch (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& label, bool textAtRight = false)
        : Button (label), right (textAtRight)
    {
        setTitle (state.getParameter (id)->getName (64));
        setClickingTogglesState (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment = std::make_unique<juce::ButtonParameterAttachment> (*state.getParameter (id), *this);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        auto b = getLocalBounds().toFloat();
        const auto pill = right ? juce::Rectangle<float> (2, b.getCentreY() - 8.5f, 32, 17)
                                : juce::Rectangle<float> (b.getCentreX() - 16, 3, 32, 17);
        const bool lit = getToggleState();
        g.setColour (Look::cream.withAlpha (lit ? 1.0f : over ? 0.32f : 0.22f));
        g.fillRoundedRectangle (pill, 8.5f);
        g.setColour (lit ? Look::ink : Look::cream);
        g.fillEllipse (pill.getX() + (lit ? 17.7f : 2.7f), pill.getY() + 2.7f, 11.6f, 11.6f);
        g.setColour (Look::cream);
        g.setFont (Look::font (right ? 13.0f : 11.0f, Look::semibold, 0.5f));
        if (right) g.drawText (getName(), b.withTrimmedLeft (43), juce::Justification::centredLeft, false);
        else       g.drawText (getName(), b.withTop (26), juce::Justification::centredTop, false);
        Look::focusRing (g, *this);
    }

private:
    bool right;
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

// Plain text button; optionally outlined in the accent colour.
class WordButton : public juce::Button
{
public:
    WordButton (const juce::String& words, float px, Look::Weight w, float spacing, juce::Colour c, bool outlined = false)
        : Button (words), size (px), weight (w), space (spacing), colour (c), outline (outlined)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void setTextColour (juce::Colour c) { if (c != colour) { colour = c; repaint(); } }
    int idealWidth() const { return (int) std::ceil (juce::GlyphArrangement::getStringWidth (Look::font (size, weight, space), getName())) + 4; }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat();
        if (outline)
        {
            if (over) { g.setColour (Look::accent.withAlpha (0.15f)); g.fillRoundedRectangle (b.reduced (0.5f), 5.0f); }
            g.setColour (Look::accent);
            g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
        }
        g.setColour (over ? colour.brighter (0.25f) : colour);
        g.setFont (Look::font (size, weight, space));
        g.drawText (getName(), b, juce::Justification::centred, false);
        Look::focusRing (g, *this);
    }

private:
    float size; Look::Weight weight; float space; juce::Colour colour; bool outline;
};

class IconButton : public juce::Button
{
public:
    enum Icon { left, rightArrow, save };
    IconButton (const juce::String& title, Icon i) : Button (title), icon (i) { setTitle (title); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const float cx = (float) getWidth() / 2, cy = (float) getHeight() / 2;
        juce::Path p;
        if (icon == save)
        {
            p = juce::Drawable::parseSVGPath ("M-8 -8h12l4 4v12h-16zM-4 -8v5h7v-5M-4.5 8v-6h9v6");
            p.applyTransform (juce::AffineTransform::translation (cx, cy));
        }
        else
            p = Look::chevron (cx, cy, icon == left ? -7.0f : 7.0f, 6.6f);
        g.setColour (over ? Look::accent : Look::cream);
        g.strokePath (p, Look::stroke (1.7f));
        Look::focusRing (g, *this);
    }

private:
    Icon icon;
};

// Name box with a menu, and arrows on both sides.
class Picker : public juce::Component
{
public:
    Picker (const juce::String& title, float px) : box (px), back ("Previous " + title, IconButton::left), next ("Next " + title, IconButton::rightArrow)
    {
        box.setTitle (title);
        for (auto* c : std::initializer_list<juce::Component*> { &box, &back, &next }) addAndMakeVisible (c);
        box.onClick = [this] { if (onOpen) onOpen (box); };
        back.onClick = [this] { if (onStep) onStep (-1); };
        next.onClick = [this] { if (onStep) onStep (1); };
    }
    void setText (const juce::String& t) { if (t != box.getButtonText()) { box.setButtonText (t); box.setDescription (t); box.setTooltip (t); } }
    void resized() override
    {
        auto b = getLocalBounds();
        back.setBounds (b.removeFromLeft (26));
        next.setBounds (b.removeFromRight (26));
        box.setBounds (b);
    }
    std::function<void (juce::Component&)> onOpen;
    std::function<void (int)> onStep;

private:
    struct Box : juce::Button
    {
        explicit Box (float px) : Button ({}), size (px) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTriggeredOnMouseDown (true); }
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (Look::dark.withAlpha (0.55f));
            g.fillRoundedRectangle (b, 5.0f);
            g.setColour (Look::cream.withAlpha (over || hasKeyboardFocus (false) ? 0.6f : 0.3f));
            g.drawRoundedRectangle (b, 5.0f, 1.0f);
            g.setColour (Look::cream);
            g.strokePath (Look::chevron (b.getRight() - 15.0f, b.getCentreY(), 0.0f, 4.5f), Look::stroke (1.7f));
            g.setFont (Look::font (size, Look::medium));
            g.drawText (getButtonText(), b.withTrimmedLeft (9).withTrimmedRight (25), juce::Justification::centred, true);
        }
        float size;
    } box;
    IconButton back, next;
};

// The A and B markers on the cabinet. Dragging sideways moves Position.
class MicMarker : public juce::Component
{
public:
    MicMarker (juce::AudioProcessorValueTreeState& state, int sideIndex, const juce::String& posId, const juce::String& distId)
        : side (sideIndex),
          position (*state.getParameter (posId), [this] (float v) { pos = v; move(); }),
          distance (*state.getParameter (distId), [this] (float v) { dist = v; repaint(); })
    {
        setSize (52, 52);
        setRepaintsOnMouseActivity (true);
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTitle (side == 0 ? "Mic A position" : "Mic B position");
        position.sendInitialUpdate();
        distance.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        auto circle = [&c] (float r) { return juce::Rectangle<float> (2 * r, 2 * r).withCentre (c); };
        g.setColour (Look::accent.withAlpha (0.18f));
        g.fillEllipse (circle (15.0f + dist / 6.0f));           // the halo grows with Distance
        g.setColour (Look::dark.withAlpha (isMouseOverOrDragging() ? 0.95f : 0.8f));
        g.fillEllipse (circle (15.0f));
        g.setColour (Look::accent);
        g.drawEllipse (circle (15.0f), 2.0f);
        g.setColour (Look::cream);
        g.setFont (Look::font (13.0f, Look::semibold));
        g.drawText (side == 0 ? "A" : "B", getLocalBounds(), juce::Justification::centred, false);
    }
    bool hitTest (int x, int y) override { return juce::Point<int> (x, y).getDistanceFrom ({ 26, 26 }) <= 22; }
    void mouseDown (const juce::MouseEvent&) override { start = pos; position.beginGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto delta = e.getEventRelativeTo (getParentComponent()).getDistanceFromDragStartX();
        position.setValueAsPartOfGesture (juce::jlimit (0.0f, 1.0f, start + direction() * (float) delta / travel));
    }
    void mouseUp (const juce::MouseEvent&) override { position.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { position.setValueAsCompleteGesture (0.5f); }

private:
    static constexpr float travel = 108.0f;
    float direction() const { return side == 0 ? -1.0f : 1.0f; }
    void move() { setCentrePosition (juce::roundToInt ((side == 0 ? 408.5f : 711.5f) + direction() * pos * travel), 312); }

    int side;
    float pos = 0.5f, dist = 2.0f, start = 0.5f;
    juce::ParameterAttachment position, distance;
};

class Meter : public juce::Component
{
public:
    void push (float peak)
    {
        const float dbNow = juce::Decibels::gainToDecibels (peak, -60.0f);
        const float shown = juce::jmax (dbNow, level - 1.6f);
        if (std::abs (shown - level) > 0.05f) { level = juce::jmax (-60.0f, shown); repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (Look::cream.withAlpha (0.15f));
        g.fillRoundedRectangle (b, 3.0f);
        const float n = juce::jlimit (0.0f, 1.0f, (level + 60.0f) / 60.0f);
        if (n <= 0.0f) return;
        g.setColour (level >= -0.1f ? juce::Colour (0xffff5a3c) : level > -6.0f ? Look::accent : Look::cream);
        g.fillRoundedRectangle (b.withTop (b.getBottom() - b.getHeight() * n), 3.0f);
    }

private:
    float level = -60.0f;
};
