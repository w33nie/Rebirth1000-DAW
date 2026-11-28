// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "PartEditor.h"

#include <algorithm>
#include <cmath>

using namespace rebirth1000;

namespace arrange
{

int paintMidiNotes(std::vector<Note>& notes, int fromTick, int toTick, int grid,
                   int pitch, int length, int velocity)
{
    grid = juce::jmax(1, grid);
    length = juce::jmax(1, length);
    auto onGrid = [grid] (int tick) { return juce::jmax(0, tick) / grid * grid; };
    const int from = onGrid(fromTick), to = onGrid(toTick);
    const int first = juce::jmin(from, to), last = juce::jmax(from, to);
    int added = 0;
    for (int tick = first; tick <= last; tick += grid)
    {
        const bool occupied = std::any_of(notes.begin(), notes.end(), [=] (const Note& note)
        {
            return note.pitch == pitch && note.tick < tick + length && tick < note.tick + note.length;
        });
        if (occupied) continue;
        notes.push_back({ tick, length, pitch, juce::jlimit(1, 127, velocity) });
        ++added;
    }
    return added;
}

namespace
{
    constexpr int headerHeight = 40;
    constexpr int velocityHeight = 70;
    constexpr int scrollBar = 12;
    constexpr int toolButton = 28;
    constexpr int toolGap = 4;

    const int quanta[] = { 192, 96, 48, 24, 64, 32 };
    const char* const quantumNames[] = { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" };
    constexpr int quantumCount = 6;

    const char* const noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    // as Cubase named them: middle C, 60, is C3
    juce::String noteName(int pitch) { return juce::String(noteNames[pitch % 12]) + juce::String(pitch / 12 - 2); }

    bool isBlack(int pitch) { const int k = pitch % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

    int drumVoices(int machine) { return Rack::typeOf(machine) == Rack::M808 ? Drum808::voices : Drum909::voices; }

    const char* drumName(int machine, int voice)
    {
        return Rack::typeOf(machine) == Rack::M808 ? tr808::voiceInfo(voice).name : tr909::voiceInfo(voice).name;
    }

    int drumNote(int machine, int voice)
    {
        return Rack::typeOf(machine) == Rack::M808 ? tr808::voiceInfo(voice).note : tr909::voiceInfo(voice).note;
    }

    int drumVoice(int machine, int note)
    {
        return Rack::typeOf(machine) == Rack::M808 ? tr808::voiceForNote(note) : tr909::voiceForNote(note);
    }

    ScaleBinding editorScaleFor(State& state, PartRef ref)
    {
        const int machine = state.song().tracks[(size_t) ref.first].machine;
        return {
            [&state] { return state.processor.masterRoot(); },
            [&state] { return state.processor.masterScale(); },
            [&state, machine] { return state.processor.trackScaleLocked(machine); },
            [&state, machine] (bool on) { state.processor.setTrackScaleLocked(machine, on); },
            [&state] { return state.processor.masterScaleRevision(); },
        };
    }
}

PartEditor::PartEditor(State& s, PartRef r) : state(s), ref(r), scaleLock(editorScaleFor(s, r))
{
    const auto& track = state.song().tracks[(size_t) ref.first];
    machine = track.machine;
    drums = machineKind(machine) == MachineKind::Drums;
    colour = trackColour(track.colour);
    rebuildPitchRows(false);

    back.setShowsLed(false);
    back.setTooltip("Back to the Arrange window (Escape).");
    back.onPress = [this] { if (onClose) onClose(); };

    const char* const toolTips[] = {
        drums ? "BRUSH: click for one hit, or drag horizontally to paint every crossed Q step. Alt starts accented hits."
              : "BRUSH: click for one note a Q long, or drag horizontally to paint every crossed Q position.",
        "ERASER: click a note away.",
    };
    for (int i = 0; i < 2; ++i)
    {
        const int tool = i + Tool::Pencil;
        tools[i].setText({});
        tools[i].setIcon(tool == Tool::Pencil ? Pad::Icon::Brush : Pad::Icon::Eraser);
        tools[i].setShowsLed(false);
        tools[i].setLitFace(true);
        tools[i].setLedColour(colours::stepOrange);
        tools[i].setTooltip(toolTips[i]);
        tools[i].onPress = [this, tool] { chooseTool(tool); };
        addAndMakeVisible(tools[i]);
    }

    qPad.setShowsLed(false);
    qPad.setTooltip("Q: the grid notes are drawn on and quantized to.");
    qPad.onPress = [this] { state.editorQuantum = (state.editorQuantum + 1) % quantumCount; update(); };
    quantizeButton.setShowsLed(false);
    quantizeButton.setTooltip("Move the picked notes - or all of them, with none picked - on to the Q grid (Q key).");
    quantizeButton.onPress = [this] { quantize(); };
    zoomOut.setShowsLed(false);
    zoomIn.setShowsLed(false);
    zoomOut.onPress = [this] { pxPerTick = juce::jmax(0.02, pxPerTick / 1.5); update(); };
    zoomIn.onPress = [this] { pxPerTick = juce::jmin(8.0, pxPerTick * 1.5); update(); };

    for (juce::Component* c : std::initializer_list<juce::Component*> { &back, &qPad, &quantizeButton, &zoomOut, &zoomIn })
        addAndMakeVisible(c);
    if (! drums) addAndMakeVisible(scaleLock);

    for (auto* b : { &hBar, &vBar })
    {
        b->setColour(juce::ScrollBar::thumbColourId, colours::screw.withAlpha(0.7f));
        b->setAutoHide(false);
        b->addListener(this);
        addAndMakeVisible(b);
    }

    setWantsKeyboardFocus(false);
    load();

    // open on the notes: in KEY EDIT, the middle of the ones there are, or C3
    if (! drums)
    {
        int lo = 127, hi = 0;
        for (const auto& n : notes) { lo = juce::jmin(lo, n.pitch); hi = juce::jmax(hi, n.pitch); }
        const int middle = notes.empty() ? 60 : (lo + hi) / 2;
        int row = rowOfPitch(middle);
        if (row < 0 && ! pitchRows.empty())
            row = (int) (std::min_element(pitchRows.begin(), pitchRows.end(), [middle] (int a, int b)
            {
                return std::abs(a - middle) < std::abs(b - middle);
            }) - pitchRows.begin());
        scrollY = juce::jmax(0, row * rowHeight() - 180);
    }
    if (state.editorTool < Tool::Arrow || state.editorTool > Tool::Eraser) state.editorTool = Tool::Arrow;
    refreshToolButtons();
}

PartEditor::~PartEditor()
{
    hBar.removeListener(this);
    vBar.removeListener(this);
}

bool PartEditor::stillValid() const
{
    const auto& s = state.song();
    return ref.first >= 0 && ref.first < (int) s.tracks.size()
        && ref.second >= 0 && ref.second < (int) s.tracks[(size_t) ref.first].parts.size()
        && s.tracks[(size_t) ref.first].machine == machine;
}

//============================================================================== rows

int PartEditor::rows() const { return drums ? drumVoices(machine) : (int) pitchRows.size(); }

int PartEditor::pitchOfRow(int row) const
{
    if (drums) return drumNote(machine, row);
    return row >= 0 && row < (int) pitchRows.size() ? pitchRows[(size_t) row] : 0;
}

int PartEditor::rowOfPitch(int pitch) const
{
    if (! drums)
    {
        const auto found = std::find(pitchRows.begin(), pitchRows.end(), pitch);
        return found == pitchRows.end() ? -1 : (int) (found - pitchRows.begin());
    }
    const int v = drumVoice(machine, pitch);
    return v >= 0 && v < drumVoices(machine) ? v : -1;
}

void PartEditor::rebuildPitchRows(bool preserveScroll)
{
    if (drums) return;
    int anchor = 60, offset = 0;
    if (preserveScroll && ! pitchRows.empty())
    {
        const int oldRow = juce::jlimit(0, (int) pitchRows.size() - 1, scrollY / rowHeight());
        anchor = pitchRows[(size_t) oldRow];
        offset = scrollY % rowHeight();
    }
    pitchRows = state.processor.trackScaleLocked(machine)
        ? scalePitches(state.processor.masterRoot(), state.processor.masterScale(), 0, 127, true)
        : scalePitches(0, ScaleType::Chromatic, 0, 127, true);
    if (preserveScroll && ! pitchRows.empty())
    {
        const auto nearest = std::min_element(pitchRows.begin(), pitchRows.end(), [anchor] (int a, int b)
        {
            return std::abs(a - anchor) < std::abs(b - anchor);
        });
        scrollY = (int) (nearest - pitchRows.begin()) * rowHeight() + offset;
    }
    shownScaleRevision = state.processor.masterScaleRevision();
    scaleLock.refresh();
}

juce::String PartEditor::rowLabel(int row) const
{
    return drums ? juce::String(drumName(machine, row)) : noteName(pitchOfRow(row));
}

juce::Rectangle<int> PartEditor::grid() const
{
    auto r = getLocalBounds().withTrimmedTop(headerHeight);
    r.removeFromLeft(drums ? 150 : 76);
    r.removeFromRight(scrollBar);
    r.removeFromBottom(scrollBar + velocityHeight + 6);
    return r;
}

juce::Rectangle<int> PartEditor::velocityLane() const
{
    const auto g = grid();
    return { g.getX(), g.getBottom() + 6, g.getWidth(), velocityHeight };
}

int PartEditor::rowAt(float y) const
{
    const int row = (int) std::floor((y - (float) grid().getY() + (float) scrollY) / (float) rowHeight());
    return row >= 0 && row < rows() ? row : -1;
}

juce::Rectangle<float> PartEditor::noteBounds(const Note& n) const
{
    const int row = rowOfPitch(n.pitch);
    const float y = yOfRow(juce::jmax(0, row));
    if (drums)
    {
        const float d = (float) rowHeight() * 0.62f;
        return juce::Rectangle<float>(d, d).withCentre({ xOf(n.tick), y + (float) rowHeight() * 0.5f });
    }
    const float x0 = xOf(n.tick), x1 = xOf(n.tick + n.length);
    return { x0, y + 1.0f, juce::jmax(3.0f, x1 - x0), (float) rowHeight() - 2.0f };
}

int PartEditor::noteAt(juce::Point<float> p) const
{
    for (int i = (int) notes.size() - 1; i >= 0; --i)
        if (rowOfPitch(notes[(size_t) i].pitch) >= 0 && noteBounds(notes[(size_t) i]).expanded(drums ? 2.0f : 0.0f).contains(p))
            return i;
    return -1;
}

bool PartEditor::onRightEdge(juce::Point<float> p, int i) const
{
    if (drums || i < 0) return false;
    const auto b = noteBounds(notes[(size_t) i]);
    return p.x >= b.getRight() - 5.0f && b.getWidth() > 10.0f;
}

int PartEditor::quantum() const { return quanta[state.editorQuantum]; }

int PartEditor::snap(double tick) const
{
    return juce::jlimit(0, juce::jmax(0, partLength - 1), (int) std::lround(tick / quantum()) * quantum());
}

int PartEditor::paintTickAt(float x) const
{
    const int tick = (int) std::floor(tickAt(x) / quantum()) * quantum();
    const int clamped = juce::jlimit(0, juce::jmax(0, partLength - 1), tick);
    return clamped / quantum() * quantum();
}

void PartEditor::paintTo(float x)
{
    if (paintPitch < 0 || paintLastTick < 0) return;
    const int tick = paintTickAt(x);
    paintMidiNotes(notes, paintLastTick, tick, quantum(), paintPitch, paintLength, paintVelocity);
    paintLastTick = tick;
}

//============================================================================== the part

void PartEditor::load()
{
    if (! stillValid()) return;
    const auto& part = state.song().tracks[(size_t) ref.first].parts[(size_t) ref.second];

    // the picked notes, found again after the song has sorted them
    std::vector<Note> wasPicked;
    for (int i : picked) if (i < (int) notes.size()) wasPicked.push_back(notes[(size_t) i]);

    notes.clear();
    for (auto note : part.notes)
        if (note.tick >= part.sourceOffset && note.tick < part.sourceOffset + part.length)
        {
            note.tick -= part.sourceOffset;
            notes.push_back(note);
        }
    partLength = part.length;
    colour = trackColour(state.song().tracks[(size_t) ref.first].colour);
    seenVersion = state.doc().version();

    picked.clear();
    for (const auto& w : wasPicked)
        for (int i = 0; i < (int) notes.size(); ++i)
            if (notes[(size_t) i] == w && picked.count(i) == 0) { picked.insert(i); break; }

    update();
}

void PartEditor::commit()
{
    if (! stillValid()) return;
    const auto r = ref;
    const auto edited = notes;
    state.doc().edit([r, edited] (Song& s)
    {
        auto& part = s.tracks[(size_t) r.first].parts[(size_t) r.second];
        std::vector<Note> merged;
        for (const auto& note : part.notes)
            if (note.tick < part.sourceOffset || note.tick >= part.sourceOffset + part.length)
                merged.push_back(note);   // hidden source material is not touched by the editor
        for (auto note : edited)
        {
            note.tick += part.sourceOffset;
            merged.push_back(note);
        }
        part.notes = std::move(merged);
        part.sortNotes();
    });
    load();
    state.repaintAll();
}

void PartEditor::duplicateNotes(const std::vector<Note>& source, const std::set<int>& selected,
                                int tickDelta, int pitchDelta)
{
    notes = source;
    picked = selected;
    if (tickDelta == 0 && pitchDelta == 0) return;
    const auto overlaps = [](const Note& a, const Note& b)
    {
        return a.pitch == b.pitch && a.tick < b.tick + b.length && b.tick < a.tick + a.length;
    };
    std::vector<Note> copies;
    for (int i : selected)
    {
        Note copy = source[(size_t) i];
        copy.tick += tickDelta;
        copy.pitch += pitchDelta;
        if (copy.tick < 0 || copy.tick > partLength - copy.length || !pitchVisible(copy.pitch)) return;
        for (int original : selected)
            if (overlaps(copy, source[(size_t) original])) return;
        copies.push_back(copy);
    }
    notes.erase(std::remove_if(notes.begin(), notes.end(), [&](const Note& existing)
    {
        return std::any_of(copies.begin(), copies.end(), [&](const Note& n) { return overlaps(n, existing); });
    }), notes.end());
    picked.clear();
    for (const auto& copy : copies)
    {
        picked.insert((int) notes.size());
        notes.push_back(copy);
    }
}

void PartEditor::quantize()
{
    const bool all = picked.empty();
    for (int i = 0; i < (int) notes.size(); ++i)
        if ((all && pitchVisible(notes[(size_t) i].pitch)) || picked.count(i))
            notes[(size_t) i].tick = snap(notes[(size_t) i].tick);
    commit();
}

void PartEditor::deleteSelected()
{
    if (picked.empty()) return;
    std::vector<Note> kept;
    for (int i = 0; i < (int) notes.size(); ++i)
        if (picked.count(i) == 0) kept.push_back(notes[(size_t) i]);
    notes = kept;
    picked.clear();
    commit();
}

void PartEditor::chooseTool(int requested)
{
    state.editorTool = toggledTool(state.editorTool, requested);
    refreshToolButtons();
    repaint();
}

void PartEditor::refreshToolButtons()
{
    for (int tool = Tool::Pencil; tool <= Tool::Eraser; ++tool)
        tools[tool - Tool::Pencil].setLit(state.editorTool == tool);
}

bool PartEditor::toolButtonLit(int tool) const
{
    return tool >= Tool::Pencil && tool <= Tool::Eraser && tools[tool - Tool::Pencil].isLit();
}

Pad::Icon PartEditor::toolButtonIcon(int tool) const
{
    return tool >= Tool::Pencil && tool <= Tool::Eraser ? tools[tool - Tool::Pencil].getIcon() : Pad::Icon::None;
}

void PartEditor::update()
{
    const auto g = grid();
    if (g.getWidth() > 0)
    {
        const double length = juce::jmax((double) partLength, scrollTick + g.getWidth() / pxPerTick);
        hBar.setRangeLimits(0.0, length, juce::dontSendNotification);
        hBar.setCurrentRange(scrollTick, g.getWidth() / pxPerTick, juce::dontSendNotification);

        const int total = rows() * rowHeight();
        scrollY = juce::jlimit(0, juce::jmax(0, total - g.getHeight()), scrollY);
        vBar.setRangeLimits(0.0, juce::jmax((double) total, (double) g.getHeight()), juce::dontSendNotification);
        vBar.setCurrentRange(scrollY, g.getHeight(), juce::dontSendNotification);
    }
    qPad.setText(juce::String("Q ") + quantumNames[state.editorQuantum]);
    repaint();
}

void PartEditor::scrollBarMoved(juce::ScrollBar* b, double start)
{
    if (b == &hBar) scrollTick = start;
    else            scrollY = (int) start;
    repaint();
}

void PartEditor::tick()
{
    const auto revision = state.processor.masterScaleRevision();
    if (! drums && revision != shownScaleRevision)
    {
        // Changing the visible pitch map during a gesture would reinterpret its row.
        // Cancel the uncommitted gesture, then rebuild without touching stored notes.
        if (drag != Drag::None)
        {
            notes = before;
            drag = Drag::None;
            dragNote = paintPitch = paintLastTick = -1;
        }
        rebuildPitchRows(true);
        for (auto it = picked.begin(); it != picked.end();)
            if (*it < 0 || *it >= (int) notes.size() || ! pitchVisible(notes[(size_t) *it].pitch)) it = picked.erase(it);
            else ++it;
        update();
    }
    if (drag == Drag::None && state.doc().version() != seenVersion) load();
    if (state.songPlaying()) repaint();
}

bool PartEditor::perform(shortcuts::Action action)
{
    using A = shortcuts::Action;
    switch (action)
    {
        case A::CloseEditor: if (onClose) onClose(); return true;
        case A::Delete: deleteSelected(); return true;
        case A::Duplicate:
        {
            if (picked.empty() || drag != Drag::None) return true;
            int first = partLength, end = 0;
            for (int i : picked)
            {
                const auto& n = notes[(size_t) i];
                first = std::min(first, n.tick);
                end = std::max(end, n.tick + n.length);
            }
            const auto original = notes;
            const auto selected = picked;
            duplicateNotes(original, selected, end - first, 0);
            if (notes != original) commit();
            else repaint();
            return true;
        }
        case A::Quantize: quantize(); return true;
        case A::SelectAll:
            picked.clear();
            for (int i = 0; i < (int) notes.size(); ++i)
                if (pitchVisible(notes[(size_t) i].pitch)) picked.insert(i);
            repaint(); return true;
        case A::Arrow: chooseTool(Tool::Arrow); return true;
        case A::Pencil: chooseTool(Tool::Pencil); return true;
        case A::Eraser: chooseTool(Tool::Eraser); return true;
        default: return false;
    }
}

//============================================================================== painting

void PartEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::rail);

    // the header
    header = getLocalBounds().removeFromTop(headerHeight);
    drawFace(g, header.toFloat().reduced(0.0f, 2.0f), colours::mixer);
    if (stillValid())
    {
        const auto& track = state.song().tracks[(size_t) ref.first];
        const auto& part = track.parts[(size_t) ref.second];
        g.setColour(colours::light);
        g.setFont(fonts::bold(13.0f));
        g.drawText(juce::String(drums ? "DRUM EDIT  " : "KEY EDIT  ") + juce::String(track.name)
                       + (part.name.empty() ? juce::String() : "  /  " + juce::String(part.name)),
                   back.getRight() + 14, 0, 320, headerHeight, juce::Justification::centredLeft);
        g.setColour(colours::light.withAlpha(0.6f));
        g.setFont(fonts::bold(10.0f));
        g.drawText("FROM " + position(part.start).substring(0, 7) + "  TO " + position(part.end()).substring(0, 7),
                   back.getRight() + 14, headerHeight - 14, 320, 12, juce::Justification::centredLeft);
    }

    const auto gr = grid();
    const auto labels = juce::Rectangle<int>(0, gr.getY(), gr.getX(), gr.getHeight());

    // the rows: the keys, or the instruments
    g.saveState();
    g.reduceClipRegion(labels.getUnion(gr));
    for (int row = 0; row < rows(); ++row)
    {
        const float y = yOfRow(row);
        if (y > (float) gr.getBottom() || y + (float) rowHeight() < (float) gr.getY()) continue;
        const auto rr = juce::Rectangle<float>(0.0f, y, (float) gr.getRight(), (float) rowHeight());
        const int pitch = pitchOfRow(row);

        if (drums)
        {
            g.setColour(row % 2 == 0 ? juce::Colour(0xff20242a) : juce::Colour(0xff1c2025));
            g.fillRect(rr);
        }
        else
        {
            g.setColour(isBlack(pitch) ? juce::Colour(0xff191c21) : juce::Colour(0xff21252b));
            g.fillRect(rr);
            if (pitch % 12 == 0)
            {
                g.setColour(juce::Colours::black.withAlpha(0.6f));
                g.drawHorizontalLine(juce::roundToInt(y + (float) rowHeight()) - 1, 0.0f, (float) gr.getRight());
            }
        }
    }

    // the label column: piano keys, or the drum map's names
    for (int row = 0; row < rows(); ++row)
    {
        const float y = yOfRow(row);
        if (y > (float) gr.getBottom() || y + (float) rowHeight() < (float) gr.getY()) continue;
        const auto key = juce::Rectangle<float>(0.0f, y, (float) labels.getWidth() - 2.0f, (float) rowHeight());
        const int pitch = pitchOfRow(row);

        if (drums)
        {
            g.setColour(juce::Colour(0xff2a2f37));
            g.fillRect(key.reduced(0.0f, 0.5f));
            g.setColour(colours::light.withAlpha(0.85f));
            g.setFont(fonts::bold(10.0f));
            g.drawText(rowLabel(row), key.reduced(8.0f, 0.0f), juce::Justification::centredLeft);
        }
        else
        {
            g.setColour(isBlack(pitch) ? juce::Colour(0xff111111) : juce::Colour(0xffe9e9e4));
            g.fillRect(isBlack(pitch) ? key.withWidth(key.getWidth() * 0.62f) : key);
            g.setColour(juce::Colours::black.withAlpha(0.35f));
            g.drawHorizontalLine(juce::roundToInt(y + (float) rowHeight()) - 1, 0.0f, key.getRight());
            if (pitch % 12 == 0)
            {
                g.setColour(colours::ink);
                g.setFont(fonts::bold(9.0f));
                g.drawText(noteName(pitch), key.reduced(4.0f, 0.0f), juce::Justification::centredRight);
            }
        }
    }

    // the 950: the samples its programme plays, named on their keys
    if (! drums && Rack::typeOf(machine) == Rack::M950)
    {
        g.setFont(fonts::bold(8.5f));
        const auto& sampler = machine == Rack::M950 ? state.processor.rack.sampler950 : state.processor.rack.sampler950b;
        const bool drumDisk = juce::File(sampler.diskPath()).getFileName().equalsIgnoreCase("Drums.hfe");
        for (const auto& span : sampler.keySpans())
        {
            int firstRow = rows(), lastRow = -1;
            for (int row = 0; row < rows(); ++row)
            {
                const int pitch = pitchOfRow(row);
                if (pitch >= span.low && pitch <= span.high)
                {
                    if (drumDisk)
                    {
                        const bool black = isBlack(pitch);
                        const float w = (float) gr.getX() * (black ? 0.62f : 1.f);
                        const juce::Rectangle<float> key(1.f, yOfRow(row), w - 2.f, (float)rowHeight());
                        g.setColour(black ? juce::Colour(0xff111111) : juce::Colour(0xffe9e9e4));
                        g.fillRect(key.reduced(0, 0.5f));
                        g.setColour(black ? juce::Colours::white : juce::Colours::black);
                        g.drawFittedText(juce::String(span.sample).trim(), key.toNearestInt().reduced(2, 0),
                                         juce::Justification::centredLeft, 1, 0.7f);
                    }
                    firstRow = juce::jmin(firstRow, row);
                    lastRow = juce::jmax(lastRow, row);
                }
            }
            if (lastRow < firstRow) continue;
            const float y = yOfRow(firstRow);
            const float h = (float) ((lastRow - firstRow + 1) * rowHeight());
            g.setColour(colour.withAlpha(0.18f));
            g.fillRect(juce::Rectangle<float>((float) gr.getX(), y, (float) gr.getWidth(), h));
            g.setColour(colour.brighter(0.3f));
            if (!drumDisk) g.drawText(juce::String(span.sample), juce::Rectangle<float>((float) gr.getX() + 4.0f, y, 160.0f, juce::jmin(h, 12.0f)),
                       juce::Justification::centredLeft);
        }
    }
    g.restoreState();

    // the grid: the beats and Q lines, and beyond the end of the part shaded
    g.saveState();
    g.reduceClipRegion(gr);
    for (int t = (int) std::floor(scrollTick / quantum()) * quantum(); ; t += quantum())
    {
        const float x = xOf(t);
        if (x > (float) gr.getRight()) break;
        const bool bar = t % ticksPerBar == 0, beat = t % ticksPerQuarter == 0;
        g.setColour(juce::Colours::black.withAlpha(bar ? 0.75f : beat ? 0.45f : 0.2f));
        g.drawVerticalLine(juce::roundToInt(x), (float) gr.getY(), (float) gr.getBottom());
    }
    const float end = xOf(partLength);
    if (end < (float) gr.getRight())
    {
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRect(juce::Rectangle<float>(end, (float) gr.getY(), (float) gr.getRight() - end, (float) gr.getHeight()));
    }

    // a mono line's slides: a note overlapping the next is drawn joined to it
    if (machineKind(machine) == MachineKind::Mono)
    {
        g.setColour(colour.brighter(0.4f));
        for (size_t i = 0; i + 1 < notes.size(); ++i)
        {
            const auto& a = notes[i];
            for (size_t j = i + 1; j < notes.size(); ++j)
            {
                const auto& b = notes[j];
                if (b.tick <= a.tick) continue;
                if (b.tick < a.tick + a.length)
                {
                    if (! pitchVisible(a.pitch) || ! pitchVisible(b.pitch)) break;
                    const auto ra = noteBounds(a), rb = noteBounds(b);
                    g.drawLine(rb.getX(), ra.getCentreY(), rb.getX() + 6.0f, rb.getCentreY(), 2.0f);
                }
                break;
            }
        }
    }

    // the notes
    for (int i = 0; i < (int) notes.size(); ++i)
    {
        const auto& n = notes[(size_t) i];
        if (rowOfPitch(n.pitch) < 0) continue;
        const auto r = noteBounds(n);
        if (r.getRight() < (float) gr.getX() || r.getX() > (float) gr.getRight()) continue;
        const bool sel = picked.count(i) > 0;
        const float strength = 0.45f + 0.55f * (float) n.velocity / 127.0f;
        const auto c = n.tick >= partLength ? colours::screw : colour.withMultipliedBrightness(strength);

        if (drums)
        {
            juce::Path d;
            d.addQuadrilateral(r.getCentreX(), r.getY(), r.getRight(), r.getCentreY(), r.getCentreX(), r.getBottom(), r.getX(), r.getCentreY());
            g.setColour(c);
            g.fillPath(d);
            g.setColour(sel ? colours::light : juce::Colours::black.withAlpha(0.7f));
            g.strokePath(d, juce::PathStrokeType(sel ? 2.0f : 1.0f));
        }
        else
        {
            g.setColour(c);
            g.fillRect(r);
            g.setColour(sel ? colours::light : juce::Colours::black.withAlpha(0.7f));
            g.drawRect(r, sel ? 2.0f : 1.0f);
        }
    }

    if (drag == Drag::Box)
    {
        g.setColour(colours::light.withAlpha(0.12f));
        g.fillRect(box);
        g.setColour(colours::light.withAlpha(0.6f));
        g.drawRect(box, 1.0f);
    }

    // where the song is playing, if in this part
    if (state.songPlaying() && stillValid())
    {
        const double at = state.now() - state.song().tracks[(size_t) ref.first].parts[(size_t) ref.second].start;
        if (at >= 0.0 && at < partLength)
        {
            g.setColour(colours::ledRed);
            g.fillRect(xOf(at) - 0.5f, (float) gr.getY(), 1.5f, (float) gr.getHeight());
        }
    }
    g.restoreState();

    // the velocity lane
    const auto vl = velocityLane();
    g.setColour(juce::Colour(0xff15181c));
    g.fillRect(vl);
    g.setColour(colours::light.withAlpha(0.5f));
    g.setFont(fonts::bold(9.0f));
    g.drawText("VELOCITY", 0, vl.getY(), vl.getX() - 6, 14, juce::Justification::centredRight);
    g.saveState();
    g.reduceClipRegion(vl);
    for (int i = 0; i < (int) notes.size(); ++i)
    {
        const auto& n = notes[(size_t) i];
        if (! pitchVisible(n.pitch)) continue;
        const float x = xOf(n.tick);
        const float h = (float) (vl.getHeight() - 4) * (float) n.velocity / 127.0f;
        g.setColour(picked.count(i) ? colours::light : colour.withMultipliedBrightness(0.5f + 0.5f * (float) n.velocity / 127.0f));
        g.fillRect(x, (float) vl.getBottom() - h, 3.0f, h);
    }
    g.restoreState();

    g.setColour(juce::Colours::black);
    g.drawRect(gr);
    g.drawRect(vl);
}

void PartEditor::resized()
{
    auto h = getLocalBounds().removeFromTop(headerHeight).reduced(8, 6);
    back.setBounds(h.removeFromLeft(100));

    zoomIn.setBounds(h.removeFromRight(30));
    h.removeFromRight(4);
    zoomOut.setBounds(h.removeFromRight(30));
    h.removeFromRight(16);
    quantizeButton.setBounds(h.removeFromRight(90));
    h.removeFromRight(4);
    qPad.setBounds(h.removeFromRight(70));
    h.removeFromRight(16);
    if (! drums)
    {
        scaleLock.setBounds(h.removeFromRight(toolButton));
        h.removeFromRight(toolGap);
    }
    for (int t = 1; t >= 0; --t)
    {
        tools[t].setBounds(h.removeFromRight(toolButton));
        h.removeFromRight(toolGap);
    }

    const auto gr = grid();
    vBar.setBounds(gr.getRight(), gr.getY(), scrollBar, gr.getHeight());
    const auto vl = velocityLane();
    hBar.setBounds(gr.getX(), vl.getBottom(), gr.getWidth(), scrollBar);

    // the whole part across the window, to start with
    if (gr.getWidth() > 0 && seenVersion >= 0 && scrollTick == 0.0)
        pxPerTick = juce::jlimit(0.02, 8.0, ((double) gr.getWidth() - 2.0 * inset) / juce::jmax(ticksPerBar, partLength));
    update();
}

//============================================================================== the mouse

void PartEditor::mouseMove(const juce::MouseEvent& e)
{
    const int i = noteAt(e.position);
    if (! grid().contains(e.getPosition())) setMouseCursor(juce::MouseCursor::NormalCursor);
    else if (state.editorTool == Tool::Eraser) setMouseCursor(i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    else if (state.editorTool == Tool::Pencil) setMouseCursor(juce::MouseCursor::CrosshairCursor);
    else if (i >= 0)                        setMouseCursor(onRightEdge(e.position, i) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor);
    else                                    setMouseCursor(juce::MouseCursor::NormalCursor);
}

void PartEditor::mouseDown(const juce::MouseEvent& e)
{
    downAt = e.position;
    lastX = e.position.x;
    before = notes;
    drag = Drag::None;
    dragNote = -1;
    paintPitch = paintLastTick = -1;

    // the velocity lane: drawn across
    if (velocityLane().contains(e.getPosition()) && state.editorTool != Tool::Eraser)
    {
        drag = Drag::Velocity;
        mouseDrag(e);
        return;
    }
    if (! grid().contains(e.getPosition())) return;

    const int i = noteAt(e.position);
    const int row = rowAt(e.position.y);

    if (!e.mods.isLeftButtonDown()) return;
    if (state.editorTool == Tool::Eraser)
    {
        picked.clear();
        drag = Drag::Erase;
        lastErase = e.position;
        mouseDrag(e);
        return;
    }
    if ((state.editorTool == Tool::Arrow || state.editorTool == Tool::Pencil) && e.getNumberOfClicks() == 2)
    {
        if (i >= 0)
        {
            notes.erase(notes.begin() + i);
            picked.clear();
            repaint(grid());
        }
        return;
    }

    // Pencil painting is add-only. It stays on the lane where the gesture began, fills
    // every crossed Q position, and leaves existing notes exactly as they were.
    if (state.editorTool == Tool::Pencil && row >= 0)
    {
        paintPitch = pitchOfRow(row);
        paintLastTick = paintTickAt(e.position.x);
        paintLength = drums ? ticksPerStep / 2 : quantum();
        paintVelocity = drums && e.mods.isAltDown() ? 127 : 100;
        drag = Drag::Paint;
        picked.clear();
        paintMidiNotes(notes, paintLastTick, paintLastTick, quantum(), paintPitch, paintLength, paintVelocity);
        repaint(grid());
        return;
    }

    if (i >= 0)
    {
        // pick it, and drag it - or its end
        if (e.mods.isShiftDown()) { if (! picked.erase(i)) picked.insert(i); repaint(); return; }
        if (picked.count(i) == 0) picked = { i };
        dragNote = i;
        if (e.mods.isCtrlDown())
        {
            copySelection = picked;
            drag = Drag::Copy;
        }
        else drag = onRightEdge(e.position, i) ? Drag::Resize : Drag::Move;
    }
    else
    {
        if (! e.mods.isShiftDown()) picked.clear();
        drag = Drag::Box;
        box = {};
    }
    repaint();
}

void PartEditor::mouseDrag(const juce::MouseEvent& e)
{
    switch (drag)
    {
        case Drag::Velocity:
        {
            // every note whose start the mouse passes over takes the velocity at its height
            const auto vl = velocityLane();
            const int v = juce::jlimit(1, 127, (int) std::lround((vl.getBottom() - e.position.y) / (vl.getHeight() - 4) * 127.0f));
            const float x0 = juce::jmin(lastX, e.position.x) - 3.0f;
            const float x1 = juce::jmax(lastX, e.position.x) + 3.0f;
            for (int i = 0; i < (int) notes.size(); ++i)
            {
                if (! pitchVisible(notes[(size_t) i].pitch)) continue;
                const float x = xOf(notes[(size_t) i].tick);
                if (x >= x0 && x <= x1 && (picked.empty() || picked.count(i))) notes[(size_t) i].velocity = v;
            }
            lastX = e.position.x;
            break;
        }

        case Drag::Copy:
        case Drag::Move:
        {
            if (dragNote < 0) break;
            const Note& anchor = before[(size_t) dragNote];
            const int dt = snap(anchor.tick + (e.position.x - downAt.x) / pxPerTick) - anchor.tick;
            const int dr = (int) std::floor((e.position.y - (float) grid().getY() + (float) scrollY) / (float) rowHeight())
                         - (int) std::floor((downAt.y - (float) grid().getY() + (float) scrollY) / (float) rowHeight());
            if (drag == Drag::Copy)
            {
                const int row = std::clamp(rowOfPitch(anchor.pitch) + dr, 0, rows() - 1);
                duplicateNotes(before, copySelection, dt, pitchOfRow(row) - anchor.pitch);
                break;
            }
            for (int i : picked)
            {
                Note n = before[(size_t) i];
                n.tick = juce::jlimit(0, partLength - 1, n.tick + dt);
                const int row = juce::jlimit(0, rows() - 1, rowOfPitch(n.pitch) + dr);
                n.pitch = pitchOfRow(row);
                notes[(size_t) i] = n;
            }
            break;
        }

        case Drag::Resize:
        {
            if (dragNote < 0) break;
            const Note& anchor = before[(size_t) dragNote];
            const int end = (int) std::lround((anchor.tick + anchor.length + (e.position.x - downAt.x) / pxPerTick) / quantum()) * quantum();
            const int dl = juce::jmax(quantum() / 4, end - anchor.tick) - anchor.length;
            for (int i : picked)
                notes[(size_t) i].length = juce::jmax(1, before[(size_t) i].length + dl);
            break;
        }

        case Drag::Erase:
        {
            const juce::Line<float> path(lastErase, e.position);
            notes.erase(std::remove_if(notes.begin(), notes.end(), [&](const Note& note)
            {
                if (!pitchVisible(note.pitch)) return false;
                const auto bounds = grid().toFloat().getIntersection(noteBounds(note));
                return !bounds.isEmpty() && (bounds.contains(lastErase) || bounds.contains(e.position)
                                             || bounds.intersects(path));
            }), notes.end());
            lastErase = e.position;
            repaint(grid());
            return;
        }
        case Drag::Paint:
            paintTo(e.position.x);
            repaint(grid());
            return;

        case Drag::Box:
            box = juce::Rectangle<float>(downAt, e.position);
            break;

        default: break;
    }
    repaint();
}

void PartEditor::mouseUp(const juce::MouseEvent& e)
{
    if (drag == Drag::Copy && e.mouseWasDraggedSinceMouseDown()) mouseDrag(e);
    if (drag == Drag::Erase && e.position != lastErase) mouseDrag(e);
    if (drag == Drag::Box)
    {
        for (int i = 0; i < (int) notes.size(); ++i)
            if (rowOfPitch(notes[(size_t) i].pitch) >= 0 && noteBounds(notes[(size_t) i]).intersects(box)) picked.insert(i);
        box = {};
        drag = Drag::None;
        repaint();
        return;
    }

    const bool changed = notes != before;
    drag = Drag::None;
    paintPitch = paintLastTick = -1;
    if (changed) commit();
    else         repaint();
}

void PartEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const double at = tickAt(e.position.x);
        pxPerTick = juce::jlimit(0.02, 8.0, pxPerTick * std::pow(1.25, w.deltaY * 4.0));
        scrollTick = juce::jmax(0.0, at - (e.position.x - (float) grid().getX() - inset) / pxPerTick);
    }
    else if (e.mods.isShiftDown())
    {
        scrollTick = juce::jmax(0.0, scrollTick - w.deltaY * 200.0 / pxPerTick);
    }
    else
    {
        scrollY -= (int) (w.deltaY * 160.0f);
    }
    update();
}

} // namespace arrange
