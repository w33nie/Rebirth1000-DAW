// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Widgets.h"

class DebirthProcessor;

// The project's visual master scale. It filters note rows only; choosing one never edits MIDI.
class ScaleSelector final : public juce::Component
{
public:
    explicit ScaleSelector(DebirthProcessor&);

    void refresh();
    void resized() override;

private:
    void showMenu(bool root);

    DebirthProcessor& processor;
    Pad rootButton, button;
};
