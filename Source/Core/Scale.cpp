// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Scale.h"

#include <algorithm>

namespace rebirth1000
{

namespace
{
    constexpr std::array<int, 12> notes(std::initializer_list<int> values)
    {
        std::array<int, 12> out {};
        int i = 0;
        for (const int value : values) out[(size_t) i++] = value;
        return out;
    }

    const ScaleDefinition definitions[scaleTypeCount] = {
        { "major",           "Major",             notes({ 0, 2, 4, 5, 7, 9, 11 }),       7 },
        { "naturalMinor",    "Natural Minor",     notes({ 0, 2, 3, 5, 7, 8, 10 }),       7 },
        { "harmonicMinor",   "Harmonic Minor",    notes({ 0, 2, 3, 5, 7, 8, 11 }),       7 },
        { "melodicMinor",    "Melodic Minor",     notes({ 0, 2, 3, 5, 7, 9, 11 }),       7 },
        { "dorian",          "Dorian",            notes({ 0, 2, 3, 5, 7, 9, 10 }),       7 },
        { "phrygian",        "Phrygian",          notes({ 0, 1, 3, 5, 7, 8, 10 }),       7 },
        { "lydian",          "Lydian",            notes({ 0, 2, 4, 6, 7, 9, 11 }),       7 },
        { "mixolydian",      "Mixolydian",        notes({ 0, 2, 4, 5, 7, 9, 10 }),       7 },
        { "locrian",         "Locrian",           notes({ 0, 1, 3, 5, 6, 8, 10 }),       7 },
        { "majorPentatonic", "Major Pentatonic",  notes({ 0, 2, 4, 7, 9 }),              5 },
        { "minorPentatonic", "Minor Pentatonic",  notes({ 0, 3, 5, 7, 10 }),             5 },
        { "blues",           "Blues",             notes({ 0, 3, 5, 6, 7, 10 }),          6 },
        { "chromatic",       "Chromatic",         notes({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }), 12 },
    };

    const char* const pitchNames[12] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
}

const ScaleDefinition& scaleDefinition(ScaleType type)
{
    const int index = std::clamp((int) type, 0, scaleTypeCount - 1);
    return definitions[index];
}

ScaleType scaleTypeFromId(const std::string& id)
{
    for (int i = 0; i < scaleTypeCount; ++i)
        if (id == definitions[i].id) return (ScaleType) i;
    return ScaleType::Major;
}

const char* pitchClassName(int root)
{
    return pitchNames[((root % 12) + 12) % 12];
}

bool scaleContains(int root, ScaleType type, int midiPitch)
{
    const int interval = ((midiPitch - root) % 12 + 12) % 12;
    const auto& scale = scaleDefinition(type);
    return std::find(scale.intervals.begin(), scale.intervals.begin() + scale.size, interval)
        != scale.intervals.begin() + scale.size;
}

std::vector<int> scalePitches(int root, ScaleType type, int low, int high, bool descending)
{
    low = std::clamp(low, 0, 127);
    high = std::clamp(high, 0, 127);
    if (low > high) std::swap(low, high);

    std::vector<int> pitches;
    for (int pitch = low; pitch <= high; ++pitch)
        if (scaleContains(root, type, pitch)) pitches.push_back(pitch);
    if (descending) std::reverse(pitches.begin(), pitches.end());
    return pitches;
}

} // namespace rebirth1000
