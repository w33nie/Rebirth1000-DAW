// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "ArrangeState.h"

namespace arrange
{

//
// The compact transport along the bottom of the Arrange window: position, the left and
// right locators, CYCLE, and whether the window follows the song as it plays. The global
// transport above owns start/play/stop, SONG mode and tempo.
//
// The keys are the ST's numeric keypad's: Enter plays from the cursor, . goes back to the
// start, / turns the cycle on and off. The space bar plays and stops anywhere.
//
class ArrangeTransport final : public juce::Component
{
public:
    explicit ArrangeTransport(State&);

    void tick();
    void paint(juce::Graphics&) override;
    void resized() override;

    void toStart();
    void playFromCursor();
    void toggleCycle();

private:
    void moveLocator(bool right, int bars);

    State& state;
    Pad cycle { "CYCLE" }, follow { "FOLLOW" };
    LedText pos, left, right;
};

} // namespace arrange
