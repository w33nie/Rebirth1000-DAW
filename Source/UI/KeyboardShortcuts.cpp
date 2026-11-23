// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.
#include "KeyboardShortcuts.h"
#include <algorithm>

namespace shortcuts
{
namespace
{
juce::KeyPress keyCombination(const juce::KeyPress& key)
{
    // Text characters vary with Caps Lock/layout; mouse buttons aren't shortcut modifiers.
    return { key.getKeyCode(), key.getModifiers().getRawFlags() & juce::ModifierKeys::allKeyboardModifiers, 0 };
}
}

std::vector<Binding> Map::defaults()
{
    using K = juce::KeyPress;
    const int ctrl = juce::ModifierKeys::ctrlModifier;
    auto key = [] (int code, int mods = 0) { return K(code, mods, 0); };
    std::vector<Binding> result {
        { Action::TogglePlay, "togglePlay", "Transport: Play / stop", Everywhere, { key(K::spaceKey) } },
        { Action::Play, "play", "Transport: Play", Everywhere, {} },
        { Action::Stop, "stop", "Transport: Stop", Everywhere, {} },
        { Action::Record, "record", "Transport: Toggle recording", Everywhere, {} },
        { Action::ToggleRackArrange, "toggleRackArrange", "View: Toggle Rack / Arrange", Everywhere, { key(K::tabKey) } },
        { Action::Drag, "drag", "Transport: Drag (hold)", Everywhere, { key(K::leftKey) } },
        { Action::Push, "push", "Transport: Push (hold)", Everywhere, { key(K::rightKey) } },
        { Action::PlayCursor, "playCursor", "Song: Play from cursor", Song, { key(K::returnKey) } },
        { Action::ToStart, "toStart", "Song: Return to start", Song, { key(K::numberPadDecimalPoint) } },
        { Action::Cycle, "cycle", "Song: Toggle cycle", Song, { key(K::numberPadDivide) } },
        { Action::Undo, "undo", "Edit: Undo", Everywhere, { key('Z', ctrl) } },
        { Action::Redo, "redo", "Edit: Redo", Everywhere, { key('Y', ctrl) } },
        { Action::Duplicate, "duplicate", "Edit: Duplicate selected clips / notes", Song, { key('D', ctrl) } },
        { Action::Copy, "copy", "Arrange: Copy parts", Arrange, { key('C', ctrl) } },
        { Action::Paste, "paste", "Arrange: Paste parts", Arrange, { key('V', ctrl) } },
        { Action::CopyPattern, "copyPattern", "Rack: Copy selected pattern", Rack, { key('C', ctrl) } },
        { Action::PastePattern, "pastePattern", "Rack: Paste selected pattern", Rack, { key('V', ctrl) } },
        { Action::SelectAll, "selectAll", "Edit: Select all parts / notes", Song, { key('A', ctrl) } },
        { Action::Delete, "delete", "Edit: Delete selected clips, track, or notes", Song, { key(K::deleteKey), key(K::backspaceKey) } },
        { Action::ToggleClipMute, "toggleClipMute", "Arrange: Toggle MIDI clip mute", Arrange,
          { key('0'), key(K::numberPad0) } },
        { Action::CloseEditor, "closeEditor", "Editor: Return to Arrange", Editor, { key(K::escapeKey) } },
        { Action::Quantize, "quantize", "Editor: Quantize notes", Editor, { key('Q') } },
        { Action::Arrow, "arrow", "Tool: Return to Arrow", Song, {} },
        { Action::Pencil, "pencil", "Tool: Toggle brush / drum stick", Song, { key('B') } },
        { Action::Eraser, "eraser", "Tool: Eraser", Song, {} },
        { Action::Scissors, "scissors", "Arrange tool: Scissors", Arrange, {} },
        { Action::Glue, "glue", "Arrange tool: Glue", Arrange, {} },
        { Action::SoloTrack, "soloTrack", "Arrange: Solo selected track", Arrange, {} },
        { Action::MuteTrack, "muteTrack", "Arrange: Mute selected track", Arrange, {} },
        { Action::ToggleAutomation, "toggleAutomation", "Arrange: Show / hide automation lanes", Arrange, { key('A') } }
    };
   #if JUCE_MAC
    // The old handlers accepted both Control and Command on macOS.
    for (auto& b : result)
        if (! b.keys.empty() && b.keys.front().getModifiers().isCtrlDown())
            b.keys.push_back(key(b.keys.front().getKeyCode(), juce::ModifierKeys::commandModifier));
   #endif
    for (int i = 0; i < 8; ++i)
        result.push_back({ (Action) ((int) Action::Pattern1 + i), "pattern" + juce::String(i + 1),
                           "Selected machine: Pattern " + juce::String(i + 1), Rack | Arrange, {} });
    for (int i = 0; i < 4; ++i)
        result.push_back({ (Action) ((int) Action::BankA + i), "bank" + juce::String(i),
                           "Selected machine: Bank " + juce::String::charToString((juce::juce_wchar) ('A' + i)), Rack | Arrange, {} });
    return result;
}

juce::File Map::defaultFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("MzDebirth").getChildFile("KeyboardShortcuts.xml");
}
Map::Map(juce::File file) : settingsFile(std::move(file)), entries(defaults()) { load(); }

Action Map::find(const juce::KeyPress& key, int context) const
{
    for (const auto& b : entries)
        if ((b.contexts & context) != 0)
            for (const auto& k : b.keys)
                if (keyCombination(key) == k) return b.action;
    return Action::None;
}

juce::String Map::conflict(Action action, const juce::KeyPress& key) const
{
    auto target = std::find_if(entries.begin(), entries.end(), [action] (const auto& b) { return b.action == action; });
    if (target == entries.end()) return "Unknown action";
    for (const auto& b : entries)
        if (b.action != action && (target->contexts & b.contexts) != 0)
            for (const auto& k : b.keys)
                if (keyCombination(key) == k) return b.name;
    return {};
}

juce::String Map::assign(Action action, const juce::KeyPress& key)
{
    if (! key.isValid()) return "Invalid key";
    auto error = conflict(action, key);
    if (error.isNotEmpty()) return error;
    for (auto& b : entries)
        if (b.action == action && std::find(b.keys.begin(), b.keys.end(), keyCombination(key)) == b.keys.end())
            b.keys.push_back(keyCombination(key));
    return {};
}
void Map::clear(Action action) { for (auto& b : entries) if (b.action == action) b.keys.clear(); }

bool Map::save() const
{
    juce::XmlElement xml("KeyboardShortcuts");
    xml.setAttribute("version", 3);
    for (const auto& b : entries)
    {
        auto* node = xml.createNewChildElement("Action");
        node->setAttribute("id", b.id);
        for (const auto& key : b.keys) node->createNewChildElement("Key")->setAttribute("value", key.getTextDescription());
    }
    if (settingsFile == juce::File() || ! settingsFile.getParentDirectory().createDirectory()) return false;
    juce::TemporaryFile temp(settingsFile);
    return xml.writeTo(temp.getFile()) && temp.overwriteTargetFileWithTemporary();
}

bool Map::load()
{
    auto xml = juce::XmlDocument::parse(settingsFile);
    if (xml == nullptr || ! xml->hasTagName("KeyboardShortcuts")) return false;
    const int version = xml->getIntAttribute("version");
    if (version < 1 || version > 3) return false;
    auto candidate = defaults();
    std::vector<juce::String> seen;
    std::vector<juce::KeyPress> legacyViewKeys;
    bool legacyViewWasCustomized = false;
    for (auto* node : xml->getChildIterator())
    {
        const auto id = node->getStringAttribute("id");
        if (version == 1 && (id == "rack" || id == "arrange"))
        {
            std::vector<juce::KeyPress> keys;
            for (auto* k : node->getChildIterator())
            {
                if (! k->hasTagName("Key")) continue;
                auto parsed = juce::KeyPress::createFromDescription(k->getStringAttribute("value"));
                if (! parsed.isValid()) return false;
                keys.push_back(keyCombination(parsed));
            }
            const int oldDefault = id == "rack" ? juce::KeyPress::F1Key : juce::KeyPress::F2Key;
            const bool isDefault = keys.size() == 1 && keys.front() == keyCombination({ oldDefault, 0, 0 });
            if (! isDefault)
            {
                legacyViewWasCustomized = true;
                for (const auto& key : keys)
                    if (std::find(legacyViewKeys.begin(), legacyViewKeys.end(), key) == legacyViewKeys.end())
                        legacyViewKeys.push_back(key);
            }
            continue;
        }
        auto found = std::find_if(candidate.begin(), candidate.end(), [&] (const auto& b) { return b.id == node->getStringAttribute("id"); });
        if (! node->hasTagName("Action") || found == candidate.end()) continue;
        if (std::find(seen.begin(), seen.end(), found->id) != seen.end()) return false;
        seen.push_back(found->id);
        found->keys.clear();
        for (auto* k : node->getChildIterator())
        {
            if (! k->hasTagName("Key")) continue;
            auto key = juce::KeyPress::createFromDescription(k->getStringAttribute("value"));
            if (! key.isValid()) return false;
            found->keys.push_back(keyCombination(key));
        }
    }
    if (version == 1 && legacyViewWasCustomized)
        for (auto& binding : candidate)
            if (binding.action == Action::ToggleRackArrange) binding.keys = std::move(legacyViewKeys);
    if (version < 3)
    {
        // Numpad 0 was Stop's old default. Reclaim only that key; every other legacy
        // Stop customization and every unrelated binding remains exactly as saved.
        for (auto& binding : candidate)
            if (binding.action == Action::Stop)
                binding.keys.erase(std::remove(binding.keys.begin(), binding.keys.end(),
                                               keyCombination({ juce::KeyPress::numberPad0, 0, 0 })),
                                   binding.keys.end());
    }
    // Older maps may already assign Ctrl+D to a different song command.
    if (std::find(seen.begin(), seen.end(), "duplicate") == seen.end())
    {
        auto& duplicate = *std::find_if(candidate.begin(), candidate.end(),
            [](const Binding& b) { return b.action == Action::Duplicate; });
        for (const auto& binding : candidate)
            if (binding.action != Action::Duplicate && (binding.contexts & duplicate.contexts))
                for (const auto& key : binding.keys)
                    duplicate.keys.erase(std::remove(duplicate.keys.begin(), duplicate.keys.end(), key), duplicate.keys.end());
    }
    for (size_t i = 0; i < candidate.size(); ++i)
        for (size_t j = i + 1; j < candidate.size(); ++j)
            if ((candidate[i].contexts & candidate[j].contexts) != 0)
                for (const auto& key : candidate[i].keys)
                    if (std::find(candidate[j].keys.begin(), candidate[j].keys.end(), key) != candidate[j].keys.end()) return false;
    entries = std::move(candidate);
    return true;
}

bool Map::isDown(Action action) const
{
    for (const auto& b : entries)
        if (b.action == action)
            for (const auto& k : b.keys) if (k.isCurrentlyDown()) return true;
    return false;
}

bool Map::permitsShortcuts(juce::Component* focus, juce::Component* root)
{
    if (focus == nullptr || root == nullptr || (focus != root && ! root->isParentOf(focus))) return false;
    if (juce::Component::getCurrentlyModalComponent() != nullptr) return false;
    for (auto* c = focus; c != nullptr; c = c->getParentComponent())
        if (dynamic_cast<juce::TextEditor*>(c) != nullptr) return false;
    return true;
}

namespace
{
class EditorPanel final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit EditorPanel(Map& map) : live(map), draft(map), list("Actions", this)
    {
        setWantsKeyboardFocus(true);
        heading.setText("Select an action, then Assign key and press a key combination. Clear keys removes all its bindings.\n"
                        "Patterns target the selected Arrange track or last machine clicked in Rack. Changes apply only with Save.", juce::dontSendNotification);
        heading.setFont(juce::FontOptions(14.0f));
        status.setText("Shared keys are allowed only in separate contexts. Text entry keeps its normal keys.", juce::dontSendNotification);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &heading, &list, &status, &assign, &clear, &defaults, &save, &cancel }) addAndMakeVisible(c);
        list.setRowHeight(30);
        list.selectRow(0);
        assign.onClick = [this] { capturing = true; status.setText("Press the key combination to add (including Escape). Click Cancel to discard changes.", juce::dontSendNotification); grabKeyboardFocus(); };
        clear.onClick = [this] { capturing = false; draft.clear(selected()); list.repaint(); status.setText("Keys cleared. Use Save to apply.", juce::dontSendNotification); };
        defaults.onClick = [this] { capturing = false; draft.restoreDefaults(); list.repaint(); status.setText("Defaults restored in this dialog. Use Save to apply.", juce::dontSendNotification); };
        save.onClick = [this]
        {
            capturing = false;
            if (! draft.save()) { status.setText("Could not save shortcuts. Check access to " + Map::defaultFile().getFullPathName(), juce::dontSendNotification); return; }
            live = draft;
            close();
        };
        cancel.onClick = [this] { close(); };
        setSize(780, 620);
    }
    bool keyPressed(const juce::KeyPress& key) override
    {
        if (! capturing) return false;
        capturing = false;
        auto error = draft.assign(selected(), key);
        status.setText(error.isEmpty() ? "Added " + key.getTextDescription() + ". Use Save to apply."
                                      : "Conflict: " + key.getTextDescription() + " is assigned to " + error + ". Clear that assignment first.", juce::dontSendNotification);
        list.repaint();
        return true;
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced(16);
        heading.setBounds(r.removeFromTop(64));
        auto buttons = r.removeFromBottom(34);
        assign.setBounds(buttons.removeFromLeft(125).reduced(3));
        clear.setBounds(buttons.removeFromLeft(110).reduced(3));
        defaults.setBounds(buttons.removeFromLeft(150).reduced(3));
        cancel.setBounds(buttons.removeFromRight(90).reduced(3));
        save.setBounds(buttons.removeFromRight(90).reduced(3));
        status.setBounds(r.removeFromBottom(62));
        list.setBounds(r);
    }
private:
    Action selected() const { return draft.bindings()[(size_t) juce::jmax(0, list.getSelectedRow())].action; }
    void close() { if (auto* window = findParentComponentOfClass<juce::DialogWindow>()) window->exitModalState(0); }
    int getNumRows() override { return (int) draft.bindings().size(); }
    juce::String getNameForRow(int row) override
    {
        if (! juce::isPositiveAndBelow(row, getNumRows())) return {};
        const auto& b = draft.bindings()[(size_t) row];
        juce::StringArray keys;
        for (const auto& key : b.keys) keys.add(key.getTextDescription());
        return b.name + ": " + (keys.isEmpty() ? "Unassigned" : keys.joinIntoString(", "));
    }
    void selectedRowsChanged(int) override { capturing = false; }
    void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool picked) override
    {
        if (! juce::isPositiveAndBelow(row, getNumRows())) return;
        if (picked) g.fillAll(juce::Colours::steelblue.withAlpha(0.35f));
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(14.0f));
        const auto& b = draft.bindings()[(size_t) row];
        juce::StringArray keys;
        for (const auto& key : b.keys) keys.add(key.getTextDescription());
        g.drawText(b.name, 8, 0, width / 2, height, juce::Justification::centredLeft);
        g.drawText(keys.isEmpty() ? "Unassigned" : keys.joinIntoString(", "), width / 2 + 8, 0, width / 2 - 16, height, juce::Justification::centredLeft);
    }
    Map& live;
    Map draft;
    bool capturing = false;
    juce::Label heading, status;
    juce::ListBox list;
    juce::TextButton assign { "Assign key..." }, clear { "Clear keys" }, defaults { "Restore Defaults" }, save { "Save" }, cancel { "Cancel" };
};
}

void showEditor(Map& map, juce::Component* parent)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(new EditorPanel(map));
    options.dialogTitle = "Keyboard Shortcuts";
    options.dialogBackgroundColour = juce::Colour(0xff24262b);
    options.componentToCentreAround = parent;
    options.escapeKeyTriggersCloseButton = false;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}
}
