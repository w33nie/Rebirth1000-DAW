// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "AcidGenerator.h"
#include "Song.h"

#include <atomic>
#include <cmath>
#include <functional>
#include <algorithm>
#include <cstdint>
#include <array>
#include <memory>
#include <vector>

namespace rebirth1000
{

constexpr int stepsPerPattern  = 16;
constexpr int banks            = 4;                        // A to D
constexpr int patternsPerBank  = 8;
constexpr int patternsPerTrack = banks * patternsPerBank;

//
// Everything a pattern holds is packed into atomic words, so the panel can edit a pattern
// while the audio thread plays it, with no lock between them. The panel is the only writer.
//

//
// A step of a bass line, as the 303 writes one: a note within an octave, an octave switch,
// and accent and slide. A slide holds the note over into the next step and glides to it.
//
struct BassStep
{
    int  note   = 0;        // 0 to 12, C up to the C above
    int  octave = 0;        // -1 DOWN, 0, +1 UP
    bool gate   = false;    // off is a rest
    bool accent = false;
    bool slide  = false;

    int midiNote(int root) const { return root + note + 12 * octave; }

    uint32_t pack() const
    {
        return (uint32_t) note | (uint32_t) (octave + 1) << 4
             | (uint32_t) gate << 6 | (uint32_t) accent << 7 | (uint32_t) slide << 8;
    }

    static BassStep unpack(uint32_t w)
    {
        BassStep s;
        s.note   = (int) (w & 15u) > 12 ? 12 : (int) (w & 15u);
        s.octave = (int) ((w >> 4) & 3u) - 1;
        if (s.octave > 1) s.octave = 1;
        s.gate   = (w >> 6) & 1u;
        s.accent = (w >> 7) & 1u;
        s.slide  = (w >> 8) & 1u;
        return s;
    }
};

// Print one turn of a Rack lane into linear song time. For ramps, sample the
// two edges too: a take may start mid-ramp or wrap before the next note step.
template<class PointAt, class Emit>
void printAutomationStep(int step, int length, bool linear, int count, PointAt pointAt, Emit emit)
{
    const int start = step * ticksPerStep;
    const int last = start + ticksPerStep - 1;
    AutoPoint previous {};
    bool hasPrevious = false;
    bool emittedStart = false;
    for (int i = 0; i < count; ++i)
    {
        const auto p = pointAt(i);
        if (p.tick >= length * ticksPerStep && !(length == stepsPerPattern && p.tick == ticksPerBar)) break;
        auto between = [&](int tick)
        {
            return previous.value + (p.value - previous.value) * (tick - previous.tick) / (p.tick - previous.tick);
        };
        if (linear && hasPrevious && !emittedStart && previous.tick < start && p.tick > start)
        {
            emit(AutoPoint{0, between(start)});
            emittedStart = true;
        }
        if (p.tick > last)
        {
            if (linear && hasPrevious && previous.tick < last)
                emit(AutoPoint{ticksPerStep - 1, between(last)});
            break;
        }
        if (p.tick >= start)
        {
            emit(AutoPoint{p.tick - start, p.value});
            emittedStart = true;
        }
        previous = p;
        hasPrevious = true;
    }
}

struct PatternBase
{
    static constexpr int automationParams = 96;
    static constexpr int automationPoints = 34; // two boundaries plus two points per step

    struct PublishedLane
    {
        std::atomic<unsigned> revision { 0 };
        std::atomic<int> lengthSteps { stepsPerPattern };
        std::atomic<int> count { 0 };
        std::atomic<int> interpolation { 0 };
        std::atomic<int> ticks[automationPoints] {};
        std::atomic<float> values[automationPoints] {};
    };

    std::atomic<int> length { stepsPerPattern };   // 1 to 16
    // Edited and serialized on the message thread. Audio consumes only `published`.
    std::vector<AutoLane> automation;
    // Keep the fixed, lock-free audio cache off the Rack object's stack. It is
    // allocated once with the pattern and never replaced on the audio thread.
    std::unique_ptr<std::array<PublishedLane, automationParams>> published =
        std::make_unique<std::array<PublishedLane, automationParams>>();

    int len() const
    {
        const int n = length.load(std::memory_order_relaxed);
        return n < 1 ? 1 : (n > stepsPerPattern ? stepsPerPattern : n);
    }

    void publishLane(int parameter, const std::string& id, bool parameterStepped)
    {
        if (parameter < 0 || parameter >= automationParams) return;
        hasAutomation.store(std::any_of(automation.begin(), automation.end(), [](const AutoLane& l) { return !l.points.empty(); }), std::memory_order_relaxed);
        auto& out = (*published)[(size_t) parameter];
        out.revision.fetch_add(1, std::memory_order_acq_rel); // odd: being written
        const auto lane = std::find_if(automation.begin(), automation.end(), [&id] (const AutoLane& l)
        {
            return l.param == id;
        });
        const int lengthSteps = lane == automation.end() || !lane->lengthSteps ? len() : std::clamp(lane->lengthSteps, 1, stepsPerPattern);
        out.lengthSteps.store(lengthSteps, std::memory_order_relaxed);
        int n = 0;
        if (lane != automation.end())
        {
            lane->lengthSteps = lengthSteps;
            const int end = lengthSteps * ticksPerStep;
            while (n < automationPoints && n < (int) lane->points.size()
                   && (lane->points[n].tick < end || (end == ticksPerBar && lane->points[n].tick == end)))
                ++n;
        }
        for (int i = 0; i < n; ++i)
        {
            out.ticks[i].store(lane->points[(size_t) i].tick, std::memory_order_relaxed);
            out.values[i].store(lane->points[(size_t) i].value, std::memory_order_relaxed);
        }
        int mode = 1;
        if (lane != automation.end())
        {
            if (lane->interpolation == AutoLane::Interpolation::Step) mode = 1;
            if (lane->interpolation == AutoLane::Interpolation::Linear && ! parameterStepped) mode = 0;
        }
        out.interpolation.store(mode, std::memory_order_relaxed);
        out.count.store(n, std::memory_order_release);
        out.revision.fetch_add(1, std::memory_order_release); // even: published
    }

    void clearAutomation()
    {
        automation.clear();
        hasAutomation = false;
        for (int i = 0; i < automationParams; ++i)
        {
            (*published)[(size_t) i].revision.fetch_add(1, std::memory_order_acq_rel);
            (*published)[(size_t) i].count.store(0, std::memory_order_release);
            (*published)[(size_t) i].revision.fetch_add(1, std::memory_order_release);
        }
    }

    void copyAutomationFrom(const PatternBase& other)
    {
        automation = other.automation;
        hasAutomation = other.hasAutomation.load();
        for (int p = 0; p < automationParams; ++p)
        {
            const auto& in = (*other.published)[(size_t) p];
            auto& out = (*published)[(size_t) p];
            out.revision.fetch_add(1, std::memory_order_acq_rel);
            const int n = std::clamp(in.count.load(std::memory_order_acquire), 0, automationPoints);
            for (int i = 0; i < n; ++i)
            {
                out.ticks[i].store(in.ticks[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
                out.values[i].store(in.values[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
            }
            out.lengthSteps.store(in.lengthSteps.load(std::memory_order_relaxed), std::memory_order_relaxed);
            out.interpolation.store(in.interpolation.load(std::memory_order_relaxed), std::memory_order_relaxed);
            out.count.store(n, std::memory_order_release);
            out.revision.fetch_add(1, std::memory_order_release);
        }
    }

    std::atomic<bool> hasAutomation {false};

    bool automatedValue(int parameter, double tick, float& value) const
    {
        if (parameter < 0 || parameter >= automationParams) return false;
        const auto& lane = (*published)[(size_t) parameter];
        const unsigned before = lane.revision.load(std::memory_order_acquire);
        if ((before & 1u) != 0) return false;
        const int n = std::clamp(lane.count.load(std::memory_order_acquire), 0, automationPoints);
        if (n <= 0) return false;
        tick = std::fmod(tick, lane.lengthSteps.load(std::memory_order_relaxed) * (double)ticksPerStep);
        int after = 0;
        while (after < n && lane.ticks[after].load(std::memory_order_relaxed) <= tick) ++after;
        if (after == 0) return false;
        const int lastTick = lane.ticks[after - 1].load(std::memory_order_relaxed);
        if ((after == n || lane.interpolation.load(std::memory_order_relaxed) != 0)
            && lastTick / ticksPerStep != (int)tick / ticksPerStep) return false;
        if (after == n) value = lane.values[n - 1].load(std::memory_order_relaxed);
        else
        {
            const int a = after - 1;
            const float av = lane.values[a].load(std::memory_order_relaxed);
            if (lane.interpolation.load(std::memory_order_relaxed) != 0) value = av;
            else
            {
                const int at = lane.ticks[a].load(std::memory_order_relaxed);
                const int bt = lane.ticks[after].load(std::memory_order_relaxed);
                const float bv = lane.values[after].load(std::memory_order_relaxed);
                value = bt == at ? av : av + (bv - av) * (float) ((tick - at) / (double) (bt - at));
            }
        }
        return before == lane.revision.load(std::memory_order_acquire);
    }
};

struct BassPattern : PatternBase
{
    std::atomic<uint32_t> steps[stepsPerPattern] {};

    BassStep get(int i) const      { return BassStep::unpack(steps[i].load(std::memory_order_relaxed)); }
    void set(int i, const BassStep& s) { steps[i].store(s.pack(), std::memory_order_relaxed); }

    void clear()
    {
        for (auto& s : steps) s.store(0, std::memory_order_relaxed);
        length = stepsPerPattern;
        clearAutomation();
    }

    void copyFrom(const BassPattern& o)
    {
        for (int i = 0; i < stepsPerPattern; ++i) steps[i].store(o.steps[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
        length = o.len();
        copyAutomationFrom(o);
    }
};

//
// A grid: a row of sixteen bits per thing that can be struck, a bit per step.
//
template <int Rows>
struct GridPattern : PatternBase
{
    static constexpr int rows = Rows;

    std::atomic<uint32_t> hits[rows] {};

    bool get(int row, int step) const { return (hits[row].load(std::memory_order_relaxed) >> step) & 1u; }

    void set(int row, int step, bool on)
    {
        const uint32_t w = hits[row].load(std::memory_order_relaxed);
        hits[row].store(on ? (w | 1u << step) : (w & ~(1u << step)), std::memory_order_relaxed);
    }

    bool rowIsEmpty(int row) const { return hits[row].load(std::memory_order_relaxed) == 0; }

    void clear()
    {
        for (auto& h : hits) h.store(0, std::memory_order_relaxed);
        length = stepsPerPattern;
        this->clearAutomation();
    }

    void copyFrom(const GridPattern& o)
    {
        for (int r = 0; r < rows; ++r) hits[r].store(o.hits[r].load(std::memory_order_relaxed), std::memory_order_relaxed);
        length = o.len();
        this->copyAutomationFrom(o);
    }
};

//
// A drum pattern: a row per instrument, and one more for the accents, which fall on every
// instrument struck on that step. Sixteen rows, the most any of the drum machines has.
//
struct DrumPattern : GridPattern<17>
{
    static constexpr int voices    = 16;
    static constexpr int accentRow = 16;
    std::atomic<unsigned> mutedVoices { 0 };
    void clear() { GridPattern::clear(); mutedVoices = 0; }
    void copyFrom(const DrumPattern& other)
    {
        GridPattern::copyFrom(other);
        mutedVoices = other.mutedVoices.load();
    }
};

//
// A sampler's pattern: a row per MIDI note, so any number can sound on a step, then a row of
// accents, and a row of ties. A note on a tied step that was sounding on the step before
// carries on rather than being struck again - which is how a note is made longer than half
// a step.
//
struct NotePattern : GridPattern<130>
{
    using Velocities = std::array<int, stepsPerPattern>;
    std::array<std::atomic<int>, stepsPerPattern> velocities {};
    Velocities velocitySnapshot() const
    {
        Velocities result {};
        for (int i = 0; i < stepsPerPattern; ++i) result[i] = velocities[i].load();
        return result;
    }
    void restoreVelocities(const Velocities& values)
    {
        for (int i = 0; i < stepsPerPattern; ++i) velocities[i] = values[i];
    }
    void clear() { GridPattern::clear(); restoreVelocities({}); }
    void copyFrom(const NotePattern& p) { GridPattern::copyFrom(p); restoreVelocities(p.velocitySnapshot()); }
    int velocityAt(int step, int plain, int accent) const
    {
        const int v = velocities[step].load();
        return v > 0 ? std::min(v, 127) : get(accentRow, step) ? accent : plain;
    }
    static constexpr int notes     = 128;
    static constexpr int accentRow = 128;
    static constexpr int tieRow    = 129;
};

//
// A machine's patterns, and which of them is playing. The panel picks one (selected) and
// edits it; a playing machine moves on to it when the pattern it is on comes back round,
// as the hardware does, so a change always lands on the bar.
//
struct TrackBase
{
    static constexpr int maxChain = 64;

    std::atomic<int>  selected { 0 };     // the one on the panel; plays from the next loop
    std::atomic<int>  current  { 0 };     // the one playing
    std::atomic<int>  position { -1 };    // the step playing, for the lights; -1 stopped
    std::atomic<int64_t> automationPhase { -1 }; // elapsed steps in this uninterrupted pattern
    std::atomic<bool> shuffle  { true };  // whether this machine follows the shuffle
    AcidSettings acid;                    // message-thread generator state; notes remain authoritative

    struct AutomationEdit
    {
        int pattern = 0;
        std::vector<AutoLane> before, after;
        std::function<void(bool)> applyVelocity;
    };
    std::vector<AutomationEdit> automationUndo, automationRedo;

    // A chain is edited on the message thread and consumed on the audio thread. Its fixed
    // atomic storage keeps pattern boundaries allocation- and lock-free. Writing length last
    // publishes a complete list; revision asks the player to begin the edited list at its
    // first entry on the next pattern boundary.
    std::atomic<bool> chainEnabled { false };
    std::atomic<int> chainLength { 0 };
    std::atomic<int> chainPatterns[maxChain] {};
    std::atomic<int> chainPlayingEntry { -1 };
    std::atomic<unsigned> chainRevision { 0 };

    std::vector<int> chain() const
    {
        const int n = std::clamp(chainLength.load(std::memory_order_acquire), 0, maxChain);
        std::vector<int> out;
        out.reserve((size_t) n);
        for (int i = 0; i < n; ++i)
            out.push_back(std::clamp(chainPatterns[i].load(std::memory_order_relaxed), 0, patternsPerTrack - 1));
        return out;
    }

    void setChain(const std::vector<int>& entries)
    {
        const int n = std::min((int) entries.size(), maxChain);
        for (int i = 0; i < n; ++i)
            chainPatterns[i].store(std::clamp(entries[(size_t) i], 0, patternsPerTrack - 1), std::memory_order_relaxed);
        chainLength.store(n, std::memory_order_release);
        chainRevision.fetch_add(1, std::memory_order_release);
    }

    bool appendChainPattern(int pattern)
    {
        auto entries = chain();
        if ((int) entries.size() >= maxChain) return false;
        entries.push_back(std::clamp(pattern, 0, patternsPerTrack - 1));
        setChain(entries);
        return true;
    }

    uint64_t rememberAutomationEdit(int patternIndex, std::vector<AutoLane> before)
    {
        auto after = pattern(patternIndex).automation;
        if (before == after) return 0;
        return rememberEdit({ patternIndex, std::move(before), std::move(after) });
    }

    // Capture only the edited sequencer words. Other rows and automation stay independent.
    template <size_t N, class Words>
    std::function<void()> beginWordEdit(int index, Words& words)
    {
        using Value = decltype(words[0].load());
        std::array<Value, N> before;
        for (size_t i = 0; i < N; ++i) before[i] = words[i].load();
        return [this, index, &words, before]
        {
            std::array<Value, N> after;
            for (size_t i = 0; i < N; ++i) after[i] = words[i].load();
            if (before == after) return;
            rememberEdit({index, {}, {}, [&words, before, after](bool redo)
            {
                for (size_t i = 0; i < N; ++i)
                    if (before[i] != after[i]) words[i] = redo ? after[i] : before[i];
            }});
        };
    }

    std::function<uint64_t(AutomationEdit)> projectEdit;
    std::function<bool(uint64_t)> cancelProjectEdit;
    uint64_t rememberEdit(AutomationEdit edit)
    {
        if (projectEdit) return projectEdit(std::move(edit));
        automationUndo.push_back(std::move(edit));
        if (automationUndo.size() > 100) automationUndo.erase(automationUndo.begin());
        automationRedo.clear();
        return 0;
    }

    int undoAutomation(bool redo)
    {
        auto& from = redo ? automationRedo : automationUndo;
        auto& to = redo ? automationUndo : automationRedo;
        if (from.empty()) return -1;
        auto edit = std::move(from.back());
        from.pop_back();
        if (edit.applyVelocity) edit.applyVelocity(redo);
        else pattern(edit.pattern).automation = redo ? edit.after : edit.before;
        to.push_back(edit);
        return edit.pattern;
    }

    void enableChain(bool enabled)
    {
        chainEnabled.store(enabled, std::memory_order_release);
        chainRevision.fetch_add(1, std::memory_order_release);
    }

    std::function<void()> onPlaybackStep;
    virtual ~TrackBase() = default;
    virtual PatternBase& pattern(int index) = 0;
    virtual void clear(int index) = 0;
    virtual void copy(int from, int to) = 0;
};

template <class P>
struct Track final : TrackBase
{
    P patterns[patternsPerTrack];

    PatternBase& pattern(int i) override { return patterns[i]; }
    void clear(int i) override           { patterns[i].clear(); }
    void copy(int from, int to) override { if (from != to) patterns[to].copyFrom(patterns[from]); }

    P& edited() { return patterns[selected.load()]; }

    // audio thread: the pattern and step to play now, and on to the next
    const P& advance(int& step)
    {
        if (pos >= patterns[current.load()].len()) pos = 0;   // shortened under us
        if (pos == 0)
        {
            const unsigned revision = chainRevision.load(std::memory_order_acquire);
            if (revision != seenChainRevision)
            {
                seenChainRevision = revision;
                chainCursor = 0;
                chainStarted = false;
            }

            const int n = std::clamp(chainLength.load(std::memory_order_acquire), 0, maxChain);
            if (chainEnabled.load(std::memory_order_acquire) && n > 0)
            {
                if (chainStarted) chainCursor = (chainCursor + 1) % n;
                else chainCursor = std::min(chainCursor, n - 1);
                current = std::clamp(chainPatterns[chainCursor].load(std::memory_order_relaxed), 0, patternsPerTrack - 1);
                chainPlayingEntry = chainCursor;
                chainStarted = true;
            }
            else
            {
                current = selected.load();
                chainPlayingEntry = -1;
                chainStarted = false;
            }
        }
        const P& p = patterns[current.load()];
        step = pos;
        position = pos;
        const int patternIndex = current.load();
        automationPhase = patternIndex == phasePattern ? automationPhase.load() + 1 : 0;
        phasePattern = patternIndex;
        if (onPlaybackStep) onPlaybackStep();
        if (++pos >= p.len()) pos = 0;
        return p;
    }

    void rewind()
    {
        pos = 0;
        phasePattern = -1;
        automationPhase = -1;
        chainCursor = 0;
        chainStarted = false;
        seenChainRevision = chainRevision.load(std::memory_order_acquire);
        const int n = std::clamp(chainLength.load(std::memory_order_acquire), 0, maxChain);
        if (chainEnabled.load(std::memory_order_acquire) && n > 0)
            current = std::clamp(chainPatterns[0].load(std::memory_order_relaxed), 0, patternsPerTrack - 1);
        else
            current = selected.load();
        chainPlayingEntry = -1;
        position = -1;
    }

private:
    int pos = 0;
    int phasePattern = -1;
    int chainCursor = 0;
    bool chainStarted = false;
    unsigned seenChainRevision = 0;
};

} // namespace rebirth1000
