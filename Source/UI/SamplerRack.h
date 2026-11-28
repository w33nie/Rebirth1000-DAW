// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Widgets.h"
#include "RackAutomationLane.h"

//
// The sampler's steps, as a grid of notes two octaves high, any number of them on a step,
// with a row of accents and a row of ties under them. A tied step carries on the notes it
// shares with the step before, rather than striking them again.
//
// The keys the programme answers are lit; a keygroup of one key - a drum, usually - is
// named by its sample.
//
class SampleRoll final : public juce::Component
{
public:
    SampleRoll(rebirth1000::Track<rebirth1000::NotePattern>&, ScaleBinding);

    static constexpr int visibleNotes = 24;
    static constexpr int automationLabelWidth = 92;

    void setSpans(std::vector<rebirth1000::Sampler950::Span>);
    void setLowest(int note);
    int lowest() const { return low; }

    void tick(bool playing);

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr int labelWidth = automationLabelWidth, headerHeight = 12;
    static constexpr int rows = visibleNotes + 2;   // then ACCENT, then TIE

    juce::Rectangle<int> cell(int step, int row) const;
    int stepAt(int x) const;
    int rowAt(int y) const;
    int patternRowOf(int row) const;                // the NotePattern row a screen row shows
    std::vector<int> pitchRows() const;
    void apply(int step, int row);

    rebirth1000::Track<rebirth1000::NotePattern>& track;
    std::vector<rebirth1000::Sampler950::Span> spans;
    int low = 36;
    ScaleBinding scale;
    uint32_t shownScaleRevision = 0;

    bool paintOn = true;
    static constexpr int velocityHeight = 40;
    int velocityPattern = -1;
    rebirth1000::NotePattern::Velocities beforeVelocity {};
    std::function<void()> finishNotes;
    int notePattern = -1;
    int lastStep = -1;
    int shownPosition = -2;
    float wheel = 0;
};

class SamplerRack final : public juce::Component
{
public:
    PatternPanel& patternPanel() { return patterns; }
    void selectAutomationParameter(const std::string& id, bool clear) { automation.selectParameter(id); if (clear) automation.clearSelectedParameter(); }
    bool hasAutomation(const std::string& id) const { return automation.parameterAutomated(id); }
    SamplerRack(rebirth1000::Sampler950&, rebirth1000::Channel&, std::function<bool()> playing, const Theme&, ScaleBinding,
                rebirth1000::Rack&, int owner);

    void tick(bool blinkPhase);
    void refresh();
    void follow();   // the knobs and switches read back, as the song's automation moves them

    // the name, the disk row, the knobs, the fold bar and the roll - or folded, no roll; the
    // bar stays where it is either way
    int preferredHeight() const
    {
        const int top = 8 + 30 + 28 + 8 + 64 + 8 + FoldBar::height;
        return isFolded() ? juce::jmax(foldedMinimum, top + 8)
                          : top + 2 + 12 + 26 * 10 + 40 + 10 + RackAutomationLane::melodicHeight + 4;
    }

    // the step roll folded away, and told of when its bar is clicked - the height changes
    void setFolded(bool);
    bool isFolded() const { return ! fold.isOpen(); }
    std::function<void()> onFold;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void chooseDisk();
    void showDisk();      // the disk and programme have changed: everything that shows them

    rebirth1000::Sampler950& sampler;
    std::function<bool()> playing;
    Theme theme;

    PatternPanel patterns;
    Pad loadDisk { "LOAD DISK" };
    juce::ComboBox programBox;
    Pad octaveDown { "OCT -" }, octaveUp { "OCT +" };
    std::vector<std::unique_ptr<juce::Component>> controls;
    FoldBar fold;
    SampleRoll roll;
    ScaleLockButton scaleLock;
    RackAutomationLane automation;
    MixerStrip strip;

    std::unique_ptr<juce::FileChooser> chooser;
    std::string shownDisk;
    int shownProgram = -2;
    juce::String diskText, message;
    juce::Rectangle<int> face, display;
};
