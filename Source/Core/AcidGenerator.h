// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.
#pragma once

#include "Scale.h"
#include <cstdint>
#include <vector>

namespace rebirth1000
{
struct AcidSettings
{
    uint32_t seed = 1;
    int type = 55, density = 58, melody = 1, rhythm = 1;
    int rate = 2, gate = 55, accent = 55, slide = 35;
    int octaves = 2, transpose = 0;
    bool pitchLock = false, rhythmLock = false, accentLock = false, gateLock = false;
};

struct AcidNote
{
    int step = 0, pitch = 36, velocity = 100, gate = 50;
    bool slide = false;
    bool operator==(const AcidNote& o) const
    { return step == o.step && pitch == o.pitch && velocity == o.velocity && gate == o.gate && slide == o.slide; }
};

std::vector<AcidNote> generateAcid(const AcidSettings&, int steps, int root, ScaleType, bool scaleLocked,
                                   const std::vector<AcidNote>& current = {});
}
