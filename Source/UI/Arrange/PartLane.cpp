// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "PartLane.h"
#include "Ruler.h"

#include <algorithm>
#include <cmath>
#include <limits>

using namespace rebirth1000;

namespace arrange
{

std::vector<std::pair<int, Part>> PartLane::clipboard;
PartLane::AutoClipboard PartLane::automationClipboard;

namespace
{
    // the patches a part on the machine can choose, by number, as the machine names them
    std::vector<std::string> patchNames(const RebirthProcessor& proc, int machine)
    {
        auto& rack = const_cast<RebirthProcessor&>(proc).rack;
        if (machine < 0 || machine >= Rack::channels) return {};
        return rack.visit(machine, [] (auto& x) -> std::vector<std::string>
        {
            using T = std::decay_t<decltype(x)>;
            if constexpr (std::is_same_v<T, SynthDX7>)
            {
                auto names = x.programNames();
                for (size_t i = 0; i < names.size(); ++i)
                    names[i] = juce::String(i + 1).paddedLeft('0', 2).toStdString() + " " + names[i];
                return names;
            }
            else if constexpr (std::is_same_v<T, Sampler950> || std::is_same_v<T, Synth106>) return x.programNames();
            else return {};
        });
    }

    // A part placed on a track, kept in order of start; returns where it went.
    void place(std::vector<Part>& parts, Part p)
    {
        const auto at = std::upper_bound(parts.begin(), parts.end(), p.start,
                                         [] (int start, const Part& q) { return start < q.start; });
        parts.insert(at, std::move(p));
    }

    // Where a part is now, after an edit has moved things about: the one at that start, of
    // that length and name.
    int find(const std::vector<Part>& parts, const Part& p, int first = 0)
    {
        for (int i = first; i < (int) parts.size(); ++i)
            if (parts[(size_t) i].start == p.start && parts[(size_t) i].length == p.length
                && parts[(size_t) i].sourceOffset == p.sourceOffset
                && parts[(size_t) i].name == p.name && parts[(size_t) i].muted == p.muted
                && parts[(size_t) i].colour == p.colour && parts[(size_t) i].loop == p.loop && parts[(size_t) i].program == p.program
                && parts[(size_t) i].notes == p.notes && parts[(size_t) i].automation == p.automation)
                return i;
        return -1;
    }

    bool valid(const Song& s, PartRef r)
    {
        return r.first >= 0 && r.first < (int) s.tracks.size()
            && r.second >= 0 && r.second < (int) s.tracks[(size_t) r.first].parts.size();
    }

    const Part& partOf(const Song& s, PartRef r) { return s.tracks[(size_t) r.first].parts[(size_t) r.second]; }

    juce::String patternName(int pattern)
    {
        return juce::String::charToString((juce::juce_wchar) ('A' + pattern / patternsPerBank)) + juce::String(pattern % patternsPerBank + 1);
    }
}

PartLane::PartLane(State& s) : state(s) {}

//============================================================================== geometry

int PartLane::rowAt(float y) const
{
    const int absolute = (int) std::floor(y + (float) state.scrollY);
    const int row = state.rowAtY(absolute);
    return row >= 0 && row < (int) state.song().tracks.size() && ! state.inAutomation(row, absolute) ? row : -1;
}

int PartLane::automationRowAt(float y) const
{
    const int absolute = (int) std::floor(y + (float) state.scrollY);
    const int row = state.rowAtY(absolute);
    return state.inAutomation(row, absolute) ? row : -1;
}

juce::Rectangle<float> PartLane::automationBounds(int row) const
{
    return { 0.0f, rowY(row) + (float) trackHeight, (float) getWidth(), (float) automationHeight };
}

int PartLane::automationOwner(int row) const
{
    return row == fxRow(state.song()) ? Rack::FX
         : juce::isPositiveAndBelow(row, (int) state.song().tracks.size()) ? state.song().tracks[(size_t) row].machine : -1;
}

const std::vector<AutoLane>& PartLane::automationLanes(const Song& song, int row) const
{
    return row == fxRow(song) ? song.fx : song.tracks[(size_t) row].automation;
}

std::vector<AutoLane>& PartLane::automationLanes(Song& song, int row) const
{
    return row == fxRow(song) ? song.fx : song.tracks[(size_t) row].automation;
}

AutoPoint PartLane::automationPoint(int row, juce::Point<float> position) const
{
    const int owner = automationOwner(row);
    const std::string& param = state.shownAutomation[(size_t) owner];
    const int index = state.processor.rack.paramIndex(owner, param);
    const auto bounds = automationBounds(row).reduced(0.0f, 5.0f);
    const float lo = state.processor.rack.paramLo(owner, index), hi = state.processor.rack.paramHi(owner, index);
    float value = lo + (1.0f - juce::jlimit(0.0f, 1.0f, (position.y - bounds.getY()) / bounds.getHeight())) * (hi - lo);
    if (state.processor.rack.paramStepped(owner, index)) value = juce::jlimit(lo, hi, std::round(value));
    return { state.snapped(state.tickAt(position.x)), value };
}

int PartLane::automationPointAt(int row, juce::Point<float> position) const
{
    const int owner = automationOwner(row);
    if (owner < 0 || owner >= Rack::owners) return -1;
    const std::string& param = state.shownAutomation[(size_t) owner];
    if (param.empty() || param == "-") return -1;
    const int index = state.processor.rack.paramIndex(owner, param);
    if (index < 0) return -1;
    const auto& lanes = automationLanes(state.song(), row);
    const auto lane = std::find_if(lanes.begin(), lanes.end(), [&] (const AutoLane& l) { return l.param == param; });
    if (lane == lanes.end()) return -1;
    const auto bounds = automationBounds(row).reduced(0.0f, 5.0f);
    const float lo = state.processor.rack.paramLo(owner, index), hi = state.processor.rack.paramHi(owner, index);
    auto yOf = [&] (float value)
    {
        return bounds.getY() + bounds.getHeight() * (1.0f - juce::jlimit(0.0f, 1.0f, (value - lo) / juce::jmax(1.0e-6f, hi - lo)));
    };
    int best = -1;
    float distance = 8.0f;
    for (int i = 0; i < (int) lane->points.size(); ++i)
    {
        const auto& point = lane->points[(size_t) i];
        const float d = position.getDistanceFrom({ (float) state.xOf(point.tick), yOf(point.value) });
        if (d < distance) { distance = d; best = i; }
    }
    return best;
}

int PartLane::clipAutomationPointAt(int row, juce::Point<float> position, int& partIndex) const
{
    partIndex = -1;
    if (row < 0 || row >= (int) state.song().tracks.size()) return -1;
    const int owner = automationOwner(row);
    const std::string& param = state.shownAutomation[(size_t) owner];
    const int index = state.processor.rack.paramIndex(owner, param);
    if (index < 0 || param.empty() || param == "-") return -1;
    const auto bounds = automationBounds(row).reduced(0.0f, 5.0f);
    const float lo = state.processor.rack.paramLo(owner, index), hi = state.processor.rack.paramHi(owner, index);
    auto yOf = [&] (float value) { return bounds.getY() + bounds.getHeight() * (1.0f - (value - lo) / juce::jmax(1.0e-6f, hi - lo)); };
    int best = -1; float distance = 8.0f;
    const auto& parts = state.song().tracks[(size_t) row].parts;
    for (int p = 0; p < (int) parts.size(); ++p)
    {
        const auto& part = parts[(size_t) p];
        const auto lane = std::find_if(part.automation.begin(), part.automation.end(), [&] (const AutoLane& l) { return l.param == param; });
        if (lane == part.automation.end()) continue;
        for (int i = 0; i < (int) lane->points.size(); ++i)
        {
            const auto& point = lane->points[(size_t) i];
            if (point.tick < part.sourceOffset || point.tick >= part.sourceOffset + part.length) continue;
            const int timeline = part.start + point.tick - part.sourceOffset;
            const float d = position.getDistanceFrom({ (float) state.xOf(timeline), yOf(point.value) });
            if (d < distance) { distance = d; best = i; partIndex = p; }
        }
    }
    return best;
}

bool PartLane::automationRefPoint(const AutoRef& ref, int& timeline, float& value,
                                  AutoLane::Interpolation* interpolation) const
{
    if (ref.row < 0 || ref.row > (int) state.song().tracks.size()) return false;
    const std::vector<AutoLane>* lanes = nullptr;
    const Part* part = nullptr;
    if (ref.part >= 0)
    {
        const auto& parts = state.song().tracks[(size_t) ref.row].parts;
        if (ref.part >= (int) parts.size()) return false;
        part = &parts[(size_t) ref.part];
        lanes = &part->automation;
    }
    else lanes = &automationLanes(state.song(), ref.row);
    const auto lane = std::find_if(lanes->begin(), lanes->end(), [&] (const AutoLane& l) { return l.param == ref.param; });
    if (lane == lanes->end()) return false;
    const auto point = std::find_if(lane->points.begin(), lane->points.end(), [&] (const AutoPoint& p) { return p.tick == ref.tick; });
    if (point == lane->points.end()) return false;
    timeline = part == nullptr ? point->tick : part->start + point->tick - part->sourceOffset;
    value = point->value;
    if (interpolation != nullptr) *interpolation = lane->interpolation;
    return true;
}

void PartLane::updateAutomationMove(const juce::MouseEvent& e)
{
    if (automationDragPoints.empty() || automationRow < 0) return;
    int delta = state.snapped(state.tickAt(e.position.x)) - state.snapped(state.tickAt(downAt.x));
    int minimum = -automationDragPoints.front().timeline;
    int maximum = std::numeric_limits<int>::max();
    for (const auto& point : automationDragPoints)
    {
        minimum = juce::jmax(minimum, -point.timeline);
        if (point.ref.part >= 0 && point.ref.row >= 0 && point.ref.row < (int) state.song().tracks.size())
        {
            const auto& parts = state.song().tracks[(size_t) point.ref.row].parts;
            if (point.ref.part < (int) parts.size())
            {
                const auto& part = parts[(size_t) point.ref.part];
                minimum = juce::jmax(minimum, part.start - point.timeline);
                maximum = juce::jmin(maximum, part.end() - 1 - point.timeline);
            }
        }
    }
    automationMoveTicks = juce::jlimit(minimum, maximum, delta);

    const int owner = automationOwner(automationRow);
    const int index = state.processor.rack.paramIndex(owner, automationParam);
    if (index < 0) return;
    const float lo = state.processor.rack.paramLo(owner, index), hi = state.processor.rack.paramHi(owner, index);
    const float height = automationBounds(automationRow).reduced(0.0f, 5.0f).getHeight();
    float dv = (downAt.y - e.position.y) / juce::jmax(1.0f, height) * (hi - lo);
    float lowDelta = -std::numeric_limits<float>::max(), highDelta = std::numeric_limits<float>::max();
    for (const auto& point : automationDragPoints)
    {
        lowDelta = juce::jmax(lowDelta, lo - point.value);
        highDelta = juce::jmin(highDelta, hi - point.value);
    }
    automationMoveValue = juce::jlimit(lowDelta, highDelta, dv);
    if (state.processor.rack.paramStepped(owner, index)) automationMoveValue = std::round(automationMoveValue);
}

void PartLane::updateAutomationBox(juce::Rectangle<float> area, bool additive)
{
    automationSelection = additive ? automationSelectionBeforeBox : std::vector<AutoRef>();
    if (automationRow < 0 || automationRow > (int) state.song().tracks.size()) return;
    const int owner = automationOwner(automationRow);
    const int index = state.processor.rack.paramIndex(owner, automationParam);
    if (index < 0) return;
    const auto bounds = automationBounds(automationRow).reduced(0.0f, 5.0f);
    const float lo = state.processor.rack.paramLo(owner, index), hi = state.processor.rack.paramHi(owner, index);
    auto yOf = [&] (float value) { return bounds.getY() + bounds.getHeight() * (1.0f - (value - lo) / juce::jmax(1.0e-6f, hi - lo)); };
    auto add = [&] (AutoRef ref, int timeline, float value)
    {
        if (! area.contains(juce::Point<float> { (float) state.xOf(timeline), yOf(value) })) return;
        const auto same = std::find_if(automationSelection.begin(), automationSelection.end(), [&] (const AutoRef& r)
        { return r.row == ref.row && r.part == ref.part && r.tick == ref.tick && r.param == ref.param; });
        if (same == automationSelection.end()) automationSelection.push_back(std::move(ref));
    };
    const auto& base = automationLanes(state.song(), automationRow);
    const auto trackLane = std::find_if(base.begin(), base.end(), [&] (const AutoLane& l) { return l.param == automationParam; });
    if (trackLane != base.end())
        for (const auto& point : trackLane->points) add({ automationRow, -1, point.tick, automationParam }, point.tick, point.value);
    if (automationRow >= (int) state.song().tracks.size()) return;
    const auto& track = state.song().tracks[(size_t) automationRow];
    for (int p = 0; p < (int) track.parts.size(); ++p)
    {
        const auto& part = track.parts[(size_t) p];
        const auto lane = std::find_if(part.automation.begin(), part.automation.end(), [&] (const AutoLane& l) { return l.param == automationParam; });
        if (lane == part.automation.end()) continue;
        for (const auto& point : lane->points)
            if (point.tick >= part.sourceOffset && point.tick < part.sourceOffset + part.length)
                add({ automationRow, p, point.tick, automationParam },
                    part.start + point.tick - part.sourceOffset, point.value);
    }
}

void PartLane::updateAutomationDraft(int row, juce::Point<float> position)
{
    AutoPoint point = automationPoint(row, position);
    if (automationPart >= 0 && row < (int) state.song().tracks.size()
        && automationPart < (int) state.song().tracks[(size_t) row].parts.size())
    {
        const auto& part = state.song().tracks[(size_t) row].parts[(size_t) automationPart];
        point.tick = part.sourceOffset + juce::jlimit(0, part.length - 1, point.tick - part.start);
    }
    if (lastPaint.tick < 0) lastPaint = point;
    auto first = lastPaint, last = point;
    if (first.tick > last.tick) std::swap(first, last);
    auto atTick = [&](int tick) { return std::lower_bound(automationDraft.begin(), automationDraft.end(), tick,
        [](const AutoPoint& p, int t) { return p.tick < t; }); };
    std::vector<AutoPoint> stroke;
    if (!automationOriginal.empty() && first.tick > 0)
        stroke.push_back({first.tick - 1, automationAt(automationDraft, first.tick - 1, paintStepped)});
    const int owner = automationOwner(row);
    const bool discrete = state.processor.rack.paramStepped(owner, state.processor.rack.paramIndex(owner, automationParam));
    const int stride = juce::jmax(1, state.grid());
    for (int tick = first.tick; tick < last.tick; tick += stride)
    {
        const float fraction = float(tick - first.tick) / float(last.tick - first.tick);
        const float value = first.value + fraction * (last.value - first.value);
        stroke.push_back({tick, discrete ? std::round(value) : value});
    }
    stroke.push_back(first.tick == last.tick ? point : last);
    if (!automationOriginal.empty())
        stroke.push_back({last.tick + 1, automationAt(automationDraft, last.tick + 1, paintStepped)});
    auto pos = automationDraft.erase(atTick(stroke.front().tick), atTick(stroke.back().tick + 1));
    automationDraft.insert(pos, stroke.begin(), stroke.end());
    lastPaint = point;
}

void PartLane::commitAutomationDraft()
{
    if (automationRow < 0 || automationParam.empty() || automationParam == "-" || automationDraft == automationOriginal) return;
    const int row = automationRow;
    const std::string param = automationParam;
    const auto points = automationDraft;
    const int part = automationPart;
    state.doc().edit([this, row, part, param, points] (Song& song)
    {
        if (part >= 0 && row < (int) song.tracks.size() && part < (int) song.tracks[(size_t) row].parts.size())
            replaceAutomation(song.tracks[(size_t) row].parts[(size_t) part].automation, param, points);
        else replaceAutomation(automationLanes(song, row), param, points);
    });
}

juce::Rectangle<float> PartLane::partBounds(int track, const Part& p) const
{
    const float x0 = (float) state.xOf(p.start), x1 = (float) state.xOf(p.end());
    return { x0, rowY(track) + 3.0f, juce::jmax(3.0f, x1 - x0), (float) trackHeight - 6.0f };
}

bool PartLane::partAt(juce::Point<float> pos, PartRef& ref) const
{
    const int row = rowAt(pos.y);
    if (row < 0) return false;
    const auto& parts = state.song().tracks[(size_t) row].parts;
    for (int i = (int) parts.size() - 1; i >= 0; --i)   // the last drawn, on top
        if (partBounds(row, parts[(size_t) i]).contains(pos))
        {
            ref = { row, i };
            return true;
        }
    return false;
}

bool PartLane::onRightEdge(juce::Point<float> pos, PartRef ref) const
{
    if (! valid(state.song(), ref)) return false;
    const auto b = partBounds(ref.first, partOf(state.song(), ref));
    return pos.x >= b.getRight() - 6.0f && (b.getWidth() > 12.0f || pos.x >= b.getCentreX());
}

bool PartLane::onLeftEdge(juce::Point<float> pos, PartRef ref) const
{
    if (! valid(state.song(), ref)) return false;
    const auto b = partBounds(ref.first, partOf(state.song(), ref));
    return pos.x <= b.getX() + 6.0f && (b.getWidth() > 12.0f || pos.x < b.getCentreX());
}

int PartLane::dragTicks(const juce::MouseEvent& e) const
{
    if (! valid(state.song(), anchor)) return 0;
    const auto& song = state.song();
    const int from = partOf(song, anchor).start;
    int to = state.snapped(from + (e.position.x - downAt.x) / state.pxPerTick);

    // nothing picked goes before the top of the song
    int earliest = from;
    for (const auto& r : state.selection)
        if (valid(song, r)) earliest = juce::jmin(earliest, partOf(song, r).start);
    to = juce::jmax(to, from - earliest);
    return to - from;
}

int PartLane::dragTracks(const juce::MouseEvent& e) const
{
    const int from = state.rowAtY((int) (downAt.y + (float) state.scrollY));
    const int to = state.rowAtY((int) (e.position.y + (float) state.scrollY));
    return from >= 0 && to >= 0 ? state.slotOf(to) - state.slotOf(from) : 0;
}

int PartLane::targetTrack(int from, int by) const
{
    // by rows shown: a machine out of the rack is stepped over
    const auto& tracks = state.song().tracks;
    const int slot = juce::jlimit(0, state.slotOf((int) tracks.size()) - 1, state.slotOf(from) + by);
    const int to = juce::jmax(0, state.rowOfSlot(slot));
    return machineKind(tracks[(size_t) to].machine) == machineKind(tracks[(size_t) from].machine) ? to : from;
}

//============================================================================== painting

void PartLane::paintPart(juce::Graphics& g, juce::Rectangle<float> r, const Part& p, juce::Colour colour,
                         bool selected, int machine) const
{
    if (p.colour >= 0) colour = trackColour(p.colour).withAlpha(colour.getFloatAlpha());
    const auto fill = p.muted ? colour.withMultipliedSaturation(0.2f).withAlpha(0.35f) : colour.withAlpha(0.8f);
    g.setColour(fill);
    g.fillRoundedRectangle(r, 3.0f);

    // a miniature of the notes, over the range of pitches the part uses
    if (! p.notes.empty() && r.getWidth() > 6.0f)
    {
        int lo = 127, hi = 0;
        for (const auto& n : p.notes)
            if (n.tick >= p.sourceOffset && n.tick < p.sourceOffset + p.length)
            {
                lo = juce::jmin(lo, n.pitch);
                hi = juce::jmax(hi, n.pitch);
            }
        if (lo > hi) lo = hi = 60;
        const auto body = r.reduced(2.0f, 3.0f).withTrimmedTop(11.0f);
        const bool drums = machineKind(machine) == MachineKind::Drums;

        g.setColour(juce::Colours::black.withAlpha(p.muted ? 0.3f : 0.65f));
        for (const auto& n : p.notes)
        {
            if (n.tick < p.sourceOffset || n.tick >= p.sourceOffset + p.length) continue;
            const float y = hi == lo ? body.getCentreY()
                                     : body.getBottom() - (float) (n.pitch - lo) / (float) (hi - lo) * (body.getHeight() - 2.0f) - 1.0f;
            const float local = (float) (n.tick - p.sourceOffset);
            const float x0 = r.getX() + local * (float) state.pxPerTick;
            const float x1 = drums ? x0 + 1.5f : juce::jmin(r.getRight(), x0 + (float) (n.length * state.pxPerTick));
            g.fillRect(x0, y - 1.0f, juce::jmax(1.5f, x1 - x0), 2.0f);
        }
    }

    if (p.name.size() > 0 && r.getWidth() > 18.0f)
    {
        g.setColour(colours::ink.withAlpha(p.muted ? 0.5f : 0.9f));
        g.setFont(fonts::bold(9.5f));
        g.drawText(juce::String(p.name), r.reduced(4.0f, 1.0f).withHeight(12.0f), juce::Justification::centredLeft);
    }

    // the patch it changes to, at the other end of its top line
    if (p.program >= 0 && takesPatches(machine) && r.getWidth() > 60.0f)
    {
        const auto names = patchNames(state.processor, machine);
        const juce::String patch = p.program < (int) names.size() ? juce::String(names[(size_t) p.program]) : "PATCH " + juce::String(p.program + 1);
        g.setColour(colours::ink.withAlpha(p.muted ? 0.5f : 0.9f));
        g.setFont(fonts::bold(9.0f));
        g.drawText(patch.trim(), r.reduced(4.0f, 1.0f).withHeight(12.0f), juce::Justification::centredRight);
    }

    g.setColour(selected ? colours::light : juce::Colours::black.withAlpha(0.6f));
    g.drawRoundedRectangle(r.reduced(0.5f), 3.0f, selected ? 2.0f : 1.0f);
}

//
// A row's automation in its own lane under the parts: held before its first point and after
// its last, with steps for switches and straight interpolation for continuous controls.
//
void PartLane::previewAutomation(std::vector<AutoLane>& lanes, int row, int part) const
{
    if (row != automationRow) return;
    if (drag == Drag::AutomationDraw && part == automationPart)
        replaceAutomation(lanes, automationParam, automationDraft);
    if (drag != Drag::AutomationMove) return;
    for (auto& lane : lanes)
    {
        if (lane.param != automationParam) continue;
        for (auto& point : lane.points)
            for (const auto& moving : automationDragPoints)
                if (moving.ref.part == part && moving.ref.tick == point.tick)
                {
                    point.tick += automationMoveTicks;
                    point.value += automationMoveValue;
                    break;
                }
        std::stable_sort(lane.points.begin(), lane.points.end(), [](auto a, auto b) { return a.tick < b.tick; });
    }
}

void PartLane::paintAutomation(juce::Graphics& g, int row, int owner, const std::vector<AutoLane>& lanes) const
{
    if (! state.automationVisible) return;
    static const juce::Colour inks[] = { colours::light, colours::stepYellow, colours::ledGreen,
                                         juce::Colour(0xff7fd6ff), juce::Colour(0xffff9fd0) };

    const auto bounds = automationBounds(row);
    if (bounds.getY() > (float) getHeight() || bounds.getBottom() < 0.0f) return;

    const auto& rack = state.processor.rack;
    const float top = bounds.getY() + 5.0f, height = bounds.getHeight() - 10.0f;
    const float width = (float) getWidth();
    const auto& visibleLanes = lanes;

    for (size_t l = 0; l < visibleLanes.size(); ++l)
    {
        const auto& lane = visibleLanes[l];
        const int param = rack.paramIndex(owner, lane.param);
        if (param < 0 || lane.points.empty() || ! state.shows(owner, lane.param)) continue;
        const auto& points = lane.points;
        if (points.empty()) continue;
        const float lo = rack.paramLo(owner, param), hi = rack.paramHi(owner, param);
        const bool stepped = rack.paramStepped(owner, param) || lane.interpolation == AutoLane::Interpolation::Step;
        auto yOf = [&] (float v) { return top + height * (1.0f - juce::jlimit(0.0f, 1.0f, (v - lo) / juce::jmax(1.0e-6f, hi - lo))); };

        juce::Path path;
        path.startNewSubPath(0.0f, yOf(points.front().value));
        float lastY = yOf(points.front().value);
        for (const auto& p : points)
        {
            const float x = (float) state.xOf(p.tick), py = yOf(p.value);
            if (stepped) path.lineTo(x, lastY);
            path.lineTo(x, py);
            lastY = py;
        }
        path.lineTo(width, lastY);

        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.strokePath(path, juce::PathStrokeType(3.0f));
        const auto ink = inks[l % (sizeof inks / sizeof inks[0])];
        g.setColour(ink.withAlpha(0.9f));
        g.strokePath(path, juce::PathStrokeType(1.5f));

        // The selected parameter is editable, so show each of its points as a handle.
        if (owner >= 0 && owner < Rack::owners && state.shownAutomation[(size_t) owner] == lane.param)
        {
            for (const auto& p : points)
            {
                const juce::Point<float> centre { (float) state.xOf(p.tick), yOf(p.value) };
                const bool selected = std::any_of(automationSelection.begin(), automationSelection.end(), [&] (const AutoRef& ref)
                {
                    if (ref.row != row || ref.param != lane.param) return false;
                    if (ref.part < 0) return ref.tick == p.tick;
                    if (ref.row < 0 || ref.row >= (int) state.song().tracks.size()) return false;
                    if (ref.part >= (int) state.song().tracks[(size_t) ref.row].parts.size()) return false;
                    const auto& part = state.song().tracks[(size_t) ref.row].parts[(size_t) ref.part];
                    return part.start + ref.tick - part.sourceOffset == p.tick;
                });
                g.setColour(juce::Colours::black.withAlpha(0.8f));
                g.fillEllipse(juce::Rectangle<float>(selected ? 11.0f : 8.0f, selected ? 11.0f : 8.0f).withCentre(centre));
                g.setColour(selected ? ink.brighter(0.9f) : ink);
                g.fillEllipse(juce::Rectangle<float>(selected ? 7.0f : 5.0f, selected ? 7.0f : 5.0f).withCentre(centre));
                if (selected)
                {
                    g.setColour(juce::Colours::white.withAlpha(0.8f));
                    g.drawEllipse(juce::Rectangle<float>(9.0f, 9.0f).withCentre(centre), 1.0f);
                }
            }
        }
    }
}

void PartLane::paint(juce::Graphics& g)
{
    const auto& song = state.song();
    const auto& tracks = song.tracks;

    g.fillAll(juce::Colour(0xff181b20));

    // the lanes, and FX's under them
    for (int i = 0; i < rowCount(song); ++i)
    {
        if (! state.shown(i)) continue;
        const float y = rowY(i);
        if (y > (float) getHeight() || y + trackHeight + (state.automationVisible ? automationHeight : 0) < 0.0f) continue;
        const auto fill = i == fxRow(song)  ? juce::Colour(0xff191b20)
                        : i == state.track  ? juce::Colour(0xff272c35)
                        : i % 2 == 0        ? juce::Colour(0xff1f2329) : juce::Colour(0xff1c1f25);
        g.setColour(fill);
        g.fillRect(0.0f, y, (float) getWidth(), (float) trackHeight);
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.drawHorizontalLine(juce::roundToInt(y) + trackHeight - 1, 0.0f, (float) getWidth());
        if (state.automationVisible)
        {
            g.setColour(juce::Colour(0xff15181d));
            g.fillRect(0.0f, y + (float) trackHeight, (float) getWidth(), (float) automationHeight);
            g.setColour(juce::Colours::black.withAlpha(0.65f));
            g.drawHorizontalLine(juce::roundToInt(y) + trackHeight + automationHeight - 1, 0.0f, (float) getWidth());
        }
    }

    // the cycle, faintly, and the grid
    const float lx = (float) state.xOf(song.left), rx = (float) state.xOf(song.right);
    g.setColour(song.cycle ? colours::ledGreen.withAlpha(0.06f) : colours::light.withAlpha(0.025f));
    g.fillRect(lx, 0.0f, rx - lx, (float) getHeight());
    drawGrid(g, state, getLocalBounds(), true);

    // the parts
    for (int t = 0; t < (int) tracks.size(); ++t)
    {
        if (! state.shown(t)) continue;
        const float y = rowY(t);
        if (y > (float) getHeight() || y + trackHeight < 0.0f) continue;
        const auto colour = trackColour(tracks[(size_t) t].colour);
        const auto& parts = tracks[(size_t) t].parts;

        for (int i = 0; i < (int) parts.size(); ++i)
        {
            const auto r = partBounds(t, parts[(size_t) i]);
            if (r.getRight() < 0.0f || r.getX() > (float) getWidth()) continue;
            const bool picked = state.selection.count({ t, i }) > 0;
            const bool resizing = drag == Drag::ResizeLeft || drag == Drag::ResizeRight;
            const bool moving = (picked && drag == Drag::Move) || (resizing && anchor == PartRef { t, i });
            paintPart(g, r, parts[(size_t) i], colour.withAlpha(moving ? 0.4f : 1.0f), picked, tracks[(size_t) t].machine);
        }
    }

    // Track lanes and clip-owned lanes share the same display. Clip points are translated
    // from their source coordinates to the song timeline only for drawing/playback.
    for (int t = 0; t < (int) tracks.size(); ++t)
        if (state.shown(t))
        {
            auto shown = tracks[(size_t) t].automation;
            previewAutomation(shown, t, -1);
            const auto& parts = tracks[(size_t) t].parts;
            for (const auto& part : parts)
            {
                std::vector<AutoLane> preview;
                const int index = int(&part - parts.data());
                const bool editing = t == automationRow && (drag == Drag::AutomationMove
                    || (drag == Drag::AutomationDraw && index == automationPart));
                if (editing)
                {
                    preview = part.automation;
                    previewAutomation(preview, t, index);
                }
                for (const auto& lane : editing ? preview : part.automation)
                    for (const auto& point : lane.points)
                        if (point.tick >= part.sourceOffset && point.tick < part.sourceOffset + part.length)
                        {
                            setAutomationPoint(shown, lane.param, { part.start + point.tick - part.sourceOffset, point.value });
                            auto found = std::find_if(shown.begin(), shown.end(), [&] (const AutoLane& l) { return l.param == lane.param; });
                            if (found != shown.end()) found->interpolation = lane.interpolation;
                        }
            }
            paintAutomation(g, t, tracks[(size_t) t].machine, shown);
        }
    auto fx = song.fx;
    previewAutomation(fx, fxRow(song), -1);
    paintAutomation(g, fxRow(song), Rack::FX, fx);

    // what a drag would do
    const auto mouse = getMouseXYRelative().toFloat();
    if ((drag == Drag::Move || drag == Drag::Copy) && valid(song, anchor))
    {
        const int dt = state.snapped(partOf(song, anchor).start + (mouse.x - downAt.x) / state.pxPerTick) - partOf(song, anchor).start;
        const int fromRow = state.rowAtY((int) (downAt.y + (float) state.scrollY));
        const int toRow = state.rowAtY((int) (mouse.y + (float) state.scrollY));
        const int dr = fromRow >= 0 && toRow >= 0 ? state.slotOf(toRow) - state.slotOf(fromRow) : 0;
        for (const auto& r : state.selection)
        {
            if (! valid(song, r)) continue;
            Part ghost = partOf(song, r);
            ghost.start = juce::jmax(0, ghost.start + dt);
            const int to = targetTrack(r.first, dr);
            paintPart(g, partBounds(to, ghost), ghost, trackColour(tracks[(size_t) to].colour).withAlpha(0.75f), true,
                      tracks[(size_t) r.first].machine);
        }
    }
    else if ((drag == Drag::ResizeLeft || drag == Drag::ResizeRight) && valid(song, anchor))
    {
        // the part as it will be; a left trim changes only its exposed source window
        Part ghost = partOf(song, anchor);
        if (drag == Drag::ResizeLeft) resizePartLeft(ghost, resizeTo);
        else resizePart(ghost, resizeTo - ghost.start);
        paintPart(g, partBounds(anchor.first, ghost), ghost, trackColour(tracks[(size_t) anchor.first].colour).withAlpha(0.75f),
                  true, tracks[(size_t) anchor.first].machine);
        g.setColour(colours::light);
        g.drawRoundedRectangle(partBounds(anchor.first, ghost), 3.0f, 1.5f);
    }
    else if (drag == Drag::Draw && drawTrack >= 0)
    {
        const float x0 = (float) state.xOf(drawFrom), x1 = (float) state.xOf(drawTo);
        g.setColour(trackColour(tracks[(size_t) drawTrack].colour).withAlpha(0.5f));
        g.fillRoundedRectangle(x0, rowY(drawTrack) + 3.0f, x1 - x0, (float) trackHeight - 6.0f, 3.0f);
    }
    else if (drag == Drag::Box || drag == Drag::AutomationBox)
    {
        g.setColour(colours::light.withAlpha(0.12f));
        g.fillRect(box);
        g.setColour(colours::light.withAlpha(0.6f));
        g.drawRect(box, 1.0f);
    }

    if (drag == Drag::AutomationMove && ! automationDragPoints.empty())
    {
        const int owner = automationOwner(automationRow);
        const int index = state.processor.rack.paramIndex(owner, automationParam);
        if (index >= 0)
        {
            const auto bounds = automationBounds(automationRow).reduced(0.0f, 5.0f);
            const float lo = state.processor.rack.paramLo(owner, index), hi = state.processor.rack.paramHi(owner, index);
            auto yOf = [&] (float value) { return bounds.getY() + bounds.getHeight() * (1.0f - (value - lo) / juce::jmax(1.0e-6f, hi - lo)); };
            g.setColour(colours::ledBlue.brighter(0.8f));
            for (const auto& point : automationDragPoints)
                g.fillEllipse(juce::Rectangle<float>(9.0f, 9.0f).withCentre(
                    { (float) state.xOf(point.timeline + automationMoveTicks), yOf(point.value + automationMoveValue) }));
        }
    }

    // the cursor, and where the song is playing
    const float cx = (float) state.xOf(song.cursor);
    g.setColour(colours::light.withAlpha(0.5f));
    g.drawVerticalLine(juce::roundToInt(cx), 0.0f, (float) getHeight());
    if (state.songPlaying())
    {
        g.setColour(colours::ledRed);
        g.fillRect((float) state.xOf(state.now()) - 0.5f, 0.0f, 1.5f, (float) getHeight());
    }
}

//============================================================================== the mouse

void PartLane::mouseMove(const juce::MouseEvent& e)
{
    const int autoRow = automationRowAt(e.position.y);
    if (autoRow >= 0)
    {
        int partIndex = -1;
        int point = automationPointAt(autoRow, e.position);
        if (point < 0) point = clipAutomationPointAt(autoRow, e.position, partIndex);
        setMouseCursor(state.arrangeTool == Tool::Pencil ? juce::MouseCursor::CrosshairCursor
                     : (state.arrangeTool == Tool::Arrow && point >= 0) ? juce::MouseCursor::DraggingHandCursor
                     : (state.arrangeTool == Tool::Eraser && point >= 0) ? juce::MouseCursor::PointingHandCursor
                     : juce::MouseCursor::NormalCursor);
        return;
    }
    PartRef ref;
    const bool over = partAt(e.position, ref);

    switch (state.arrangeTool)
    {
        case Tool::Pencil:   setMouseCursor(juce::MouseCursor::CrosshairCursor); break;
        case Tool::Eraser:
        case Tool::Glue:
        case Tool::Scissors: setMouseCursor(over ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor); break;
        default:
            setMouseCursor(over && (onLeftEdge(e.position, ref) || onRightEdge(e.position, ref)) ? juce::MouseCursor::LeftRightResizeCursor
                         : over ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }
}

void PartLane::mouseDown(const juce::MouseEvent& e)
{
    downAt = e.position;
    drag = Drag::None;

    if (e.mods.isPopupMenu())
    {
        toolbox(e);
        return;
    }

    const int autoRow = automationRowAt(e.position.y);
    if (autoRow >= 0)
    {
        const int owner = automationOwner(autoRow);
        if (owner < 0 || owner >= Rack::owners) return;
        const std::string param = state.shownAutomation[(size_t) owner];
        const int paramIndex = state.processor.rack.paramIndex(owner, param);
        if (param.empty() || param == "-" || paramIndex < 0) return;   // "All" is display-only

        const auto& lanes = automationLanes(state.song(), autoRow);
        const auto lane = std::find_if(lanes.begin(), lanes.end(), [&] (const AutoLane& l) { return l.param == param; });
        int partIndex = -1;
        int point = automationPointAt(autoRow, e.position);
        if (point < 0) point = clipAutomationPointAt(autoRow, e.position, partIndex);
        if (state.arrangeTool == Tool::Arrow && point >= 0)
        {
            int sourceTick = 0;
            if (partIndex >= 0)
            {
                const auto& owned = state.song().tracks[(size_t) autoRow].parts[(size_t) partIndex].automation;
                const auto ownedLane = std::find_if(owned.begin(), owned.end(), [&] (const AutoLane& l) { return l.param == param; });
                if (ownedLane != owned.end() && point < (int) ownedLane->points.size()) sourceTick = ownedLane->points[(size_t) point].tick;
            }
            else if (lane != lanes.end() && point < (int) lane->points.size()) sourceTick = lane->points[(size_t) point].tick;
            AutoRef picked { autoRow, partIndex, sourceTick, param };
            const auto same = std::find_if(automationSelection.begin(), automationSelection.end(), [&] (const AutoRef& r)
            { return r.row == picked.row && r.part == picked.part && r.tick == picked.tick && r.param == picked.param; });
            if (e.mods.isShiftDown())
            {
                if (same == automationSelection.end()) automationSelection.push_back(picked);
                else automationSelection.erase(same);
            }
            else if (same == automationSelection.end()) automationSelection = { picked };
            state.selection.clear();

            const auto selected = std::find_if(automationSelection.begin(), automationSelection.end(), [&] (const AutoRef& r)
            { return r.row == picked.row && r.part == picked.part && r.tick == picked.tick && r.param == picked.param; });
            if (selected != automationSelection.end())
            {
                automationRow = autoRow;
                automationParam = param;
                automationDragPoints.clear();
                for (const auto& ref : automationSelection)
                {
                    if (ref.row != autoRow || ref.param != param) continue;
                    int timeline = 0; float value = 0.0f;
                    if (automationRefPoint(ref, timeline, value)) automationDragPoints.push_back({ ref, timeline, value });
                }
                automationMoveTicks = 0;
                automationMoveValue = 0.0f;
                drag = Drag::AutomationMove;
            }
        }
        else if (state.arrangeTool == Tool::Arrow)
        {
            automationRow = autoRow;
            automationParam = param;
            automationSelectionBeforeBox = automationSelection;
            if (! e.mods.isShiftDown()) automationSelection.clear();
            state.selection.clear();
            drag = Drag::AutomationBox;
            box = {};
        }
        else if (state.arrangeTool == Tool::Eraser && point >= 0)
        {
            state.doc().edit([this, autoRow, partIndex, param, point] (Song& song)
            {
                if (partIndex >= 0 && autoRow < (int) song.tracks.size()
                    && partIndex < (int) song.tracks[(size_t) autoRow].parts.size())
                    deleteAutomationPoint(song.tracks[(size_t) autoRow].parts[(size_t) partIndex].automation, param, (size_t) point);
                else deleteAutomationPoint(automationLanes(song, autoRow), param, (size_t) point);
            });
        }
        else if (state.arrangeTool == Tool::Pencil)
        {
            automationRow = autoRow;
            automationParam = param;
            if (partIndex < 0 && autoRow < (int) state.song().tracks.size())
            {
                const int tick = (int) state.tickAt(e.position.x);
                const auto& parts = state.song().tracks[(size_t) autoRow].parts;
                for (int i = 0; i < (int) parts.size(); ++i)
                    if (tick >= parts[i].start && tick < parts[i].end()
                        && std::any_of(parts[i].automation.begin(), parts[i].automation.end(),
                            [&](const AutoLane& l) { return l.param == param; })) partIndex = i;
            }
            automationPart = partIndex;
            lastPaint.tick = -1;
            paintStepped = state.processor.rack.paramStepped(owner, paramIndex)
                || (lane != lanes.end() && lane->interpolation == AutoLane::Interpolation::Step);
            if (partIndex >= 0)
            {
                const auto& partLanes = state.song().tracks[(size_t) autoRow].parts[(size_t) partIndex].automation;
                const auto partLane = std::find_if(partLanes.begin(), partLanes.end(), [&] (const AutoLane& l) { return l.param == param; });
                automationOriginal = partLane == partLanes.end() ? std::vector<AutoPoint>() : partLane->points;
                if (partLane != partLanes.end()) paintStepped = state.processor.rack.paramStepped(owner, paramIndex) || partLane->interpolation == AutoLane::Interpolation::Step;
            }
            else automationOriginal = lane == lanes.end() ? std::vector<AutoPoint>() : lane->points;
            automationDraft = automationOriginal;
            automationPointIndex = point;
            drag = Drag::AutomationDraw;
            updateAutomationDraft(autoRow, e.position);
        }
        state.repaintAll();
        return;
    }

    const int row = rowAt(e.position.y);
    automationSelection.clear();
    if (row >= 0) { state.track = row; state.trackSelected = true; }

    PartRef ref;
    const bool over = partAt(e.position, ref);
    const auto& song = state.song();

    switch (state.arrangeTool)
    {
        case Tool::Arrow:
            if (! over)
            {
                if (! e.mods.isShiftDown()) state.selection.clear();
                drag = Drag::Box;
                box = {};
                break;
            }
            if (e.mods.isShiftDown())
            {
                if (! state.selection.erase(ref)) state.selection.insert(ref);
                break;
            }
            if (state.selection.count(ref) == 0) state.selection = { ref };
            anchor = ref;
            if (onLeftEdge(e.position, ref))
            {
                drag = Drag::ResizeLeft;
                resizeTo = partOf(song, ref).start;
            }
            else if (onRightEdge(e.position, ref))
            {
                drag = Drag::ResizeRight;
                resizeTo = partOf(song, ref).end();
            }
            else
            {
                drag = e.mods.isAltDown() || e.mods.isCtrlDown() ? Drag::Copy : Drag::Move;
            }
            break;

        case Tool::Pencil:
            if (row < 0) break;
            drag = Drag::Draw;
            drawTrack = row;
            drawFrom = state.snappedDown(state.tickAt(e.position.x));
            drawTo = drawFrom + juce::jmax(state.grid(), ticksPerBar);
            break;

        case Tool::Eraser:
            if (over)
            {
                state.doc().edit([ref] (Song& s) { s.tracks[(size_t) ref.first].parts.erase(s.tracks[(size_t) ref.first].parts.begin() + ref.second); });
                state.selection.clear();
            }
            break;

        case Tool::Scissors:
            if (over)
            {
                const Part& p = partOf(song, ref);
                const int cut = state.snapped(state.tickAt(e.position.x));
                if (cut > p.start && cut < p.end())
                {
                    state.doc().edit([ref, cut] (Song& s)
                    {
                        auto& parts = s.tracks[(size_t) ref.first].parts;
                        Part left = parts[(size_t) ref.second], right = left;
                        const int offset = cut - left.start;

                        left.length = offset;
                        right.start = cut;
                        right.length -= offset;
                        right.sourceOffset += offset;

                        parts.erase(parts.begin() + ref.second);
                        place(parts, left);
                        place(parts, right);
                    });
                    state.selection.clear();
                }
            }
            break;

        case Tool::Glue:
            if (over)
            {
                const auto& parts = song.tracks[(size_t) ref.first].parts;
                if (ref.second + 1 < (int) parts.size())
                {
                    state.doc().edit([ref] (Song& s)
                    {
                        auto& ps = s.tracks[(size_t) ref.first].parts;
                        Part& a = ps[(size_t) ref.second];
                        const Part b = ps[(size_t) ref.second + 1];
                        const int newLength = juce::jmax(a.length, b.end() - a.start);
                        resizePart(a, newLength);
                        for (auto n : b.notes)
                            if (n.tick >= b.sourceOffset && n.tick < b.sourceOffset + b.length)
                            {
                                const int timelineTick = b.start + n.tick - b.sourceOffset;
                                n.tick = a.sourceOffset + timelineTick - a.start;
                                a.notes.push_back(n);
                            }
                        for (const auto& lane : b.automation)
                        {
                            for (const auto& point : lane.points)
                                if (point.tick >= b.sourceOffset && point.tick < b.sourceOffset + b.length)
                                {
                                    const int timelineTick = b.start + point.tick - b.sourceOffset;
                                    setAutomationPoint(a.automation, lane.param,
                                                       { a.sourceOffset + timelineTick - a.start, point.value });
                                }
                            auto merged = std::find_if(a.automation.begin(), a.automation.end(),
                                                       [&] (const AutoLane& l) { return l.param == lane.param; });
                            if (merged != a.automation.end()) merged->interpolation = lane.interpolation;
                        }
                        a.sortNotes();
                        ps.erase(ps.begin() + ref.second + 1);
                    });
                    state.selection = { ref };
                }
            }
            break;

        default: break;
    }

    state.repaintAll();
}

void PartLane::mouseDrag(const juce::MouseEvent& e)
{
    switch (drag)
    {
        case Drag::ResizeRight:
            if (valid(state.song(), anchor))
            {
                const Part& p = partOf(state.song(), anchor);
                resizeTo = juce::jmax(p.start + juce::jmin(state.grid(), ticksPerBar),
                                      state.snapped(p.end() + (e.position.x - downAt.x) / state.pxPerTick));
            }
            break;

        case Drag::ResizeLeft:
            if (valid(state.song(), anchor))
            {
                const Part& p = partOf(state.song(), anchor);
                const int minimum = juce::jmin(state.grid(), ticksPerBar);
                const int earliest = juce::jmax(0, p.start - p.sourceOffset);
                resizeTo = juce::jlimit(earliest, p.end() - minimum,
                                       state.snapped(p.start + (e.position.x - downAt.x) / state.pxPerTick));
            }
            break;

        case Drag::Draw:
        {
            const int a = state.snappedDown(state.tickAt(downAt.x));
            const int b = state.snapped(state.tickAt(e.position.x));
            drawFrom = juce::jmin(a, b);
            drawTo = juce::jmax(drawFrom + state.grid(), juce::jmax(a, b));
            break;
        }

        case Drag::Box:
            box = { juce::jmin(downAt.x, e.position.x), juce::jmin(downAt.y, e.position.y),
                    std::abs(e.position.x - downAt.x), std::abs(e.position.y - downAt.y) };
            break;

        case Drag::AutomationBox:
            box = { juce::jmin(downAt.x, e.position.x), juce::jmin(downAt.y, e.position.y),
                    std::abs(e.position.x - downAt.x), std::abs(e.position.y - downAt.y) };
            updateAutomationBox(box, e.mods.isShiftDown());
            break;

        case Drag::AutomationDraw:
            if (automationRow >= 0) updateAutomationDraft(automationRow, e.position);
            break;

        case Drag::AutomationMove:
            if (e.getDistanceFromDragStart() > 3) updateAutomationMove(e);
            break;

        default: break;
    }
    repaint();
}

void PartLane::mouseUp(const juce::MouseEvent& e)
{
    const auto& song = state.song();
    const bool moved = e.getDistanceFromDragStart() > 3;

    if ((drag == Drag::Move || drag == Drag::Copy) && moved && valid(song, anchor))
    {
        const int dt = dragTicks(e), dr = dragTracks(e);
        if (dt != 0 || dr != 0 || drag == Drag::Copy)
        {
            const bool copy = drag == Drag::Copy;
            const auto picked = state.selection;
            std::vector<std::pair<int, Part>> placed;

            state.doc().edit([&] (Song& s)
            {
                std::vector<std::pair<int, Part>> going;
                for (const auto& r : picked)
                    if (valid(s, r))
                    {
                        Part p = partOf(s, r);
                        p.start += dt;
                        going.emplace_back(targetTrack(r.first, dr), p);
                    }

                // the originals out first, from the back, so the indices hold
                if (! copy)
                    for (auto it = picked.rbegin(); it != picked.rend(); ++it)
                        if (valid(s, *it)) s.tracks[(size_t) it->first].parts.erase(s.tracks[(size_t) it->first].parts.begin() + it->second);

                for (auto& [t, p] : going) place(s.tracks[(size_t) t].parts, p);
                placed = going;
            });

            state.selection.clear();
            for (const auto& [t, p] : placed)
                if (const int i = find(state.song().tracks[(size_t) t].parts, p); i >= 0) state.selection.insert({ t, i });
        }
    }
    else if ((drag == Drag::ResizeLeft || drag == Drag::ResizeRight) && valid(song, anchor))
    {
        const PartRef r = anchor;
        if (drag == Drag::ResizeLeft)
        {
            if (resizeTo != partOf(song, r).start)
                state.doc().edit([r, start = resizeTo] (Song& s) { resizePartLeft(s.tracks[(size_t) r.first].parts[(size_t) r.second], start); });
        }
        else
        {
            const int length = juce::jmax(1, resizeTo - partOf(song, r).start);
            if (length != partOf(song, r).length)
                state.doc().edit([r, length] (Song& s) { resizePart(s.tracks[(size_t) r.first].parts[(size_t) r.second], length); });
        }
    }
    else if (drag == Drag::Draw && drawTrack >= 0 && drawTo > drawFrom)
    {
        const int t = drawTrack, from = drawFrom, to = drawTo;
        Part p;
        p.start = from;
        p.length = to - from;
        state.doc().edit([t, p] (Song& s) { place(s.tracks[(size_t) t].parts, p); });
        if (const int i = find(state.song().tracks[(size_t) t].parts, p); i >= 0) state.selection = { { t, i } };
    }
    else if (drag == Drag::Box && ! box.isEmpty())
    {
        for (int t = 0; t < (int) song.tracks.size(); ++t)
            for (int i = 0; i < (int) song.tracks[(size_t) t].parts.size(); ++i)
                if (partBounds(t, song.tracks[(size_t) t].parts[(size_t) i]).intersects(box))
                    state.selection.insert({ t, i });
    }
    else if (drag == Drag::AutomationDraw)
    {
        commitAutomationDraft();
    }
    else if (drag == Drag::AutomationMove && moved && ! automationDragPoints.empty())
    {
        const auto original = automationDragPoints;
        const int dt = automationMoveTicks;
        const float dv = automationMoveValue;
        state.doc().edit([original, dt, dv] (Song& edited)
        {
            auto lanesFor = [&] (const AutoRef& ref) -> std::vector<AutoLane>*
            {
                if (ref.row < 0 || ref.row > (int) edited.tracks.size()) return nullptr;
                if (ref.part < 0) return ref.row == (int) edited.tracks.size()
                                       ? &edited.fx : &edited.tracks[(size_t) ref.row].automation;
                auto& parts = edited.tracks[(size_t) ref.row].parts;
                return ref.part < (int) parts.size() ? &parts[(size_t) ref.part].automation : nullptr;
            };
            for (const auto& item : original)
            {
                auto* lanes = lanesFor(item.ref);
                if (lanes == nullptr) continue;
                auto lane = std::find_if(lanes->begin(), lanes->end(), [&] (const AutoLane& l) { return l.param == item.ref.param; });
                if (lane == lanes->end()) continue;
                const auto old = std::find_if(lane->points.begin(), lane->points.end(),
                                              [&] (const AutoPoint& p) { return p.tick == item.ref.tick; });
                if (old != lane->points.end()) lane->points.erase(old);
            }
            for (const auto& item : original)
            {
                auto* lanes = lanesFor(item.ref);
                if (lanes == nullptr) continue;
                setAutomationPoint(*lanes, item.ref.param, { item.ref.tick + dt, item.value + dv });
            }
        });
        for (auto& ref : automationSelection)
            if (std::any_of(original.begin(), original.end(), [&] (const AutoDragPoint& p)
                { return p.ref.row == ref.row && p.ref.part == ref.part && p.ref.tick == ref.tick && p.ref.param == ref.param; }))
                ref.tick += dt;
    }

    drag = Drag::None;
    drawTrack = -1;
    box = {};
    automationRow = -1;
    automationPointIndex = -1;
    automationPart = -1;
    automationParam.clear();
    automationOriginal.clear();
    automationDraft.clear();
    automationDragPoints.clear();
    automationSelectionBeforeBox.clear();
    automationMoveTicks = 0;
    automationMoveValue = 0.0f;
    state.repaintAll();
}

void PartLane::mouseDoubleClick(const juce::MouseEvent& e)
{
    PartRef ref;
    if (state.arrangeTool == Tool::Arrow && partAt(e.position, ref) && onOpenPart)
    {
        drag = Drag::None;
        onOpenPart(ref);
    }
}

void PartLane::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        // zoom about the mouse
        const double at = state.tickAt(e.position.x);
        state.pxPerTick = juce::jlimit(4.0 / ticksPerBar, 2000.0 / ticksPerBar, state.pxPerTick * std::pow(1.25, w.deltaY * 4.0));
        state.scrollTick = juce::jmax(0.0, at - e.position.x / state.pxPerTick);
    }
    else if (e.mods.isShiftDown() || std::abs(w.deltaX) > std::abs(w.deltaY))
    {
        const float d = std::abs(w.deltaX) > std::abs(w.deltaY) ? w.deltaX : w.deltaY;
        state.scrollTick = juce::jmax(0.0, state.scrollTick - d * 200.0 / state.pxPerTick);
    }
    else
    {
        const int total = state.contentHeight();
        state.scrollY = juce::jlimit(0, juce::jmax(0, total - getHeight() + trackHeight), state.scrollY - (int) (w.deltaY * 120.0f));
    }
    state.repaintAll();
}

//============================================================================== edits

void PartLane::deleteSelection()
{
    if (! automationSelection.empty())
    {
        clipboard.clear();
        const auto selected = automationSelection;
        state.doc().edit([selected] (Song& song)
        {
            for (const auto& ref : selected)
            {
                if (ref.row < 0 || ref.row > (int) song.tracks.size()) continue;
                std::vector<AutoLane>* lanes = nullptr;
                if (ref.row == (int) song.tracks.size()) lanes = &song.fx;
                else if (ref.part >= 0 && ref.part < (int) song.tracks[(size_t) ref.row].parts.size())
                    lanes = &song.tracks[(size_t) ref.row].parts[(size_t) ref.part].automation;
                else lanes = &song.tracks[(size_t) ref.row].automation;
                auto lane = std::find_if(lanes->begin(), lanes->end(), [&] (const AutoLane& l) { return l.param == ref.param; });
                if (lane == lanes->end()) continue;
                auto point = std::find_if(lane->points.begin(), lane->points.end(), [&] (const AutoPoint& p) { return p.tick == ref.tick; });
                if (point != lane->points.end()) lane->points.erase(point);
                if (lane->points.empty()) lanes->erase(lane);
            }
        });
        automationSelection.clear();
        state.repaintAll();
        return;
    }
    if (state.selection.empty()) return;
    const auto picked = state.selection;
    state.doc().edit([picked] (Song& s)
    {
        for (auto it = picked.rbegin(); it != picked.rend(); ++it)
            if (valid(s, *it)) s.tracks[(size_t) it->first].parts.erase(s.tracks[(size_t) it->first].parts.begin() + it->second);
    });
    state.selection.clear();
    state.repaintAll();
}

void PartLane::copySelection()
{
    if (! automationSelection.empty())
    {
        clipboard.clear();
        automationClipboard = {};
        const auto& first = automationSelection.front();
        automationClipboard.param = first.param;
        int earliest = std::numeric_limits<int>::max();
        for (const auto& ref : automationSelection)
        {
            if (ref.param != first.param || ref.row < 0 || ref.row > (int) state.song().tracks.size()) continue;
            const std::vector<AutoLane>* lanes = nullptr;
            if (ref.row == (int) state.song().tracks.size()) lanes = &state.song().fx;
            else if (ref.part >= 0 && ref.part < (int) state.song().tracks[(size_t) ref.row].parts.size())
                lanes = &state.song().tracks[(size_t) ref.row].parts[(size_t) ref.part].automation;
            else lanes = &state.song().tracks[(size_t) ref.row].automation;
            const auto lane = std::find_if(lanes->begin(), lanes->end(), [&] (const AutoLane& l) { return l.param == ref.param; });
            if (lane == lanes->end()) continue;
            const auto point = std::find_if(lane->points.begin(), lane->points.end(), [&] (const AutoPoint& p) { return p.tick == ref.tick; });
            if (point == lane->points.end()) continue;
            int timeline = point->tick;
            if (ref.part >= 0)
            {
                const auto& part = state.song().tracks[(size_t) ref.row].parts[(size_t) ref.part];
                timeline = part.start + point->tick - part.sourceOffset;
            }
            earliest = juce::jmin(earliest, timeline);
            automationClipboard.points.push_back({ timeline, point->value });
            automationClipboard.interpolation = lane->interpolation;
        }
        if (automationClipboard.points.empty()) return;
        for (auto& point : automationClipboard.points) point.tick -= earliest;
        return;
    }
    automationClipboard = {};
    clipboard.clear();
    for (const auto& r : state.selection)
        if (valid(state.song(), r)) clipboard.emplace_back(r.first, partOf(state.song(), r));
}

void PartLane::paste()
{
    if (! automationClipboard.points.empty() && state.track >= 0 && state.track < (int) state.song().tracks.size())
    {
        const int row = state.track, at = state.song().cursor;
        const auto copied = automationClipboard;
        const int owner = state.song().tracks[(size_t) row].machine;
        if (owner < 0 || owner >= Rack::owners
            || state.shownAutomation[(size_t) owner] != copied.param
            || state.processor.rack.paramIndex(owner, copied.param) < 0)
            return;
        state.doc().edit([row, at, copied] (Song& song)
        {
            auto& lanes = song.tracks[(size_t) row].automation;
            for (const auto& point : copied.points) setAutomationPoint(lanes, copied.param, { at + point.tick, point.value });
            auto lane = std::find_if(lanes.begin(), lanes.end(), [&] (const AutoLane& l) { return l.param == copied.param; });
            if (lane != lanes.end()) lane->interpolation = copied.interpolation;
        });
        automationSelection.clear();
        for (const auto& point : copied.points)
            automationSelection.push_back({ row, -1, at + point.tick, copied.param });
        state.repaintAll();
        return;
    }
    // At the cursor, on the track picked - each part to a track as far from it as it was
    // from the first copied - keeping their spacing.
    if (clipboard.empty() || state.song().tracks.empty()) return;

    int earliest = clipboard.front().second.start, top = clipboard.front().first;
    for (const auto& [t, p] : clipboard) { earliest = juce::jmin(earliest, p.start); top = juce::jmin(top, t); }

    const int at = state.song().cursor;
    const int base = juce::jlimit(0, (int) state.song().tracks.size() - 1, state.track);
    std::vector<std::pair<int, Part>> going;
    for (const auto& [t, p] : clipboard)
    {
        const auto& tracks = state.song().tracks;
        const int to = juce::jlimit(0, (int) tracks.size() - 1, base + t - top);
        if (! state.shown(to)) continue;
        if (machineKind(tracks[(size_t) to].machine) != machineKind(tracks[(size_t) juce::jlimit(0, (int) tracks.size() - 1, t)].machine)) continue;
        Part q = p;
        q.start = at + p.start - earliest;
        going.emplace_back(to, q);
    }
    if (going.empty()) return;

    state.doc().edit([going] (Song& s) { for (const auto& [t, p] : going) place(s.tracks[(size_t) t].parts, p); });

    state.selection.clear();
    int end = at;
    for (const auto& [t, p] : going)
    {
        if (const int i = find(state.song().tracks[(size_t) t].parts, p); i >= 0) state.selection.insert({ t, i });
        end = juce::jmax(end, p.end());
    }
    state.doc().adjust([end] (Song& s) { s.cursor = end; });   // ready to paste again after
    state.repaintAll();
}

void PartLane::repeatSelection(int times, bool overwrite)
{
    const auto& song = state.song();
    std::vector<std::pair<int, Part>> originals;
    int first = std::numeric_limits<int>::max(), last = 0;
    for (auto ref : state.selection)
    {
        if (!valid(song, ref)) continue;
        const auto& part = partOf(song, ref);
        originals.emplace_back(ref.first, part);
        first = std::min(first, part.start);
        last = std::max(last, part.end());
    }
    if (originals.empty() || last <= first || times < 1) return;
    std::vector<std::pair<int, Part>> copies;
    for (int k = 1; k <= times; ++k)
        for (const auto& original : originals)
        {
            copies.push_back(original);
            copies.back().second.start += k * (last - first);
        }

    state.selection.clear();
    automationSelection.clear();
    state.doc().edit([&](Song& dest)
    {
        // Clear only occupied destination intervals, before inserting any copies.
        if (overwrite)
            for (const auto& [row, part] : copies)
                clearRange(dest.tracks[(size_t) row], part.start, part.end(), true);
        for (const auto& [row, part] : copies)
            place(dest.tracks[(size_t) row].parts, part);
    });
    if (overwrite)
    {
        for (const auto& [row, part] : copies)
        {
            const auto& parts = state.song().tracks[(size_t) row].parts;
            int i = find(parts, part);
            while (i >= 0 && !state.selection.emplace(row, i).second)
                i = find(parts, part, i + 1);
        }
    }
    state.repaintAll();
}

void PartLane::insertPattern(int track, int pattern, int at)
{
    const int machine = state.song().tracks[(size_t) track].machine;
    Part p = partFromPattern(state.processor.rack, machine, pattern, 1);
    p.start = at;
    state.doc().edit([track, p] (Song& s) { place(s.tracks[(size_t) track].parts, p); });
    if (const int i = find(state.song().tracks[(size_t) track].parts, p); i >= 0) state.selection = { { track, i } };
    state.repaintAll();
}

//============================================================================== the toolbox

void PartLane::toolbox(const juce::MouseEvent& e)
{
    PartRef ref;
    const bool over = partAt(e.position, ref);
    const int row = rowAt(e.position.y);
    const int at = state.snappedDown(state.tickAt(e.position.x));
    if (over && state.selection.count(ref) == 0) state.selection = { ref };
    if (row >= 0) state.track = row;
    state.repaintAll();

    juce::PopupMenu m;
    m.addSectionHeader("TOOLS");
    for (int t = 0; t < Tool::count; ++t) m.addItem(1 + t, toolName(t), true, state.arrangeTool == t);

    juce::PopupMenu snaps;
    for (int s = 0; s < Snap::count; ++s) snaps.addItem(20 + s, snapName(s), true, state.snap == s);
    m.addSubMenu("Snap", snaps);

    if (over)
    {
        const auto& p = partOf(state.song(), ref);
        m.addSeparator();
        m.addSectionHeader(p.name.empty() ? juce::String("PART") : "PART " + juce::String(p.name));
        m.addItem(30, "Edit", onOpenPart != nullptr);
        m.addItem(31, "Rename...");
        juce::PopupMenu repeat;
        for (int k : { 1, 2, 3, 4, 8, 16 }) repeat.addItem(40 + k, juce::String(k) + (k == 1 ? " time" : " times"));
        m.addSubMenu("Repeat", repeat);
        m.addItem(32, p.muted ? "Unmute" : "Mute");
        m.addItem(33, "Delete");
        auto colours = paletteMenu(p.colour);
        colours.addSeparator();
        colours.addItem(199, "Use Track Color", true, p.colour < 0);
        m.addSubMenu("COLOR", colours);

        // the patch it plays on: the machine's own as its panel has it, or one of its own
        const int machine = state.song().tracks[(size_t) ref.first].machine;
        if (takesPatches(machine))
        {
            const auto names = patchNames(state.processor, machine);
            juce::PopupMenu patches;
            patches.addItem(999, "The panel's own", true, p.program < 0);
            patches.addSeparator();
            const int perMenu = Rack::typeOf(machine) == Rack::M106 ? 8 : (int) names.size();   // the 106's by bank, as it numbers them
            for (int from = 0; from < (int) names.size(); from += juce::jmax(1, perMenu))
            {
                juce::PopupMenu group;
                auto& into = perMenu < (int) names.size() ? group : patches;
                for (int i = from; i < juce::jmin((int) names.size(), from + perMenu); ++i)
                    into.addItem(1000 + i, juce::String(names[(size_t) i]).trim(), true, p.program == i);
                if (perMenu < (int) names.size())
                    patches.addSubMenu(juce::String(names[(size_t) from]).substring(0, 2), group, true, juce::Image(), p.program >= from && p.program < from + perMenu);
            }
            m.addSubMenu("Patch", patches);
        }
    }

    if (row >= 0)
    {
        // the rack's patterns for this track's machine, as parts
        const int machine = state.song().tracks[(size_t) row].machine;
        juce::PopupMenu fromRack;
        for (int b = 0; b < banks; ++b)
        {
            juce::PopupMenu bank;
            for (int i = 0; i < patternsPerBank; ++i)
            {
                const int pattern = b * patternsPerBank + i;
                const bool written = ! partFromPattern(state.processor.rack, machine, pattern, 1).notes.empty();
                bank.addItem(100 + pattern, patternName(pattern), written);
            }
            fromRack.addSubMenu(juce::String("Bank ") + juce::String::charToString((juce::juce_wchar) ('A' + b)), bank);
        }
        m.addSeparator();
        m.addSectionHeader(juce::String("TRACK ") + juce::String(state.song().tracks[(size_t) row].name));
        m.addSubMenu(juce::String("Insert a pattern from the ") + machineName(machine) + " at " + position(at).substring(0, 7), fromRack);
        m.addItem(34, "Insert an empty bar here");
    }

    juce::Component::SafePointer<PartLane> self(this);
    m.setLookAndFeel(&getLookAndFeel());
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(),
                    [self, ref, row, at] (int id)
    {
        if (self == nullptr || id == 0) return;
        auto& st = self->state;

        if (id >= 1 && id <= Tool::count)   st.arrangeTool = toggledTool(st.arrangeTool, id - 1);
        else if (id >= 20 && id < 20 + Snap::count) st.snap = id - 20;
        else if (id == 30 && self->onOpenPart) self->onOpenPart(ref);
        else if (id == 31)
        {
            auto* w = new juce::AlertWindow("Rename the part", {}, juce::MessageBoxIconType::NoIcon, self.getComponent());
            w->addTextEditor("name", juce::String(partOf(st.song(), ref).name));
            w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
            w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            w->enterModalState(true, juce::ModalCallbackFunction::create([self, w, ref] (int result)
            {
                if (result != 1 || self == nullptr) return;
                const auto name = w->getTextEditorContents("name").trim().toStdString();
                self->state.doc().edit([ref, name] (Song& s) { if (valid(s, ref)) s.tracks[(size_t) ref.first].parts[(size_t) ref.second].name = name; });
                self->state.repaintAll();
            }), true);
        }
        else if (id == 32) st.doc().edit([ref] (Song& s) { if (valid(s, ref)) { auto& p = s.tracks[(size_t) ref.first].parts[(size_t) ref.second]; p.muted = ! p.muted; } });
        else if (id == 33) self->deleteSelection();
        else if (id >= 199 && id < 200 + trackColours)
        {
            const auto selection = st.selection;
            st.doc().edit([selection, id](Song& song)
            {
                for (const auto& r : selection)
                    if (valid(song, r)) song.tracks[r.first].parts[r.second].colour = id - 200;
            });
        }
        else if (id == 34 && row >= 0)
        {
            Part p;
            p.start = at;
            st.doc().edit([row, p] (Song& s) { place(s.tracks[(size_t) row].parts, p); });
        }
        else if (id == 999 || id >= 1000)
        {
            // every part picked on the same machine onto that patch
            const int program = id == 999 ? -1 : id - 1000;
            const auto picked = st.selection;
            const int machine = valid(st.song(), ref) ? st.song().tracks[(size_t) ref.first].machine : -1;
            st.doc().edit([picked, ref, machine, program] (Song& s)
            {
                for (const auto& r : picked.empty() ? std::set<PartRef> { ref } : picked)
                    if (valid(s, r) && s.tracks[(size_t) r.first].machine == machine)
                        s.tracks[(size_t) r.first].parts[(size_t) r.second].program = program;
            });
        }
        else if (id > 40 && id <= 56) self->repeatSelection(id - 40);
        else if (id >= 100 && row >= 0) self->insertPattern(row, id - 100, at);

        st.repaintAll();
    });
}

} // namespace arrange
