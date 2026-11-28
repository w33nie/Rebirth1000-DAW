// Rebirth1000 factory recalls. Projects referencing the original ROM retain their bank.
#pragma once

#include "J106/Banks.h"

namespace rebirth1000
{
inline const j106::Bank& currentJunoFactory()
{
    static const auto bank = []
    {
        auto result = j106::factoryBank();
        struct Pluck { const char* name; float decay; };
        // Decay is exponential. These pitched sounds need enough cycles after the attack
        // to establish a note before their low or zero sustain takes over.
        constexpr Pluck plucks[] = {
            {"KALIMBA", 7.2f}, {"MARIMBA", 6.6f}, {"MUSIC BOX", 7.6f}, {"HARP", 7.8f},
            {"STEEL DRUM", 6.8f}, {"PIZZICATO", 6.1f}, {"HARPSICHORD", 6.9f},
            {"PLUCK", 6.2f}, {"PLUCK BASS", 5.9f},
            {"DIGI PLUCK", 6.5f}, {"SEQ PLUCK", 5.9f}
        };
        for (auto& patch : result.patches)
        {
            j106::Settings settings;
            patch.applyTo(settings);
            settings.cutoff = 10.f;
            for (const auto& pluck : plucks)
                if (patch.name == pluck.name) settings.decay = pluck.decay;
            patch = j106::Patch::from(settings, patch.name);
        }
        return result;
    }();
    return bank;
}
}
