// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Widgets.h"

#include <juce_audio_basics/juce_audio_basics.h>

void drawFace(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setGradientFill(juce::ColourGradient(c.brighter(0.08f), r.getX(), r.getY(),
                                           c.darker(0.12f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(c.brighter(0.35f).withAlpha(0.6f));
    g.drawLine(r.getX() + 3.0f, r.getY() + 0.5f, r.getRight() - 3.0f, r.getY() + 0.5f, 1.0f);
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawRoundedRectangle(r.reduced(0.5f), 3.0f, 1.0f);
}

//============================================================================== Pad

Pad::Pad(juce::String t) : text(std::move(t)) {}

void Pad::setText(const juce::String& t) { if (t != text) { text = t; repaint(); } }
void Pad::setLit(bool b)                 { if (b != lit) { lit = b; repaint(); } }
void Pad::setMarked(bool b)              { if (b != marked) { marked = b; repaint(); } }

void Pad::setFace(juce::Colour f, juce::Colour t)
{
    face = f;
    ink = t;
    repaint();
}

void Pad::mouseDown(const juce::MouseEvent& e)
{
    pressModifiers = e.mods;
    if (e.mods.isPopupMenu()) return;
    pressed = true;
    repaint();
    if (onPress) onPress();
}

void Pad::mouseUp(const juce::MouseEvent&)
{
    const bool was = pressed;
    pressed = false;
    repaint();
    if (was && onRelease) onRelease();
}

void Pad::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    if (pressed) r = r.translated(0.0f, 1.0f);

    g.setGradientFill(juce::ColourGradient(face.brighter(pressed ? 0.0f : 0.15f), r.getX(), r.getY(),
                                           face.darker(0.3f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, 3.0f);
    if (litFace && lit)   // too small a pad for an LED: lit, it glows instead
    {
        g.setColour(led.withAlpha(0.65f));
        g.fillRoundedRectangle(r, 3.0f);
    }
    g.setColour(marked ? markedColour : juce::Colours::black.withAlpha(0.7f));
    g.drawRoundedRectangle(r, 3.0f, marked ? 1.8f : 1.0f);

    auto inside = r.reduced(2.0f, getHeight() <= 16 ? 0.0f : 2.0f);
    const auto fullInside = inside;
    const bool tall = r.getHeight() >= 26.0f;

    if (showsLed)
    {
        const float d = tall ? 6.0f : 5.0f;
        const auto ledBox = tall ? juce::Rectangle<float>(d, d).withCentre({ inside.getCentreX(), inside.getY() + 5.0f })
                                 : juce::Rectangle<float>(d, d).withCentre({ inside.getX() + 5.0f, inside.getCentreY() });
        if (lit)
        {
            g.setColour(led.withAlpha(0.35f));
            g.fillEllipse(ledBox.expanded(3.0f));
        }
        g.setColour(lit ? led.brighter(0.3f) : (hasLedOff ? ledOff : led.darker(2.2f).withAlpha(0.9f)));
        g.fillEllipse(ledBox);

        if (tall) inside.removeFromTop(9.0f);
        else      inside.removeFromLeft(9.0f);
    }

    if (icon == Icon::Brush)
    {
        // A small vector brush, rather than a font glyph whose shape varies by platform.
        const float size = juce::jmin(inside.getWidth(), inside.getHeight());
        const auto b = juce::Rectangle<float>(size * 1.15f, size * 0.82f).withCentre(inside.getCentre());
        g.setColour(ink);
        g.drawLine(b.getX() + b.getWidth() * 0.38f, b.getBottom() - b.getHeight() * 0.28f,
                   b.getRight() - b.getWidth() * 0.08f, b.getY() + b.getHeight() * 0.12f,
                   juce::jmax(2.0f, size * 0.18f));
        juce::Path head;
        head.startNewSubPath(b.getX() + b.getWidth() * 0.08f, b.getBottom() - b.getHeight() * 0.08f);
        head.lineTo(b.getX() + b.getWidth() * 0.18f, b.getY() + b.getHeight() * 0.48f);
        head.lineTo(b.getX() + b.getWidth() * 0.46f, b.getY() + b.getHeight() * 0.70f);
        head.lineTo(b.getX() + b.getWidth() * 0.35f, b.getBottom());
        head.closeSubPath();
        g.fillPath(head);
    }
    else if (icon == Icon::Eraser)
    {
        const float size = juce::jmin(inside.getWidth(), inside.getHeight());
        const auto c = inside.getCentre();
        const auto transform = juce::AffineTransform::rotation(-0.55f).translated(c.x, c.y);
        juce::Path body;
        body.addRoundedRectangle(-size * 0.48f, -size * 0.23f, size * 0.96f, size * 0.46f, size * 0.10f);
        body.applyTransform(transform);
        g.setColour(ink);
        g.fillPath(body);
        const auto seamTop = juce::Point<float>(size * 0.08f, -size * 0.23f).transformedBy(transform);
        const auto seamBottom = juce::Point<float>(size * 0.08f, size * 0.23f).transformedBy(transform);
        g.setColour(face.darker(0.55f));
        g.drawLine({ seamTop, seamBottom }, juce::jmax(1.0f, size * 0.07f));
    }
    else if (icon == Icon::Scissors)
    {
        const float size = juce::jmin(inside.getWidth(), inside.getHeight());
        const auto c = inside.getCentre();
        const float ring = size * 0.29f;
        g.setColour(ink);
        g.drawEllipse(juce::Rectangle<float>(ring, ring).withCentre({ c.x - size * 0.30f, c.y - size * 0.19f }),
                      juce::jmax(1.5f, size * 0.09f));
        g.drawEllipse(juce::Rectangle<float>(ring, ring).withCentre({ c.x - size * 0.30f, c.y + size * 0.24f }),
                      juce::jmax(1.5f, size * 0.09f));
        g.drawLine(c.x - size * 0.13f, c.y - size * 0.08f, c.x + size * 0.48f, c.y + size * 0.36f,
                   juce::jmax(1.7f, size * 0.10f));
        g.drawLine(c.x - size * 0.13f, c.y + size * 0.10f, c.x + size * 0.48f, c.y - size * 0.36f,
                   juce::jmax(1.7f, size * 0.10f));
        g.fillEllipse(juce::Rectangle<float>(size * 0.13f, size * 0.13f).withCentre(c));
    }
    else if (icon == Icon::Glue)
    {
        const float size = juce::jmin(inside.getWidth(), inside.getHeight());
        const auto c = inside.getCentre();
        const float left = c.x - size * 0.34f, right = c.x + size * 0.34f;
        const float top = c.y - size * 0.45f, bottom = c.y + size * 0.46f;
        g.setColour(ink);
        g.fillRoundedRectangle(c.x - size * 0.20f, top, size * 0.40f, size * 0.18f, size * 0.04f);
        juce::Path bottle;
        bottle.startNewSubPath(c.x - size * 0.16f, top + size * 0.18f);
        bottle.lineTo(c.x - size * 0.16f, top + size * 0.31f);
        bottle.lineTo(left, top + size * 0.43f);
        bottle.lineTo(left, bottom - size * 0.08f);
        bottle.quadraticTo(left, bottom, left + size * 0.08f, bottom);
        bottle.lineTo(right - size * 0.08f, bottom);
        bottle.quadraticTo(right, bottom, right, bottom - size * 0.08f);
        bottle.lineTo(right, top + size * 0.43f);
        bottle.lineTo(c.x + size * 0.16f, top + size * 0.31f);
        bottle.lineTo(c.x + size * 0.16f, top + size * 0.18f);
        bottle.closeSubPath();
        g.fillPath(bottle);
        g.setColour(face.darker(0.55f));
        g.fillRoundedRectangle(left + size * 0.08f, c.y, size * 0.52f, size * 0.18f, size * 0.04f);
    }
    else if (icon == Icon::ScaleLock)
    {
        const float size = juce::jmin(inside.getWidth(), inside.getHeight());
        const auto c = inside.getCentre();
        g.setColour(ink);
        g.drawLine(c.x - size * 0.28f, c.y - size * 0.36f, c.x - size * 0.28f, c.y + size * 0.22f,
                   juce::jmax(1.5f, size * 0.09f));
        g.drawLine(c.x - size * 0.28f, c.y - size * 0.36f, c.x + size * 0.05f, c.y - size * 0.26f,
                   juce::jmax(1.5f, size * 0.09f));
        g.fillEllipse(juce::Rectangle<float>(size * 0.30f, size * 0.22f)
                          .withCentre({ c.x - size * 0.39f, c.y + size * 0.28f }));
        const auto lock = juce::Rectangle<float>(size * 0.46f, size * 0.38f)
                              .withCentre({ c.x + size * 0.25f, c.y + size * 0.19f });
        g.fillRoundedRectangle(lock, size * 0.05f);
        const auto shackle = lock.withTrimmedBottom(lock.getHeight() * 0.42f).expanded(-size * 0.08f, size * 0.13f);
        juce::Path arc;
        arc.addArc(shackle.getX(), shackle.getY(), shackle.getWidth(), shackle.getHeight(),
                   juce::MathConstants<float>::pi, juce::MathConstants<float>::twoPi, true);
        g.strokePath(arc, juce::PathStrokeType(juce::jmax(1.4f, size * 0.08f)));
    }
    else if (arrow != 0)
    {
        // drawn, not a glyph: the fonts that have the triangles do not agree on their size
        const auto c = inside.getCentre();
        const float w = 5.0f, h = 6.0f;
        juce::Path p;
        p.addTriangle(c.x - w * arrow, c.y - h, c.x - w * arrow, c.y + h, c.x + w * arrow, c.y);
        g.setColour(ink);
        g.fillPath(p);
    }
    else if (text.isNotEmpty())
    {
        if (centredText) inside = fullInside;
        g.setColour(ink);
        g.setFont(fonts::bold(juce::jmin(textHeight, inside.getHeight() - 1.0f)));
        g.drawFittedText(text, inside.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

//============================================================================== ScaleLockButton

ScaleLockButton::ScaleLockButton(ScaleBinding b) : binding(std::move(b))
{
    pad.setIcon(Pad::Icon::ScaleLock);
    pad.setShowsLed(false);
    pad.setLitFace(true);
    pad.setLedColour(colours::stepYellow);
    pad.setTooltip("Scale Lock: show only rows in the master Key/Scale. Hidden notes are kept and still play.");
    pad.onPress = [this]
    {
        if (binding.setLocked) binding.setLocked(! binding.isLocked());
        refresh();
    };
    addAndMakeVisible(pad);
    refresh();
}

void ScaleLockButton::refresh()
{
    pad.setLit(binding.isLocked());
}

void ScaleLockButton::resized()
{
    pad.setBounds(getLocalBounds());
}

//============================================================================== Knob

Knob::Knob(const juce::String& l, float lo, float hi, float initial,
           std::function<float()> g, std::function<void(float)> s)
    : legend(l), get(std::move(g)), set(std::move(s))
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setRange(lo, hi, 0.0);
    slider.setMouseDragSensitivity(180);
    slider.setScrollWheelEnabled(false);   // the wheel scrolls the rack, not whatever it passes over
    slider.setDoubleClickReturnValue(true, initial);
    slider.setPopupDisplayEnabled(true, true, nullptr);
    slider.textFromValueFunction = [] (double v) { return juce::String(v, 1); };
    slider.onValueChange = [this] { set((float) slider.getValue()); };
    slider.onDragStart = [this] { if (onHeld) onHeld(true); };
    slider.onDragEnd = [this] { if (onHeld) onHeld(false); };
    addAndMakeVisible(slider);
    addMouseListener(this, true);

    setColours(juce::Colour(0xff1d1d1f), colours::light, colours::ink);
    refresh();
}

void Knob::setColours(juce::Colour cap, juce::Colour pointer, juce::Colour ink)
{
    slider.setColour(juce::Slider::rotarySliderFillColourId, cap);
    slider.setColour(juce::Slider::thumbColourId, pointer);
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, ink);
    legendInk = ink;
    repaint();
}

void Knob::refresh()
{
    slider.setValue(get(), juce::dontSendNotification);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop(12);
    const int side = juce::jmin(r.getWidth(), r.getHeight());
    slider.setBounds(r.withSizeKeepingCentre(side, side).withY(r.getY()));
}

void Knob::paint(juce::Graphics& g)
{
    g.setColour(legendInk);
    g.setFont(fonts::bold(compactLegend ? 8.5f : 9.5f));
    const auto label = getLocalBounds().removeFromTop(12);
    if (compactLegend)
        g.drawFittedText(legend, label, juce::Justification::centred, 1, 0.65f);
    else
        g.drawText(legend, label, juce::Justification::centred);
    if (hasAutomation && hasAutomation())
    {
        g.setColour(juce::Colour(0xffe04444));
        g.fillEllipse((float) getWidth() - 9.0f, 3.0f, 6.0f, 6.0f);
    }
}

void Knob::mouseDown(const juce::MouseEvent& e)
{
    if (! onAutomation) return;
    if (! e.mods.isPopupMenu()) { onAutomation(false); return; }
    juce::PopupMenu menu;
    menu.addItem(1, "Clear Automation", hasAutomation && hasAutomation());
    juce::Component::SafePointer<Knob> safe(this);
    menu.setLookAndFeel(&getLookAndFeel());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [safe] (int result)
    {
        if (safe != nullptr && result == 1 && safe->onAutomation) safe->onAutomation(true);
    });
}

//============================================================================== Switch

Switch::Switch(const juce::String& l, juce::StringArray p, std::function<int()> g, std::function<void(int)> s)
    : legend(l), positions(std::move(p)), get(std::move(g)), set(std::move(s))
{
    pad.setShowsLed(false);
    pad.onPress = [this]
    {
        set((get() + 1) % juce::jmax(1, positions.size()));
        refresh();
    };
    addAndMakeVisible(pad);
    refresh();
}

void Switch::refresh()
{
    pad.setText(positions[juce::jlimit(0, positions.size() - 1, get())]);
}

void Switch::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop(14);
    pad.setBounds(r.withSizeKeepingCentre(juce::jmin(r.getWidth(), padWidth), 24));
}

void Switch::paint(juce::Graphics& g)
{
    g.setColour(legendInk);
    g.setFont(fonts::bold(9.5f));
    g.drawText(legend, getLocalBounds().removeFromTop(12), juce::Justification::centred);
}

//============================================================================== LedNumber

LedNumber::LedNumber(int l, int h, int i, int d, std::function<int()> g, std::function<void(int)> s)
    : lo(l), hi(h), initial(i), digits(d), get(std::move(g)), set(std::move(s))
{
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
}

void LedNumber::put(int v)
{
    set(juce::jlimit(lo, hi, v));
    repaint();
}

void LedNumber::setDecimals(int d)
{
    decimals = d;
    unit = 1;
    for (int i = 0; i < d; ++i) unit *= 10;
    repaint();
}

// a whole unit, or with Shift held the last place
int LedNumber::step(const juce::ModifierKeys& m) const { return m.isShiftDown() ? 1 : unit; }

void LedNumber::mouseDown(const juce::MouseEvent& e)
{
    if (onGesture) onGesture(true);
    dragFrom = get();
    dragBase = 0;
    dragFine = e.mods.isShiftDown();
}

void LedNumber::mouseDrag(const juce::MouseEvent& e)
{
    // Shift pressed or let go mid-drag carries on from where the value is, not from the start
    const int dy = e.getDistanceFromDragStartY();
    if (e.mods.isShiftDown() != dragFine)
    {
        dragFine = e.mods.isShiftDown();
        dragFrom = get();
        dragBase = dy;
    }
    put(dragFrom - (dy - dragBase) / 4 * step(e.mods));
}

void LedNumber::mouseUp(const juce::MouseEvent&) { if (onGesture) onGesture(false); }

void LedNumber::mouseDoubleClick(const juce::MouseEvent&)     { put(initial); }

void LedNumber::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! wheelEnabled) { Component::mouseWheelMove(e, w); return; }

    wheel += w.deltaY * 8.0f;
    const int whole = (int) wheel;
    if (whole != 0) { wheel -= (float) whole; put(get() + whole * step(e.mods)); }
}

void LedNumber::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(colours::display);
    g.fillRoundedRectangle(r, 2.0f);
    g.setColour(juce::Colours::black);
    g.drawRoundedRectangle(r.reduced(0.5f), 2.0f, 1.0f);

    const auto font = fonts::digits(r.getHeight() * 0.78f);
    g.setFont(font);
    // with a point, the value in units and its last places: 1283 tenths is 128.3
    auto text = [this] (int v)
    {
        if (decimals == 0) return juce::String(v);
        return juce::String(v / unit) + "." + juce::String(std::abs(v % unit)).paddedLeft('0', decimals);
    };
    juce::String unlit = juce::String::repeatedString("8", digits - decimals);
    if (decimals > 0) unlit << "." << juce::String::repeatedString("8", decimals);

    g.setColour(colours::ledOff.withAlpha(0.4f));   // the unlit segments, there but not read
    g.drawText(unlit, r.reduced(4.0f, 0.0f), juce::Justification::centredRight);
    g.setColour(colours::ledRed);
    g.drawText(text(shown ? shown() : get()), r.reduced(4.0f, 0.0f), juce::Justification::centredRight);
}

//============================================================================== FoldBar

FoldBar::FoldBar()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setOpen(true);
}

void FoldBar::setOpen(bool b)
{
    open = b;
    setTooltip(open ? "Fold the " + label.toLowerCase() + " away, to see more of the rack at once."
                    : "Unfold the " + label.toLowerCase() + ".");
    repaint();
}

void FoldBar::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    setOpen(! open);
    if (onToggle) onToggle();
}

void FoldBar::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float cy = r.getCentreY();

    // the triangle: down when open, right when folded
    juce::Path p;
    if (open) p.addTriangle(4.0f, cy - 3.0f, 12.0f, cy - 3.0f, 8.0f, cy + 3.0f);
    else      p.addTriangle(5.0f, cy - 4.0f, 5.0f, cy + 4.0f, 11.0f, cy);
    g.setColour(ink);
    g.fillPath(p);

    g.setFont(fonts::bold(9.0f));
    const juce::String text = open ? label : label + "  (FOLDED)";
    g.drawText(text, r.withTrimmedLeft(18.0f), juce::Justification::centredLeft);

    // a rule on from the text, to the end
    const float from = 18.0f + juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), text) + 8.0f;
    g.setColour(ink.withAlpha(0.35f));
    g.fillRect(from, cy, r.getRight() - from, 1.0f);
}

//============================================================================== PatternPanel

namespace
{
    juce::String patternLabel(int pattern)
    {
        pattern = juce::jlimit(0, rebirth1000::patternsPerTrack - 1, pattern);
        return juce::String::charToString((juce::juce_wchar) ('A' + pattern / rebirth1000::patternsPerBank))
             + juce::String(pattern % rebirth1000::patternsPerBank + 1);
    }

    class ChainEditor final : public juce::Component, private juce::ListBoxModel, private juce::Timer
    {
    public:
        ChainEditor(rebirth1000::TrackBase& t, juce::String name, std::function<void()> changed,
                    std::function<void()> closeEditor)
            : track(t), trackName(std::move(name)), onChange(std::move(changed)), onClose(std::move(closeEditor))
        {
            list.setModel(this);
            list.setRowHeight(24);
            list.setColour(juce::ListBox::backgroundColourId, colours::rail.darker(0.25f));
            addAndMakeVisible(list);

            remove.setTooltip("Remove the selected chain entry.");
            up.setTooltip("Move the selected chain entry earlier.");
            down.setTooltip("Move the selected chain entry later.");
            clear.setTooltip("Clear this pattern chain.");
            remove.onPress = [this]
            {
                auto entries = track.chain();
                if (selected < 0 || selected >= (int) entries.size()) return;
                entries.erase(entries.begin() + selected);
                change(entries, juce::jmin(selected, (int) entries.size() - 1));
            };
            up.onPress = [this] { move(-1); };
            down.onPress = [this] { move(1); };
            clear.onPress = [this]
            {
                track.setChain({});
                track.enableChain(false);
                selected = -1;
                refresh();
                if (onChange) onChange();
            };
            close.setShowsLed(false);
            close.setTooltip("Close the pattern-chain editor. The chain is kept.");
            close.onPress = [this] { if (onClose) onClose(); };
            for (auto* button : { &remove, &up, &down, &clear, &close })
            {
                button->setShowsLed(false);
                addAndMakeVisible(*button);
            }
            refresh();
            startTimerHz(20);
        }

        void refreshFromTrack()
        {
            selected = (int) track.chain().size() - 1;
            refresh();
            if (selected >= 0) list.scrollToEnsureRowIsOnscreen(selected);
        }

        int getNumRows() override { return (int) track.chain().size(); }

        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selectedRow) override
        {
            const auto entries = track.chain();
            if (row < 0 || row >= (int) entries.size()) return;
            const bool playing = row == track.chainPlayingEntry.load();
            if (selectedRow) g.fillAll(colours::pad.brighter(0.2f));
            if (playing)
            {
                g.setColour(colours::stepOrange.withAlpha(0.65f));
                g.fillRoundedRectangle(2.0f, 2.0f, (float) width - 4.0f, (float) height - 4.0f, 3.0f);
            }
            g.setColour(colours::light);
            g.setFont(fonts::bold(11.0f));
            g.drawText(juce::String(row + 1) + "   " + patternLabel(entries[(size_t) row])
                       + (playing ? "   PLAYING" : ""), 8, 0, width - 12, height, juce::Justification::centredLeft);
        }

        void selectedRowsChanged(int row) override { selected = row; }

        void resized() override
        {
            auto r = getLocalBounds().reduced(8);
            auto header = r.removeFromTop(22);
            close.setBounds(header.removeFromRight(28));
            list.setBounds(r.removeFromTop(190));
            r.removeFromTop(6);
            auto row = r.removeFromTop(24);
            remove.setBounds(row.removeFromLeft(68));
            row.removeFromLeft(4);
            up.setBounds(row.removeFromLeft(34));
            row.removeFromLeft(4);
            down.setBounds(row.removeFromLeft(34));
            r.removeFromTop(6);
            clear.setBounds(r.removeFromTop(24).removeFromLeft(86));
        }

        void paint(juce::Graphics& g) override
        {
            g.fillAll(colours::mixer);
            g.setColour(colours::light);
            g.setFont(fonts::bold(12.0f));
            g.drawText("EDIT CHAIN â€” " + trackName, getLocalBounds().reduced(8).removeFromTop(20), juce::Justification::centredLeft);
        }

    private:
        void timerCallback() override { list.repaint(); }

        void refresh()
        {
            list.updateContent();
            list.selectRow(selected);
            list.repaint();
        }

        void change(const std::vector<int>& entries, int newSelection)
        {
            track.setChain(entries);
            selected = newSelection;
            refresh();
            if (onChange) onChange();
        }

        void move(int direction)
        {
            auto entries = track.chain();
            const int to = selected + direction;
            if (selected < 0 || selected >= (int) entries.size() || to < 0 || to >= (int) entries.size()) return;
            std::swap(entries[(size_t) selected], entries[(size_t) to]);
            change(entries, to);
        }

        rebirth1000::TrackBase& track;
        juce::String trackName;
        std::function<void()> onChange;
        std::function<void()> onClose;
        juce::ListBox list;
        Pad remove { "REMOVE" }, up { "UP" }, down { "DOWN" }, clear { "CLEAR" }, close { "X" };
        int selected = -1;
    };

    std::vector<rebirth1000::AcidNote> readAcidNotes(rebirth1000::TrackBase& track, int root)
    {
        using namespace rebirth1000;
        std::vector<AcidNote> notes;
        const int index = track.selected.load();
        if (auto* mono = dynamic_cast<Track<BassPattern>*>(&track))
        {
            auto& p = mono->patterns[index];
            for (int step = 0; step < p.len(); ++step)
            {
                const auto s = p.get(step);
                if (s.gate) notes.push_back({ step, s.midiNote(root), s.accent ? 127 : 100, s.slide ? 105 : 50, s.slide });
            }
        }
        else if (auto* poly = dynamic_cast<Track<NotePattern>*>(&track))
        {
            auto& p = poly->patterns[index];
            for (int step = 0; step < p.len(); ++step)
                for (int pitch = 0; pitch < NotePattern::notes; ++pitch)
                    if (p.get(pitch, step)) notes.push_back({ step, pitch, p.get(NotePattern::accentRow, step) ? 127 : 100,
                                                             p.get(NotePattern::tieRow, step) ? 100 : 50,
                                                             p.get(NotePattern::tieRow, step) });
        }
        return notes;
    }

    void editPatternNotes(rebirth1000::TrackBase&, int root, const std::function<void()>& change);

    void writeAcidNotes(rebirth1000::TrackBase& track, int root, const std::vector<rebirth1000::AcidNote>& notes)
    {
        using namespace rebirth1000;
        const int index = track.selected.load();
        if (auto* mono = dynamic_cast<Track<BassPattern>*>(&track))
        {
            auto& p = mono->patterns[index];
            const int length = p.len();
            for (auto& word : p.steps) word = 0;
            for (const auto& n : notes)
            {
                int relative = n.pitch - root;
                while (relative < -12) relative += 12;
                while (relative > 24) relative -= 12;
                BassStep s;
                s.gate = true; s.note = relative;
                if (relative < 0) { s.octave = -1; s.note += 12; }
                else if (relative > 12) { s.octave = 1; s.note -= 12; }
                s.accent = n.velocity >= 112; s.slide = n.slide;
                if (n.step >= 0 && n.step < length) p.set(n.step, s);
            }
        }
        else if (auto* poly = dynamic_cast<Track<NotePattern>*>(&track))
        {
            auto& p = poly->patterns[index];
            const int length = p.len();
            for (auto& word : p.hits) word = 0;
            for (auto& velocity : p.velocities) velocity = 0;
            for (const auto& n : notes)
            {
                if (n.step < 0 || n.step >= length || n.pitch < 0 || n.pitch >= NotePattern::notes) continue;
                p.set(n.pitch, n.step, true);
                if (n.velocity >= 112) p.set(NotePattern::accentRow, n.step, true);
                if (n.slide && n.step + 1 < length) p.set(NotePattern::tieRow, n.step + 1, true);
            }
        }
    }

    class AcidPanel final : public juce::Component
    {
    public:
        AcidPanel(rebirth1000::TrackBase& t, ScaleBinding b, int rootPitch, juce::String name,
                  std::function<void()> changed)
            : track(t), scale(std::move(b)), root(rootPitch), trackName(std::move(name)), onChange(std::move(changed))
        {
            generate.setShowsLed(false); generate.setLedColour(colours::stepOrange);
            generate.onPress = [this] { track.acid.seed = juce::Random::getSystemRandom().nextInt(); apply(); };
            addAndMakeVisible(generate);

            const char* names[] = { "TYPE", "DENSITY", "MELODY", "RHYTHM", "GATE", "ACCENT", "SLIDE", "TRANSPOSE" };
            const int mins[] = { 0, 0, 1, 1, 0, 0, 0, -24 };
            const int maxs[] = { 100, 100, 16, 16, 100, 100, 100, 24 };
            const int values[] = { track.acid.type, track.acid.density, track.acid.melody, track.acid.rhythm,
                                   track.acid.gate, track.acid.accent, track.acid.slide, track.acid.transpose };
            for (int i = 0; i < 8; ++i)
            {
                labels[i].setText(names[i], juce::dontSendNotification); labels[i].setColour(juce::Label::textColourId, colours::light);
                sliders[i].setSliderStyle(juce::Slider::LinearHorizontal);
                sliders[i].setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 18);
                sliders[i].setRange(mins[i], maxs[i], 1); sliders[i].setValue(values[i], juce::dontSendNotification);
                sliders[i].onDragEnd = [this, i] { setValue(i, (int) sliders[i].getValue()); apply(); };
                addAndMakeVisible(labels[i]); addAndMakeVisible(sliders[i]);
            }
            rate.addItemList({ "1/4", "1/8", "1/16", "1/32" }, 1); rate.setSelectedItemIndex(track.acid.rate);
            rate.onChange = [this] { track.acid.rate = rate.getSelectedItemIndex(); apply(); };
            octaves.addItemList({ "1 octave", "2 octaves", "3 octaves" }, 1); octaves.setSelectedItemIndex(track.acid.octaves - 1);
            octaves.onChange = [this] { track.acid.octaves = octaves.getSelectedItemIndex() + 1; apply(); };
            addAndMakeVisible(rate); addAndMakeVisible(octaves);

            Pad* locks[] = { &pitchLock, &rhythmLock, &accentLock, &gateLock };
            const bool state[] = { track.acid.pitchLock, track.acid.rhythmLock, track.acid.accentLock, track.acid.gateLock };
            for (int i = 0; i < 4; ++i)
            {
                locks[i]->setLedColour(colours::stepYellow); locks[i]->setLit(state[i]);
                addAndMakeVisible(*locks[i]);
            }
            pitchLock.onPress = [this] { track.acid.pitchLock = ! track.acid.pitchLock; pitchLock.setLit(track.acid.pitchLock); };
            rhythmLock.onPress = [this] { track.acid.rhythmLock = ! track.acid.rhythmLock; rhythmLock.setLit(track.acid.rhythmLock); };
            accentLock.onPress = [this] { track.acid.accentLock = ! track.acid.accentLock; accentLock.setLit(track.acid.accentLock); };
            gateLock.onPress = [this] { track.acid.gateLock = ! track.acid.gateLock; gateLock.setLit(track.acid.gateLock); };
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced(10); r.removeFromTop(24);
            generate.setBounds(r.removeFromTop(30)); r.removeFromTop(6);
            for (int i = 0; i < 8; ++i) { auto row = r.removeFromTop(25); labels[i].setBounds(row.removeFromLeft(82)); sliders[i].setBounds(row); }
            r.removeFromTop(5); auto boxes = r.removeFromTop(26); rate.setBounds(boxes.removeFromLeft(120)); boxes.removeFromLeft(8); octaves.setBounds(boxes);
            r.removeFromTop(8); auto locks = r.removeFromTop(25); const int w = locks.getWidth() / 4;
            for (auto* b : { &pitchLock, &rhythmLock, &accentLock, &gateLock }) b->setBounds(locks.removeFromLeft(w).reduced(2, 0));
        }
        void paint(juce::Graphics& g) override
        {
            g.fillAll(colours::mixer); g.setColour(colours::light); g.setFont(fonts::bold(13));
            g.drawText("ACID GEN â€” " + trackName, getLocalBounds().reduced(10).removeFromTop(22), juce::Justification::centredLeft);
        }

    private:
        void setValue(int i, int value)
        {
            int* values[] = { &track.acid.type, &track.acid.density, &track.acid.melody, &track.acid.rhythm,
                              &track.acid.gate, &track.acid.accent, &track.acid.slide, &track.acid.transpose };
            *values[i] = value;
        }
        void apply()
        {
            auto current = readAcidNotes(track, root);
            const auto notes = rebirth1000::generateAcid(track.acid, track.pattern(track.selected.load()).len(),
                                                     scale.root ? scale.root() : 0,
                                                     scale.scale ? scale.scale() : rebirth1000::ScaleType::Major,
                                                     scale.isLocked(), current);
            editPatternNotes(track, root, [&] { writeAcidNotes(track, root, notes); });
            if (onChange) onChange();
        }
        rebirth1000::TrackBase& track; ScaleBinding scale; int root; juce::String trackName; std::function<void()> onChange;
        Pad generate { "GENERATE" }, pitchLock { "PITCH" }, rhythmLock { "RHYTHM" }, accentLock { "ACCENT" }, gateLock { "GATE" };
        juce::Slider sliders[8]; juce::Label labels[8]; juce::ComboBox rate, octaves;
    };
}

PatternPanel* PatternPanel::activeChainEditor = nullptr;

PatternPanel::PatternPanel(rebirth1000::TrackBase& t, rebirth1000::Channel& c, std::function<bool()> p)
    : track(t), channel(c), playing(std::move(p))
{
    using namespace rebirth1000;

    for (int i = 0; i < patternsPerBank; ++i)
    {
        numbers[i].setText(juce::String(i + 1));
        numbers[i].onPress = [this, i]
        {
            chooseNumber(track, channel, playing(), songPlaying && songPlaying(), i);
            if (activeChainEditor == this) appendSelectedToChain();
            if (onChange) onChange();
        };
        addAndMakeVisible(numbers[i]);
    }

    for (int b = 0; b < banks; ++b)
    {
        bankPads[b].setText(juce::String::charToString((juce::juce_wchar) ('A' + b)));
        bankPads[b].onPress = [this, b] { chooseBank(track, playing(), b); if (onChange) onChange(); };
        addAndMakeVisible(bankPads[b]);
    }

    chain.setLedColour(colours::stepOrange);
    chain.setTooltip("Enable this machine's independent pattern chain. Changes take effect at a pattern boundary.");
    chain.onPress = [this]
    {
        const bool enable = ! track.chainEnabled.load();
        track.enableChain(enable);
        if (enable) channel.stopWanted = false;
        if (onChange) onChange();
    };
    editChain.setShowsLed(false);
    editChain.setTooltip("Edit this machine's pattern chain: add, remove, repeat, and reorder existing patterns.");
    editChain.onPress = [this] { openChainEditor(); };
    addAndMakeVisible(chain);
    addAndMakeVisible(editChain);

    acidGen.setShowsLed(false);
    acidGen.setTooltip("Generate an editable acid sequence in this machine's selected pattern.");
    acidGen.onPress = [this] { openAcidGenerator(); };
    addChildComponent(acidGen);

    shuffle.setTooltip("Whether this machine swings with the SHUFFLE knob in the transport.");
    shuffle.onPress = [this] { track.shuffle = ! track.shuffle.load(); };
    addAndMakeVisible(shuffle);

    // Not a switch: STOP only stops. Picking a pattern is what brings the machine back.
    stop.setTooltip("STOP this machine at the start of the next bar: it lets go of its notes and plays "
                    "nothing more. Pick a pattern to bring it back in, at the start of a bar.");
    stop.setLedColour(colours::ledRed);
    stop.onPress = [this] { channel.stopWanted = true; };
    addAndMakeVisible(stop);

    copy.setTooltip("Copy this pattern, to paste over another - on this machine or another. A mono synth's "
                    "line pastes onto the other mono synth, or onto the 950, the dx7 or the 106 as notes; "
                    "their notes paste onto each other; a drum pattern onto its own machine.");
    copy.onPress = [this] { copySelected(); };
    paste.onPress = [this] { pasteSelected(); };
    clear.setTooltip("Clear this pattern.");
    clear.onPress = [this] { clearSelected(); };
    for (auto* b : { &copy, &paste, &clear })
    {
        b->setShowsLed(false);
        addAndMakeVisible(*b);
    }

    steps = std::make_unique<LedNumber>(1, stepsPerPattern, stepsPerPattern, 2,
        [this] { return track.pattern(track.selected.load()).len(); },
        [this] (int v)
        {
            if (lengthPattern >= 0 && track.selected.load() != lengthPattern) return;
            track.pattern(track.selected.load()).length = v;
            if (onChange) onChange();
        });
    steps->onGesture = [this](bool begin)
    {
        if (begin)
        {
            lengthPattern = track.selected.load();
            previousLength = track.pattern(lengthPattern).len();
        }
        else if (lengthPattern >= 0)
        {
            auto& length = track.pattern(lengthPattern).length;
            const int after = length.load();
            if (previousLength != after)
                track.rememberEdit({lengthPattern, {}, {}, [&length, before = previousLength, after](bool redo)
                    { length = redo ? after : before; }});
            lengthPattern = -1;
        }
    };
    steps->setTooltip("How many steps this pattern has. Drag up or down; double-click for 16.");
    steps->setWheelEnabled(false);
    addAndMakeVisible(*steps);
}

PatternPanel::~PatternPanel()
{
    closeChainEditor();
}

void PatternPanel::copySelected()
{
    copyOut();
}


void PatternPanel::enableAcidGenerator(ScaleBinding scale, int rootPitch, juce::String generatorName)
{
    acidScale = std::make_unique<ScaleBinding>(std::move(scale));
    acidRootPitch = rootPitch;
    acidTrackName = std::move(generatorName);
    acidGen.setVisible(true);
    resized();
}

void PatternPanel::openAcidGenerator()
{
    if (! acidScale) return;
    auto panel = std::make_unique<AcidPanel>(track, *acidScale, acidRootPitch, acidTrackName,
                                             [this] { if (onChange) onChange(); });
    panel->setSize(390, 350);
    juce::CallOutBox::launchAsynchronously(std::move(panel), acidGen.getScreenBounds(), nullptr);
}

void PatternPanel::openChainEditor()
{
    if (activeChainEditor == this)
    {
        closeChainEditor();
        return;
    }
    closeOpenChainEditor();

    auto* top = getTopLevelComponent();
    if (top == nullptr) return;
    juce::Component::SafePointer<PatternPanel> safe(this);
    auto editor = std::make_unique<ChainEditor>(track, trackName,
                                                [safe] { if (safe != nullptr && safe->onChange) safe->onChange(); },
                                                [safe]
                                                {
                                                    juce::MessageManager::callAsync([safe]
                                                    {
                                                        if (safe != nullptr) safe->closeChainEditor();
                                                    });
                                                });
    editor->setSize(270, 290);
    const auto anchor = top->getLocalArea(nullptr, editChain.getScreenBounds());
    int x = juce::jlimit(4, juce::jmax(4, top->getWidth() - editor->getWidth() - 4), anchor.getRight() + 6);
    int y = juce::jlimit(4, juce::jmax(4, top->getHeight() - editor->getHeight() - 4), anchor.getY());
    editor->setTopLeftPosition(x, y);
    top->addAndMakeVisible(*editor);
    editor->toFront(false);
    chainEditor = std::move(editor);
    activeChainEditor = this;
}

void PatternPanel::closeChainEditor()
{
    if (activeChainEditor == this) activeChainEditor = nullptr;
    chainEditor.reset();
}

void PatternPanel::closeOpenChainEditor()
{
    if (activeChainEditor != nullptr) activeChainEditor->closeChainEditor();
}

bool PatternPanel::isChainEditorOpen() const
{
    return activeChainEditor == this && chainEditor != nullptr;
}

void PatternPanel::appendSelectedToChain()
{
    if (! track.appendChainPattern(track.selected.load())) return;
    if (auto* editor = dynamic_cast<ChainEditor*>(chainEditor.get())) editor->refreshFromTrack();
}

//
// THE CLIPBOARD, one for the whole rack: what was copied, by kind, with its notes. A mono
// synth's line is kept as its steps and the pitch its note 0 plays, so it can go onto the
// other mono synth or into a roll of notes at the pitches it had; a roll's notes go onto
// either roll; a drum pattern only back onto its own machine, whose rows are its instruments.
// Nothing goes from a roll onto a mono synth - chords have nowhere to go on one.
//
namespace
{
    struct Clip
    {
        enum Kind { None, Mono, Notes, Drums } kind = None;
        const rebirth1000::TrackBase* from = nullptr;
        int length = rebirth1000::stepsPerPattern;
        int root = 36;
        unsigned mutedVoices = 0;
        uint32_t steps[rebirth1000::stepsPerPattern] {};
        uint32_t hits[rebirth1000::NotePattern::rows] {};
        rebirth1000::NotePattern::Velocities velocities {};
        std::vector<rebirth1000::AutoLane> automation;
    };
    Clip patternClipboard;

    Clip::Kind kindOf(const rebirth1000::TrackBase& t)
    {
        using namespace rebirth1000;
        if (dynamic_cast<const Track<BassPattern>*>(&t) != nullptr) return Clip::Mono;
        if (dynamic_cast<const Track<NotePattern>*>(&t) != nullptr) return Clip::Notes;
        if (dynamic_cast<const Track<DrumPattern>*>(&t) != nullptr) return Clip::Drums;
        return Clip::None;
    }
}

static Clip capturePattern(rebirth1000::TrackBase& track, int index, int monoRoot)
{
    using namespace rebirth1000;
    Clip clip;
    clip.kind = kindOf(track);
    clip.from = &track;
    clip.root = monoRoot;
    clip.length = track.pattern(index).len();
    clip.automation = track.pattern(index).automation;

    if (auto* mono = dynamic_cast<Track<BassPattern>*>(&track))
        for (int i = 0; i < stepsPerPattern; ++i) clip.steps[i] = mono->patterns[index].steps[i].load();
    else if (auto* notes = dynamic_cast<Track<NotePattern>*>(&track))
    {
        clip.velocities = notes->patterns[index].velocitySnapshot();
        for (int r = 0; r < NotePattern::rows; ++r) clip.hits[r] = notes->patterns[index].hits[r].load();
    }
    else if (auto* drums = dynamic_cast<Track<DrumPattern>*>(&track))
    {
        clip.mutedVoices = drums->patterns[index].mutedVoices.load();
        for (int r = 0; r < DrumPattern::rows; ++r) clip.hits[r] = drums->patterns[index].hits[r].load();
    }
    return clip;
}

void PatternPanel::copyOut()
{
    patternClipboard = capturePattern(track, track.selected.load(), monoRoot);
}

bool PatternPanel::canPaste() const
{
    const auto here = kindOf(track);
    switch (patternClipboard.kind)
    {
        case Clip::Mono:  return here == Clip::Mono || here == Clip::Notes;
        case Clip::Notes: return here == Clip::Notes;
        case Clip::Drums: return patternClipboard.from == &track;
        default:          return false;
    }
}

static void pastePattern(rebirth1000::TrackBase& track, int index, int monoRoot, const Clip& clip)
{
    using namespace rebirth1000;

    if (auto* mono = dynamic_cast<Track<BassPattern>*>(&track))
    {
        // the same pitches from this machine's root, an octave nearer where they will not reach
        auto& p = mono->patterns[index];
        for (int i = 0; i < stepsPerPattern; ++i)
        {
            BassStep s = BassStep::unpack(clip.steps[i]);
            if (clip.root == monoRoot) { p.set(i, s); continue; }
            int rel = s.midiNote(clip.root) - monoRoot;
            while (rel < -12) rel += 12;
            while (rel > 24) rel -= 12;
            s.octave = rel < 0 ? -1 : rel > 12 ? 1 : 0;
            s.note = rel - 12 * s.octave;
            p.set(i, s);
        }
        p.length = clip.length;
        p.automation = clip.automation;
        return;
    }

    if (auto* notes = dynamic_cast<Track<NotePattern>*>(&track))
    {
        auto& p = notes->patterns[index];
        if (clip.kind == Clip::Notes)
        {
            p.restoreVelocities(clip.velocities);
            for (int r = 0; r < NotePattern::rows; ++r) p.hits[r].store(clip.hits[r]);
            p.length = clip.length;
            p.automation = clip.automation;
            return;
        }

        // a line as notes: each gate a note at its pitch, accents as accents, and a slide onto
        // the same pitch a tie - the one slide a roll of notes can hold
        p.clear();
        for (int i = 0; i < clip.length; ++i)
        {
            const BassStep s = BassStep::unpack(clip.steps[i]);
            if (! s.gate) continue;
            const int pitch = juce::jlimit(0, NotePattern::notes - 1, s.midiNote(clip.root));
            p.set(pitch, i, true);
            if (s.accent) p.set(NotePattern::accentRow, i, true);

            const BassStep before = BassStep::unpack(clip.steps[(i + clip.length - 1) % clip.length]);
            if (i > 0 && before.gate && before.slide && before.midiNote(clip.root) == s.midiNote(clip.root))
                p.set(NotePattern::tieRow, i, true);
        }
        p.length = clip.length;
        p.automation = clip.automation;
        return;
    }

    if (auto* drums = dynamic_cast<Track<DrumPattern>*>(&track))
    {
        auto& p = drums->patterns[index];
        p.mutedVoices = clip.mutedVoices;
        for (int r = 0; r < DrumPattern::rows; ++r) p.hits[r].store(clip.hits[r]);
        p.length = clip.length;
        p.automation = clip.automation;
    }
}

namespace
{
    void editPatternNotes(rebirth1000::TrackBase& track, int root, const std::function<void()>& change)
    {
        const int index = track.selected.load();
        auto before = capturePattern(track, index, root);
        change();
        auto after = capturePattern(track, index, root);
        track.rememberEdit({index, {}, {}, [target = &track, index, root,
            before = std::move(before), after = std::move(after)](bool redo)
        {
            pastePattern(*target, index, root, redo ? after : before);
        }});
    }
}

void PatternPanel::clearSelected()
{
    editPatternNotes(track, monoRoot, [this] { track.clear(track.selected.load()); });
    if (onChange) onChange();
}

void PatternPanel::pasteSelected()
{
    if (!canPaste()) return;
    editPatternNotes(track, monoRoot, [this] { pastePattern(track, track.selected.load(), monoRoot, patternClipboard); });
    if (onChange) onChange();
}

void PatternPanel::chooseNumber(rebirth1000::TrackBase& track, rebirth1000::Channel& channel,
                                bool playing, bool inSong, int number)
{
    if (number < 0 || number >= rebirth1000::patternsPerBank) return;
    const int index = track.selected.load() / rebirth1000::patternsPerBank * rebirth1000::patternsPerBank + number;
    if (track.chainEnabled.load())
    {
        // With a chain armed, the selector is strictly the pattern being edited. The audio
        // thread owns current and advances it through the chain at pattern boundaries.
        track.selected = index;
        return;
    }
    if (inSong)
    {
        if (channel.liveWanted.load() && index == track.selected.load())
        {
            channel.liveWanted = false;
            return;
        }
        channel.liveWanted = true;
    }
    track.selected = index;
    if (! playing) track.current = index;
    channel.stopWanted = false;
}

void PatternPanel::chooseBank(rebirth1000::TrackBase& track, bool playing, int bank)
{
    if (bank < 0 || bank >= rebirth1000::banks) return;
    track.selected = bank * rebirth1000::patternsPerBank + track.selected.load() % rebirth1000::patternsPerBank;
    if (! playing && ! track.chainEnabled.load()) track.current = track.selected.load();
}

void PatternPanel::tick(bool blinkPhase)
{
    using namespace rebirth1000;

    const int sel = track.selected.load(), cur = track.current.load();
    const int bank = sel / patternsPerBank;
    const bool waiting = playing() && cur != sel;

    // The song playing, the pads show a pattern only while it has the machine: lit, or
    // blinking while it waits for the bar to take over or to hand back.
    if (songPlaying && songPlaying())
    {
        const bool wanted = channel.liveWanted.load(), live = channel.live.load();
        const bool lit = wanted == live ? live : blinkPhase;
        for (int i = 0; i < patternsPerBank; ++i)
        {
            const int index = bank * patternsPerBank + i;
            numbers[i].setLit(index == sel && lit && (! (live && waiting) || blinkPhase));
            numbers[i].setMarked(live && waiting && index == cur);
        }
    }
    else
    {
        for (int i = 0; i < patternsPerBank; ++i)
        {
            const int index = bank * patternsPerBank + i;
            numbers[i].setLit(index == sel && (! waiting || blinkPhase));
            numbers[i].setMarked(waiting && index == cur);
        }
    }
    for (int b = 0; b < banks; ++b)
        bankPads[b].setLit(b == bank);

    shuffle.setLit(track.shuffle.load());
    chain.setLit(track.chainEnabled.load());

    // STOP: lit while stopped, blinking while it waits for the bar to stop or to start again
    const bool stopWaiting = playing() && channel.stopWanted.load() != channel.stopped.load();
    stop.setLit(stopWaiting ? blinkPhase : channel.stopped.load());
    const bool can = canPaste();
    paste.setEnabled(can);
    paste.setAlpha(can ? 1.0f : 0.5f);
    paste.setTooltip(can ? "Paste the copied pattern over this one."
                         : "Nothing copied that this machine can take: copy a pattern first. Chords don't "
                           "paste onto a mono synth, nor one drum machine's pattern onto the other.");
    steps->repaint();
}

void PatternPanel::setCompact(bool c)
{
    if (c == compact) return;
    compact = c;
    shuffle.setText(compact ? "SHUF" : "SHUFFLE");
    resized();
    repaint();
}

void PatternPanel::resized()
{
    constexpr int inset = 8;
    constexpr int gap = 4;
    constexpr int headerHeight = 20;
    constexpr int chainWidth = 48;
    constexpr int editWidth = 48;

    if (compact)
    {
        auto r = getLocalBounds().reduced(6);
        const int w = r.getWidth() / 4;
        for (int row = 0; row < 2; ++row)
        {
            auto line = r.removeFromTop(20);
            for (int i = 0; i < 4; ++i)
                numbers[row * 4 + i].setBounds(line.getX() + i * w, line.getY(), w, 20);
            r.removeFromTop(2);
        }

        r.removeFromTop(2);
        auto line = r.removeFromTop(20);
        for (int b = 0; b < rebirth1000::banks; ++b)
            bankPads[b].setBounds(line.getX() + b * w, line.getY(), w, 20);

        r.removeFromTop(4);
        line = r.removeFromTop(20);
        steps->setBounds(line.removeFromLeft(40));
        line.removeFromLeft(4);
        if (acidScale)
        {
            acidGen.setBounds(line.removeFromLeft(52));
            line.removeFromLeft(2);
        }
        const int e = line.getWidth() / 3;
        copy.setBounds(line.removeFromLeft(e));
        paste.setBounds(line.removeFromLeft(e));
        clear.setBounds(line);

        r.removeFromTop(2);
        line = r.removeFromTop(20);
        constexpr int compactChainWidth = 44;
        chain.setBounds(line.removeFromLeft(compactChainWidth));
        line.removeFromLeft(2);
        editChain.setBounds(line.removeFromLeft(compactChainWidth));
        line.removeFromLeft(2);
        const int remaining = line.getWidth();
        shuffle.setBounds(line.removeFromLeft((remaining - 2) / 2));
        line.removeFromLeft(2);
        stop.setBounds(line);
        return;
    }

    auto r = getLocalBounds().reduced(inset);
    auto title = r.removeFromTop(headerHeight);
    if (acidScale) acidGen.setBounds(title.removeFromLeft(64));
    editChain.setBounds(title.removeFromRight(editWidth));
    title.removeFromRight(gap);
    chain.setBounds(title.removeFromRight(chainWidth));

    auto grid = r.removeFromTop(64);
    const int w = grid.getWidth() / 4;
    for (int i = 0; i < rebirth1000::patternsPerBank; ++i)
        numbers[i].setBounds(grid.getX() + (i % 4) * w, grid.getY() + (i / 4) * 32, w, 32);

    r.removeFromTop(14);
    auto bankRow = r.removeFromTop(24);
    for (int b = 0; b < rebirth1000::banks; ++b)
        bankPads[b].setBounds(bankRow.getX() + b * w, bankRow.getY(), w, 24);

    r.removeFromTop(14);
    auto row = r.removeFromTop(24);
    steps->setBounds(row.removeFromLeft(40));
    row.removeFromLeft(6);
    stop.setBounds(row.removeFromRight(46));
    row.removeFromRight(4);
    shuffle.setBounds(row);

    r.removeFromTop(8);
    auto edit = r.removeFromTop(20);
    const int e = (edit.getWidth() - 2 * gap) / 3;
    copy.setBounds(edit.removeFromLeft(e));
    edit.removeFromLeft(gap);
    paste.setBounds(edit.removeFromLeft(e));
    edit.removeFromLeft(gap);
    clear.setBounds(edit);
}

void PatternPanel::paint(juce::Graphics& g)
{
    drawFace(g, getLocalBounds().toFloat(), colours::metal);
    if (compact) return;   // the pads say what they are; there is no room to say it twice

    auto r = getLocalBounds().reduced(8);
    g.setColour(colours::light);
    g.setFont(fonts::bold(11.0f));
    if (! acidScale) g.drawText("PATTERN", r.removeFromTop(14), juce::Justification::centredLeft);
    else             r.removeFromTop(14);

    g.setFont(fonts::bold(9.0f));
    g.setColour(colours::light.withAlpha(0.7f));
    r.removeFromTop(66);
    g.drawText("BANK", r.removeFromTop(12), juce::Justification::bottomLeft);
    r.removeFromTop(26);
    g.drawText("STEPS", r.removeFromTop(12), juce::Justification::bottomLeft);
}

//============================================================================== LevelMeter

namespace
{
    constexpr float meterFloor = -48.0f, meterTop = 6.0f;
    constexpr float fallPerTick = 24.0f / 30.0f;   // dB a second, at the panel's 30 a second
    constexpr int holdTicks = 30;                  // a second

    float meterFraction(float db) { return juce::jlimit(0.0f, 1.0f, (db - meterFloor) / (meterTop - meterFloor)); }
}

LevelMeter::LevelMeter()
{
    setInterceptsMouseClicks(false, false);
}

void LevelMeter::push(float peakL, float peakR)
{
    bool changed = false;
    const float peaks[2] = { peakL, peakR };
    for (int i = 0; i < 2; ++i)
    {
        auto& b = bars[i];
        const float db = juce::Decibels::gainToDecibels(peaks[i], -100.0f);
        const float level = std::max(db, b.level - fallPerTick);

        if (db >= b.held)            { b.held = db; b.holdFor = holdTicks; }
        else if (--b.holdFor <= 0)   { b.held = level; }

        changed |= std::abs(level - b.level) > 0.05f || b.holdFor == holdTicks;
        b.level = level;
    }
    if (changed) repaint();
}

void LevelMeter::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff0d0e10));
    g.fillRoundedRectangle(area, 1.5f);

    // the two bars, along the meter: side by side standing up, one over the other lying down
    for (int i = 0; i < 2; ++i)
    {
        auto bar = vertical ? area.reduced(1.0f).withWidth((area.getWidth() - 3.0f) / 2.0f).translated(i * (area.getWidth() - 1.0f) / 2.0f, 0.0f)
                            : area.reduced(1.0f).withHeight((area.getHeight() - 3.0f) / 2.0f).translated(0.0f, i * (area.getHeight() - 1.0f) / 2.0f);
        const float length = vertical ? bar.getHeight() : bar.getWidth();

        // the part of the bar between two levels, from the quiet end
        auto span = [&] (float from, float to)
        {
            const float a = meterFraction(from) * length, b = meterFraction(to) * length;
            return vertical ? juce::Rectangle<float>(bar.getX(), bar.getBottom() - b, bar.getWidth(), b - a)
                            : juce::Rectangle<float>(bar.getX() + a, bar.getY(), b - a, bar.getHeight());
        };

        const struct { float from, to; juce::Colour colour; } zones[] = {
            { meterFloor, -12.0f, colours::ledGreen },
            { -12.0f, 0.0f, colours::stepYellow },
            { 0.0f, meterTop, colours::ledRed },
        };
        const float level = bars[i].level;
        for (const auto& z : zones)
        {
            g.setColour(z.colour.withAlpha(0.12f));   // unlit, there to read the scale by
            g.fillRect(span(z.from, z.to));
            if (level > z.from)
            {
                g.setColour(z.colour);
                g.fillRect(span(z.from, std::min(level, z.to)));
            }
        }

        // the peak, held
        if (bars[i].held > meterFloor)
        {
            const float held = std::min(bars[i].held, meterTop);
            g.setColour(held >= 0.0f ? colours::ledRed : colours::light);
            const auto line = span(held - 0.8f, held);
            g.fillRect(line);
        }
    }
}

//============================================================================== MixerStrip

MixerStrip::MixerStrip(rebirth1000::Channel& c, const juce::String& n)
    : channel(c), name(n),
      pan("PAN", -1.0f, 1.0f, 0.0f, [&c] { return c.pan.load(); }, [&c] (float v) { c.pan = v; ControlHooks::move(&c, 1, v); }),
      delay("DELAY", 0.0f, 1.0f, 0.0f, [&c] { return c.delay.load(); }, [&c] (float v) { c.delay = v; ControlHooks::move(&c, 2, v); }),
      reverb("REVERB", 0.0f, 1.0f, 0.0f, [&c] { return c.reverb.load(); }, [&c] (float v) { c.reverb = v; ControlHooks::move(&c, 3, v); })
{
    // A channel's controls, for automation, in the order the rack lists them after a
    // machine's own: level, pan, the sends, MUTE, and the inserts.
    pan.onHeld    = [&c] (bool h) { ControlHooks::hold(&c, 1, h); };
    delay.onHeld  = [&c] (bool h) { ControlHooks::hold(&c, 2, h); };
    reverb.onHeld = [&c] (bool h) { ControlHooks::hold(&c, 3, h); };

    pan.setColours(juce::Colour(0xff1a1d22), colours::light, colours::light);
    pan.setValueText([] (double v)
    {
        const int p = juce::roundToInt(v * 100.0);
        return p == 0 ? juce::String("C") : (p < 0 ? "L" + juce::String(-p) : "R" + juce::String(p));
    });
    addAndMakeVisible(pan);

    delay.setColours(juce::Colour(0xff1a1d22), colours::stepOrange, colours::light);
    delay.setValueText([] (double v) { return juce::String(juce::roundToInt(v * 100.0)) + "%"; });
    delay.setTooltip("How much of this channel goes to the DELAY, after its fader.");
    addAndMakeVisible(delay);

    reverb.setColours(juce::Colour(0xff1a1d22), colours::stepYellow, colours::light);
    reverb.setValueText([] (double v) { return juce::String(juce::roundToInt(v * 100.0)) + "%"; });
    reverb.setTooltip("How much of this channel goes to the REVERB, after its fader.");
    addAndMakeVisible(reverb);

    // the inserts, in the order the sound goes through them
    struct Insert { Pad& pad; std::atomic<bool>& on; const char* tip; int param; };
    for (auto& in : { Insert { dist, channel.dist, "Through the DIST unit.", 5 },
                      Insert { pcf,  channel.pcf,  "Through the PCF: the filter the PCF pattern plays.", 6 },
                      Insert { comp, channel.comp, "Through the COMP unit.", 7 } })
    {
        auto* on = &in.on;
        auto* pad = &in.pad;
        auto* ch = &channel;
        const int param = in.param;
        pad->setTooltip(in.tip);
        pad->setLedColour(colours::ledGreen);
        pad->onPress = [on, pad, ch, param]
        {
            *on = ! on->load();
            pad->setLit(on->load());
            ControlHooks::move(ch, param, on->load() ? 1.0f : 0.0f);
        };
        addAndMakeVisible(*pad);
    }

    fader.setSliderStyle(juce::Slider::LinearVertical);
    fader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    fader.setRange(0.0, 1.0, 0.0);
    fader.setScrollWheelEnabled(false);
    fader.setDoubleClickReturnValue(true, 0.7);
    fader.setPopupDisplayEnabled(true, true, nullptr);
    fader.textFromValueFunction = [] (double v)
    {
        return v <= 0.0 ? juce::String("-inf dB") : juce::String(juce::Decibels::gainToDecibels(v * v), 1) + " dB";
    };
    fader.setColour(juce::Slider::rotarySliderOutlineColourId, colours::light.withAlpha(0.5f));
    fader.setColour(juce::Slider::thumbColourId, colours::light);
    fader.onValueChange = [this] { channel.level = (float) fader.getValue(); ControlHooks::move(&channel, 0, channel.level.load()); };
    fader.onDragStart = [this] { ControlHooks::hold(&channel, 0, true); };
    fader.onDragEnd = [this] { ControlHooks::hold(&channel, 0, false); };
    addAndMakeVisible(fader);
    meter.setTooltip("What this channel puts into the output, left and right - after its fader, pan and "
                     "the MASTER. Red: this machine alone would take the output over full scale.");
    addAndMakeVisible(meter);

    mute.setLedColour(colours::stepYellow);
    mute.onPress = [this]
    {
        const bool next = ! (isMuted ? isMuted(channel) : channel.mute.load());
        if (setMuted) setMuted(channel, next); else channel.mute = next;
        mute.setLit(next);
        ControlHooks::move(&channel, 4, next ? 1.0f : 0.0f);
    };
    addAndMakeVisible(mute);

    solo.setLedColour(colours::stepYellow);
    solo.setTooltip("Solo this machine. Ctrl-click to add or remove this machine from a solo group.");
    solo.onPress = [this]
    {
        const bool next = ! (isSoloed ? isSoloed(channel) : channel.solo.load());
        if (setSoloed) setSoloed(channel, solo.clickModifiers().isCtrlDown()); else channel.solo = next;
        solo.setLit(isSoloed ? isSoloed(channel) : channel.solo.load());
    };
    addAndMakeVisible(solo);

    setTooltip("Click the name to play this machine from a MIDI keyboard - picked under Options, "
               "Audio/MIDI Settings. One machine at a time; click again for none.");
    refresh();
}

void MixerStrip::refresh()
{
    pan.refresh();
    delay.refresh();
    reverb.refresh();
    fader.setValue(channel.level.load(), juce::dontSendNotification);
    mute.setLit(isMuted ? isMuted(channel) : channel.mute.load());
    solo.setLit(isSoloed ? isSoloed(channel) : channel.solo.load());
    dist.setLit(channel.dist.load());
    pcf.setLit(channel.pcf.load());
    comp.setLit(channel.comp.load());
}

void MixerStrip::setCompact(bool c)
{
    if (c == compact) return;
    compact = c;

    // too narrow for the words and an LED: a letter each, and the face glows when on
    const std::pair<Pad*, const char*> pads[] = { { &dist, "DIST" }, { &pcf, "PCF" }, { &comp, "COMP" },
                                                  { &mute, "MUTE" }, { &solo, "SOLO" } };
    for (auto [pad, word] : pads)
    {
        pad->setText(c ? juce::String::charToString(word[0]) : juce::String(word));
        pad->setShowsLed(! c);
        pad->setLitFace(c);
    }
    fader.setSliderStyle(c ? juce::Slider::LinearHorizontal : juce::Slider::LinearVertical);
    meter.setVertical(! c);
    delay.setLegend(c ? "DLY" : "DELAY");    // three knobs to a row, folded
    reverb.setLegend(c ? "REV" : "REVERB");

    resized();
    repaint();
}

void MixerStrip::resized()
{
    auto r = getLocalBounds().reduced(6);
    r.removeFromTop(18);

    if (compact)
    {
        auto knobs = r.removeFromTop(40);
        const int third = knobs.getWidth() / 3;
        pan.setBounds(knobs.removeFromLeft(third));
        delay.setBounds(knobs.removeFromLeft(third));
        reverb.setBounds(knobs);

        r.removeFromTop(3);
        auto keys = r.removeFromTop(16);
        const int w = keys.getWidth() / 4;
        for (auto* p : { &dist, &pcf, &comp })
            p->setBounds(keys.removeFromLeft(w));
        mute.setBounds(keys);

        r.removeFromTop(2);
        auto soloRow = r.removeFromTop(16);
        solo.setBounds(soloRow.removeFromRight(w));

        // under the keys, wherever the strip ends - beside a tall folded machine, a fader
        // floating in the middle of nothing reads as something else - and the meter under it
        r.removeFromTop(3);
        fader.setBounds(r.removeFromTop(16).reduced(4, 0));
        r.removeFromTop(3);
        meter.setBounds(r.removeFromTop(5).reduced(4, 0));
        return;
    }

    auto knobs = r.removeFromTop(46);
    pan.setBounds(knobs.removeFromLeft(knobs.getWidth() / 2));
    delay.setBounds(knobs);

    // the second send under the first, on a row of its own
    knobs = r.removeFromTop(44);
    reverb.setBounds(knobs.withSizeKeepingCentre(knobs.getWidth() / 2, knobs.getHeight()));

    r.removeFromTop(4);
    for (auto* p : { &dist, &pcf, &comp })
    {
        p->setBounds(r.removeFromTop(18));
        r.removeFromTop(2);
    }

    solo.setBounds(r.removeFromBottom(24));
    r.removeFromBottom(4);
    mute.setBounds(r.removeFromBottom(24));
    r.removeFromBottom(4);

    // the meter down the right, the fader in what is left: its marks reach 15 either side
    meter.setBounds(r.removeFromRight(8));
    r.removeFromRight(2);
    fader.setBounds(r.withSizeKeepingCentre(36, r.getHeight()));
}

void MixerStrip::tick()
{
    meter.push(channel.peakL.exchange(0.0f), channel.peakR.exchange(0.0f));
    mute.setLit(isMuted ? isMuted(channel) : channel.mute.load());
    solo.setLit(isSoloed ? isSoloed(channel) : channel.solo.load());
    if ((isMidi && isMidi(channel)) != midiLit) repaint();   // the MIDI light moved, or a rack loaded
}

std::function<bool(const rebirth1000::Channel&)> MixerStrip::isMidi;
std::function<void(const rebirth1000::Channel&)> MixerStrip::pickMidi;
std::function<bool(const rebirth1000::Channel&)> MixerStrip::isMuted;
std::function<bool(const rebirth1000::Channel&)> MixerStrip::isSoloed;
std::function<void(const rebirth1000::Channel&, bool)> MixerStrip::setMuted;
std::function<void(const rebirth1000::Channel&, bool)> MixerStrip::setSoloed;

void MixerStrip::paint(juce::Graphics& g)
{
    drawFace(g, getLocalBounds().toFloat(), colours::mixer);

    // the name plate - green, with a light, while the keyboard plays this machine
    auto top = plate();
    midiLit = isMidi && isMidi(channel);
    g.setColour(midiLit ? colours::ledGreen.darker(0.9f) : colours::mixerEdge);
    g.fillRoundedRectangle(top.toFloat(), 2.0f);
    if (midiLit)
    {
        g.setColour(colours::ledGreen);
        g.fillEllipse(top.toFloat().removeFromLeft((float) top.getHeight()).reduced(4.5f));
    }
    g.setColour(colours::light);
    g.setFont(fonts::bold(10.0f));
    g.drawText(name, top, juce::Justification::centred);
}

void MixerStrip::mouseUp(const juce::MouseEvent& e)
{
    if (plate().contains(e.getPosition()) && pickMidi)
    {
        pickMidi(channel);
        repaint();
    }
}

//============================================================================== Theme

void Theme::drawFace(juce::Graphics& g, juce::Rectangle<int> area) const
{
    ::drawFace(g, area.toFloat(), face);
    if (! brushed) return;

    juce::Random grain(name.hashCode());
    for (int y = area.getY() + 2; y < area.getBottom() - 2; y += 2)
    {
        g.setColour(juce::Colours::white.withAlpha(0.02f + 0.04f * grain.nextFloat()));
        g.fillRect(area.getX() + 2, y, area.getWidth() - 4, 1);
    }
}

void Theme::drawTitle(juce::Graphics& g, juce::Rectangle<int> area) const
{
    g.setColour(title);
    g.setFont(fonts::bold(24.0f));
    const int w = juce::roundToInt(juce::GlyphArrangement::getStringWidth(fonts::bold(24.0f), name)) + 10;
    g.drawText(name, area.removeFromLeft(w), juce::Justification::centredLeft);
    g.setColour(inkDim);
    g.setFont(fonts::bold(10.5f));
    g.drawText(subtitle, area, juce::Justification::centredLeft);
}

void refreshControl(juce::Component& c)
{
    if (auto* k = dynamic_cast<Knob*>(&c)) k->refresh();
    if (auto* s = dynamic_cast<Switch*>(&c)) s->refresh();
}
