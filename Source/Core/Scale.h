// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include <array>
#include <string>
#include <vector>

namespace rebirth1000
{

enum class ScaleType
{
    Major,
    NaturalMinor,
    HarmonicMinor,
    MelodicMinor,
    Dorian,
    Phrygian,
    Lydian,
    Mixolydian,
    Locrian,
    MajorPentatonic,
    MinorPentatonic,
    Blues,
    Chromatic,
    count
};

struct ScaleDefinition
{
    const char* id;
    const char* name;
    std::array<int, 12> intervals;
    int size;
};

constexpr int scaleTypeCount = (int) ScaleType::count;

const ScaleDefinition& scaleDefinition(ScaleType);
ScaleType scaleTypeFromId(const std::string& id);
const char* pitchClassName(int root);
bool scaleContains(int root, ScaleType, int midiPitch);

// The MIDI pitches accepted in an inclusive range, in screen order when descending is true.
std::vector<int> scalePitches(int root, ScaleType, int low, int high, bool descending = false);

} // namespace rebirth1000
