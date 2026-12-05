// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Knobs.h"
#include "PCF/Pcf.h"
#include "PCD/RebirthDist.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace rebirth1000
{

//
// The effects units' panels, as ReBirth had them: one of each, its knobs shared by every
// channel switched into it.
//
struct EffectSettings
{
    // DIST
    float distAmount = 70.0f / 127.0f;   // 0 to 1, ReBirth's 0 to 127: the drive, 70 as ReBirth starts
    float distShape  = 0.0f;             // 0 to 1, ReBirth's 0 to 127: 0 a hard clip, then ever further round its curve

    // PCF - the pattern-controlled filter
    int   pcfPattern = 0;        // 0 to 31
    float pcfFreq    = 0.35f;    // 0 to 1: where the filter rests, 40 Hz to 10 kHz
    float pcfQ       = 0.4f;     // 0 to 1: resonance
    float pcfAmount  = 0.6f;     // 0 to 1: how far a step's level opens it, up to seven octaves
    float pcfDecay   = 0.35f;    // 0 to 1: how fast it closes again, 15 ms to 1.5 s
    int   pcfMode    = 0;        // pcf::Mode: LP or BP

    // DELAY - a send
    int sendSteps = 3, sendTriplet = 0;
    float sendFeedback = 0.4f, sendPan = 0.0f;
    float sendToSpring = 0, sendSpringHPF = 0, sendSpringRes = 0, sendSpringRate = 0.45f;
    int sendSpringLFO = 0;
    float sendSpringDecay = 0.55f, sendSpringTension = 0.5f, sendSpringPre = 0.0533333f;
    int   delaySteps    = 3;     // 1 to 16 sixteenths
    int   delayTriplet  = 0;     // and two thirds of that
    float delayFeedback = 0.4f;  // 0 to 1
    float delayPan      = 0.0f;  // -1 to +1, where the echoes come back

    // COMP
    float compRatio     = 4.0f;  // 1 to 20
    float compThreshold = -18.0f;// dB, -40 to 0
    int   compMaster    = 0;     // the whole mix through it, too

    // REVERB - a send, like the DELAY
    float reverbDecay = 0.5f;    // 0 to 1: a small room to a long hall
    float reverbTone  = 0.5f;    // 0 to 1: dark, the highs dying first, to bright
    float reverbPre   = 0.15f;   // 0 to 1: the pre-delay, 0 to 150 ms
    int   reverbType  = 0;       // 0 room, 1 spring
    float springDecay   = 0.55f;
    float springTension = 0.5f;
    float springPre     = 0.0533333f; // 8 ms on the shared 150 ms PRE range

    // LIMIT - the master's limiter, last of all
    int   limiter = 1;
};

const std::vector<Control<EffectSettings>>& controlsFx();

//
// The PCF is MzPCF's - its patterns, envelope and filter, compiled from its repository, so
// the rack's PCF and the plugin are one and the same. The rack strikes one pcf::Envelope on
// its own clock, and each channel switched in keeps its own pcf::Filter.
//
// Its panel, as MzPCF's Settings: the rack has no MIX or LEVEL, so those stay at all
// through the filter, and 0 dB.
//
pcf::Settings pcfSettings(const EffectSettings&);

//
// DIST. ReBirth's own, as OpenRB-338 decoded it, compiled from MzPCD's repository so the
// plugin's distortion and the rack's are one: AMOUNT and SHAPE are ReBirth's 0 to 127, the
// panel's 0 to 1 scaled to them, and SHAPE 0 is ReBirth 1.5's hard clip.
//
class Distortion
{
public:
    void prepare(double rate) { unit.prepare(rate); }
    void process(float* x, int n, float amount, float shape);

private:
    rbdist::Distortion unit;
};

//
// COMP. A peak compressor, the two sides of a stereo channel linked, with its own make-up
// gain - half of what it takes off at the threshold - so switching it in does not just make
// things quieter.
//
class Compressor
{
public:
    void prepare(double rate);
    void process(float* left, float* right, int n, float thresholdDb, float ratio);

    float reduction() const { return lastReductionDb; }   // for a meter, if one is wanted

private:
    float attack = 0.99f, release = 0.999f, env = 0;
    float lastReductionDb = 0;
};

//
// LIMIT. The master's brickwall limiter, the last thing before the output, so the rack never
// clips however hard it is pushed. It looks ahead 1.5 ms - the output is that much late - so
// the gain is already down when a peak arrives, and holds every sample under the ceiling,
// -0.3 dBFS; it lets go again over about 100 ms. Left and right are limited together, so the
// image stays where it is. Off, it passes the sound as it is, just as late, so switching it
// neither clicks nor jumps.
//
class Limiter
{
public:
    static constexpr float ceiling = 0.9661f;   // -0.3 dBFS

    void prepare(double rate);
    void process(float* left, float* right, int n, bool on);

    // the most it took off in the last block, in dB (0 or less)
    float reduction() const { return lastReductionDb; }
    int latency() const { return look; }   // in samples

private:
    int look = 72;                       // the lookahead, in samples
    std::vector<float> delayL, delayR;   // the sound, `look` samples late
    std::vector<float> wanted;           // the gain each of the last look + 1 samples wanted
    std::vector<float> smoothed;         // the last `look` gains, averaged for the attack
    int delayAt = 0, wantedAt = 0, smoothedAt = 0;
    double sum = 0;
    double env = 1.0, release = 0.9998;   // double: near 1 a float can't take the release's small steps
    float lastReductionDb = 0;
};

//
// DELAY. One delay line, fed by every channel's send, its time a number of steps at the
// rack's tempo. When the time changes, the read point slews to the new one rather than
// jumping, so it bends like a tape echo rather than clicking. The echoes are darkened a
// little on each pass and can never run away.
//
class SpringSendInput
{
public:
    void prepare(double sampleRate);
    void process(float* direct, const float* echoes, int count, const EffectSettings& settings);
    void clear() { prepare(rate); }
    static float cutoffHz(float normalized);
    static float rateHz(float normalized);
private:
    double rate = 48000, phase = 0;
    float slew = 0, delayGain = 0, filterMix = 0, modulation = 0;
    float cutoff = 0, resonance = 0, speed = 0.45f;
    float previous = 0, next = 0.5f, band = 0, low = 0;
    uint32_t randomState = 0x935ef274u;
};

class StepDelay
{
public:
    void prepare(double rate, double maxSeconds);
    void clear();

    // adds the echoes of `in` to left and right
    void process(const float* in, float* left, float* right, int n,
                 double delaySamples, float feedback, float pan, float* wetTap = nullptr);

private:
    std::vector<float> line;
    int write = 0;
    double time = -1;
    float damp = 0, dampCoef = 0.4f;
};

//
// REVERB. A send, as the DELAY is: every channel's reverb send summed, through a short
// pre-delay, into a room - eight comb filters side by side, each damped so the highs die
// first, then four all-passes one after another to smear their echoes into a wash. It is the
// Schroeder-Moorer reverb, in the shape Freeverb made the usual one. The right side's delays
// run a little longer than the left's, so it comes back wide from a mono send.
//
class Reverb
{
public:
    static constexpr double maxPreDelay = 0.15;   // seconds, at reverbPre 1

    void prepare(double rate);
    void clear();

    // adds the reverb of `in` to left and right
    void process(const float* in, float* left, float* right, int n,
                 float decay, float tone, float preDelay);

private:
    struct Comb    { std::vector<float> buf; int pos = 0; float store = 0; };
    struct AllPass { std::vector<float> buf; int pos = 0; };

    Comb combs[2][8];
    AllPass allPasses[2][4];
    std::vector<float> pre;
    int prePos = 0;
    double rate = 48000;
};

// A short, resonant feedback delay swept by two subtly phase-offset LFO taps. The input
// replaces its dry path: process() writes a calibrated dry/wet stereo result, ready to add
// to an unaffected bus. Parameter smoothing keeps automation and live knob moves click-free.
class Flanger
{
public:
    void prepare(double sampleRate);
    void clear();
    // dry contains the bypass bus and routed the effect bus. They become stereo L/R.
    void process(float* dry, float* routed, int n, float depth, float speed);

private:
    std::vector<float> line;
    int write = 0;
    double rate = 48000.0, phase = 0.0;
    float smoothDepth = 0.4f, smoothSpeed = 0.25f, feedbackSample = 0.0f;
};

// A wet-only convolution of the bundled Fender spring-tank impulse response. The rack's
// channel sends supply the dry/wet amount, so this processor must never pass its input dry.
class SpringReverb
{
public:
    static constexpr double maxPreDelay = Reverb::maxPreDelay;
    explicit SpringReverb(bool drumSend = false);
    ~SpringReverb();
    SpringReverb(const SpringReverb&) = delete;
    SpringReverb& operator=(const SpringReverb&) = delete;
    void prepare(double sampleRate);
    void clear();
    int impulseSamples() const;
    unsigned impulseLoadCount() const;
    int maximumTailSamples() const;
    void process(const float* input, float* left, float* right, int n,
                 float decay, float tension, float preDelay);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    std::vector<float> pre;
    std::vector<float> stereoDelay;
    int preAt = 0;
    int stereoAt = 0;
    double rate = 48000.0;
    float smoothTension = 0.5f;
    float tensionLow[2] {}, tensionDc[2] {};
};

} // namespace rebirth1000
