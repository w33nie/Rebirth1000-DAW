// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Knobs.h"
#include "Patterns.h"
#include "Effects.h"

#include "SH101/Engine.h"
#include "TB303/Engine.h"
#include "TR808/Engine.h"
#include "TR909/Engine.h"

#include <cstdint>

namespace rebirth1000
{

//============================================================================== the mono synths

//
// What a mono line needs of a synth, for each one: strike, let go, render. The 303 takes an
// accent as a velocity; the 101 has no velocity at all, and keeps its own time for its
// synced modulator, so it is told where the rack's clock is.
//
struct Tb303Voice
{
    using Settings = tb303::Settings;
    tb303::Engine engine;

    void prepare(double rate)               { engine.prepare(rate); }
    void setSettings(const Settings& s)     { engine.setSettings(s); }
    void setClock(bool, double, double)     {}
    void noteOn(int note, bool accent)      { engine.noteOn(note, accent ? 127 : 90); }
    void noteOff(int note)                  { engine.noteOff(note); }
    void allNotesOff()                      { engine.allNotesOff(); }
    void render(float* out, int n)          { engine.render(out, n); }
};

struct Sh101Voice
{
    using Settings = sh101::Settings;
    sh101::Engine engine;

    void prepare(double rate)               { engine.prepare(rate); }
    void setSettings(const Settings& s)     { engine.setSettings(s); }
    void setClock(bool playing, double quarters, double bpm) { engine.setHostClock(true, playing, quarters, bpm); }
    void noteOn(int note, bool)             { engine.noteOn(note); }
    void noteOff(int note)                  { engine.noteOff(note); }
    void allNotesOff()                      { engine.allNotesOff(); }
    void render(float* out, int n)          { engine.render(out, n); }
};

//
// A mono synth played from a pattern. A step's note is struck as it begins and let go half
// way through; a slide holds it over instead, and the next note is struck before it is let
// go - which the 303 takes for a slide, and the 101 for a legato, gliding when its
// PORTAMENTO is on AUTO.
//
template <class Voice>
class MonoLine
{
public:
    using Settings = typename Voice::Settings;

    MonoLine(const std::vector<Control<Settings>>& controls, int root)
        : knobs(controls), rootNote(root) {}

    Knobs<Settings> knobs;
    Track<BassPattern> track;
    const int rootNote;                      // a step's note 0 at octave 0

    void prepare(double rate) { voice.prepare(rate); }

    void update(bool playing, double quarters, double bpm)
    {
        voice.setSettings(knobs.readAudio());
        voice.setClock(playing, quarters, bpm);
    }

    void render(float* out, int n) { voice.render(out, n); }

    void start() { track.rewind(); release(); }
    void stop()  { release(); voice.allNotesOff(); track.position = -1; }

    void step()
    {
        int i = 0;
        const BassPattern& p = track.advance(i);
        const BassStep s = p.get(i);

        // A rest - and a note slid into a rest ends here.
        if (! s.gate) { release(); return; }

        const int note = s.midiNote(rootNote);

        if (held >= 0 && tied)
        {
            // Struck over the one held, then that let go. Slid on to the same note, it
            // just holds on.
            if (note != held)
            {
                voice.noteOn(note, s.accent);
                voice.noteOff(held);
            }
        }
        else
        {
            release();
            voice.noteOn(note, s.accent);
        }

        held = note;
        tied = s.slide;
    }

    void gateOff()
    {
        if (! tied) release();
    }

    //
    // Played from the song, a note at a time rather than a step. A note that starts before
    // the one sounding has ended slides into it, as a slid step does: struck over it, then
    // the old one let go - or, on the same note, just held on. Velocity 110 and up is an
    // accent.
    //
    static constexpr int accentVelocity = 110;

    void songNoteOn(int note, int velocity, bool slide)
    {
        const bool accent = velocity >= accentVelocity;

        if (slide && held >= 0)
        {
            if (note != held)
            {
                voice.noteOn(note, accent);
                voice.noteOff(held);
            }
        }
        else
        {
            release();
            voice.noteOn(note, accent);
        }

        held = note;
        tied = false;
    }

    // a note ending lets go only if it is still the one sounding
    void songNoteOff(int note)
    {
        if (note == held) release();
    }

    const decltype(Voice::engine)& view() const { return voice.engine; }

private:
    void release()
    {
        if (held >= 0) voice.noteOff(held);
        held = -1;
        tied = false;
    }

    Voice voice;
    int  held = -1;        // the note sounding, if any
    bool tied = false;     // and it slides on into the next step
};

//============================================================================== the drum machines

struct DrumEffects
{
    static constexpr int maxVoices = 16;
    std::atomic<float> depth { 0.45f }, speed { 0.25f };
    std::atomic<bool> fl[maxVoices] {};
    std::atomic<float> send[maxVoices] {}, rvb[maxVoices] {};

    uint32_t mask(int voices) const
    {
        uint32_t result = 0;
        for (int i = 0; i < voices; ++i) if (fl[i].load(std::memory_order_relaxed)) result |= 1u << i;
        return result;
    }
};

//
// A drum machine played from a pattern. Every hit rings out on its own, so stopping lets
// them; there are no gates to close.
//
template <class Engine, class S, int Voices>
class DrumMachine
{
public:
    using Settings = S;
    static constexpr int voices = Voices;
    static_assert(Voices <= DrumPattern::voices, "a drum pattern has sixteen rows");

    explicit DrumMachine(const std::vector<Control<Settings>>& controls) : knobs(controls) {}

    Knobs<Settings> knobs;
    DrumEffects effects;
    Track<DrumPattern> track;

    void prepare(double rate)
    {
        engine.prepare(rate);
        flanger.prepare(rate);
        sendDelay.prepare(rate, 6.5);
        spring.prepare(rate);
        springInputFilter.prepare(rate);
        springReset.store(false);
        springTail = 0;
        previousDecay = EffectSettings{}.sendSpringDecay;
    }
    void update()
    {
        pending = knobs.readAudio();
        applySettings(0);
    }
    void render(float* left, float* right, int n)
    {
        render(left, right, n, EffectSettings{}, 6000.0);
    }

    void render(float* left, float* right, int n, const EffectSettings& fx, double stepSamples)
    {
        const float* overrides = knobs.audioOverrides ? knobs.audioOverrides + knobs.size() : nullptr;
        auto effective = [overrides](int i, float base)
        {
            return overrides && std::isfinite(overrides[i]) ? overrides[i] : base;
        };
        if (springReset.exchange(false))
        {
            spring.clear();
            springInputFilter.clear();
            springTail = 0;
        }
        float gains[voices], springGains[voices];
        uint32_t mask = 0;
        for (int v = 0; v < voices; ++v)
        {
            const float rvb = effective(2 + 2 * voices + v, effects.rvb[v].load());
            springGains[v] = rvb * rvb;
            gains[v] = effective(2 + voices + v, effects.send[v].load());
            if (effective(2 + v, effects.fl[v].load()) >= 0.5f) mask |= 1u << v;
        }
        const double time = stepSamples * fx.sendSteps * (fx.sendTriplet ? 2.0 / 3.0 : 1.0);
        constexpr int shared = 2 + 3 * voices;
        EffectSettings inputSettings = fx;
        inputSettings.sendToSpring = effective(shared, fx.sendToSpring);
        inputSettings.sendSpringHPF = effective(shared + 1, fx.sendSpringHPF);
        inputSettings.sendSpringRes = effective(shared + 2, fx.sendSpringRes);
        inputSettings.sendSpringLFO = effective(shared + 3, (float)fx.sendSpringLFO) >= 0.5f;
        inputSettings.sendSpringRate = effective(shared + 4, fx.sendSpringRate);
        float send[256], springInput[256], wetDelay[256] {};
        if (fx.sendSpringDecay != previousDecay)
        {
            springTail = spring.maximumTailSamples();
            previousDecay = fx.sendSpringDecay;
        }
        while (n > 0)
        {
            const int count = std::min(n, 256);
            engine.renderRouted(left, right, count, mask, send, gains, springInput, springGains);
            flanger.process(left, right, count, effective(0, effects.depth.load()), effective(1, effects.speed.load()));
            sendDelay.process(send, left, right, count, time, fx.sendFeedback, fx.sendPan, wetDelay);
            springInputFilter.process(springInput, wetDelay, count, inputSettings);
            if (std::any_of(springInput, springInput + count, [](float x) { return x != 0.f; }))
                springTail = spring.maximumTailSamples();
            if (springTail > 0)
            {
                spring.process(springInput, left, right, count, fx.sendSpringDecay, fx.sendSpringTension, fx.sendSpringPre);
                springTail -= count;
            }
            left += count;
            right += count;
            n -= count;
        }
    }

    unsigned springImpulseLoads() const { return spring.impulseLoadCount(); }
    void resetSpringSend() { springReset.store(true); }

    void start() { track.rewind(); }
    void stop()  { track.position = -1; }

    void step()
    {
        int i = 0;
        const DrumPattern& p = track.advance(i);
        const bool accented = p.get(DrumPattern::accentRow, i);

        unsigned hits = 0;
        for (int v = 0; v < voices; ++v)
            if (p.get(v, i)) hits |= 1u << v;
        hits &= ~p.mutedVoices.load();
        lastHits = hits;
        lastAccent = accented;
        if (hits != 0) applySettings(hits);
        for (int v = 0; v < voices; ++v)
            if (hits & (1u << v)) engine.trigger(v, accented);
    }

    unsigned lastHits = 0; // audio-thread strike snapshot for Song recording
    bool lastAccent = false;

    // Played from the song: one instrument, accented at velocity 110 and up.
    static constexpr int accentVelocity = 110;

    void hit(int voice, int velocity)
    {
        if (voice >= 0 && voice < voices)
        {
            applySettings(1u << voice);
            engine.trigger(voice, velocity >= accentVelocity);
        }
    }

    const Engine& view() const { return engine; }

private:
    // The engines accept one settings block for all circuits. Keep each circuit's
    // strike parameters until its next hit, while passing live gains through.
    Settings pending {}, latched {};
    void applySettings(unsigned hits)
    {
        auto applied = pending;
        for (int i = 0; i < knobs.size(); ++i)
        {
            const auto& control = knobs.control(i);
            if (!control.triggerMask) continue;
            if (control.triggerMask & hits) latched.*control.knob = pending.*control.knob;
            applied.*control.knob = latched.*control.knob;
        }
        engine.setSettings(applied);
    }

    Engine engine;
    Flanger flanger;
    StepDelay sendDelay;
    SpringSendInput springInputFilter;
    SpringReverb spring {true};
    std::atomic<bool> springReset { false };
    int springTail = 0;
    float previousDecay = 0.55f;
};

const std::vector<Control<tb303::Settings>>& controls303();
const std::vector<Control<sh101::Settings>>& controls101();
const std::vector<Control<tr808::Settings>>& controls808();
const std::vector<Control<tr909::Settings>>& controls909();

using Synth303 = MonoLine<Tb303Voice>;
using Synth101 = MonoLine<Sh101Voice>;
using Drum808 = DrumMachine<tr808::Engine, tr808::Settings, tr808::Voice::count>;
using Drum909 = DrumMachine<tr909::Engine, tr909::Settings, tr909::Voice::count>;

} // namespace rebirth1000
