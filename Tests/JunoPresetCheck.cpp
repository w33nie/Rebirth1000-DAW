// Render every factory patch, including the bank used by pre-revision projects.
#include "Core/JunoFactory.h"
#include "J106/Engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

struct Measurement
{
    double endSeconds = 0, peak = 0;
    int heldVoices = 0;
};

static Measurement render(j106::Settings settings, int rate, int holdMs, int pitch)
{
    settings.hiss = 0; // measure the note independently of the analogue noise floor
    j106::Engine engine;
    engine.prepare(rate);
    engine.setSettings(settings);
    engine.noteOn(pitch);
    const int hold = rate * holdMs / 1000;
    const int count = hold + rate * 2;
    std::vector<float> left(count), right(count);
    engine.render(left.data(), right.data(), hold);
    Measurement m;
    m.heldVoices = engine.activeVoices();
    engine.noteOff(pitch);
    engine.render(left.data() + hold, right.data() + hold, count - hold);
    const int window = rate / 200;
    for (int from = 0; from < count; from += window)
    {
        const int end = std::min(count, from + window);
        double energy = 0;
        for (int i = from; i < end; ++i)
        {
            if (!std::isfinite(left[i]) || !std::isfinite(right[i])) return {};
            m.peak = std::max(m.peak, (double)std::max(std::abs(left[i]), std::abs(right[i])));
            energy += left[i] * left[i] + right[i] * right[i];
        }
        if (energy > 0.000001 * 2 * (end - from)) m.endSeconds = end / (double)rate;
    }
    return m;
}

int main()
{
    int failures = 0;
    std::puts("slot,name,attack,decay,sustain,release,cutoff,old_held_end_s,new_held_end_s,short_end_s,peak_dbfs,old_decay,old_cutoff,source_duration,finding");
    for (int i = 0; i < 128; ++i)
    {
        const auto& patch = rebirth1000::currentJunoFactory().patches[i];
        j106::Settings old, now;
        j106::factoryBank().patches[i].applyTo(old);
        patch.applyTo(now);
        auto before = render(old, 48000, 1000, 60);
        auto held = render(now, 48000, 1000, 60);
        auto shortNote = render(now, 48000, 60, 60);
        bool ok = held.peak > 0.001 && shortNote.peak > 0 && now.cutoff == 10
                  && old.attack == now.attack && old.release == now.release;
        const bool correctedDecay = old.decay != now.decay;
        if (correctedDecay)
        {
            auto openFilterOnly = old;
            openFilterOnly.cutoff = now.cutoff;
            const auto baseline = render(openFilterOnly, 48000, 1000, 60);
            ok &= held.endSeconds > baseline.endSeconds && held.heldVoices > 0;
        }
        if (patch.name == "KALIMBA")
        {
            auto clipped = now;
            clipped.release = 0;
            for (int rate : {44100, 48000, 96000})
            {
                auto normal = render(now, rate, 60, 64);
                auto fast = render(clipped, rate, 60, 64);
                ok &= normal.endSeconds > fast.endSeconds && normal.heldVoices > 0;
            }
            ok &= held.endSeconds >= 0.1 && held.endSeconds > 3 * before.endSeconds;
        }
        if (!ok) { ++failures; std::fprintf(stderr, "Failed factory check for %s\n", patch.name.c_str()); }
        std::printf("%s,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.3f,%.3f,%.3f,%.1f,%.2f,%.2f,synthesized,%s\n",
                    j106::Bank::number(i).c_str(), patch.name.c_str(), now.attack, now.decay, now.sustain,
                    now.release, now.cutoff, before.endSeconds, held.endSeconds, shortNote.endSeconds,
                    20 * std::log10(held.peak + 1.e-12), old.decay, old.cutoff,
                    correctedDecay ? "short factory decay corrected" : "original envelope retained");
    }
    return failures ? 1 : 0;
}
