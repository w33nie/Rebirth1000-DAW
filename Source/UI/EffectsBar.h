// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Widgets.h"

//
// The PCF's pattern, drawn: a bar a step, as tall as the level the filter is struck at, the
// step playing lit.
//
class PcfDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PcfDisplay(rebirth1000::Rack&);

    void tick();
    void paint(juce::Graphics&) override;

private:
    rebirth1000::Rack& rack;
    int shownPattern = -1, shownStep = -2;
};

//
// The effects units, along under the transport where they are always to hand, as ReBirth
// kept them: DIST, PCF, DELAY and COMP. Which channels go through them is on each channel's
// mixer strip.
//
class EffectsBar final : public juce::Component
{
public:
    int selectedDrum() const { return flangerMachine; }
    explicit EffectsBar(rebirth1000::Rack&);

    void tick();
    void refresh();
    void follow();   // the knobs and switches read back, as the song's automation moves them

    void paint(juce::Graphics&) override;
    void resized() override;
    enum class Group { masterLeft, send, masterRight };
    juce::Rectangle<int> panelBounds(Group) const;
    bool layoutIsContained() const;
    bool headerControlsAligned() const;

private:
    struct Unit
    {
        const char* name;
        std::vector<juce::Component*> parts;
        juce::Rectangle<int> area;
        int width;
    };

    juce::Component* control(const char* id);
    Pad* toggle(const char* id, const char* text, const char* tip);
    rebirth1000::DrumEffects* selectedDrumEffects();
    void chooseFlangerTarget();
    void chooseReverbType();
    void refreshDynamicControls();

    rebirth1000::Rack& rack;
    Theme theme;

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::unique_ptr<LedNumber> pcfPattern, delaySteps, sendSteps;
    Knob *flDepth = nullptr, *flSpeed = nullptr, *reverbDecay = nullptr, *reverbMiddle = nullptr, *reverbPre = nullptr;
    Pad *flTarget = nullptr, *reverbHeader = nullptr, *compMaster = nullptr;
    int flangerMachine = rebirth1000::Rack::M808;
    PcfDisplay pcfDisplay;
    std::vector<Unit> units;
    std::vector<std::pair<Pad*, int>> toggles;   // a pad, and the control it switches
};
