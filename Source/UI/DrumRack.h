// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Widgets.h"
#include "RackAutomationLane.h"

#include <bitset>

// Apply one fixed paint state across an inclusive run of drum steps. Shared by the
// 808/909 Rack interaction and its deterministic tests.
int paintDrumStepRange(rebirth1000::DrumPattern&, int row, int firstStep, int lastStep, bool on);

//
// A drum machine's strip: its knobs in a column per instrument, as on the hardware, then
// the instrument select and the sixteen step keys - pick an instrument, or AC for the
// accents, and the keys show and set its steps. An instrument with steps written has a
// bright edge. The knobs fold away, for once the sounds are set: the steps stay.
//
class DrumRack final : public juce::Component
{
public:
    PatternPanel& patternPanel() { return patterns; }
    void selectAutomationParameter(const std::string& id, bool clear);
    bool hasAutomation(const std::string& id) const { return automation.parameterAutomated(id); }
    // a column of the panel: its name under it, and the ids of its knobs, top to bottom
    struct ColumnSpec { const char* label; std::vector<const char*> ids; };

    // an instrument on the select row
    struct VoiceSpec { const char* code; const char* name; int column; };

    // the colours along the step keys, and under each column - the 808's red to white
    struct Palette
    {
        std::function<juce::Colour(int step)> stepFace;
        juce::Colour stepInk, selectFace, selectInk;
        std::function<juce::Colour(int column, int columns)> band;
        juce::Colour bandInk, ledColour, ledOffColour, markedColour;
    };

    template <class Machine>
    DrumRack(Machine& m, rebirth1000::Channel& channel, std::function<bool()> playing, const Theme& t,
             std::vector<ColumnSpec> layout, std::vector<VoiceSpec> voiceList, Palette palette,
             rebirth1000::Rack& rack, int owner)
        : DrumRack(m.track, m.effects, channel, std::move(playing), t, std::move(voiceList), std::move(palette), rack, owner)
    {
        for (const auto& spec : layout)
        {
            Column col { spec.label, {}, {} };
            for (const char* id : spec.ids)
            {
                const int i = m.knobs.indexOf(id);
                jassert(i >= 0);
                controls.push_back(makeControl(m.knobs, i, theme));
                addAndMakeVisible(*controls.back());
                col.controls.push_back(controls.back().get());
            }
            maxKnobs = juce::jmax(maxKnobs, (int) col.controls.size());
            columns.push_back(std::move(col));
        }
        configureFlSwitches();
    }

    void tick(bool blinkPhase);
    void refresh();
    void follow();   // the knobs and switches read back, as the song's automation moves them
    int preferredHeight() const;

    void setFolded(bool);
    bool isFolded() const { return ! fold.isOpen(); }
    std::function<void()> onFold;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    DrumRack(rebirth1000::Track<rebirth1000::DrumPattern>&, rebirth1000::DrumEffects&, rebirth1000::Channel&, std::function<bool()> playing,
             const Theme&, std::vector<VoiceSpec>, Palette, rebirth1000::Rack&, int owner);

    static constexpr int sendHeight = 36;
    struct Column
    {
        const char* label;
        std::vector<juce::Component*> controls;
        juce::Rectangle<int> area;
        std::unique_ptr<Pad> fl;
        std::unique_ptr<Knob> send, rvb;
        int activeVoice = -1;
    };

    static constexpr int knobHeight = 50, labelHeight = 24;

    void showRow();
    void selectVoice(int pad);
    void selectMaster();
    void updateAutomationContext(int voice);
    void configureFlSwitches();
    void refreshFlSwitches();
    int rowOfPad(int pad) const;
    int stepOf(const juce::Component*) const;
    void applyPaintedSteps(float fromX, float toX);
    void finishPainting();

    rebirth1000::Track<rebirth1000::DrumPattern>& track;
    rebirth1000::Rack& rack;
    const int owner;
    rebirth1000::DrumEffects& drumEffects;
    std::function<bool()> playing;
    Theme theme;
    Palette palette;

    PatternPanel patterns;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<Column> columns;
    int maxKnobs = 1;
    FoldBar fold;

    std::vector<VoiceSpec> voiceList;
    std::vector<std::unique_ptr<Pad>> voices;   // AC first, then the instruments
    Pad master { "MASTER" };
    Pad steps[rebirth1000::stepsPerPattern];
    RackAutomationLane automation;
    int row = 0;                                  // the pattern row the keys show
    int automationVoice = -2;                     // -2 accent, -1 master, otherwise voice

    bool painting = false, paintOn = false;
    int paintPattern = -1, paintRow = -1;
    float paintLastX = 0.0f;
    std::function<void()> finishSteps;
    std::vector<std::unique_ptr<Pad>> mutes;
    std::bitset<rebirth1000::stepsPerPattern> paintedSteps;

    MixerStrip strip;
    juce::Rectangle<int> face;
};
