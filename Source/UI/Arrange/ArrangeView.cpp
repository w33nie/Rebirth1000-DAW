// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "ArrangeView.h"

#include <algorithm>
#include <cmath>

using namespace debirth;

namespace arrange
{

namespace
{
    constexpr int toolbarHeight = 36;
    constexpr int transportHeight = 46;
    constexpr int trackListWidth = 250;
    constexpr int bar = 12;   // the scroll bars
    constexpr int toolButton = 28;
    constexpr int toolGap = 4;
    constexpr int legacyToolBlock = 5 * (82 + 4) + 12;

    const char* const toolTips[Tool::count] = {
        "ARROW: pick parts (shift for more), drag to move, Alt-drag to copy, drag the right edge to "
        "resize. Double-click a part to edit it.",
        "PENCIL: drag out a new, empty part - or click for a bar's.",
        "ERASER: click a part to delete it.",
        "SCISSORS: click a part to cut it in two there.",
        "GLUE: click a part to join it to the next on its track.",
    };
}

ArrangeView::ArrangeView(DebirthProcessor& p)
    : state(p), tracks(state), ruler(state), lane(state), transport(state)
{
    state.changed = [this] { update(); };
    state.showMachine = [this] (int machine) { if (onShowMachine) onShowMachine(machine); };
    state.removeMachine = [this] (int machine) { if (onRemoveMachine) onRemoveMachine(machine); };

    for (int t = Tool::Pencil; t < Tool::count; ++t)
    {
        auto& button = tools[t - Tool::Pencil];
        static const Pad::Icon icons[] = { Pad::Icon::Brush, Pad::Icon::Eraser, Pad::Icon::Scissors,
                                           Pad::Icon::Glue };
        button.setText({});
        button.setIcon(icons[t - Tool::Pencil]);
        button.setShowsLed(false);
        button.setLitFace(true);
        button.setLedColour(colours::stepOrange);
        button.setTooltip(toolTips[t]);
        button.onPress = [this, t] { state.arrangeTool = toggledTool(state.arrangeTool, t); update(); };
        addAndMakeVisible(button);
    }

    snap.setShowsLed(false);
    snap.setTooltip("SNAP: what parts move and size to - a bar, a beat, a sixteenth, or nothing.");
    snap.onPress = [this] { state.snap = (state.snap + 1) % Snap::count; update(); };
    automation.setLedColour(colours::stepYellow);
    automation.setShowsLed(false);
    automation.setLitFace(true);
    automation.setTooltip("AUTOMATION (A): show or hide the editable automation lanes below the tracks.");
    automation.onPress = [this] { perform(shortcuts::Action::ToggleAutomation); };
    zoomOut.setShowsLed(false);
    zoomIn.setShowsLed(false);
    zoomOut.setTooltip("Zoom out. Ctrl and the wheel zoom about the mouse.");
    zoomIn.setTooltip("Zoom in. Ctrl and the wheel zoom about the mouse.");
    zoomOut.onPress = [this] { zoom(1.0 / 1.5); };
    zoomIn.onPress = [this] { zoom(1.5); };
    undo.setShowsLed(false);
    redo.setShowsLed(false);
    undo.setTooltip("Undo the last edit to the song (Ctrl+Z).");
    redo.setTooltip("Redo it (Ctrl+Y).");
    undo.onPress = [this] { state.doc().undo(); state.selection.clear(); update(); };
    redo.onPress = [this] { state.doc().redo(); state.selection.clear(); update(); };
    exportSong.setShowsLed(false);
    exportSong.setTooltip("Export the song to a WAV or FLAC file - the whole song, or between the locators when "
                          "CYCLE is on - rendered on a copy of the rack, so playing goes on undisturbed.");
    exportSong.onPress = [this] { if (onExport) onExport(); };

    for (juce::Component* c : std::initializer_list<juce::Component*> { &snap, &automation, &zoomOut, &zoomIn, &undo, &redo, &exportSong })
        addAndMakeVisible(c);

    lane.onOpenPart = [this] (PartRef r) { openPart(r); };
    state.clearAutomationSelection = [this] { lane.clearAutomationPointSelection(); };

    for (auto* b : { &hBar, &vBar })
    {
        b->setColour(juce::ScrollBar::thumbColourId, colours::screw.withAlpha(0.7f));
        b->addListener(this);
        b->setAutoHide(false);
        addAndMakeVisible(b);
    }

    addAndMakeVisible(tracks);
    addAndMakeVisible(ruler);
    addAndMakeVisible(lane);
    addAndMakeVisible(transport);
    update();
}

ArrangeView::~ArrangeView()
{
    hBar.removeListener(this);
    vBar.removeListener(this);
}

juce::Rectangle<int> ArrangeView::editorArea() const
{
    return getLocalBounds().withTrimmedBottom(transportHeight + 4);
}

void ArrangeView::openPart(PartRef r)
{
    closeEditor();
    editor = std::make_unique<PartEditor>(state, r);
    // closed after the click that asked for it is done with the editor
    juce::Component::SafePointer<ArrangeView> self(this);
    editor->onClose = [self]
    {
        juce::MessageManager::callAsync([self] { if (self != nullptr) self->closeEditor(); });
    };
    addAndMakeVisible(*editor);
    editor->setBounds(editorArea());
}

void ArrangeView::closeEditor()
{
    if (editor == nullptr) return;
    removeChildComponent(editor.get());
    editor.reset();
    update();
}

void ArrangeView::zoom(double by)
{
    // about the middle of the lanes
    const double middle = state.tickAt(lane.getWidth() * 0.5);
    state.pxPerTick = juce::jlimit(4.0 / ticksPerBar, 2000.0 / ticksPerBar, state.pxPerTick * by);
    state.scrollTick = juce::jmax(0.0, middle - lane.getWidth() * 0.5 / state.pxPerTick);
    update();
}

void ArrangeView::update()
{
    const auto& song = state.song();

    // keep the picks good: an edit may have taken a track or part away
    state.track = juce::jlimit(0, juce::jmax(0, (int) song.tracks.size() - 1), state.track);
    for (auto it = state.selection.begin(); it != state.selection.end(); )
    {
        const bool ok = it->first < (int) song.tracks.size() && it->second < (int) song.tracks[(size_t) it->first].parts.size();
        it = ok ? std::next(it) : state.selection.erase(it);
    }

    // the scroll bars: the song and some room after it; the tracks and one more
    const double width = lane.getWidth() > 0 ? lane.getWidth() / state.pxPerTick : (double) ticksPerBar * 16;
    const double length = std::max({ (double) song.end(), (double) song.right, state.now(), state.scrollTick + width })
                        + 16.0 * ticksPerBar;
    hBar.setRangeLimits(0.0, length, juce::dontSendNotification);
    hBar.setCurrentRange(state.scrollTick, width, juce::dontSendNotification);

    const int total = state.contentHeight() + trackHeight;
    state.scrollY = juce::jlimit(0, juce::jmax(0, total - lane.getHeight()), state.scrollY);
    vBar.setRangeLimits(0.0, juce::jmax((double) total, (double) lane.getHeight()), juce::dontSendNotification);
    vBar.setCurrentRange(state.scrollY, lane.getHeight(), juce::dontSendNotification);

    for (int t = Tool::Pencil; t < Tool::count; ++t)
        tools[t - Tool::Pencil].setLit(state.arrangeTool == t);
    snap.setText(juce::String("SNAP ") + snapName(state.snap));
    automation.setLit(state.automationVisible);
    undo.setAlpha(state.doc().canUndo() ? 1.0f : 0.45f);
    redo.setAlpha(state.doc().canRedo() ? 1.0f : 0.45f);

    tracks.repaint();
    ruler.repaint();
    lane.repaint();
}

void ArrangeView::scrollBarMoved(juce::ScrollBar* b, double start)
{
    if (b == &hBar) state.scrollTick = start;
    else            state.scrollY = (int) start;
    tracks.repaint();
    ruler.repaint();
    lane.repaint();
}

void ArrangeView::tick()
{
    auto& rack = state.processor.rack;

    // which machines are sounding
    std::array<bool, Rack::channels> active {};
    for (int m = 0; m < Rack::channels; ++m)
    {
        if (! rack.channel[m].inRack.load()) continue;
        rack.visit(m, [this, &active, m] (auto& x)
        {
            using T = std::decay_t<decltype(x)>;
            if constexpr (isMono<T>) active[(size_t) m] = x.view().gateIsOn();
            else if constexpr (isDrums<T>)
            {
                // a drum machine sounds while its hits keep coming
                uint32_t n = 0;
                for (int v = 0; v < T::voices; ++v) n += x.view().hitCount(v);
                active[(size_t) m] = n != lastHits[(size_t) m];
                lastHits[(size_t) m] = n;
            }
            else active[(size_t) m] = x.activeVoices() > 0;
        });
    }
    tracks.setActivity(active);

    transport.tick();

    // an editor open on a part an undo has taken away goes
    if (editor != nullptr)
    {
        if (editor->stillValid()) editor->tick();
        else                      closeEditor();
    }

    if (state.doc().version() != seenVersion)
    {
        seenVersion = state.doc().version();
        update();
    }

    // the song playing, or a take recording into it: keep it in view, a page at a time as
    // Cubase did
    if (state.songPlaying() || state.processor.taking())
    {
        if (state.follow && lane.getWidth() > 0)
        {
            const double x = state.xOf(state.now());
            if (x < 0.0 || x > lane.getWidth() - 20.0)
            {
                state.scrollTick = juce::jmax(0.0, std::floor(state.now() / ticksPerBar) * ticksPerBar);
                update();
            }
        }
        ruler.repaint();
        lane.repaint();
    }
}

void ArrangeView::refresh()
{
    closeEditor();
    state.selection.clear();
    state.scrollTick = 0.0;
    state.scrollY = 0;

    // the whole song in view, as far as it will go and still be read
    const int end = state.song().end();
    if (end > 0 && lane.getWidth() > 0)
        state.pxPerTick = juce::jlimit(12.0 / ticksPerBar, 64.0 / ticksPerBar,
                                       lane.getWidth() / (double) (end + ticksPerBar));
    update();
}

int ArrangeView::selectedMachine() const
{
    if (state.track < 0 || state.track >= (int) state.song().tracks.size() || ! state.shown(state.track)) return -1;
    return state.song().tracks[(size_t) state.track].machine;
}

bool ArrangeView::arrangeToolButtonLit(int tool) const
{
    return tool >= Tool::Pencil && tool < Tool::count && tools[tool - Tool::Pencil].isLit();
}

bool ArrangeView::editorToolButtonLit(int tool) const
{
    return editor != nullptr && editor->toolButtonLit(tool);
}

Pad::Icon ArrangeView::arrangeToolButtonIcon(int tool) const
{
    return tool >= Tool::Pencil && tool < Tool::count ? tools[tool - Tool::Pencil].getIcon() : Pad::Icon::None;
}

Pad::Icon ArrangeView::editorToolButtonIcon(int tool) const
{
    return editor != nullptr ? editor->toolButtonIcon(tool) : Pad::Icon::None;
}

bool ArrangeView::perform(shortcuts::Action action)
{
    using A = shortcuts::Action;
    switch (action)
    {
        case A::Cycle: transport.toggleCycle(); return true;
        case A::Stop: state.processor.rack.playing = false; return true;
        case A::ToStart: transport.toStart(); return true;
        case A::PlayCursor: transport.playFromCursor(); return true;
        case A::Undo: state.doc().undo(); state.selection.clear(); lane.clearAutomationPointSelection(); update(); return true;
        case A::Redo: state.doc().redo(); state.selection.clear(); lane.clearAutomationPointSelection(); update(); return true;
        case A::ToggleAutomation:
            state.automationVisible = ! state.automationVisible;
            update();
            return true;
        default: break;
    }
    if (editor != nullptr) return editor->perform(action);
    switch (action)
    {
        case A::Copy: lane.copySelection(); return true;
        case A::Paste: lane.paste(); return true;
        case A::Delete:
            if (lane.hasAutomationSelection() || ! state.selection.empty()) lane.deleteSelection();
            else if (state.trackSelected && selectedMachine() >= 0 && state.removeMachine)
            {
                state.removeMachine(selectedMachine());
                state.trackSelected = false;
                update();
            }
            return true;
        case A::ToggleClipMute:
            if (state.selection.empty()) return true;
            {
                bool mute = false;
                for (const auto& [track, part] : state.selection)
                    if (track >= 0 && track < (int) state.song().tracks.size()
                        && part >= 0 && part < (int) state.song().tracks[(size_t) track].parts.size())
                        mute |= ! state.song().tracks[(size_t) track].parts[(size_t) part].muted;
                const auto selected = state.selection;
                state.doc().edit([selected, mute] (Song& song)
                {
                    for (const auto& [track, part] : selected)
                        if (track >= 0 && track < (int) song.tracks.size()
                            && part >= 0 && part < (int) song.tracks[(size_t) track].parts.size())
                            song.tracks[(size_t) track].parts[(size_t) part].muted = mute;
                });
                update();
            }
            return true;
        case A::SelectAll:
            state.selection.clear();
            for (int t = 0; t < (int) state.song().tracks.size(); ++t)
                for (int i = 0; i < (int) state.song().tracks[(size_t) t].parts.size(); ++i) state.selection.insert({ t, i });
            update(); return true;
        case A::SoloTrack:
            if (selectedMachine() < 0) return false;
            state.processor.toggleTrackSolo(selectedMachine(), false);
            update(); return true;
        case A::MuteTrack:
            if (selectedMachine() < 0) return false;
            state.doc().edit([row = state.track, action] (Song& song)
            {
                auto& track = song.tracks[(size_t) row];
                track.mute = ! track.mute;
            });
            update(); return true;
        default: break;
    }
    if (action >= A::Arrow && action <= A::Glue)
    {
        const int requested = (int) action - (int) A::Arrow;
        state.arrangeTool = toggledTool(state.arrangeTool, requested);
        update();
        return true;
    }
    return false;
}

void ArrangeView::resized()
{
    auto r = getLocalBounds();

    transport.setBounds(r.removeFromBottom(transportHeight));
    r.removeFromBottom(4);

    toolbar = r.removeFromTop(toolbarHeight);
    {
        auto t = toolbar.reduced(8, 4);
        auto toolArea = t;
        for (auto& p : tools)
        {
            p.setBounds(toolArea.removeFromLeft(toolButton));
            toolArea.removeFromLeft(toolGap);
        }
        automation.setBounds(toolArea.removeFromLeft(toolButton));
        // Keep the text controls at their established positions while the icon tools
        // form a compact group at the left edge.
        t.removeFromLeft(legacyToolBlock);
        snap.setBounds(t.removeFromLeft(90));
        t.removeFromLeft(6);
        zoomOut.setBounds(t.removeFromLeft(30));
        t.removeFromLeft(4);
        zoomIn.setBounds(t.removeFromLeft(30));

        redo.setBounds(t.removeFromRight(60));
        t.removeFromRight(4);
        undo.setBounds(t.removeFromRight(60));
        t.removeFromRight(16);
        exportSong.setBounds(t.removeFromRight(70));
    }

    tracks.setBounds(r.removeFromLeft(trackListWidth).withTrimmedBottom(bar));
    vBar.setBounds(r.removeFromRight(bar).withTrimmedTop(rulerHeight).withTrimmedBottom(bar));
    hBar.setBounds(r.removeFromBottom(bar));
    ruler.setBounds(r.removeFromTop(rulerHeight));
    lane.setBounds(r);

    if (editor != nullptr) editor->setBounds(editorArea());
    update();
}

void ArrangeView::paint(juce::Graphics& g)
{
    g.fillAll(colours::rail);
    drawFace(g, toolbar.toFloat(), colours::mixer);
}

} // namespace arrange
