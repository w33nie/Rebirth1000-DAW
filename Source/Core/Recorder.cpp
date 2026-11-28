// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Recorder.h"

#include <algorithm>

namespace rebirth1000
{

void Recorder::begin(int start, const bool arm[Rack::channels], bool over)
{
    startTick = start;
    overdub = over;
    for (int m = 0; m < Rack::channels; ++m)
    {
        armed[m] = arm[m];
        runs[m].clear();
        eligibility[m].clear();
    }
    lastStep = -1;
}

void Recorder::setEligible(int machine, int tick, bool audible)
{
    auto& changes = eligibility[machine];
    auto at = std::lower_bound(changes.begin(), changes.end(), tick,
                               [](const auto& change, int t) { return change.first < t; });
    if (at != changes.end() && at->first == tick) at->second = audible;
    else if ((at == changes.begin() || std::prev(at)->second) != audible)
        changes.insert(at, {tick, audible});
}

void Recorder::add(Rack& rack, const Rack::Played& p)
{
    lastStep = std::max(lastStep, p.step);

    const int m = p.machine;
    if (m < 0 || m >= Rack::channels || ! armed[m]) return;

    if (p.parameter >= 0)
    {
        auto& run = runs[m].back();
        const auto id = rack.paramId(m, p.parameter);
        const int tick = (int)(p.step - run.first) * ticksPerStep + p.tickOffset;
        setAutomationPoint(run.automation, id, {tick, p.value});
        auto& lane = *std::find_if(run.automation.begin(), run.automation.end(),
            [&](const AutoLane& l) { return l.param == id; });
        lane.rackSteps = true;
        lane.isolatedSteps = p.linear;
        lane.interpolation = p.linear ? AutoLane::Interpolation::Linear : AutoLane::Interpolation::Step;
        return;
    }

    // on from the run before, or a new one
    auto& list = runs[m];
    if (list.empty() || list.back().pattern != p.pattern || p.step != list.back().last + 1)
        list.push_back({ p.pattern, p.step, p.step, {}, {} });
    Run& run = list.back();
    run.last = p.step;

    // the notes of this one step of the pattern, as they are now
    if (p.drumHits >= 0)
    {
        const int onset = (int)(p.step - run.first) * ticksPerStep;
        const bool is808 = Rack::typeOf(m) == Rack::M808;
        for (int v = 0; v < (is808 ? Drum808::voices : Drum909::voices); ++v)
            if (p.drumHits & (1u << v))
                run.notes.push_back({onset, ticksPerStep / 2, is808 ? tr808::voiceInfo(v).note : tr909::voiceInfo(v).note,
                                     p.drumAccent ? 127 : 100});
        return;
    }
    const Part pattern = partFromPattern(rack, m, p.pattern, 1, false);
    const int from = p.index * ticksPerStep, to = from + ticksPerStep;
    const int offset = (int) (p.step - run.first) * ticksPerStep - from;
    for (Note n : pattern.notes)
    {
        if (n.tick < from || n.tick >= to) continue;
        n.tick += offset;
        run.notes.push_back(n);
    }

}

int Recorder::end() const
{
    const int64_t bars = (lastStep + stepsPerPattern) / stepsPerPattern;   // the bar it stopped in, whole
    return startTick + (int) (bars * ticksPerBar);
}

void Recorder::apply(Rack& rack, Song& song, std::function<bool(int, int, int)> hasLiveAutomation) const
{
    if (empty()) return;

    for (int m = 0; m < Rack::channels; ++m)
    {
        if (! armed[m] || (overdub && runs[m].empty())) continue;

        auto t = std::find_if(song.tracks.begin(), song.tracks.end(), [m] (const SongTrack& s) { return s.machine == m; });
        if (t == song.tracks.end()) continue;

        // A take is over the whole track, for its bars; an overdub only where the machine
        // played, and the track's SHUFFLE is the song's - the rest of it swings as it did.
        if (! overdub)
        {
            clearRange(*t, startTick, end());
            t->shuffle = rack.track(m).shuffle.load();
        }

        const auto& list = runs[m];
        for (size_t i = 0; i < list.size(); ++i)
        {
            const Run& run = list[i];

            Part part;
            part.name = std::string(1, (char) ('A' + run.pattern / patternsPerBank)) + std::to_string(run.pattern % patternsPerBank + 1);
            part.start = startTick + (int) run.first * ticksPerStep;
            part.length = (int) (run.last - run.first + 1) * ticksPerStep;
            if (run.notes.empty() && run.automation.empty()
                && !(hasLiveAutomation && hasLiveAutomation(m, part.start, part.end()))) continue;
            part.notes = run.notes;
            part.automation = run.automation;

            // A note may carry on past the run - a slide, a tie. Into the next run, straight
            // on, it slides or holds as it did; into a gap, it lets go where the machine did.
            const bool joined = i + 1 < list.size() && list[i + 1].first == run.last + 1;
            if (! joined)
                for (auto& n : part.notes)
                    n.length = std::max(1, std::min(n.length, part.length - n.tick));

            part.sortNotes();
            int from = part.start;
            bool audible = true;
            auto print = [&](int to)
            {
                if (!audible || to <= from) return;
                Part slice;
                slice.name = part.name;
                slice.start = from;
                slice.sourceOffset = from - part.start;
                slice.length = to - from;
                const auto excluded = std::find_if(eligibility[m].begin(), eligibility[m].end(),
                    [from](const auto& change) { return change.first > from && !change.second; });
                for (auto note : part.notes)
                {
                    const int onset = part.start + note.tick;
                    if (onset < from || onset >= to) continue;
                    if (to < part.end() || !joined) note.length = std::min(note.length, to - onset);
                    if (excluded != eligibility[m].end())
                        note.length = std::min(note.length, excluded->first - onset);
                    slice.notes.push_back(note);
                }
                for (const auto& lane : part.automation)
                {
                    auto copy = lane;
                    copy.points.clear();
                    for (auto p : lane.points)
                        if (p.tick >= slice.sourceOffset && p.tick < slice.sourceOffset + slice.length)
                            copy.points.push_back(p);
                    if (!copy.points.empty()) slice.automation.push_back(std::move(copy));
                }
                if (!slice.notes.empty() || !slice.automation.empty()
                    || (hasLiveAutomation && hasLiveAutomation(m, from, to)))
                {
                    if (overdub) clearRange(*t, from, to);
                    t->parts.push_back(std::move(slice));
                }
            };
            for (const auto& [tick, state] : eligibility[m])
            {
                if (tick >= part.end()) break;
                if (tick > from) { print(tick); from = tick; }
                audible = state;
            }
            print(part.end());
        }

        std::stable_sort(t->parts.begin(), t->parts.end(), [] (const Part& a, const Part& b) { return a.start < b.start; });
    }
}

} // namespace rebirth1000
