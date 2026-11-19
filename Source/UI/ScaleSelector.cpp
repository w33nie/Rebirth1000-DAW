// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "ScaleSelector.h"

#include "Processor.h"

using namespace debirth;

ScaleSelector::ScaleSelector(DebirthProcessor& p) : processor(p)
{
    button.setShowsLed(false);
    button.setTooltip("Master Key/Scale: Scale Lock filters melodic note grids to these notes. "
                      "Changing it never changes or removes MIDI notes.");
    button.onPress = [this] { showMenu(); };
    addAndMakeVisible(button);
    refresh();
}

void ScaleSelector::refresh()
{
    button.setText(juce::String(pitchClassName(processor.masterRoot())) + " "
                   + scaleDefinition(processor.masterScale()).name + "  v");
}

void ScaleSelector::showMenu()
{
    juce::PopupMenu roots, scales, menu;
    for (int root = 0; root < 12; ++root)
        roots.addItem(100 + root, pitchClassName(root), true, root == processor.masterRoot());
    for (int scale = 0; scale < scaleTypeCount; ++scale)
        scales.addItem(200 + scale, scaleDefinition((ScaleType) scale).name, true,
                       scale == (int) processor.masterScale());
    menu.addSubMenu("Root note", roots);
    menu.addSubMenu("Scale", scales);

    juce::Component::SafePointer<ScaleSelector> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&button), [safe] (int choice)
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
    button.setBounds(getLocalBounds());
}
