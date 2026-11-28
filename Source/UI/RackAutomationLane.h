// Rebirth1000 - pattern-relative Rack automation editor.
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Widgets.h"
#include <juce_gui_basics/juce_gui_basics.h>

class RackAutomationLane final : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int laneHeight = 62;
    static constexpr int selectorHeight = 24;
    static constexpr int melodicHeight = laneHeight;
    static constexpr int drumHeight = laneHeight + 4 + selectorHeight;

    RackAutomationLane(rebirth1000::Rack&, rebirth1000::TrackBase&, int owner, bool selectorBelow, int labelWidth = 40);

    void layoutInRow(juce::Rectangle<int> laneBounds, juce::Rectangle<int> patternColumn);
    int sequenceLength() const;
    void setSequenceLength(int);
    int playingStep() const;
    void refresh();
    void setParameterFilter(std::vector<int>);
    void selectParameter(const std::string&);
    void clearSelectedParameter();
    bool parameterAutomated(const std::string&) const;
    std::function<void()> onAutomationChanged;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> selectorBounds() const;
    juce::Rectangle<float> graphBounds() const;
    void showParameterMenu();
    void showClearMenu(int step, juce::Point<int> screen);
    void clearStep(int step);
    std::vector<int> availableParameters() const;
    int selectedIndex() const;
    rebirth1000::PatternBase& pattern() const;
    rebirth1000::AutoLane* lane();
    const rebirth1000::AutoLane* lane() const;
    float valueAt(float y) const;
    int stepAt(float x) const;
    void publish();
    void putStep(int step, float value);
    void clearAll();

    rebirth1000::Rack& rack;
    rebirth1000::TrackBase& track;
    const int owner;
    const bool below;
    const int labelWidth;
    std::vector<int> parameterFilter;
    std::string parameter;
    int lastPaintedStep = -1;
    std::vector<rebirth1000::AutoLane> beforeGesture;
    int gesturePattern = -1;
    int insertedPattern = -1, insertedStep = -1;
    std::string insertedParameter;
    uint64_t insertedEdit = 0;
    int gridLeft = 0, panelWidth = 0;
    int shownLength = 0;
    LedNumber lengthControl;
    int lengthPattern = -1;
    std::string lengthParameter;
    std::vector<rebirth1000::AutoLane> beforeLength;
    int shownPattern = -1;
    float shownBase = 0;
    int shownPosition = -2;
};
