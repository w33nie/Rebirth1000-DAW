// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Widgets.h"
#include "RackAutomationLane.h"

//
// A mono line's steps, as a piano roll: a column a step, a row a note from C to the C above,
// and under them the switches each step has - UP and DOWN an octave, ACCENT if the synth has
// one, and SLIDE.
//
// Click a cell to put that note on that step, or click the note there (or right-click) to
// make it a rest; drag along to keep going. Steps past the pattern's length are shaded, and
// kept.
//
class NoteRoll final : public juce::Component
{
public:
    NoteRoll(rebirth1000::Track<rebirth1000::BassPattern>&, bool hasAccent, int rootNote, ScaleBinding);

    bool tick(bool playing);   // true when a scale change altered its row count
    int rowCount() const;
    int totalRows() const { return rows(); }

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    enum class Kind { Note, Up, Down, Accent, Slide };

    static constexpr int labelWidth = 40, headerHeight = 12;

    std::vector<int> noteRows() const;
    int noteCount() const { return (int) noteRows().size(); }
    int rows() const { return noteCount() + (hasAccent ? 4 : 3); }
    int noteOfRow(int row) const;
    int rowOfNote(int note) const;
    Kind kindOf(int row) const;
    juce::Rectangle<int> cell(int step, int row) const;
    int stepAt(int x) const;
    int rowAt(int y) const;
    void apply(int step, int row);

    rebirth1000::Track<rebirth1000::BassPattern>& track;
    const bool hasAccent;
    const int rootNote;
    ScaleBinding scale;

    // what a drag does to each step it crosses, chosen by the first one
    bool paintOn = true;
    std::function<void()> finishNotes;
    int notePattern = -1;
    int lastStep = -1;
    int shownPosition = -2;
    uint32_t shownScaleRevision = 0;
    int shownRows = 0;
};

//
// A mono synth's strip: its pattern section, its panel with the step roll under the knobs,
// and its mixer channel.
//
// The panel's controls are laid out in rows of sections, each a name over a run of
// controls in the order the machine's table lists them.
//
class MonoRack final : public juce::Component
{
public:
    struct Section { const char* name; int count; };
    using Row = std::vector<Section>;

    template <class Line>
    MonoRack(Line& line, rebirth1000::Channel& channel, std::function<bool()> playing,
             const Theme& t, std::vector<Row> layout, bool hasAccent, ScaleBinding scale,
             rebirth1000::Rack& rack, int owner)
        : MonoRack(line.track, channel, std::move(playing), t, std::move(layout), hasAccent,
                   line.rootNote, std::move(scale), rack, owner)
    {
        patterns.setMonoRoot(line.rootNote);
        for (int i = 0; i < line.knobs.size(); ++i)
        {
            controls.push_back(makeControl(line.knobs, i, theme));
            addAndMakeVisible(*controls.back());
        }
        jassert((int) controls.size() == countOf(rows));
    }

    void tick(bool blinkPhase);
    void refresh();
    void follow();   // the knobs and switches read back, as the song's automation moves them
    int preferredHeight() const;

    // the step roll folded away, and told of when its bar is clicked - the height changes
    void setFolded(bool);
    bool isFolded() const { return ! fold.isOpen(); }
    std::function<void()> onFold;

    void paint(juce::Graphics&) override;
    void resized() override;
    PatternPanel& patternPanel() { return patterns; }
    void selectAutomationParameter(const std::string& id, bool clear) { automation.selectParameter(id); if (clear) automation.clearSelectedParameter(); }
    bool hasAutomation(const std::string& id) const { return automation.parameterAutomated(id); }

private:
    MonoRack(rebirth1000::Track<rebirth1000::BassPattern>&, rebirth1000::Channel&, std::function<bool()> playing,
             const Theme&, std::vector<Row>, bool hasAccent, int rootNote, ScaleBinding,
             rebirth1000::Rack&, int owner);

    static int countOf(const std::vector<Row>&);

    static constexpr int controlWidth = 54, controlHeight = 64, sectionGap = 12, sectionLabel = 13;

    std::function<bool()> playing;
    Theme theme;
    std::vector<Row> rows;

    PatternPanel patterns;
    std::vector<std::unique_ptr<juce::Component>> controls;
    FoldBar fold;
    NoteRoll roll;
    ScaleLockButton scaleLock;
    RackAutomationLane automation;
    MixerStrip strip;

    juce::Rectangle<int> face, titleArea;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> sectionAreas;
};
