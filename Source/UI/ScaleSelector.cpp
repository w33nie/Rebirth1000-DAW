// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "ScaleSelector.h"

#include "Processor.h"

using namespace rebirth1000;

ScaleSelector::ScaleSelector(RebirthProcessor& p) : processor(p)
{
    rootButton.setShowsLed(false);
    rootButton.setTooltip("Master root note");
    rootButton.onPress = [this] { showMenu(true); };
    addAndMakeVisible(rootButton);
    button.setShowsLed(false);
    button.setTooltip("Master Key/Scale: Scale Lock filters melodic note grids to these notes. "
                      "Changing it never changes or removes MIDI notes.");
    button.onPress = [this] { showMenu(false); };
    addAndMakeVisible(button);
    refresh();
}

void ScaleSelector::refresh()
{
    rootButton.setText(pitchClassName(processor.masterRoot()));
    button.setText(scaleDefinition(processor.masterScale()).name);
}

void ScaleSelector::showMenu(bool chooseRoot)
{
    juce::PopupMenu roots, scales, menu;
    for (int root = 0; root < 12; ++root)
        roots.addItem(100 + root, pitchClassName(root), true, root == processor.masterRoot());
    for (int scale = 0; scale < scaleTypeCount; ++scale)
        scales.addItem(200 + scale, scaleDefinition((ScaleType) scale).name, true,
                       scale == (int) processor.masterScale());
    menu = chooseRoot ? roots : scales;

    juce::Component::SafePointer<ScaleSelector> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(chooseRoot ? &rootButton : &button), [safe] (int choice)
    {
        if (safe == nullptr || choice == 0) return;
        if (choice >= 100 && choice < 112) safe->processor.setMasterRoot(choice - 100);
        if (choice >= 200 && choice < 200 + scaleTypeCount)
            safe->processor.setMasterScale((ScaleType) (choice - 200));
        safe->refresh();
    });
}

void ScaleSelector::resized()
{
    auto area = getLocalBounds();
    rootButton.setBounds(area.removeFromLeft(38));
    area.removeFromLeft(3);
    button.setBounds(area);
}
