// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "EffectsBar.h"

#include <algorithm>
#include <cmath>

using namespace rebirth1000;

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
    flTarget = target.get(); flTarget->setShowsLed(false); flTarget->setTooltip("Choose which 808 or 909 the FLANGER knobs edit.");
    flTarget->getProperties().set("width", 42); flTarget->onPress = [this] { chooseFlangerTarget(); };
    addAndMakeVisible(*flTarget); owned.push_back(std::move(target));

    auto header = std::make_unique<Pad>("REVERB");
    reverbHeader = header.get(); reverbHeader->setShowsLed(false);
    reverbHeader->setTextHeight(9.f);
    reverbHeader->setCentredText(true);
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
    const int sendStepIndex = fx.indexOf("sendSteps");
    sendSteps = std::make_unique<LedNumber>(1, stepsPerPattern, 3, 2,
        [&fx, sendStepIndex] { return (int) fx.get(sendStepIndex); },
        [&fx, sendStepIndex](int value) { fx.set(sendStepIndex, (float)value); ControlHooks::move(&fx, sendStepIndex, (float)value); });
    addAndMakeVisible(*sendSteps);

    compMaster = toggle("compMaster", "", "Enable the master COMP while preserving its settings.");
    units = {
        { "DIST", { control("distAmount"), control("distShape") }, {}, 0 },
        { "PCF",  { pcfPattern.get(), &pcfDisplay, control("pcfFreq"), control("pcfQ"), control("pcfAmount"),
                    control("pcfDecay"), control("pcfMode") }, {}, 0 },
        { "DELAY", { delaySteps.get(), toggle("delayTriplet", "3", "Triplet: two thirds of the steps."),
                     control("delayFeedback"), control("delayPan") }, {}, 0 },
        { "REVERB", { reverbDecay, reverbMiddle, reverbPre }, {}, 0 },
        { "FLANGER", { flTarget, flDepth, flSpeed }, {}, 0 },
        { "DLY SEND", {sendSteps.get(), toggle("sendTriplet", "3", "Triplet drum delay time"),
                       control("sendFeedback"), control("sendPan"), control("sendToSpring")}, {}, 0 },
        { "SEND SPRING REVERB", {control("sendSpringDecay"), control("sendSpringTension"), control("sendSpringPre"),
              control("sendSpringHPF"), control("sendSpringRes"), control("sendSpringRate"),
              toggle("sendSpringLFO", "LFO", "Smooth random spring input cutoff modulation")}, {}, 0 },
        { "COMP", { control("compRatio"), control("compThreshold"), compMaster }, {}, 0 },
    };
    refreshDynamicControls();
}

DrumEffects* EffectsBar::selectedDrumEffects()
{
    switch (flangerMachine)
    {
        case Rack::M808: return &rack.drum808.effects;
        case Rack::M909: return &rack.drum909.effects;
        case Rack::M808 + Rack::types: return &rack.drum808b.effects;
        case Rack::M909 + Rack::types: return &rack.drum909b.effects;
        default: return nullptr;
    }
}

void EffectsBar::chooseFlangerTarget()
{
    juce::PopupMenu menu;
    const int machines[] = { Rack::M808, Rack::M909, Rack::M808 + Rack::types, Rack::M909 + Rack::types };
    for (int i = 0; i < 4; ++i)
        menu.addItem(i + 1, juce::String(i % 2 == 0 ? "808" : "909") + (i >= 2 ? " 2" : ""),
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
    reverbHeader->setSize(juce::GlyphArrangement::getStringWidthInt(fonts::bold(9.f), spring ? "SPRING REVERB" : "REVERB") + 12,
                          reverbHeader->getHeight());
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
        if (s.startsWith("send")) k->useCompactLegend();
        if (s == "compRatio")          k->setValueText([] (double v) { return juce::String(v, 1) + ":1"; });
        else if (s == "compThreshold") k->setValueText([] (double v) { return juce::String(v, 1) + " dB"; });
        else if (s == "reverbPre" || s == "sendSpringPre")     k->setValueText([] (double v)
        {
            return juce::String(juce::roundToInt(v * Reverb::maxPreDelay * 1000.0)) + " ms";
        });
        else if (s == "sendSpringHPF") k->setValueText([](double v) { return v == 0 ? juce::String("OFF") : juce::String(SpringSendInput::cutoffHz((float)v), 0) + " Hz"; });
        else if (s == "sendSpringRate") k->setValueText([](double v) { return juce::String(SpringSendInput::rateHz((float)v), 2) + " Hz"; });
        else if (s == "delayPan" || s == "sendPan")      k->setValueText([] (double v)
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
        if (std::strcmp(rack.fx.control(i).id, "sendSpringLFO") == 0) ControlHooks::select(&rack.fx, i, false);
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
    sendSteps->repaint();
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
    constexpr int boxGap = 5;
    constexpr int padX = 5;
    constexpr int padY = 6;
    constexpr int headerHeight = 18;
    constexpr int controlGap = 4;
    constexpr int knobWidth = 44;
    constexpr int delayDigitsWidth = 30;
    constexpr int switchWidth = 52;

    auto partWidth = [&] (juce::Component* p)
    {
        if (p == flTarget || p == compMaster) return 0; // header controls
        if (p == pcfPattern.get() || p == delaySteps.get()) return 40;
        if (p == &pcfDisplay) return 96;
        if (dynamic_cast<Switch*>(p) != nullptr) return switchWidth;
        if (dynamic_cast<Pad*>(p) != nullptr) return (int) p->getProperties()["width"];
        return knobWidth;
    };
    auto naturalWidth = [&] (const Unit& u)
    {
        int content = 0, count = 0;
        for (auto* p : u.parts)
            if (const int w = partWidth(p); w > 0) { content += w; ++count; }
        if (count > 1) content += controlGap * (count - 1);
        int header = 60;
        const juce::String name(u.name);
        if (name == "DELAY") return 2 * padX + delayDigitsWidth + 2 * (controlGap + knobWidth);
        if (name == "DLY SEND") return 2 * padX + delayDigitsWidth + 2 * (2 + 30);
        if (name == "SEND SPRING REVERB") return 2 * padX + 3 * 32 + 2 * controlGap;
        if (name == "REVERB") header = 100;
        else if (name == "FLANGER") header = juce::GlyphArrangement::getStringWidthInt(fonts::bold(9.f), name) + 12 + 42;
        else if (name == "COMP") header = 60 + 4 + 26;
        return 2 * padX + juce::jmax(content, header);
    };

    auto r = getLocalBounds();

    for (auto& u : units)
    {
        u.width = naturalWidth(u);
        u.area = r.removeFromLeft(juce::jmin(u.width, r.getWidth()));
        r.removeFromLeft(boxGap);

        auto inner = u.area.reduced(padX, padY);
        auto header = inner.removeFromTop(headerHeight);
        const juce::String name(u.name);
        if (name == "REVERB") reverbHeader->setBounds(header.withWidth(reverbHeader->getWidth()));
        else if (name == "FLANGER") flTarget->setBounds(header.withTrimmedLeft(juce::GlyphArrangement::getStringWidthInt(fonts::bold(9.f), name) + 12).withWidth(42));
        else if (name == "COMP") compMaster->setBounds(header.withTrimmedLeft(juce::GlyphArrangement::getStringWidthInt(fonts::bold(9.f), name) + 12).withWidth(26));
        const int y = inner.getY(), h = inner.getHeight();

        if (name == "DELAY" || name == "DLY SEND")
        {
            auto steps = inner.removeFromLeft(delayDigitsWidth);
            u.parts[0]->setBounds(steps.getX(), y + 12, delayDigitsWidth, 23);
            u.parts[1]->setBounds(steps.getX(), y + 38, 26, 18);
            inner.removeFromLeft(name == "DLY SEND" ? 2 : controlGap);
            if (name == "DLY SEND")
            {
                auto pair = inner.removeFromLeft(30);
                u.parts[2]->setBounds(pair.removeFromTop(h / 2));
                u.parts[3]->setBounds(pair);
                u.parts[4]->setBounds(inner);
                continue;
            }
            else
            {
                u.parts[2]->setBounds(inner.removeFromLeft(knobWidth));
                inner.removeFromLeft(controlGap);
            }
            u.parts[3]->setBounds(inner);
            continue;
        }
        if (name == "SEND SPRING REVERB")
        {
            u.parts[6]->setBounds(header.removeFromRight(46));
            auto upper = inner.removeFromTop(h / 2);
            for (int col = 0; col < 3; ++col)
            {
                u.parts[col]->setBounds(upper.removeFromLeft(32));
                u.parts[col + 3]->setBounds(inner.removeFromLeft(32));
                upper.removeFromLeft(controlGap);
                inner.removeFromLeft(controlGap);
            }
            continue;
        }
        int x = inner.getX();
        for (auto* p : u.parts)
        {
            int w = partWidth(p);
            if (w == 0) continue;
            if (p == pcfPattern.get() || p == delaySteps.get())
                p->setBounds(x, y + 14, w, 30);
            else if (p == &pcfDisplay)
                p->setBounds(x, y + 6, w, h - 12);
            else if (dynamic_cast<Pad*>(p) != nullptr)
                p->setBounds(x, y + 14, w, 28);
            else
                p->setBounds(x, y, w, h);
            x += w + controlGap;
        }
    }
}

void EffectsBar::paint(juce::Graphics& g)
{
    for (const auto& u : units)
    {
        if (juce::String(u.name) == "SEND SPRING REVERB" || juce::String(u.name) == "FLANGER" || juce::String(u.name) == "DLY SEND")
        {
            g.setColour(juce::Colour(0xff263a32));
            g.fillRoundedRectangle(u.area.reduced(2).toFloat(), 3.0f);
        }
        else
            theme.drawFace(g, u.area);

        const juce::String title = juce::String(u.name) == "DLY SEND" ? "DELAY"
                                 : juce::String(u.name) == "SEND SPRING REVERB" ? "SPRING" : u.name;
        auto tag = u.area.reduced(8, 6).removeFromTop(18).withWidth(juce::roundToInt(juce::GlyphArrangement::getStringWidth(fonts::bold(9.f), title)) + 8);
        if (juce::String(u.name) == "REVERB")
        {
            continue;
        }
        g.setColour(colours::mixerEdge);
        g.fillRoundedRectangle(tag.toFloat(), 2.0f);
        g.setColour(colours::light);
        g.setFont(fonts::bold(9.f));
        g.drawText(title, tag, juce::Justification::centred);


        if (juce::String(u.name) == "PCF" || juce::String(u.name) == "DELAY" || juce::String(u.name) == "DLY SEND")
        {
            const auto* led = u.parts.front();
            g.setColour(colours::light.withAlpha(0.75f));
            g.setFont(fonts::bold(9.0f));
            g.drawText(juce::String(u.name) == "PCF" ? "PATTERN" : "STEPS",
                       led->getBounds().withY(led->getY() - 13).withHeight(12).withWidth(60), juce::Justification::centredLeft);
        }
    }
}

juce::Rectangle<int> EffectsBar::panelBounds(Group group) const
{
    juce::Rectangle<int> bounds;
    for (const auto& unit : units)
    {
        const juce::String name(unit.name);
        const auto owner = (name == "DLY SEND" || name == "SEND SPRING REVERB" || name == "FLANGER") ? Group::send
                         : name == "COMP" ? Group::masterRight : Group::masterLeft;
        if (owner == group)
            bounds = bounds.getUnion(unit.area);
    }
    return bounds;
}

bool EffectsBar::layoutIsContained() const
{
    for (const auto& unit : units)
        for (auto* part : unit.parts)
            if (part != nullptr && ! unit.area.contains(part->getBounds())) return false;
    return true;
}

bool EffectsBar::headerControlsAligned() const
{
    if (flTarget == nullptr || compMaster == nullptr) return false;
    const auto fl = std::find_if(units.begin(), units.end(), [] (const Unit& u) { return juce::String(u.name) == "FLANGER"; });
    const auto comp = std::find_if(units.begin(), units.end(), [] (const Unit& u) { return juce::String(u.name) == "COMP"; });
    if (fl == units.end() || comp == units.end()) return false;
    const int flHeaderY = fl->area.getY() + 6, compHeaderY = comp->area.getY() + 6;
    return flTarget->getY() == flHeaderY && compMaster->getY() == compHeaderY
        && flTarget->getHeight() == 18 && compMaster->getHeight() == 18;
}
