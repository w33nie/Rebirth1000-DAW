// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "ArrangeState.h"

#include <array>

namespace arrange
{

// True only when this stable parameter id has actual stored automation points.
// Kept separate from the menu drawing so loaded, recorded and hand-drawn data all
// use the same test.
bool hasAutomation(const std::vector<rebirth1000::AutoLane>&, const std::string& param);

//
// The tracks down the left of the Arrange window, as Cubase listed them - one for each
// machine in the rack, in its order: a colour, an activity light, the name, the machine it
// plays, RACK to go and turn that machine's knobs, and its M (mute), S (solo) and SH
// (shuffle) switches. Click to pick a track; double-click the name to show its rack unit;
// right-click to rename it or use the rest.
//
class TrackList final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit TrackList(State&);

    // Normally absent, so a right-click opens the real menu. Tests may intercept the
    // request to verify which row it belongs to without displaying a modal popup.
    std::function<void(int)> onTrackMenu;

    // which machines are sounding, for the activity lights
    void setActivity(const std::array<bool, rebirth1000::Rack::channels>&);

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void rename(int track);

private:
    enum class Hit { None, Colour, Name, Machine, Mute, Solo, Shuffle, Rack, Fx, Shown };

    int rowAt(int y) const;
    juce::Rectangle<int> rowBounds(int row) const;
    juce::Rectangle<int> switchBounds(int row, int which) const;   // 0 M, 1 S, 2 SH, 3 RACK
    Hit hitAt(juce::Point<int>, int& row) const;
    void openTrackMenu(int row);
    void menu(int row);
    void fxMenu();
    void paintBadge(juce::Graphics&, juce::Rectangle<int> row) const;
    void paintSelector(juce::Graphics&, int row, int owner, const std::vector<rebirth1000::AutoLane>&) const;
    void automationMenu(int row);
    juce::String controlName(int owner, const std::string& param) const;
    juce::Rectangle<int> nameBounds(juce::Rectangle<int> row) const;
    juce::Rectangle<int> selectorBounds(int row) const;

    State& state;
    std::array<bool, rebirth1000::Rack::channels> active {};
};

} // namespace arrange
