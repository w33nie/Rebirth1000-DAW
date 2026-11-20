// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "EffectsBar.h"

#include <cmath>

using namespace debirth;

//============================================================================== PcfDisplay

PcfDisplay::PcfDisplay(Rack& r) : rack(r)
{
    setTooltip("The PCF pattern: on each step the filter is opened by that much, and closes again by DEC.");
}

void PcfDisplay::tick()
{
    const int pattern = (int) rack.fx.get(rack.fx.indexOf("pcfPattern"));
    const int step = rack.pcfStep();
    if (pattern == shownPattern && step == shownStep) return;
    shownPattern = pattern;
    shownStep = step;
    repaint();
}

void PcfDisplay::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(colours::display);
    g.fillRoundedRectangle(r, 2.0f);
    g.setColour(juce::Colours::black);
    g.drawRoundedRectangle(r.reduced(0.5f), 2.0f, 1.0f);

    const auto inner = r.reduced(4.0f);
    const float w = inner.getWidth() / (float) stepsPerPattern;
    for (int s = 0; s < stepsPerPattern; ++s)
    {
        const float level = pcf::level(shownPattern, s);
        const float h = juce::jmax(1.5f, inner.getHeight() * level);
        const juce::Rectangle<float> bar(inner.getX() + w * (float) s + 1.0f, inner.getBottom() - h, w - 2.0f, h);
        g.setColour(s == shownStep ? colours::ledRed.brighter(0.3f) : colours::ledRed.withAlpha(s % 4 == 0 ? 0.75f : 0.5f));
        g.fillRect(bar);
    }
}

//============================================================================== EffectsBar

EffectsBar::EffectsBar(Rack& r)
    : rack(r),
      theme { "", "", colours::mixer, colours::light, colours::light.withAlpha(0.6f), colours::light,
              juce::Colour(0xff15181d), colours::stepOrange },
      pcfDisplay(r)
{
    auto& fx = rack.fx;

    auto dynamicFxKnob = [this, &fx] (const char* roomId, const char* springId, const char* legend)
    {
        auto knob = std::make_unique<Knob>(legend, 0.0f, 1.0f, 0.5f,
            [&fx, room = juce::String(roomId), spring = juce::String(springId)]
            {
                const bool isSpring = fx.get(fx.indexOf("reverbType")) > 0.5f;
                return fx.get(fx.indexOf((isSpring ? spring : room).toRawUTF8()));
            },
            [&fx, room = juce::String(roomId), spring = juce::String(springId)] (float value)
            {
                const bool isSpring = fx.get(fx.indexOf("reverbType")) > 0.5f;
                const int index = fx.indexOf((isSpring ? spring : room).toRawUTF8());
                fx.set(index, value); ControlHooks::move(&fx, index, fx.get(index));
            });
        knob->setColours(juce::Colour(0xff15181d), colours::stepYellow, colours::light);
        knob->setValueText([] (double v) { return juce::String(juce::roundToInt(v * 100.0)); });
        knob->onHeld = [&fx, room = juce::String(roomId), spring = juce::String(springId)] (bool held)
        {
            const bool isSpring = fx.get(fx.indexOf("reverbType")) > 0.5f;
            const int index = fx.indexOf((isSpring ? spring : room).toRawUTF8());
            ControlHooks::hold(&fx, index, held);
        };
        auto* result = knob.get(); addAndMakeVisible(*result); owned.push_back(std::move(knob)); return result;
    };

    reverbDecay = dynamicFxKnob("reverbDecay", "springDecay", "DECAY");
    reverbMiddle = dynamicFxKnob("reverbTone", "springTension", "TONE");
    reverbPre = dynamicFxKnob("reverbPre", "springPre", "PRE");

    auto drumKnob = [this] (const char* legend, int index)
    {
        auto knob = std::make_unique<Knob>(legend, 0.0f, 1.0f, index == 0 ? 0.45f : 0.25f,
            [this, index] { auto* fx = selectedDrumEffects(); return fx == nullptr ? 0.0f : (index == 0 ? fx->depth.load() : fx->speed.load()); },
            [this, index] (float value)
            {
                if (auto* fx = selectedDrumEffects())
                {
                    if (index == 0) fx->depth = value; else fx->speed = value;
                    ControlHooks::move(fx, index, value);
                }
            });
        knob->setColours(juce::Colour(0xff15181d), colours::stepOrange, colours::light);
        knob->setValueText([index] (double v)
        {
            if (index == 0) return juce::String(juce::roundToInt(v * 100.0)) + "%";
            return juce::String(0.05 * std::pow(200.0, v), 2) + " Hz";
        });
        knob->onHeld = [this, index] (bool held) { if (auto* fx = selectedDrumEffects()) ControlHooks::hold(fx, index, held); };
        auto* result = knob.get(); addAndMakeVisible(*result); owned.push_back(std::move(knob)); return result;
    };
    flDepth = drumKnob("DEPTH", 0);
    flSpeed = drumKnob("SPEED", 1);

    auto target = std::make_unique<Pad>("808");
    flTarget = target.get(); flTarget->setShowsLed(false); flTarget->setTooltip("Choose which Mz808 or Mz909 the FLANGER knobs edit.");
    flTarget->getProperties().set("width", 42); flTarget->onPress = [this] { chooseFlangerTarget(); };
    addAndMakeVisible(*flTarget); owned.push_back(std::move(target));

    auto header = std::make_unique<Pad>("REVERB");
    reverbHeader = header.get(); reverbHeader->setShowsLed(false);
    reverbHeader->setTooltip("Choose the room or spring reverb algorithm.");
    reverbHeader->onPress = [this] { chooseReverbType(); };
    addAndMakeVisible(*reverbHeader); owned.push_back(std::move(header));

    pcfPattern = std::make_unique<LedNumber>(1, pcf::patterns, 1, 2,
        [&fx] { return (int) fx.get(fx.indexOf("pcfPattern")) + 1; },
        [&fx] (int v) { const int i = fx.indexOf("pcfPattern"); fx.set(i, (float) (v - 1)); ControlHooks::move(&fx, i, fx.get(i)); });
    pcfPattern->setTooltip("Which of the 32 PCF patterns plays the filter. Drag up or down, or use the wheel.");
    addAndMakeVisible(*pcfPattern);
    addAndMakeVisible(pcfDisplay);

    delaySteps = std::make_unique<LedNumber>(1, stepsPerPattern, 3, 2,
        [&fx] { return (int) fx.get(fx.indexOf("delaySteps")); },
        [&fx] (int v) { const int i = fx.indexOf("delaySteps"); fx.set(i, (float) v); ControlHooks::move(&fx, i, fx.get(i)); });
    delaySteps->setTooltip("The delay's time, in sixteenths at the rack's tempo. Drag up or down, or use the wheel.");
    addAndMakeVisible(*delaySteps);

    //
    // The widths are each unit's share of the row, scaled to fit it: what its controls need,
    // and a little over. The REVERB's room came out of the slack the others had round theirs.
    //
    units = {
        { "DIST", { control("distAmount"), control("distShape") }, {}, 105 },
        { "PCF",  { pcfPattern.get(), &pcfDisplay, control("pcfFreq"), control("pcfQ"), control("pcfAmount"),
                    control("pcfDecay"), control("pcfMode") }, {}, 390 },
        { "DELAY", { delaySteps.get(), toggle("delayTriplet", "3", "Triplet: two thirds of the steps."),
                     control("delayFeedback"), control("delayPan") }, {}, 175 },
        { "REVERB", { reverbDecay, reverbMiddle, reverbPre }, {}, 155 },
        { "FLANGER", { flTarget, flDepth, flSpeed }, {}, 180 },
        { "COMP", { control("compRatio"), control("compThreshold"),
                    toggle("compMaster", "", "Enable the master COMP while preserving its settings.") },
          {}, 175 },
    };
    refreshDynamicControls();
}

DrumEffects* EffectsBar::selectedDrumEffects()
{
    switch (flangerMachine)
    {
        case Rack::M808: return &rack.mz808.effects;
        case Rack::M909: return &rack.mz909.effects;
        case Rack::M808 + Rack::types: return &rack.mz808b.effects;
        case Rack::M909 + Rack::types: return &rack.mz909b.effects;
        default: return nullptr;
    }
}

void EffectsBar::chooseFlangerTarget()
{
    juce::PopupMenu menu;
    const int machines[] = { Rack::M808, Rack::M909, Rack::M808 + Rack::types, Rack::M909 + Rack::types };
    for (int i = 0; i < 4; ++i)
        menu.addItem(i + 1, juce::String(i % 2 == 0 ? "Mz808" : "Mz909") + (i >= 2 ? " 2" : ""),
                     rack.channel[machines[i]].inRack.load(), flangerMachine == machines[i]);
    juce::Component::SafePointer<EffectsBar> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(flTarget), [safe, machines] (int result)
    {
        if (safe == nullptr || result < 1 || result > 4) return;
        safe->flangerMachine = machines[result - 1];
        safe->refreshDynamicControls();
    });
}

void EffectsBar::chooseReverbType()
{
    const int type = (int) rack.fx.get(rack.fx.indexOf("reverbType"));
    juce::PopupMenu menu; menu.addItem(1, "Reverb", true, type == 0); menu.addItem(2, "Spring Reverb", true, type != 0);
    juce::Component::SafePointer<EffectsBar> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(reverbHeader), [safe] (int result)
    {
        if (safe == nullptr || result == 0) return;
        const int index = safe->rack.fx.indexOf("reverbType");
        safe->rack.fx.set(index, result == 2 ? 1.0f : 0.0f);
        ControlHooks::move(&safe->rack.fx, index, safe->rack.fx.get(index));
        safe->refreshDynamicControls();
    });
}

void EffectsBar::refreshDynamicControls()
{
    const bool spring = rack.fx.get(rack.fx.indexOf("reverbType")) > 0.5f;
    reverbHeader->setText(spring ? "SPRING REVERB" : "REVERB");
    reverbMiddle->setLegend(spring ? "TENSION" : "TONE");
    const int copy = flangerMachine / Rack::types;
    flTarget->setText(juce::String(Rack::typeOf(flangerMachine) == Rack::M808 ? "808" : "909") + (copy ? " 2" : ""));
    for (auto* knob : { reverbDecay, reverbMiddle, reverbPre, flDepth, flSpeed }) if (knob != nullptr) knob->refresh();
}

juce::Component* EffectsBar::control(const char* id)
{
    auto c = makeControl(rack.fx, rack.fx.indexOf(id), theme);
    if (auto* k = dynamic_cast<Knob*>(c.get()))
    {
        const juce::String s(id);
        if (s == "compRatio")          k->setValueText([] (double v) { return juce::String(v, 1) + ":1"; });
        else if (s == "compThreshold") k->setValueText([] (double v) { return juce::String(v, 1) + " dB"; });
        else if (s == "reverbPre")     k->setValueText([] (double v)
        {
            return juce::String(juce::roundToInt(v * Reverb::maxPreDelay * 1000.0)) + " ms";
        });
        else if (s == "delayPan")      k->setValueText([] (double v)
        {
            const int p = juce::roundToInt(v * 100.0);
            return p == 0 ? juce::String("C") : (p < 0 ? "L" + juce::String(-p) : "R" + juce::String(p));
        });
        else if (s == "distAmount" || s == "distShape")   // ReBirth's numbers
                                       k->setValueText([] (double v) { return juce::String(juce::roundToInt(v * 127.0)); });
        else k->setValueText([] (double v) { return juce::String(juce::roundToInt(v * 100.0)); });

        if (s == "distAmount") k->setTooltip("How hard the DIST drives, 0 to 127 as ReBirth's: it starts at 70.");
        if (s == "distShape")  k->setTooltip("The DIST's curve, 0 to 127 as ReBirth's: 0 a hard clip, as ReBirth 1.5's, "
                                             "and up from there ever further round its waveshaper.");

        if (s == "reverbDecay") k->setTooltip("How long the REVERB rings: a small room to a long hall. "
                                              "Each machine's REVERB knob sends it in.");
        if (s == "reverbTone")  k->setTooltip("The REVERB's colour: dark, the highs dying first, to bright.");
        if (s == "reverbPre")   k->setTooltip("How long before the REVERB starts, so the sound itself comes through first.");
    }
    addAndMakeVisible(*c);
    owned.push_back(std::move(c));
    return owned.back().get();
}

Pad* EffectsBar::toggle(const char* id, const char* text, const char* tip)
{
    auto pad = std::make_unique<Pad>(text);
    const int i = rack.fx.indexOf(id);
    auto* p = pad.get();
    p->setTooltip(tip);
    p->setLedColour(colours::ledGreen);
    p->getProperties().set("width", juce::String(text).length() > 1 ? 64 : 34);
    p->onPress = [this, i, p]
    {
        rack.fx.set(i, rack.fx.get(i) > 0.5f ? 0.0f : 1.0f);
        ControlHooks::move(&rack.fx, i, rack.fx.get(i));
        p->setLit(rack.fx.get(i) > 0.5f);
    };
    toggles.emplace_back(p, i);
    addAndMakeVisible(*p);
    owned.push_back(std::move(pad));
    return p;
}

void EffectsBar::tick()
{
    pcfDisplay.tick();
    pcfPattern->repaint();
    delaySteps->repaint();
}

void EffectsBar::follow()
{
    for (auto& c : owned) refreshControl(*c);
    for (auto& [pad, i] : toggles) pad->setLit(rack.fx.get(i) > 0.5f);
    if (pcfPattern != nullptr) pcfPattern->repaint();
    if (delaySteps != nullptr) delaySteps->repaint();
    refreshDynamicControls();
}

void EffectsBar::refresh()
{
    for (auto& c : owned) refreshControl(*c);
    for (auto& [pad, i] : toggles) pad->setLit(rack.fx.get(i) > 0.5f);
    pcfDisplay.tick();
    refreshDynamicControls();
    repaint();
}

void EffectsBar::resized()
{
    auto r = getLocalBounds();

    int total = 0;
    for (auto& u : units) total += u.width;
    const int gap = 6;
    const float scale = (float) (r.getWidth() - gap * ((int) units.size() - 1)) / (float) total;

    for (auto& u : units)
    {
        u.area = r.removeFromLeft(juce::roundToInt((float) u.width * scale));
        r.removeFromLeft(gap);

        auto inner = u.area.reduced(8, 6);
        auto header = inner.removeFromTop(18);
        if (juce::String(u.name) == "REVERB") reverbHeader->setBounds(header.withWidth(100).reduced(0, 1));
        const int y = inner.getY(), h = inner.getHeight();

        // a readout, a toggle or the pattern take their own widths; the knobs share the rest
        int x = inner.getX();
        for (auto* p : u.parts)
        {
            if (p == pcfPattern.get() || p == delaySteps.get())
            {
                p->setBounds(x, y + 14, 40, 30);
                x += 46;
            }
            else if (p == &pcfDisplay)
            {
                p->setBounds(x, y + 6, 120, h - 12);
                x += 128;
            }
            else if (dynamic_cast<Pad*>(p) != nullptr)
            {
                const int w = (int) p->getProperties()["width"];
                p->setBounds(x, y + 14, w, 28);
                x += w + 6;
            }
            else
            {
                p->setBounds(x, y, 44, h);
                x += 46;
            }
        }
        if (juce::String(u.name) == "COMP")
            for (auto* part : u.parts) if (auto* pad = dynamic_cast<Pad*>(part)) pad->setBounds(header.withTrimmedLeft(64).withWidth(26).reduced(0, 1));
    }
}

void EffectsBar::paint(juce::Graphics& g)
{
    for (const auto& u : units)
    {
        theme.drawFace(g, u.area);

        auto tag = u.area.reduced(8, 6).removeFromTop(15).withWidth(juce::String(u.name) == "REVERB" ? 100 : 60);
        if (juce::String(u.name) == "REVERB")
        {
            continue;
        }
        g.setColour(colours::mixerEdge);
        g.fillRoundedRectangle(tag.toFloat(), 2.0f);
        g.setColour(colours::light);
        g.setFont(fonts::bold(10.5f));
        g.drawText(u.name, tag, juce::Justification::centred);


        if (juce::String(u.name) == "PCF" || juce::String(u.name) == "DELAY")
        {
            const auto* led = juce::String(u.name) == "PCF" ? (juce::Component*) pcfPattern.get() : delaySteps.get();
            g.setColour(colours::light.withAlpha(0.75f));
            g.setFont(fonts::bold(9.0f));
            g.drawText(juce::String(u.name) == "PCF" ? "PATTERN" : "STEPS",
                       led->getBounds().withY(led->getY() - 13).withHeight(12).withWidth(60), juce::Justification::centredLeft);
        }
    }
}
