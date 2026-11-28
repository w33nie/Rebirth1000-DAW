// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.
#include "AcidGenerator.h"
#include <algorithm>
#include <random>

namespace rebirth1000
{
namespace
{
uint32_t mix(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; return x ^ (x >> 16);
}
int clampMidi(int p) { return std::clamp(p, 0, 127); }
}

std::vector<AcidNote> generateAcid(const AcidSettings& s, int steps, int root, ScaleType scale,
                                   bool locked, const std::vector<AcidNote>& current)
{
    steps = std::clamp(steps, 1, 16);
    std::mt19937 melody(mix(s.seed ^ (uint32_t) s.melody * 0x9e3779b9U));
    std::mt19937 rhythm(mix(s.seed ^ (uint32_t) s.rhythm * 0x85ebca6bU));
    auto chance = [] (std::mt19937& r, int pct) { return (int) (r() % 100) < std::clamp(pct, 0, 100); };

    const int stride[] = { 4, 2, 1, 1 };
    const int unit = stride[std::clamp(s.rate, 0, 3)];
    std::vector<int> onsets;
    for (int step = 0; step < steps; step += unit)
    {
        const bool strong = step == 0 || step % 4 == 0;
        const bool phrase = step == steps - unit || step == steps / 2;
        const int probability = std::clamp(s.density - 18 + (strong ? 28 : 0) + (phrase ? 10 : 0)
                                           + ((step & 1) ? 5 : 0), 2, 98);
        if (chance(rhythm, probability)) onsets.push_back(step);
    }
    if (onsets.empty()) onsets.push_back(0);

    // A four-note motif, developed across the phrase. High TYPE favours chord tones and
    // repetition; low TYPE admits wider, chromatic motion.
    const int coherent[] = { 0, 0, 2, -1, 4, 1, -2, 7 };
    const int wild[] = { 0, 1, -1, 3, -4, 6, -7, 12, -12 };
    int motif[4] {};
    for (int i = 0; i < 4; ++i)
    {
        const bool calm = chance(melody, s.type);
        motif[i] = calm ? coherent[melody() % std::size(coherent)] : wild[melody() % std::size(wild)];
    }

    std::vector<AcidNote> out;
    for (size_t i = 0; i < onsets.size(); ++i)
    {
        int interval = motif[i % 4];
        if (i >= 4 && chance(melody, 45)) interval += chance(melody, 50) ? 1 : -1;
        if (chance(melody, std::max(2, 28 - s.type / 4))) interval += chance(melody, 50) ? 12 : -12;
        int pitch = 36 + root + interval + s.transpose;
        const int octaveSpan = std::clamp(s.octaves, 1, 3);
        pitch += 12 * (int) (melody() % (uint32_t) octaveSpan);
        if (locked)
        {
            int direction = interval < 0 ? -1 : 1;
            for (int tries = 0; tries < 12 && ! scaleContains(root, scale, pitch); ++tries) pitch += direction;
        }
        const bool important = onsets[i] % 4 == 0 || interval == 0 || i + 1 == onsets.size();
        const int velocity = std::clamp(86 + (important ? s.accent * 35 / 100 : 0)
                                        + (int) (rhythm() % 13) - 6, 1, 127);
        const int gate = std::clamp(18 + s.gate * 72 / 100 + (int) (rhythm() % 21) - 10, 5, 110);
        const bool slid = i + 1 < onsets.size() && chance(rhythm, s.slide)
                          && onsets[i + 1] <= onsets[i] + unit;
        out.push_back({ onsets[i], clampMidi(pitch), velocity, gate, slid });
    }

    // Locks take their corresponding values from the editable pattern currently on the rack.
    if (! current.empty())
    {
        if (s.rhythmLock)
        {
            std::vector<AcidNote> remapped;
            remapped.reserve(current.size());
            for (size_t i = 0; i < current.size(); ++i)
            {
                AcidNote n = out[i % out.size()];
                n.step = current[i].step;
                remapped.push_back(n);
            }
            out = std::move(remapped);
        }
        for (size_t i = 0; i < out.size(); ++i)
        {
            const auto& old = current[i % current.size()];
            if (s.pitchLock) out[i].pitch = old.pitch;
            if (s.accentLock) out[i].velocity = old.velocity;
            if (s.gateLock) { out[i].gate = old.gate; out[i].slide = old.slide; }
        }
    }
    std::sort(out.begin(), out.end(), [] (const auto& a, const auto& b) { return a.step < b.step; });
    out.erase(std::remove_if(out.begin(), out.end(), [steps] (const auto& n) { return n.step < 0 || n.step >= steps; }), out.end());
    return out;
}
}
