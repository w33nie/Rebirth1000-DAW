// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "ArrangeState.h"

namespace arrange
{

// Add notes at every grid position crossed, in either direction. Existing notes at the
// same pitch are left untouched and block any new note that would overlap them.
int paintMidiNotes(std::vector<rebirth1000::Note>& notes, int fromTick, int toTick, int grid,
                   int pitch, int length, int velocity);

//
// A part opened for editing, as Cubase opened one from the Arrange window:
//
//   KEY EDIT   for the 303, the 101 and the 950 - a row a semitone, the keys down the side
//              (the 950's named by the samples its programme plays); notes drawn with the
//              pencil, moved and stretched with the arrow; a 303 note that overlaps the next
//              slides into it, and is drawn joined to it
//   DRUM EDIT  for the 808 and the 909 - a row an instrument, from the drum map; click or
//              drag the brush to paint hits on the grid, with Alt for accented new hits
//
// Both have a velocity lane along the bottom - drag across it to draw the velocities - and
// Q, the grid notes are drawn and quantized to. Every gesture is one undo.
//
class PartEditor final : public juce::Component, private juce::ScrollBar::Listener
{
public:
    PartEditor(State&, PartRef);
    ~PartEditor() override;

    std::function<void()> onClose;

    bool isOpenOn(PartRef r) const { return r == ref; }
    bool stillValid() const;

    void tick();                                  // from the panel's timer
    bool perform(shortcuts::Action);
    bool toolButtonLit(int tool) const;
    Pad::Icon toolButtonIcon(int tool) const;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    enum class Drag { None, Move, Copy, Resize, Erase, Paint, Box, Velocity };

    // the rows: a semitone each in KEY EDIT, top note first; an instrument each in DRUM EDIT
    int rows() const;
    int rowHeight() const { return drums ? 22 : 11; }
    int pitchOfRow(int row) const;
    int rowOfPitch(int pitch) const;               // -1 if no row plays it
    juce::String rowLabel(int row) const;
    void rebuildPitchRows(bool preserveScroll);
    bool pitchVisible(int pitch) const { return rowOfPitch(pitch) >= 0; }

    juce::Rectangle<int> grid() const;             // where the notes are drawn
    juce::Rectangle<int> velocityLane() const;
    // the part's first tick sits a little in from the edge, so a hit on it shows whole
    static constexpr float inset = 8.0f;
    float xOf(double tick) const  { return (float) grid().getX() + inset + (float) ((tick - scrollTick) * pxPerTick); }
    double tickAt(float x) const  { return (x - (float) grid().getX() - inset) / pxPerTick + scrollTick; }
    float yOfRow(int row) const   { return (float) (grid().getY() + row * rowHeight() - scrollY); }
    int rowAt(float y) const;
    juce::Rectangle<float> noteBounds(const rebirth1000::Note&) const;
    int noteAt(juce::Point<float>) const;          // the index of the note there, or -1
    bool onRightEdge(juce::Point<float>, int note) const;

    int quantum() const;
    int snap(double tick) const;
    int paintTickAt(float x) const;
    void paintTo(float x);

    void load();                                   // the part's notes, from the song
    void commit();                                 // and back, as one undo
    void duplicateNotes(const std::vector<rebirth1000::Note>& source, const std::set<int>& selected,
                        int tickDelta, int pitchDelta);
    void quantize();
    void deleteSelected();
    void chooseTool(int requested);
    void refreshToolButtons();
    void update();

    void scrollBarMoved(juce::ScrollBar*, double) override;

    State& state;
    PartRef ref;
    bool drums = false;
    int machine = 0;
    juce::Colour colour;
    std::vector<int> pitchRows;
    uint32_t shownScaleRevision = 0;

    std::vector<rebirth1000::Note> notes;              // the part's, as being edited
    std::set<int> picked;
    int partLength = rebirth1000::ticksPerBar;
    int seenVersion = -1;

    double pxPerTick = 0.5, scrollTick = 0.0;
    int scrollY = 0;

    Drag drag = Drag::None;
    juce::Point<float> downAt, lastErase;
    float lastX = 0.0f;                            // the velocity lane: where the last drag was
    std::set<int> copySelection;
    int dragNote = -1;
    int paintPitch = -1, paintLastTick = -1, paintLength = 1, paintVelocity = 100;
    std::vector<rebirth1000::Note> before;             // the notes as the drag found them
    juce::Rectangle<float> box;

    Pad back { "< ARRANGE" }, tools[2], qPad, quantizeButton { "QUANTIZE" }, zoomOut { "-" }, zoomIn { "+" };
    ScaleLockButton scaleLock;
    juce::ScrollBar hBar { false }, vBar { true };
    juce::Rectangle<int> header;
};

} // namespace arrange
