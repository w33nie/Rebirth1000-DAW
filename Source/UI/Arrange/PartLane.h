// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "ArrangeState.h"

namespace arrange
{

//
// The parts, along each track's lane, played with Cubase's tools:
//
//   ARROW     click to pick (shift for more), drag to move - to another track of the same
//             kind, too - Alt-drag to copy, drag either edge to resize, drag across empty
//             lane to pick by a box; double-click to edit the part
//   PENCIL    drag out a new, empty part - or click for a bar's
//   ERASER    click a part away
//   SCISSORS  cut a part in two where clicked
//   GLUE      join a part to the next on its track
//   MUTE      silence a part, or let it sound again
//
// Right-click for the toolbox, as on the ST, with what can be done to the part or lane
// clicked: insert a pattern from the rack as a part, repeat, rename, delete.
//
class PartLane final : public juce::Component
{
public:
    explicit PartLane(State&);

    std::function<void(PartRef)> onOpenPart;

    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // the edits the keyboard makes, too
    void deleteSelection();
    void copySelection();
    void paste();
    void duplicateSelection() { repeatSelection(1, true); }
    void repeatSelection(int times, bool overwrite = false);
    bool hasAutomationSelection() const { return ! automationSelection.empty(); }
    int selectedAutomationPointCount() const { return (int) automationSelection.size(); }
    void clearAutomationPointSelection() { automationSelection.clear(); repaint(); }

private:
    struct AutoRef { int row, part, tick; std::string param; };
    struct AutoDragPoint { AutoRef ref; int timeline; float value; };
    struct AutoClipboard { std::string param; rebirth1000::AutoLane::Interpolation interpolation; std::vector<rebirth1000::AutoPoint> points; };
    enum class Drag { None, Move, Copy, ResizeLeft, ResizeRight, Draw, Box,
                      AutomationDraw, AutomationMove, AutomationBox };

    int rowAt(float y) const;
    int automationRowAt(float y) const;
    void paintAutomation(juce::Graphics&, int row, int owner, const std::vector<rebirth1000::AutoLane>&) const;
    float rowY(int row) const { return (float) (state.rowTop(row) - state.scrollY); }
    juce::Rectangle<float> automationBounds(int row) const;
    int automationOwner(int row) const;
    const std::vector<rebirth1000::AutoLane>& automationLanes(const rebirth1000::Song&, int row) const;
    std::vector<rebirth1000::AutoLane>& automationLanes(rebirth1000::Song&, int row) const;
    int automationPointAt(int row, juce::Point<float>) const;
    int clipAutomationPointAt(int row, juce::Point<float>, int& part) const;
    rebirth1000::AutoPoint automationPoint(int row, juce::Point<float>) const;
    void updateAutomationDraft(int row, juce::Point<float>);
    void commitAutomationDraft();
    bool automationRefPoint(const AutoRef&, int& timeline, float& value,
                            rebirth1000::AutoLane::Interpolation* = nullptr) const;
    void updateAutomationMove(const juce::MouseEvent&);
    void updateAutomationBox(juce::Rectangle<float>, bool additive);
    juce::Rectangle<float> partBounds(int track, const rebirth1000::Part&) const;
    bool partAt(juce::Point<float>, PartRef&) const;
    bool onLeftEdge(juce::Point<float>, PartRef) const;
    bool onRightEdge(juce::Point<float>, PartRef) const;

    void paintPart(juce::Graphics&, juce::Rectangle<float>, const rebirth1000::Part&, juce::Colour, bool selected, int machine) const;
    void toolbox(const juce::MouseEvent&);
    void insertPattern(int track, int pattern, int at);

    // for a drag: how far, in ticks and tracks, the parts picked have moved
    int dragTicks(const juce::MouseEvent&) const;
    int dragTracks(const juce::MouseEvent&) const;
    int targetTrack(int from, int by) const;

    State& state;
    Drag drag = Drag::None;
    PartRef anchor { -1, -1 };
    juce::Point<float> downAt;
    int drawTrack = -1, drawFrom = 0, drawTo = 0;
    int resizeTo = 0;
    juce::Rectangle<float> box;
    int automationRow = -1, automationPointIndex = -1;
    int automationPart = -1;
    std::string automationParam;
    std::vector<rebirth1000::AutoPoint> automationOriginal, automationDraft;
    rebirth1000::AutoPoint lastPaint { -1, 0 };
    bool paintStepped = false;
    void previewAutomation(std::vector<rebirth1000::AutoLane>&, int row, int part) const;
    std::vector<AutoRef> automationSelection;
    std::vector<AutoRef> automationSelectionBeforeBox;
    std::vector<AutoDragPoint> automationDragPoints;
    int automationMoveTicks = 0;
    float automationMoveValue = 0.0f;

    // what COPY took, as parts with the track they came from
    static std::vector<std::pair<int, rebirth1000::Part>> clipboard;
    static AutoClipboard automationClipboard;
};

} // namespace arrange
