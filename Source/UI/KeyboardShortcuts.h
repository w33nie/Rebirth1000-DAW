// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace shortcuts
{
enum Context { Rack = 1, Arrange = 2, Editor = 4, Song = Arrange | Editor, Everywhere = Rack | Song };
enum class Action
{
    None, TogglePlay, Play, Stop, Record, ToggleRackArrange, Drag, Push,
    PlayCursor, ToStart, Cycle, Undo, Redo, Copy, Paste, Duplicate, CopyPattern, PastePattern,
    SelectAll, Delete, ToggleClipMute,
    CloseEditor, Quantize, Arrow, Pencil, Eraser, Scissors, Glue,
    SoloTrack, MuteTrack, ToggleAutomation, Pattern1, Pattern2, Pattern3, Pattern4,
    Pattern5, Pattern6, Pattern7, Pattern8, BankA, BankB, BankC, BankD
};
struct Binding
{
    Action action;
    juce::String id, name;
    int contexts;
    std::vector<juce::KeyPress> keys;
};

// UI-thread only. Stored separately from songs and audio settings.
class Map
{
public:
    explicit Map(juce::File file = defaultFile());
    static juce::File defaultFile();
    static std::vector<Binding> defaults();
    const std::vector<Binding>& bindings() const { return entries; }
    Action find(const juce::KeyPress&, int context) const;
    juce::String conflict(Action, const juce::KeyPress&) const;
    juce::String assign(Action, const juce::KeyPress&);
    void clear(Action);
    void restoreDefaults() { entries = defaults(); }
    bool save() const;
    bool load();
    bool isDown(Action) const;
    static bool permitsShortcuts(juce::Component* focus, juce::Component* root);
private:
    juce::File settingsFile;
    std::vector<Binding> entries;
};

void showEditor(Map&, juce::Component* parent);
}
