// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Rack.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <type_traits>

namespace rebirth1000
{

namespace
{
    // Raised to v if v is higher - and still raised, should the panel take it in between.
    void raise(std::atomic<float>& a, float v)
    {
        float was = a.load(std::memory_order_relaxed);
        while (v > was && ! a.compare_exchange_weak(was, v, std::memory_order_relaxed)) {}
    }
}

//============================================================================== the panels

const std::vector<Control<tb303::Settings>>& controls303()
{
    using S = tb303::Settings;
    static const std::vector<Control<S>> table = {
        { "tune",   "TUNING",  -100.0f, 100.0f, &S::tune },
        { "cutoff", "CUT OFF",    0.0f,  10.0f, &S::cutoff },
        { "res",    "RESO",       0.0f,  10.0f, &S::res },
        { "envMod", "ENV MOD",    0.0f,  10.0f, &S::envMod },
        { "decay",  "DECAY",      0.0f,  10.0f, &S::decay },
        { "accent", "ACCENT",     0.0f,  10.0f, &S::accent },
        { "wave",   "WAVEFORM",   0.0f,   1.0f, nullptr, &S::wave, "SAW|SQR" },
        { "volume", "VOLUME",     0.0f,  10.0f, &S::volume },
    };
    return table;
}

//
// The 101's panel, less what the rack does for it: its arpeggiator, its sequencer and its
// clock are the rack's now, and there is no bender to set the range of.
//
const std::vector<Control<sh101::Settings>>& controls101()
{
    using S = sh101::Settings;
    static const std::vector<Control<S>> table = {
        { "lfoRate",   "RATE",     0, 10, &S::lfoRate },
        { "lfoWave",   "WAVE",     0,  3, nullptr, &S::lfoWave,   "TRI|SQR|RND|NOISE" },
        { "lfoSync",   "SYNC",     0,  1, nullptr, &S::lfoSync,   "FREE|TEMPO" },
        { "vcoMod",    "MOD",      0, 10, &S::vcoMod },
        { "range",     "RANGE",    0,  3, nullptr, &S::range,     "16'|8'|4'|2'" },
        { "pw",        "PW",       0, 10, &S::pw },
        { "pwmSource", "PWM",      0,  2, nullptr, &S::pwmSource, "LFO|MAN|ENV" },
        { "pulse",     "PULSE",    0, 10, &S::pulse },
        { "saw",       "SAW",      0, 10, &S::saw },
        { "sub",       "SUB",      0, 10, &S::sub },
        { "subType",   "SUB WAVE", 0,  2, nullptr, &S::subType,   "-1 OCT|-2 OCT|-2 PLS" },
        { "noise",     "NOISE",    0, 10, &S::noise },
        { "portaMode", "PORTA",    0,  2, nullptr, &S::portaMode, "OFF|AUTO|ON" },
        { "portaTime", "TIME",     0, 10, &S::portaTime },
        { "cutoff",    "FREQ",     0, 10, &S::cutoff },
        { "res",       "RES",      0, 10, &S::res },
        { "vcfEnv",    "ENV",      0, 10, &S::vcfEnv },
        { "vcfMod",    "MOD",      0, 10, &S::vcfMod },
        { "vcfKybd",   "KYBD",     0, 10, &S::vcfKybd },
        { "vcaMode",   "VCA",      0,  1, nullptr, &S::vcaMode,   "ENV|GATE" },
        { "envTrig",   "TRIG",     0,  2, nullptr, &S::envTrig,   "G+T|GATE|LFO" },
        { "attack",    "A",        0, 10, &S::attack },
        { "decay",     "D",        0, 10, &S::decay },
        { "sustain",   "S",        0, 10, &S::sustain },
        { "release",   "R",        0, 10, &S::release },
        { "transpose", "TRANS",    0,  2, nullptr, &S::transpose, "LOW|MID|HIGH" },
        { "tune",      "TUNE",   -50, 50, &S::tune },
        { "volume",    "VOLUME",   0, 10, &S::volume },
    };
    return table;
}

const std::vector<Control<tr808::Settings>>& controls808()
{
    using S = tr808::Settings;
    static const std::vector<Control<S>> table = {
        { "accent",   "ACCENT", 0, 10, &S::accent },
        { "bdLevel",  "LEVEL",  0, 10, &S::bdLevel },
        { "bdTone",   "TONE",   0, 10, &S::bdTone, nullptr, nullptr, 1u << tr808::Voice::BD },
        { "bdDecay",  "DECAY",  0, 10, &S::bdDecay, nullptr, nullptr, 1u << tr808::Voice::BD },
        { "sdLevel",  "LEVEL",  0, 10, &S::sdLevel },
        { "sdTone",   "TONE",   0, 10, &S::sdTone, nullptr, nullptr, 1u << tr808::Voice::SD },
        { "sdSnappy", "SNAPPY", 0, 10, &S::sdSnappy, nullptr, nullptr, 1u << tr808::Voice::SD },
        { "ltLevel",  "LEVEL",  0, 10, &S::ltLevel },
        { "ltTuning", "TUNING", 0, 10, &S::ltTuning, nullptr, nullptr, 1u << tr808::Voice::LT | 1u << tr808::Voice::LC },
        { "mtLevel",  "LEVEL",  0, 10, &S::mtLevel },
        { "mtTuning", "TUNING", 0, 10, &S::mtTuning, nullptr, nullptr, 1u << tr808::Voice::MT | 1u << tr808::Voice::MC },
        { "htLevel",  "LEVEL",  0, 10, &S::htLevel },
        { "htTuning", "TUNING", 0, 10, &S::htTuning, nullptr, nullptr, 1u << tr808::Voice::HT | 1u << tr808::Voice::HC },
        { "rsLevel",  "LEVEL",  0, 10, &S::rsLevel },
        { "cpLevel",  "LEVEL",  0, 10, &S::cpLevel },
        { "cbLevel",  "LEVEL",  0, 10, &S::cbLevel },
        { "cyLevel",  "LEVEL",  0, 10, &S::cyLevel },
        { "cyTone",   "TONE",   0, 10, &S::cyTone, nullptr, nullptr, 1u << tr808::Voice::CY },
        { "cyDecay",  "DECAY",  0, 10, &S::cyDecay, nullptr, nullptr, 1u << tr808::Voice::CY },
        { "ohLevel",  "LEVEL",  0, 10, &S::ohLevel },
        { "ohDecay",  "DECAY",  0, 10, &S::ohDecay, nullptr, nullptr, 1u << tr808::Voice::OH },
        { "chLevel",  "LEVEL",  0, 10, &S::chLevel },
        { "volume",   "VOLUME", 0, 10, &S::volume },
    };
    return table;
}

const std::vector<Control<tr909::Settings>>& controls909()
{
    using S = tr909::Settings;
    static const std::vector<Control<S>> table = {
        { "accent",   "ACCENT", 0, 10, &S::accent },
        { "bdLevel",  "LEVEL",  0, 10, &S::bdLevel },
        { "bdTune",   "TUNE",   0, 10, &S::bdTune, nullptr, nullptr, 1u << tr909::Voice::BD },
        { "bdAttack", "ATTACK", 0, 10, &S::bdAttack, nullptr, nullptr, 1u << tr909::Voice::BD },
        { "bdDecay",  "DECAY",  0, 10, &S::bdDecay, nullptr, nullptr, 1u << tr909::Voice::BD },
        { "sdLevel",  "LEVEL",  0, 10, &S::sdLevel },
        { "sdTune",   "TUNE",   0, 10, &S::sdTune, nullptr, nullptr, 1u << tr909::Voice::SD },
        { "sdTone",   "TONE",   0, 10, &S::sdTone, nullptr, nullptr, 1u << tr909::Voice::SD },
        { "sdSnappy", "SNAPPY", 0, 10, &S::sdSnappy, nullptr, nullptr, 1u << tr909::Voice::SD },
        { "ltLevel",  "LEVEL",  0, 10, &S::ltLevel },
        { "ltTune",   "TUNE",   0, 10, &S::ltTune, nullptr, nullptr, 1u << tr909::Voice::LT },
        { "ltDecay",  "DECAY",  0, 10, &S::ltDecay, nullptr, nullptr, 1u << tr909::Voice::LT },
        { "mtLevel",  "LEVEL",  0, 10, &S::mtLevel },
        { "mtTune",   "TUNE",   0, 10, &S::mtTune, nullptr, nullptr, 1u << tr909::Voice::MT },
        { "mtDecay",  "DECAY",  0, 10, &S::mtDecay, nullptr, nullptr, 1u << tr909::Voice::MT },
        { "htLevel",  "LEVEL",  0, 10, &S::htLevel },
        { "htTune",   "TUNE",   0, 10, &S::htTune, nullptr, nullptr, 1u << tr909::Voice::HT },
        { "htDecay",  "DECAY",  0, 10, &S::htDecay, nullptr, nullptr, 1u << tr909::Voice::HT },
        { "rsLevel",  "RIM",    0, 10, &S::rsLevel },
        { "cpLevel",  "CLAP",   0, 10, &S::cpLevel },
        { "hhLevel",  "LEVEL",  0, 10, &S::hhLevel },
        { "chDecay",  "CH DEC", 0, 10, &S::chDecay, nullptr, nullptr, 1u << tr909::Voice::CH },
        { "ohDecay",  "OH DEC", 0, 10, &S::ohDecay, nullptr, nullptr, 1u << tr909::Voice::OH },
        { "crLevel",  "LEVEL",  0, 10, &S::crLevel },
        { "crTune",   "TUNE",   0, 10, &S::crTune, nullptr, nullptr, 1u << tr909::Voice::CC },
        { "rdLevel",  "LEVEL",  0, 10, &S::rdLevel },
        { "rdTune",   "TUNE",   0, 10, &S::rdTune, nullptr, nullptr, 1u << tr909::Voice::RC },
        { "volume",   "VOLUME", 0, 10, &S::volume },
    };
    return table;
}

//============================================================================== Rack

Rack::Rack()
    : synth303(controls303(), 36),   // C2
      synth101(controls101(), 48),   // C3, the 101's own middle
      drum808(controls808()),
      drum909(controls909()),
      synth303b(controls303(), 36),
      synth101b(controls101(), 48),
      drum808b(controls808()),
      drum909b(controls909())
{
    std::fill(std::begin(keyMachine), std::end(keyMachine), (int8_t) -1);   // no key held



    // the first of each in the rack, the seconds out until they're wanted
    for (int m = 0; m < channels; ++m)
    {
        channel[m].inRack = copyOf(m) == 0;
        wasInRack[m] = copyOf(m) == 0;
        std::fill(std::begin(overrides[m]), std::end(overrides[m]), std::numeric_limits<float>::quiet_NaN());
        std::fill(std::begin(songTargets[m]), std::end(songTargets[m]), std::numeric_limits<float>::quiet_NaN());
        stepDuration[m] = 1.0;
        visit(m, [&](auto& x) { x.knobs.audioOverrides = overrides[m]; });
        visit(m, [&](auto& x)
        {
            for (int i = 0; i < x.knobs.size(); ++i)
                triggerLocal[m][i] = x.knobs.control(i).triggerMask != 0;
        });
        track(m).onPlaybackStep = [this,m]
        {
            stepStart[m] = eventPosition;
            stepDuration[m] = eventDuration;
            if (playingMode != Mode::Pattern && !channel[m].live.load()) return;
            const bool previous = overriding[m];
            resolvePatternValues(m, 0.0, 0);
            if (previous || overriding[m]) updateMachine(m);
        };
    }
}

TrackBase& Rack::track(int machine)
{
    return visit(machine, [] (auto& x) -> TrackBase& { return x.track; });
}

//============================================================================== the controls

namespace
{
    // the mixer channel's controls, after a machine's own
    struct MixerParam { const char* id; const char* name; float lo, hi; bool stepped; };
    constexpr MixerParam mixerParams[] = {
        { "mixLevel",  "LEVEL",  0.0f, 1.0f, false },
        { "mixPan",    "PAN",   -1.0f, 1.0f, false },
        { "mixDelay",  "DELAY",  0.0f, 1.0f, false },
        { "mixReverb", "REVERB", 0.0f, 1.0f, false },
        { "mixMute",   "MUTE",   0.0f, 1.0f, true },
        { "mixDist",   "DIST",   0.0f, 1.0f, true },
        { "mixPcf",    "PCF",    0.0f, 1.0f, true },
        { "mixComp",   "COMP",   0.0f, 1.0f, true },
    };
    constexpr int mixerCount = (int) (sizeof mixerParams / sizeof mixerParams[0]);

    // an owner's table of knobs, whatever its machine's settings are
    template <class F>
    auto withKnobs(Rack& r, int owner, F&& f)
    {
        if (owner >= 0 && owner < Rack::channels)
            return r.visit(owner, [&f] (auto& m) { return f(m.knobs); });
        return f(r.fx);
    }

    int panelKnobCount(Rack& r, int owner)
    {
        return withKnobs(r, owner, [] (auto& k) { return k.size(); });
    }

    constexpr const char* sharedSendIds[] = {
        "sendToSpring", "sendSpringHPF", "sendSpringRes", "sendSpringLFO", "sendSpringRate"
    };
    constexpr int sharedSendCount = (int)std::size(sharedSendIds);
    int drumEffectCount(int owner)
    {
        if (Rack::typeOf(owner) == Rack::M808) return sharedSendCount + 2 + 3 * tr808::Voice::count;
        if (Rack::typeOf(owner) == Rack::M909) return sharedSendCount + 2 + 3 * tr909::Voice::count;
        return 0;
    }

    std::string drumEffectId(int owner, int i)
    {
        const int sharedStart = drumEffectCount(owner) - sharedSendCount;
        if (i >= sharedStart) return sharedSendIds[i - sharedStart];
        const int voices = (sharedStart - 2) / 3;
        if (i >= 2 + voices)
        {
            const bool spring = i >= 2 + 2 * voices;
            const int v = i - 2 - (spring ? 2 : 1) * voices;
            const std::string code = Rack::typeOf(owner) == Rack::M808 ? tr808::voiceInfo(v).code : tr909::voiceInfo(v).code;
            return (spring ? "rvb" : "dly") + code;
        }
        if (i == 0) return "flDepth";
        if (i == 1) return "flSpeed";
        const int voice = i - 2;
        if (Rack::typeOf(owner) == Rack::M808 && voice < tr808::Voice::count) return "fl" + std::string(tr808::voiceInfo(voice).code);
        if (Rack::typeOf(owner) == Rack::M909 && voice < tr909::Voice::count) return "fl" + std::string(tr909::voiceInfo(voice).code);
        return {};
    }

    std::string drumEffectName(int owner, int i)
    {
        const int sharedStart = drumEffectCount(owner) - sharedSendCount;
        constexpr const char* labels[] = {"DELAY TO RVB", "SPRING HPF", "SPRING RES", "SPRING LFO", "SPRING RATE"};
        if (i >= sharedStart) return labels[i - sharedStart];
        const int voices = (sharedStart - 2) / 3;
        if (i >= 2 + voices)
        {
            const bool spring = i >= 2 + 2 * voices;
            const int v = i - 2 - (spring ? 2 : 1) * voices;
            const std::string code = Rack::typeOf(owner) == Rack::M808 ? tr808::voiceInfo(v).code : tr909::voiceInfo(v).code;
            return code + (spring ? " RVB SEND" : " DLY SEND");
        }
        if (i == 0) return "FLANGER DEPTH";
        if (i == 1) return "FLANGER SPEED";
        const int voice = i - 2;
        if (Rack::typeOf(owner) == Rack::M808 && voice < tr808::Voice::count) return std::string(tr808::voiceInfo(voice).code) + " FL";
        if (Rack::typeOf(owner) == Rack::M909 && voice < tr909::Voice::count) return std::string(tr909::voiceInfo(voice).code) + " FL";
        return {};
    }
}

// Ownership in the automation editor is independent of the DSP's trigger-latching mask.
unsigned Rack::automationVoices909(const std::string& id)
{
    using namespace tr909::Voice;
    static const struct { const char* id; unsigned mask; } knobs[] = {
        { "bdLevel", 1u << BD }, { "bdTune", 1u << BD }, { "bdAttack", 1u << BD }, { "bdDecay", 1u << BD },
        { "sdLevel", 1u << SD }, { "sdTune", 1u << SD }, { "sdTone", 1u << SD }, { "sdSnappy", 1u << SD },
        { "ltLevel", 1u << LT }, { "ltTune", 1u << LT }, { "ltDecay", 1u << LT },
        { "mtLevel", 1u << MT }, { "mtTune", 1u << MT }, { "mtDecay", 1u << MT },
        { "htLevel", 1u << HT }, { "htTune", 1u << HT }, { "htDecay", 1u << HT },
        { "rsLevel", 1u << RS }, { "cpLevel", 1u << CP },
        { "hhLevel", (1u << CH) | (1u << OH) }, { "chDecay", 1u << CH }, { "ohDecay", 1u << OH },
        { "crLevel", 1u << CC }, { "crTune", 1u << CC }, { "rdLevel", 1u << RC }, { "rdTune", 1u << RC }
    };
    for (const auto& knob : knobs)
        if (id == knob.id) return knob.mask;
    const auto prefix = (id.rfind("dly", 0) == 0 || id.rfind("rvb", 0) == 0) ? 3u : id.rfind("fl", 0) == 0 ? 2u : 0u;
    if (prefix)
        for (int voice = 0; voice < count; ++voice)
            if (id.compare(prefix, std::string::npos, tr909::voiceInfo(voice).code) == 0)
                return 1u << voice;
    return 0;
}

int Rack::knobCount(int owner) const
{
    return panelKnobCount(const_cast<Rack&>(*this), owner) + (owner < channels ? drumEffectCount(owner) : 0);
}

int Rack::paramCount(int owner) const
{
    if (owner < 0 || owner > FX) return 0;
    return std::min((int) maxParams, knobCount(owner) + (owner < channels ? mixerCount : 0));
}

std::string Rack::paramId(int owner, int i) const
{
    if (i < 0 || i >= paramCount(owner)) return {};
    const int panel = panelKnobCount(const_cast<Rack&>(*this), owner);
    if (i < panel) return withKnobs(const_cast<Rack&>(*this), owner, [i] (auto& k) { return std::string(k.control(i).id); });
    const int fxCount = owner < channels ? drumEffectCount(owner) : 0;
    if (i < panel + fxCount) return drumEffectId(owner, i - panel);
    return mixerParams[i - panel - fxCount].id;
}

std::string Rack::paramName(int owner, int i) const
{
    if (i < 0 || i >= paramCount(owner)) return {};
    const int panel = panelKnobCount(const_cast<Rack&>(*this), owner);
    if (i < panel && typeOf(owner) == M909)
    {
        const auto id = paramId(owner, i);
        if (id == "hhLevel") return "CH/OH LEVEL";
        if (id == "crLevel") return "CC LEVEL";
        if (id == "crTune") return "CC TUNE";
        if (id == "rdLevel") return "RC LEVEL";
        if (id == "rdTune") return "RC TUNE";
    }
    if (i < panel)
        return withKnobs(const_cast<Rack&>(*this), owner, [i] (auto& k)
        {
            // a legend the panel prints more than once - each drum's LEVEL - goes by what its
            // id begins with too: "sdLevel" is SD LEVEL
            std::string legend = k.control(i).legend;
            bool twice = false;
            for (int j = 0; j < k.size(); ++j) twice |= j != i && legend == k.control(j).legend;
            if (! twice) return legend;
            std::string prefix;
            for (const char* c = k.control(i).id; *c != 0 && std::islower((unsigned char) *c); ++c)
                prefix += (char) std::toupper((unsigned char) *c);
            return prefix.empty() ? legend : prefix + " " + legend;
        });
    const int fxCount = owner < channels ? drumEffectCount(owner) : 0;
    if (i < panel + fxCount) return drumEffectName(owner, i - panel);
    return mixerParams[i - panel - fxCount].name;
}

int Rack::paramIndex(int owner, const std::string& id) const
{
    for (int i = 0; i < paramCount(owner); ++i)
        if (paramId(owner, i) == id) return i;
    return -1;
}

float Rack::paramLo(int owner, int i) const
{
    if (i < 0 || i >= paramCount(owner)) return {};
    const int panel = panelKnobCount(const_cast<Rack&>(*this), owner);
    if (i < panel) return withKnobs(const_cast<Rack&>(*this), owner, [i] (auto& k) { return k.control(i).lo; });
    const int fxCount = owner < channels ? drumEffectCount(owner) : 0;
    if (i < panel + fxCount) return 0.0f;
    return mixerParams[i - panel - fxCount].lo;
}

float Rack::paramHi(int owner, int i) const
{
    if (i < 0 || i >= paramCount(owner)) return {};
    const int panel = panelKnobCount(const_cast<Rack&>(*this), owner);
    if (i < panel) return withKnobs(const_cast<Rack&>(*this), owner, [i] (auto& k) { return k.control(i).hi; });
    const int fxCount = owner < channels ? drumEffectCount(owner) : 0;
    if (i < panel + fxCount) return 1.0f;
    return mixerParams[i - panel - fxCount].hi;
}

bool Rack::paramStepped(int owner, int i) const
{
    if (i < 0 || i >= paramCount(owner)) return {};
    const int panel = panelKnobCount(const_cast<Rack&>(*this), owner);
    if (i < panel) return withKnobs(const_cast<Rack&>(*this), owner, [i] (auto& k) { return k.control(i).sw != nullptr; });
    const int fxCount = owner < channels ? drumEffectCount(owner) : 0;
    if (i < panel + fxCount) return (i - panel >= 2 && i - panel < 2 + (fxCount - sharedSendCount - 2) / 3)
                                  || i - panel == fxCount - sharedSendCount + 3;
    return mixerParams[i - panel - fxCount].stepped;
}

float Rack::paramGet(int owner, int i) const
{
    if (i < 0 || i >= paramCount(owner)) return {};
    const int panel = panelKnobCount(const_cast<Rack&>(*this), owner);
    if (i < panel) return withKnobs(const_cast<Rack&>(*this), owner, [i] (auto& k) { return k.get(i); });
    const int fxCount = owner < channels ? drumEffectCount(owner) : 0;
    const int sharedStart = panel + fxCount - sharedSendCount;
    if (fxCount && i >= sharedStart && i < panel + fxCount)
        return fx.get(fx.indexOf(sharedSendIds[i - sharedStart]));
    if (i < panel + fxCount)
        return visit(owner, [i, panel] (const auto& machine)
        {
            using T = std::decay_t<decltype(machine)>;
            if constexpr (isDrums<T>)
            {
                const int f = i - panel;
                if (f == 0) return machine.effects.depth.load();
                if (f == 1) return machine.effects.speed.load();
                if (f >= 2 + 2 * T::voices) return machine.effects.rvb[f - 2 - 2 * T::voices].load();
                if (f >= 2 + T::voices) return machine.effects.send[f - 2 - T::voices].load();
                return machine.effects.fl[f - 2].load() ? 1.0f : 0.0f;
            }
            return 0.0f;
        });

    const Channel& c = channel[owner];
    switch (i - panel - fxCount)
    {
        case 0: return c.level.load();
        case 1: return c.pan.load();
        case 2: return c.delay.load();
        case 3: return c.reverb.load();
        case 4: return c.mute.load() ? 1.0f : 0.0f;
        case 5: return c.dist.load() ? 1.0f : 0.0f;
        case 6: return c.pcf.load() ? 1.0f : 0.0f;
        default: return c.comp.load() ? 1.0f : 0.0f;
    }
}

void Rack::paramSet(int owner, int i, float v)
{
    if (i < 0 || i >= paramCount(owner)) return;
    const int panel = panelKnobCount(*this, owner);
    if (i < panel)
    {
        withKnobs(*this, owner, [i, v] (auto& k) { k.set(i, v); return 0; });
        return;
    }

    const int fxCount = owner < channels ? drumEffectCount(owner) : 0;
    const int sharedStart = panel + fxCount - sharedSendCount;
    if (fxCount && i >= sharedStart && i < panel + fxCount)
    {
        fx.set(fx.indexOf(sharedSendIds[i - sharedStart]), v);
        return;
    }
    if (i < panel + fxCount)
    {
        visit(owner, [i, panel, v] (auto& machine)
        {
            using T = std::decay_t<decltype(machine)>;
            if constexpr (isDrums<T>)
            {
                const int f = i - panel;
                if (f == 0) machine.effects.depth = std::clamp(v, 0.0f, 1.0f);
                else if (f == 1) machine.effects.speed = std::clamp(v, 0.0f, 1.0f);
                else if (f >= 2 + 2 * T::voices) machine.effects.rvb[f - 2 - 2 * T::voices] = std::clamp(v, 0.0f, 1.0f);
                else if (f >= 2 + T::voices) machine.effects.send[f - 2 - T::voices] = std::clamp(v, 0.0f, 1.0f);
                else machine.effects.fl[f - 2] = v > 0.5f;
            }
        });
        return;
    }

    Channel& c = channel[owner];
    const float clamped = std::clamp(v, mixerParams[i - panel - fxCount].lo, mixerParams[i - panel - fxCount].hi);
    switch (i - panel - fxCount)
    {
        case 0: c.level = clamped; break;
        case 1: c.pan = clamped; break;
        case 2: c.delay = clamped; break;
        case 3: c.reverb = clamped; break;
        case 4: c.mute = v > 0.5f; break;
        case 5: c.dist = v > 0.5f; break;
        case 6: c.pcf = v > 0.5f; break;
        default: c.comp = v > 0.5f; break;
    }
}

void Rack::clearFlangerRoutes(int owner)
{
    visit(owner, [](auto& machine)
    {
        if constexpr (isDrums<std::decay_t<decltype(machine)>>)
        {
            for (auto& route : machine.effects.fl) route = false;
            machine.resetSpringSend();
            for (auto& gain : machine.effects.rvb) gain = 0.f;
        }
    });
}

void Rack::publishPatternAutomation(int owner, int pattern)
{
    if (owner < 0 || owner >= channels || pattern < 0 || pattern >= patternsPerTrack) return;
    auto& p = track(owner).pattern(pattern);
    for (int param = 0; param < paramCount(owner); ++param)
        p.publishLane(param, paramId(owner, param), paramStepped(owner, param));
}

//
// The song's automation, where the song is, at the start of a block - each control the song
// moves set as its lane says, unless a hand is on it.
//
void Rack::applyAutomation()
{
    if (! clock.isRunning() || playingMode != Mode::Song || playback == nullptr) return;

    for (int m = 0; m < channels; ++m)
        if (songTargetActive[m])
        {
            std::fill(std::begin(songTargets[m]), std::end(songTargets[m]), std::numeric_limits<float>::quiet_NaN());
            songTargetActive[m] = false;
        }
    const double tick = clock.position() * ticksPerStep + 1.e-8;
    for (const auto& lane : playback->automation)
    {
        if (lane.owner < 0 || lane.owner >= owners || lane.index < 0 || lane.index >= maxParams) continue;
        if (held[lane.owner][lane.index].load(std::memory_order_relaxed)) continue;
        if (tick < lane.start || tick >= lane.end) continue;
        if (lane.temporary && lane.owner < channels)
        {
            auto next = std::upper_bound(lane.points.begin(), lane.points.end(), tick,
                [](double time, const AutoPoint& p) { return time < p.tick; });
            if (next == lane.points.begin()) continue;
            const auto& prev = *std::prev(next);
            if ((lane.stepped || lane.isolatedSteps || next == lane.points.end())
                && (prev.tick - lane.stepOrigin) / ticksPerStep != (int)(tick - lane.stepOrigin) / ticksPerStep) continue;
            const bool nextOutsideStep = lane.isolatedSteps && next != lane.points.end()
                && (prev.tick - lane.stepOrigin) / ticksPerStep != (next->tick - lane.stepOrigin) / ticksPerStep;
            songTargets[lane.owner][lane.index] = lane.stepped || nextOutsideStep || next == lane.points.end() ? prev.value
                : prev.value + (next->value - prev.value) * (float)((tick - prev.tick) / (next->tick - prev.tick));
            songTargetActive[lane.owner] = true;
        }
        else
        {
            if (lane.owner < channels) songTargets[lane.owner][lane.index] = std::numeric_limits<float>::quiet_NaN();
            paramSet(lane.owner, lane.index, automationAt(lane.points, tick, lane.stepped));
        }
    }
}

void Rack::applyPatternAutomation()
{
    for (int m = 0; m < channels; ++m)
        resolvePatternValues(m, std::clamp((clock.position() - stepStart[m]) / stepDuration[m], 0.0, 0.999999), previousChunk);
}

float Rack::effectiveValue(int owner, int param) const
{
    const float v = overrides[owner][param];
    return std::isfinite(v) ? v : paramGet(owner, param);
}

void Rack::resolvePatternValues(int m, double fraction, int elapsed)
{
    auto& t = track(m);
    const int step = t.position.load();
    const auto& pattern = t.pattern(t.current.load());
    const bool patternPlaying = playingMode == Mode::Pattern || channel[m].live.load();
    const bool active = clock.isRunning() && patternPlaying && channel[m].inRack
                        && step >= 0 && pattern.hasAutomation;
    const bool songActive = clock.isRunning() && playingMode == Mode::Song && !patternPlaying && songTargetActive[m] && channel[m].inRack;
    if (!active && !songActive && !overriding[m]) return;
    if (!clock.isRunning())
    {
        std::fill(std::begin(overrides[m]), std::end(overrides[m]), std::numeric_limits<float>::quiet_NaN());
        overriding[m] = false;
        return;
    }
    bool any = false;
    const int count = paramCount(m);
    const int panel = panelKnobCount(*this, m);
    for (int i = 0; i < count; ++i)
    {
        float target = songActive ? songTargets[m][i] : std::numeric_limits<float>::quiet_NaN();
        float& v = overrides[m][i];
        const bool automated = !held[m][i] && (std::isfinite(target)
            || (active && pattern.automatedValue(i, (t.automationPhase.load() + fraction) * ticksPerStep, target)));
        if (!automated && !std::isfinite(v)) continue;
        const float base = paramGet(m, i);
        target = automated ? std::clamp(target, paramLo(m,i), paramHi(m,i)) : base;
        // Mixer, route and send gains have sample ramps in their processors.
        const bool smooth = i < panel && !triggerLocal[m][i] && !paramStepped(m, i) && clock.isRunning() && !held[m][i];
        if (smooth)
        {
            if (!std::isfinite(v)) v = base;
            const float blend = (float)-std::expm1(-elapsed / (0.002 * clock.getRate()));
            v += (target - v) * blend;
            if (std::abs(v - target) <= 0.0001f * (paramHi(m,i) - paramLo(m,i))) v = target;
        }
        else v = target;
        if (!automated && v == base) v = std::numeric_limits<float>::quiet_NaN();
        any |= std::isfinite(v);
    }
    overriding[m] = any;
}

void Rack::updateMachine(int m)
{
    visit(m, [&](auto& x)
    {
        using T = std::decay_t<decltype(x)>;
        if constexpr (isMono<T> || std::is_same_v<T, Sampler950>) x.update(clock.isRunning(), clock.quarters(), clock.getTempo());
        else x.update();
    });
}

void Rack::prepare(double sampleRate, int maxBlock)
{
    blockSize = maxBlock > 0 ? maxBlock : 512;
    for (auto& b : buffers) b.assign((size_t) blockSize, 0.0f);
    for (auto& b : rights) b.assign((size_t) blockSize, 0.0f);

    clock.prepare(sampleRate);
    clock.stop();

    for (int m = 0; m < channels; ++m)
        visit(m, [sampleRate] (auto& x) { x.prepare(sampleRate); x.stop(); });

    for (auto& in : inserts)
    {
        in.dist[0].prepare(sampleRate);
        in.dist[1].prepare(sampleRate);
        in.pcf.prepare(sampleRate);
        in.comp.prepare(sampleRate);
    }
    envelope.assign((size_t) blockSize, 0.0f);
    sends.assign((size_t) blockSize, 0.0f);
    reverbSends.assign((size_t) blockSize, 0.0f);
    roomL.assign((size_t) blockSize, 0.0f); roomR.assign((size_t) blockSize, 0.0f);
    springL.assign((size_t) blockSize, 0.0f); springR.assign((size_t) blockSize, 0.0f);
    compL.assign((size_t) blockSize, 0.0f); compR.assign((size_t) blockSize, 0.0f);
    pcfEnv.prepare(sampleRate);
    pcfPosition = -1;

    // sixteen steps at the slowest tempo, and some over
    delay.prepare(sampleRate, 16.0 * 15.0 / Clock::minTempo + 0.5);
    reverb.prepare(sampleRate);
    spring.prepare(sampleRate);
    springActive = false;
    masterComp.prepare(sampleRate);
    limiter.prepare(sampleRate);
}

Rack::~Rack()
{
    delete playback;
    delete pending.exchange(nullptr);
    delete retired.exchange(nullptr);
}

void Rack::render(float* left, float* right, int n, const MidiIn* midi, int count)
{
    // the keyboard's messages, in order, each played on its sample as the blocks go by
    midiCount = 0;
    for (int i = 0; i < count && midiCount < maxMidi; ++i) midiIn[midiCount++] = midi[i];
    std::stable_sort(midiIn, midiIn + midiCount, [] (const MidiIn& a, const MidiIn& b) { return a.at < b.at; });
    midiNext = 0;
    midiBase = 0;

    while (n > 0)
    {
        const int chunk = beginBlock(n < blockSize ? n : blockSize);
        renderBlock(left, right, chunk);
        previousChunk = chunk;
        endBlock();
        if (nudging != 0) nudgeHeld += chunk;
        left += chunk;
        right += chunk;
        n -= chunk;
        midiBase += chunk;
    }

    for (; midiNext < midiCount; ++midiNext) playMidi(midiIn[midiNext]);   // any past the end, now
}

//
// A message from the keyboard, to the machine whose MIDI light is lit: a mono synth plays the
// last key held, sliding from one to the next as a 303 does played legato; a drum machine
// strikes the instrument on its key, by the General MIDI drum map; the rest play chords.
// Pitch bend, the mod wheel and a sustain pedal reach the machines that have them.
//
void Rack::playMidi(const MidiIn& e)
{
    const int type = e.status & 0xF0;
    const bool on = type == 0x90 && e.data2 > 0, off = type == 0x80 || (type == 0x90 && e.data2 == 0);

    // a note-off goes where its note-on went, wherever the light is now
    int m = midiMachine.load(std::memory_order_relaxed);
    if (off && e.data1 < 128 && keyMachine[e.data1] >= 0) m = keyMachine[e.data1];
    if (m < 0 || m >= channels || ! channel[m].inRack.load()) return;

    const int note = e.data1 & 127, velocity = e.data2 & 127;
    if (on)  keyMachine[note] = (int8_t) m;
    if (off) keyMachine[note] = -1;

    visit(m, [&] (auto& x)
    {
        using T = std::decay_t<decltype(x)>;
        if constexpr (isMono<T>)
        {
            const int vel = velocity >= 100 ? T::accentVelocity : 100;   // hard, accented
            if (on)
            {
                const bool slide = monoCount > 0;
                if (monoCount < 16) monoKeys[monoCount++] = note;
                x.songNoteOn(note, vel, slide);
            }
            else if (off)
            {
                const bool wasTop = monoCount > 0 && monoKeys[monoCount - 1] == note;
                int kept = 0;
                for (int i = 0; i < monoCount; ++i) if (monoKeys[i] != note) monoKeys[kept++] = monoKeys[i];
                monoCount = kept;
                if (! wasTop) return;
                if (monoCount > 0) x.songNoteOn(monoKeys[monoCount - 1], 100, true);   // back to the note still held
                else               x.songNoteOff(note);
            }
        }
        else if constexpr (isDrums<T>)
        {
            const int voice = std::is_same_v<T, Drum808> ? tr808::voiceForNote(note) : tr909::voiceForNote(note);
            if (on && voice >= 0) x.hit(voice, velocity >= 100 ? T::accentVelocity : 100);   // hard, accented
        }
        else
        {
            if (on)       x.songNoteOn(note, velocity);
            else if (off) x.songNoteOff(note);
            else if (type == 0xE0) x.midiBend(((e.data2 & 127) << 7 | (e.data1 & 127)) - 8192);
            else if (type == 0xB0 && e.data1 == 1)
            {
                if constexpr (std::is_same_v<T, SynthDX7>)   // the dx7's MOD knob, so the panel follows it
                    x.knobs.set(x.knobs.indexOf("wheel"), (float) velocity);
                else
                    x.midiWheel(velocity);
            }
            else if (type == 0xB0 && e.data1 == 64) x.midiSustain(velocity >= 64);
        }
    });
}

//============================================================================== the song

void Rack::publish(std::unique_ptr<Playback> p)
{
    delete pending.exchange(p.release());   // one the audio thread never took is just replaced
}

void Rack::collect()
{
    delete retired.exchange(nullptr);
}

void Rack::dispatch(const SongPlayer::Due& d)
{
    if (d.kind == SongPlayer::Kind::Program)
    {
        // a part starting on its own patch - even on a machine its STOP holds, so it is ready
        if (d.machine >= 0 && d.machine < channels && channel[d.machine].inRack.load()) songProgram(d.machine, d.key);
        return;
    }

    const bool on = d.kind == SongPlayer::Kind::On;
    if (d.machine >= 0 && d.machine < channels)
    {
        if (! channel[d.machine].inRack.load())
            return;   // out of the rack: nothing reaches it
        if (on && channel[d.machine].stopped.load())
            return;   // its STOP holds it: the song's notes for it go by unplayed
        if (channel[d.machine].live.load())
            return;   // playing a pattern picked in the rack: nor do they reach it
    }
    if (d.machine < 0 || d.machine >= channels) return;
    visit(d.machine, [&d, on] (auto& x)
    {
        using T = std::decay_t<decltype(x)>;
        if constexpr (isMono<T>)       { if (on) x.songNoteOn(d.key, d.velocity, d.slide); else x.songNoteOff(d.key); }
        else if constexpr (isDrums<T>) { if (on) x.hit(d.key, d.velocity); }
        else                           { if (on) x.songNoteOn(d.key, d.velocity); else x.songNoteOff(d.key); }
    });
}

// A machine changing to a patch of its own number - -1 the one picked on its panel.
void Rack::songProgram(int machine, int program)
{
    if (machine < 0 || machine >= channels) return;
    visit(machine, [program] (auto& x)
    {
        using T = std::decay_t<decltype(x)>;
        if constexpr (! isMono<T> && ! isDrums<T>) x.songProgram(program);
    });
}

// The song started, or moved: each machine on the patch the song has it on there.
void Rack::songProgramsAt(int tick)
{
    if (playback == nullptr) return;
    for (int m = 0; m < channels; ++m)
        if (takesPatches(m) && channel[m].inRack.load())
            if (const int p = playback->programAt(m, tick); p >= -1)
                songProgram(m, p);
}

// every machine but those whose STOP holds them
void Rack::startMachines()
{
    for (int m = 0; m < channels; ++m)
        if (! channel[m].stopped.load()) startMachine(m);
}

void Rack::stopMachines()
{
    for (int m = 0; m < channels; ++m) stopMachine(m);
    player.forget();
}

void Rack::startMachine(int m)
{
    if (m >= 0 && m < channels) visit(m, [] (auto& x) { x.start(); });
}

void Rack::stopMachine(int m)
{
    if (m >= 0 && m < channels) visit(m, [] (auto& x) { x.stop(); });
}

// a step of the clock: a drum machine strikes on it; anything else strikes, or lets go half way
void Rack::stepMachine(int m, bool isStep)
{
    visit(m, [isStep] (auto& x)
    {
        if constexpr (isDrums<std::decay_t<decltype(x)>>) { if (isStep) x.step(); }
        else                                               { if (isStep) x.step(); else x.gateOff(); }
    });
}

//
// At the start of a bar - the first step of it, before any machine has played it - each
// machine's STOP as the panel wants it. Stopped, a machine lets go of what it is holding and
// plays nothing more; started again, it comes in at the top of its pattern, on this bar.
//
void Rack::applyStops()
{
    for (int m = 0; m < channels; ++m)
    {
        const bool want = channel[m].stopWanted.load();
        if (want == channel[m].stopped.load()) continue;
        if (want) stopMachine(m);
        else      startMachine(m);
        channel[m].stopped = want;
    }
}

//
// The audio thread's half of the recording queue: the step a machine has just played - its
// pattern and the step in it, as the machine's track now says.
//
void Rack::logPlayed(int64_t step, int machine)
{
    int write = playedIn.load(std::memory_order_relaxed);
    const int read = playedOut.load(std::memory_order_acquire);
    bool full = false;
    auto append = [&](Played event)
    {
        const int next = (write + 1) % maxPlayed;
        if (next == read) { full = true; return; }
        played[write] = event;
        write = next;
    };
    Played header {step, (int8_t)machine, -1, -1};
    if (machine < 0) append(header);
    else
    {
        auto& t = track(machine);
        header.pattern = (int8_t)t.current.load();
        header.index = (int8_t)t.position.load();
        visit(machine, [&](const auto& unit)
        {
            if constexpr (isDrums<std::decay_t<decltype(unit)>>)
            {
                header.drumHits = (int)unit.lastHits;
                header.drumAccent = unit.lastAccent;
            }
        });
        append(header);
        const auto& pattern = t.pattern(header.pattern);
        if (pattern.hasAutomation)
            for (int i = 0; i < paramCount(machine); ++i)
            {
                const auto& lane = (*pattern.published)[(size_t)i];
                const auto revision = lane.revision.load();
                const int count = lane.count.load();
                if (!count || (revision & 1u) || held[machine][i]) continue;
                const int length = lane.lengthSteps.load();
                const int phase = (int)(t.automationPhase.load() % length);
                const bool linear = !lane.interpolation.load();
                const int laneStart = write;
                printAutomationStep(phase, length, linear, count,
                    [&](int n) { return AutoPoint{lane.ticks[n].load(), lane.values[n].load()}; },
                    [&](AutoPoint point)
                    {
                        Played event = header;
                        event.parameter = (int16_t)i;
                        event.tickOffset = (int8_t)point.tick;
                        event.value = point.value;
                        event.linear = linear;
                        append(event);
                    });
                if (revision != lane.revision.load()) write = laneStart;
            }
    }
    if (!full) playedIn.store(write, std::memory_order_release);
}

bool Rack::takePlayed(Played& p)
{
    const int out = playedOut.load(std::memory_order_relaxed);
    if (out == playedIn.load(std::memory_order_acquire)) return false;
    p = played[out];
    playedOut.store((out + 1) % maxPlayed, std::memory_order_release);
    return true;
}

//
// At the start of a bar in SONG mode, after the STOPs: a machine with a pattern picked lets go
// of the song's notes and starts its pattern from the top; one handed back lets go of its
// pattern, for the song's next notes.
//
void Rack::applyLive()
{
    for (int m = 0; m < channels; ++m)
    {
        const bool want = channel[m].liveWanted.load();
        if (want == channel[m].live.load()) continue;
        stopMachine(m);
        if (! channel[m].stopped.load()) startMachine(m);
        channel[m].live = want;
    }
}

//
// Before each block: the transport, a new song from the panel, a jump of the cursor, a
// change of mode - and how much to render, so that the block ends exactly where the cycle
// goes round, or on the bar a change of mode waits for.
//
int Rack::beginBlock(int n)
{
    // a new song, if the last one handed back has been collected
    if (retired.load() == nullptr)
        if (Playback* p = pending.exchange(nullptr))
        {
            retired.store(playback);
            playback = p;
            player.setPlayback(p);
        }

    // the tempo, bent by DRAG or PUSH while one is held; a change of hand starts afresh
    const int dir = nudge.load();
    if (dir != nudging) { nudging = dir; nudgeHeld = 0; }
    const double heldFor = std::min(1.0, nudgeHeld / (nudgeRamp * clock.getRate()));
    const double bend = nudging * (nudgeFrom + (nudgeTo - nudgeFrom) * heldFor);
    clock.setTempo(tempo.load() * (1.0 + (nudging != 0 ? bend : 0.0)));
    clockTempo.store((float) clock.getTempo(), std::memory_order_relaxed);
    clock.setShuffle(shuffle.load());

    // the transport, as the panel last left it
    const bool wanted = playing.load();
    if (wanted != clock.isRunning())
    {
        if (wanted)
        {
            playingMode = mode.load();
            const bool fromCursor = playingMode == Mode::Song && playback != nullptr;
            clock.start(fromCursor ? (double) playback->cursor / ticksPerStep : 0.0);
            startMachines();   // in SONG mode their patterns rest, but they start as they would
            player.forget();
            if (fromCursor) songProgramsAt(playback->cursor);
        }
        else
        {
            clock.stop();
            stopMachines();
        }
    }

    if (! clock.isRunning())
    {
        playingMode = mode.load();
        modeNow = playingMode;
        songTick = -1;
        locateTo = -1;
        applyPatternAutomation();

        // no bar to wait for, stopped: a machine's STOP is as wanted at once, so PLAY starts
        // without it
        for (auto& ch : channel) ch.stopped = ch.stopWanted.load();

        // and a pattern picked over the song is let go: PLAY plays the song as written
        for (auto& ch : channel) ch.live = ch.liveWanted = false;
        return n;
    }

    const double perStep = clock.samplesPerStep();
    auto samplesTo = [&] (double step) { return (int) std::ceil((step - clock.position()) * perStep - 1.0e-6); };

    // the song's cursor moved while it plays
    if (const int to = locateTo.exchange(-1); to >= 0 && playingMode == Mode::Song)
    {
        clock.locate((double) to / ticksPerStep);
        player.releaseAll([this] (int, const SongPlayer::Due& d) { dispatch(d); });
        songProgramsAt(to);
    }

    // A change of mode waits for the bar, as a new pattern does.
    const int wantedMode = mode.load();
    if (wantedMode != playingMode)
    {
        const int64_t bar = (clock.nextStep() + 15) / 16 * 16;
        const int toBar = samplesTo((double) bar);
        if (toBar <= 0)
        {
            playingMode = wantedMode;
            stopMachines();
            if (playingMode == Mode::Pattern) startMachines();
            if (playingMode == Mode::Song && playback != nullptr) songProgramsAt((int) (clock.position() * ticksPerStep));
            for (auto& ch : channel) ch.live = ch.liveWanted = false;   // into the song as written
        }
        else if (toBar < n)
        {
            n = toBar;
        }
    }
    modeNow = playingMode;
    applyAutomation();
    applyPatternAutomation();
    if (playingMode == Mode::Pattern)
    {
        for (int m = 0; m < channels; ++m)
        {
            auto& t = track(m);
            if (t.chainEnabled && channel[m].inRack) n = clock.untilNextStep(n);
            if (overriding[m] || (channel[m].inRack && (t.pattern(t.current.load()).hasAutomation
                                                       || t.pattern(t.selected.load()).hasAutomation)))
            {
                n = clock.untilNextStep(std::min(n, 32));
                break;
            }
        }
    }

    if (playingMode == Mode::Song && std::any_of(std::begin(overriding), std::end(overriding), [](bool v) { return v; }))
        n = std::min(n, 32);

    if (playingMode == Mode::Song && playback != nullptr)
    {
        const auto& boundaries = playback->rackBoundaries;
        auto next = std::upper_bound(boundaries.begin(), boundaries.end(), clock.position() * ticksPerStep + 1.e-8);
        if (next != boundaries.end())
        {
            const int distance = samplesTo((double)*next / ticksPerStep);
            if (distance > 0) n = std::min(n, distance);
        }
    }

    if (playingMode == Mode::Song && playback != nullptr && playback->cycle)
    {
        const int toEnd = samplesTo((double) playback->right / ticksPerStep);
        if (toEnd > 0 && toEnd < n) n = toEnd;
    }

    return n;
}

void Rack::endBlock()
{
    clockAt = clock.isRunning() ? clock.position() * ticksPerStep : -1.0;

    if (! clock.isRunning() || playingMode != Mode::Song)
    {
        songTick = -1;
        return;
    }

    // round the cycle: back to the left locator, and whatever was sounding let go
    if (playback != nullptr && playback->cycle
        && clock.position() >= (double) playback->right / ticksPerStep - 1.0e-6)
    {
        clock.locate((double) playback->left / ticksPerStep);
        player.releaseAll([this] (int, const SongPlayer::Due& d) { dispatch(d); });
        songProgramsAt(playback->left);
    }

    songTick = clock.position() * ticksPerStep;
}

void Rack::renderMachines(int from, int to)
{
    // the keyboard's messages in this stretch, each on its own sample
    while (midiNext < midiCount && midiIn[midiNext].at - midiBase < to)
    {
        const int at = std::max(from, midiIn[midiNext].at - midiBase);
        renderSpan(from, at);
        playMidi(midiIn[midiNext++]);
        from = at;
    }
    renderSpan(from, to);
}

void Rack::renderSpan(int from, int to)
{
    const int n = to - from;
    if (n <= 0) return;

    // a machine out of the rack costs nothing: its buffers are left silent
    for (int m = 0; m < channels; ++m)
    {
        if (! channel[m].inRack.load(std::memory_order_relaxed)) continue;
        float* l = buffers[m].data() + from;
        float* r = rights[m].data() + from;
        visit(m, [this, l, r, n] (auto& x)
        {
            if constexpr (isDrums<std::decay_t<decltype(x)>>) x.render(l, r, n, fx.read(), clock.samplesPerStep());
            else if constexpr (isStereo<std::decay_t<decltype(x)>>) x.render(l, r, n);
            else                                                x.render(l, n);
        });
    }
}

void Rack::renderBlock(float* left, float* right, int n)
{
    const bool running = clock.isRunning();
    const bool song = running && playingMode == Mode::Song;
    for (int m = 0; m < channels; ++m)
        if (channel[m].inRack.load(std::memory_order_relaxed)) updateMachine(m);

    // a machine just taken out of the rack lets go of its notes, so none hang on its return
    for (int m = 0; m < channels; ++m)
    {
        const bool in = channel[m].inRack.load();
        if (! in && wasInRack[m]) stopMachine(m);
        wasInRack[m] = in;
    }

    int lane[channels];
    for (int m = 0; m < channels; ++m)
        lane[m] = track(m).shuffle.load() ? 1 : 0;

    // Render up to each event, then act on it, so every step lands on its sample. The PCF
    // is struck on every straight sixteenth while playing, at its pattern's level for the step.
    strikeCount = 0;
    int pos = 0;

    auto strike = [this] (int at, int l, Clock::Event e, int64_t step)
    {
        if (l == 0 && e == Clock::Event::Step && strikeCount < (int) (sizeof strikes / sizeof strikes[0]))
        {
            const int s = (int) (step % 16);
            strikes[strikeCount++] = { at, pcf::level((int) fx.get(fx.indexOf("pcfPattern")), s) };
            pcfPosition = s;
        }
    };

    if (! song)
    {
        clock.advance(n, [&] (int at, int l, Clock::Event e, int64_t step)
        {
            renderMachines(pos, at);
            pos = at > pos ? at : pos;

            const double swing = l == 1 ? clock.getShuffle() * Clock::maxSwing : 0.0;
            eventPosition = (double)step + ((step & 1) ? swing : 0.0);
            eventDuration = 1.0 + ((step & 1) ? -swing : swing);
            const bool isStep = e == Clock::Event::Step;
            if (isStep && l == 0 && step % stepsPerPattern == 0) applyStops();   // a bar begins

            auto plays = [&] (int m) { return l == lane[m] && ! channel[m].stopped.load() && channel[m].inRack.load(); };
            for (int m = 0; m < channels; ++m)
                if (plays(m)) stepMachine(m, isStep);

            // recording: the clock's own step, so the take knows how far it ran with every
            // machine stopped, and each machine's that played
            if (isStep && recording.load())
            {
                if (l == 0) logPlayed(step, -1);
                for (int m = 0; m < channels; ++m)
                    if (plays(m)) logPlayed(step, m);
            }

            strike(at, l, e, step);
        });
    }
    else
    {
        // In SONG mode the song's notes play the machines, and the clock's steps only strike
        // the PCF. The machines are still rendered up to each of the clock's events as well
        // as the song's, so they are cut into the same pieces either way and a pattern made
        // into a part sounds exactly as the pattern does.
        int dueCount = 0;
        player.advance(clock.position(), n, clock.samplesPerStep(), clock.getShuffle(),
                       [&] (int at, const SongPlayer::Due& d)
        {
            if (dueCount < maxSongDue) songDue[dueCount++] = { at, d };
        });

        int next = 0;
        clock.advance(n, [&] (int at, int l, Clock::Event e, int64_t step)
        {
            // The song's notes up to the clock's event; and if a bar begins there, each
            // machine's STOP between the notes before it and the notes on it, so a machine
            // stopped on the bar does not play the bar's first note, nor one started miss it.
            auto dueBefore = [&] (bool orOn)
            {
                for (; next < dueCount && (songDue[next].at < at || (orOn && songDue[next].at == at)); ++next)
                {
                    renderMachines(pos, songDue[next].at);
                    pos = std::max(pos, songDue[next].at);
                    dispatch(songDue[next].due);
                }
            };
            dueBefore(false);
            const double swing = l == 1 ? clock.getShuffle() * Clock::maxSwing : 0.0;
            eventPosition = (double)step + ((step & 1) ? swing : 0.0);
            eventDuration = 1.0 + ((step & 1) ? -swing : swing);
            const bool isStep = e == Clock::Event::Step;
            if (isStep && l == 0 && step % stepsPerPattern == 0)
            {
                applyStops();
                applyLive();
            }
            dueBefore(true);
            renderMachines(pos, at);
            pos = at > pos ? at : pos;

            // a machine with a pattern picked in the rack plays it, as in PATTERN mode
            auto plays = [&] (int m) { return l == lane[m] && channel[m].live.load() && ! channel[m].stopped.load() && channel[m].inRack.load(); };
            for (int m = 0; m < channels; ++m)
                if (plays(m)) stepMachine(m, isStep);

            // an overdub: what those machines play, at the song's own steps
            if (isStep && recording.load())
                for (int m = 0; m < channels; ++m)
                    if (plays(m)) logPlayed(step, m);

            strike(at, l, e, step);
        });

        for (; next < dueCount; ++next)
        {
            renderMachines(pos, songDue[next].at);
            pos = std::max(pos, songDue[next].at);
            dispatch(songDue[next].due);
        }
    }
    renderMachines(pos, n);
    if (! running) pcfPosition = -1;

    // The effects units' knobs, once a block.
    const EffectSettings settings = fx.read();
    const pcf::Settings pcfPanel = pcfSettings(settings);
    renderPcfEnvelope(n);

    // The mixer. Each channel through its inserts, then its fader and pan, and its sends to
    // the delay and the reverb after the fader. Each gain ramps across the block from where it
    // was, so moving a fader does not click.
    const float inv = 1.0f / (float) n;
    float* send = sends.data();
    float* reverbSend = reverbSends.data();

    for (int i = 0; i < n; ++i) left[i] = right[i] = send[i] = reverbSend[i] = 0.0f;

    //
    // The meters read each channel as it reaches the output: after its fader and pan, and
    // the MASTER too. Before the MASTER, a drum machine at its usual fader peaks over full
    // scale on every kick while the mix it makes sits at -3 dB - a meter in the red for
    // nothing. After it, red means this machine alone would take the output over.
    //
    const float meterGain = master.load() * master.load();
    bool anySolo = false;
    for (const auto& ch : channel) anySolo |= ch.inRack.load() && ch.solo.load();

    for (int c = 0; c < channels; ++c)
    {
        Channel& ch = channel[c];
        if (! ch.inRack.load()) continue;   // not rendered, so not mixed
        float* srcL = buffers[c].data();
        float* srcR = visit(c, [] (auto& x) { return isStereo<std::decay_t<decltype(x)>>; }) ? rights[c].data() : nullptr;

        const int mixer = knobCount(c);
        Inserts& in = inserts[c];
        if (effectiveValue(c, mixer + 5))
        {
            in.dist[0].process(srcL, n, settings.distAmount, settings.distShape);
            if (srcR != nullptr) in.dist[1].process(srcR, n, settings.distAmount, settings.distShape);
        }
        if (effectiveValue(c, mixer + 6))  in.pcf.process(srcL, srcR, envelope.data(), n, pcfPanel);
        else                in.pcf.reset();   // switched back in, it starts from rest
        if (effectiveValue(c, mixer + 7)) in.comp.process(srcL, srcR, n, settings.compThreshold, settings.compRatio);

        const bool silent = effectiveValue(c, mixer + 4) || (anySolo && ! ch.solo.load());
        const float level = silent ? 0.0f : effectiveValue(c, mixer + 0) * effectiveValue(c, mixer + 0);
        const float angle = (effectiveValue(c, mixer + 1) + 1.0f) * 0.25f * 3.14159265f;
        const float toL = level * std::cos(angle) * 1.41421356f;
        const float toR = level * std::sin(angle) * 1.41421356f;
        const float toSend = level * effectiveValue(c, mixer + 2);
        const float reverbAmount = effectiveValue(c, mixer + 3);
        // Spring's louder, characterful IR gets a perceptual send taper. Stored values and
        // automation remain unchanged, and standard REVERB keeps its established response.
        const float toReverb = level * (settings.reverbType != 0
                                      ? reverbAmount * reverbAmount
                                      : reverbAmount);

        if (srcR == nullptr) srcR = srcL;
        const float dl = (toL - gainL[c]) * inv, dr = (toR - gainR[c]) * inv, ds = (toSend - sendGain[c]) * inv;
        const float dv = (toReverb - reverbGain[c]) * inv;
        float gl = gainL[c], gr = gainR[c], gs = sendGain[c], gv = reverbGain[c];
        float peakL = 0.0f, peakR = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            gl += dl;
            gr += dr;
            gs += ds;
            gv += dv;
            const float l = srcL[i] * gl, r = srcR[i] * gr;
            left[i] += l;
            right[i] += r;
            const float mono = 0.5f * (srcL[i] + srcR[i]);
            send[i] += mono * gs;
            reverbSend[i] += mono * gv;
            peakL = std::max(peakL, std::abs(l));
            peakR = std::max(peakR, std::abs(r));
        }

        gainL[c] = toL;
        gainR[c] = toR;
        sendGain[c] = toSend;
        reverbGain[c] = toReverb;

        // the meter's peaks, held until the panel takes them; only ever raised here
        raise(ch.peakL, peakL * meterGain);
        raise(ch.peakR, peakR * meterGain);
    }

    // The delay and the reverb come back into the mix, side by side - the echoes are not sent
    // on into the room - the whole of which can go through the COMP too.
    const double stepLength = clock.samplesPerStep() * (settings.delayTriplet != 0 ? 2.0 / 3.0 : 1.0);
    delay.process(send, left, right, n, stepLength * settings.delaySteps, settings.delayFeedback, settings.delayPan);
    std::fill_n(roomL.data(), n, 0.0f); std::fill_n(roomR.data(), n, 0.0f);
    std::fill_n(springL.data(), n, 0.0f); std::fill_n(springR.data(), n, 0.0f);
    const float reverbTarget = settings.reverbType != 0 ? 1.0f : 0.0f;
    // Once a mode's crossfade is inaudible it need not consume a full reverb/convolution
    // render. During a switch both remain live until the old tail has faded from the mix.
    if (reverbTarget < 0.5f || reverbTypeMix < 0.999f)
        reverb.process(reverbSend, roomL.data(), roomR.data(), n,
                       settings.reverbDecay, settings.reverbTone, settings.reverbPre);
    if (reverbTarget > 0.5f && ! springActive)
    {
        spring.clear();
        springActive = true;
    }
    if (reverbTarget > 0.5f || reverbTypeMix > 0.001f)
        spring.process(reverbSend, springL.data(), springR.data(), n,
                       settings.springDecay, settings.springTension, settings.springPre);
    for (int i = 0; i < n; ++i)
    {
        reverbTypeMix += (reverbTarget - reverbTypeMix) * 0.0015f;
        left[i] += roomL[(size_t) i] * (1.0f - reverbTypeMix) + springL[(size_t) i] * reverbTypeMix;
        right[i] += roomR[(size_t) i] * (1.0f - reverbTypeMix) + springR[(size_t) i] * reverbTypeMix;
    }
    if (reverbTarget < 0.5f && reverbTypeMix <= 0.001f && springActive)
    {
        spring.clear();
        springActive = false;
    }

    std::copy_n(left, n, compL.data());
    std::copy_n(right, n, compR.data());
    masterComp.process(compL.data(), compR.data(), n, settings.compThreshold, settings.compRatio);
    const float compTarget = settings.compMaster != 0 ? 1.0f : 0.0f;
    for (int i = 0; i < n; ++i)
    {
        compMasterMix += (compTarget - compMasterMix) * 0.003f;
        left[i] += (compL[(size_t) i] - left[i]) * compMasterMix;
        right[i] += (compR[(size_t) i] - right[i]) * compMasterMix;
    }

    const float masterTo = master.load() * master.load();
    const float dm = (masterTo - masterGain) * inv;
    float gm = masterGain;
    float overL = 0.0f, overR = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        gm += dm;
        left[i] *= gm;
        right[i] *= gm;
        overL = std::max(overL, std::abs(left[i]));
        overR = std::max(overR, std::abs(right[i]));
    }
    masterGain = masterTo;

    // LIMIT, last of all; and the master's meter, on what goes out
    limiter.process(left, right, n, settings.limiter != 0);
    float peakL = 0.0f, peakR = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        peakL = std::max(peakL, std::abs(left[i]));
        peakR = std::max(peakR, std::abs(right[i]));
    }
    raise(masterPeakL, peakL);
    raise(masterPeakR, peakR);
    raise(masterOver, std::max(overL, overR));
    raise(limiting, -limiter.reduction());
}

//
// The PCF's envelope across the block: struck to a step's level where each step begins,
// falling away by DECAY in between.
//
void Rack::renderPcfEnvelope(int n)
{
    pcfEnv.setDecay(fx.get(fx.indexOf("pcfDecay")));

    float* e = envelope.data();
    int next = 0;
    for (int i = 0; i < n; ++i)
    {
        while (next < strikeCount && strikes[next].at <= i)
            pcfEnv.strike(strikes[next++].level);
        e[i] = pcfEnv.next();
    }
}

} // namespace rebirth1000
