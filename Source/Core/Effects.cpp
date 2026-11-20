// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Effects.h"

#include <algorithm>
#include <cmath>

namespace debirth
{

namespace
{
    constexpr float pi = 3.14159265358979f;

    float onePole(float hz, float rate) { return 1.0f - std::exp(-2.0f * pi * hz / rate); }
    float timeCoef(float seconds, float rate) { return std::exp(-1.0f / (seconds * rate)); }
}

const std::vector<Control<EffectSettings>>& controlsFx()
{
    using S = EffectSettings;
    static const std::vector<Control<S>> table = {
        { "distAmount",    "AMOUNT",   0,   1, &S::distAmount },
        { "distShape",     "SHAPE",    0,   1, &S::distShape },
        { "pcfPattern",    "PATTERN",  0,  31, nullptr, &S::pcfPattern },
        { "pcfFreq",       "FREQ",     0,   1, &S::pcfFreq },
        { "pcfQ",          "Q",        0,   1, &S::pcfQ },
        { "pcfAmount",     "AMT",      0,   1, &S::pcfAmount },
        { "pcfDecay",      "DEC",      0,   1, &S::pcfDecay },
        { "pcfMode",       "MODE",     0,   1, nullptr, &S::pcfMode, "LP|BP" },
        { "delaySteps",    "STEPS",    1,  16, nullptr, &S::delaySteps },
        { "delayTriplet",  "TRIPLET",  0,   1, nullptr, &S::delayTriplet, "OFF|ON" },
        { "delayFeedback", "F.BACK",   0,   1, &S::delayFeedback },
        { "delayPan",      "PAN",     -1,   1, &S::delayPan },
        { "compRatio",     "RATIO",    1,  20, &S::compRatio },
        { "compThreshold", "THRES",  -40,   0, &S::compThreshold },
        { "compMaster",    "MASTER",   0,   1, nullptr, &S::compMaster, "OFF|ON" },
        { "reverbDecay",   "DECAY",    0,   1, &S::reverbDecay },
        { "reverbTone",    "TONE",     0,   1, &S::reverbTone },
        { "reverbPre",     "PRE",      0,   1, &S::reverbPre },
        { "reverbType",    "TYPE",     0,   1, nullptr, &S::reverbType, "REVERB|SPRING REVERB" },
        { "springDecay",   "DECAY",    0,   1, &S::springDecay },
        { "springTension", "TENSION",  0,   1, &S::springTension },
        { "springPre",     "PRE",      0,   1, &S::springPre },
        { "limiter",       "LIMIT",    0,   1, nullptr, &S::limiter, "OFF|ON" },
    };
    return table;
}

//============================================================================== PCF

pcf::Settings pcfSettings(const EffectSettings& s)
{
    pcf::Settings p;
    p.pattern = s.pcfPattern;
    p.freq    = s.pcfFreq;
    p.q       = s.pcfQ;
    p.amount  = s.pcfAmount;
    p.decay   = s.pcfDecay;
    p.mode    = s.pcfMode;
    return p;
}

//============================================================================== Distortion

void Distortion::process(float* x, int n, float amount, float shape)
{
    unit.process(x, n, (int) std::lround(std::clamp(amount, 0.0f, 1.0f) * 127.0f),
                       (int) std::lround(std::clamp(shape, 0.0f, 1.0f) * 127.0f));
}

//============================================================================== Compressor

void Compressor::prepare(double rate)
{
    attack = timeCoef(0.004f, (float) rate);
    release = timeCoef(0.12f, (float) rate);
    env = 0;
}

//============================================================================== LIMIT

void Limiter::prepare(double rate)
{
    look = std::max(1, (int) std::lround(rate * 0.0015));
    delayL.assign((size_t) look, 0.0f);
    delayR.assign((size_t) look, 0.0f);
    wanted.assign((size_t) look + 1, 1.0f);
    smoothed.assign((size_t) look, 1.0f);
    delayAt = wantedAt = smoothedAt = 0;
    sum = (double) look;
    env = 1.0;
    release = std::exp(-1.0 / (rate * 0.1));   // 100 ms
    lastReductionDb = 0;
}

//
// Each sample says what gain it needs to stay under the ceiling. The gain used is the least
// any of the last look + 1 samples needs - so it is down for a peak from the moment the peak
// comes in - let go slowly, then averaged over `look` samples: a ramp that reaches the peak's
// gain exactly as the peak, `look` samples late, goes out. Every gain in that average is
// at most the peak's, so the peak comes out under the ceiling, with no clipping to tidy up.
//
void Limiter::process(float* left, float* right, int n, bool on)
{
    if (delayL.empty()) return;

    float least = 1.0f;
    for (int i = 0; i < n; ++i)
    {
        const float peak = std::max(std::abs(left[i]), std::abs(right[i]));
        wanted[(size_t) wantedAt] = on && peak > ceiling ? ceiling / peak : 1.0f;
        if (++wantedAt == (int) wanted.size()) wantedAt = 0;

        double hold = 1.0;
        for (const float w : wanted) hold = std::min(hold, (double) w);
        env = hold < env ? hold : hold + (env - hold) * release;
        if (env > 0.99999) env = 1.0;   // let go: quite let go, the sound as it came

        sum += env - (double) smoothed[(size_t) smoothedAt];
        smoothed[(size_t) smoothedAt] = (float) env;
        if (++smoothedAt == look) smoothedAt = 0;
        const float gain = std::min(1.0f, (float) (sum / (double) look));
        least = std::min(least, gain);

        const float l = delayL[(size_t) delayAt], r = delayR[(size_t) delayAt];
        delayL[(size_t) delayAt] = left[i];
        delayR[(size_t) delayAt] = right[i];
        if (++delayAt == look) delayAt = 0;

        left[i] = l * gain;
        right[i] = r * gain;
    }

    // the running sum, kept honest against rounding
    sum = 0;
    for (const float s : smoothed) sum += s;

    lastReductionDb = least < 1.0f ? 20.0f * std::log10(std::max(least, 1.0e-6f)) : 0.0f;
}

void Compressor::process(float* left, float* right, int n, float thresholdDb, float ratio)
{
    ratio = std::max(1.0f, ratio);
    const float slope = 1.0f - 1.0f / ratio;
    const float makeupDb = -thresholdDb * slope * 0.5f;
    float most = 0;

    for (int i = 0; i < n; ++i)
    {
        const float peak = std::max(std::fabs(left[i]), right != nullptr ? std::fabs(right[i]) : 0.0f);
        const float coef = peak > env ? attack : release;
        env = peak + (env - peak) * coef;

        const float levelDb = 20.0f * std::log10(env + 1.0e-9f);
        const float over = levelDb - thresholdDb;

        // a soft knee, 6 dB wide
        float reductionDb = 0;
        if (over > 3.0f)        reductionDb = over * slope;
        else if (over > -3.0f)  reductionDb = slope * (over + 3.0f) * (over + 3.0f) / 12.0f;
        most = std::max(most, reductionDb);

        const float gain = std::pow(10.0f, (makeupDb - reductionDb) / 20.0f);
        left[i] *= gain;
        if (right != nullptr) right[i] *= gain;
    }

    lastReductionDb = most;
}

//============================================================================== StepDelay

void StepDelay::prepare(double rate, double maxSeconds)
{
    line.assign((size_t) (rate * maxSeconds) + 8, 0.0f);
    dampCoef = onePole(4500.0f, (float) rate);
    clear();
}

void StepDelay::clear()
{
    std::fill(line.begin(), line.end(), 0.0f);
    write = 0;
    time = -1;
    damp = 0;
}

void StepDelay::process(const float* in, float* left, float* right, int n,
                        double delaySamples, float feedback, float pan)
{
    if (line.size() < 8) return;

    const int size = (int) line.size();
    const double target = std::clamp(delaySamples, 1.0, (double) size - 4);
    if (time < 0) time = target;

    const float angle = (std::clamp(pan, -1.0f, 1.0f) + 1.0f) * 0.25f * pi;
    const float gl = std::cos(angle) * 1.41421356f, gr = std::sin(angle) * 1.41421356f;
    feedback = std::clamp(feedback, 0.0f, 0.95f);

    for (int i = 0; i < n; ++i)
    {
        time += (target - time) * 0.0004;

        double read = (double) write - time;
        while (read < 0) read += size;
        const int r0 = (int) read;
        const int r1 = r0 + 1 < size ? r0 + 1 : 0;
        const float frac = (float) (read - r0);
        const float y = line[(size_t) r0] + (line[(size_t) r1] - line[(size_t) r0]) * frac;

        damp += (y - damp) * dampCoef;
        line[(size_t) write] = in[i] + std::tanh(damp * feedback);
        if (++write >= size) write = 0;

        left[i] += y * gl;
        right[i] += y * gr;
    }
}

//============================================================================== REVERB

namespace
{
    // Freeverb's lengths, in samples at 44.1 kHz: no two share a factor, so their echoes
    // never pile up on the same moment. The right side runs 23 samples longer.
    constexpr int combLengths[8]   = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
    constexpr int allPassLengths[4] = { 556, 441, 341, 225 };
    constexpr int stereoSpread = 23;

    // what goes in, scaled so eight combs ringing together come back at about the level sent -
    // Freeverb's own calibration: its 0.015 in, and its wet of a third times three out
    constexpr float inputGain = 0.015f, wetGain = 1.0f;

    // a decaying tail runs down into numbers so small they slow some processors to a crawl
    inline float flush(float x) { return std::abs(x) < 1.0e-20f ? 0.0f : x; }
}

void Reverb::prepare(double sampleRate)
{
    rate = sampleRate;
    const double k = rate / 44100.0;
    for (int side = 0; side < 2; ++side)
    {
        for (int i = 0; i < 8; ++i)
            combs[side][i].buf.assign((size_t) std::max(1.0, (combLengths[i] + side * stereoSpread) * k), 0.0f);
        for (int i = 0; i < 4; ++i)
            allPasses[side][i].buf.assign((size_t) std::max(1.0, (allPassLengths[i] + side * stereoSpread) * k), 0.0f);
    }
    pre.assign((size_t) (rate * maxPreDelay) + 2, 0.0f);
    clear();
}

void Reverb::clear()
{
    for (auto& side : combs)
        for (auto& c : side) { std::fill(c.buf.begin(), c.buf.end(), 0.0f); c.pos = 0; c.store = 0; }
    for (auto& side : allPasses)
        for (auto& a : side) { std::fill(a.buf.begin(), a.buf.end(), 0.0f); a.pos = 0; }
    std::fill(pre.begin(), pre.end(), 0.0f);
    prePos = 0;
}

void Reverb::process(const float* in, float* left, float* right, int n,
                     float decay, float tone, float preDelay)
{
    if (pre.size() < 2) return;

    // DECAY: how much each pass round a comb keeps - Freeverb's room size. TONE: how much of
    // the top each pass loses, the damping, from much (dark) to little (bright).
    const float feedback = 0.70f + 0.28f * std::clamp(decay, 0.0f, 1.0f);
    const float damp = 0.05f + 0.6f * (1.0f - std::clamp(tone, 0.0f, 1.0f));
    const int preSize = (int) pre.size();
    const int preSamples = std::clamp((int) (std::clamp(preDelay, 0.0f, 1.0f) * maxPreDelay * rate), 0, preSize - 1);

    for (int i = 0; i < n; ++i)
    {
        // the pre-delay: the send, a moment late
        pre[(size_t) prePos] = in[i];
        int r = prePos - preSamples;
        if (r < 0) r += preSize;
        const float x = pre[(size_t) r] * inputGain;
        if (++prePos >= preSize) prePos = 0;

        float out[2] = { 0.0f, 0.0f };
        for (int side = 0; side < 2; ++side)
        {
            float sum = 0.0f;
            for (auto& c : combs[side])
            {
                const float y = c.buf[(size_t) c.pos];
                c.store = flush(y * (1.0f - damp) + c.store * damp);
                c.buf[(size_t) c.pos] = x + c.store * feedback;
                if (++c.pos >= (int) c.buf.size()) c.pos = 0;
                sum += y;
            }
            for (auto& a : allPasses[side])
            {
                const float b = a.buf[(size_t) a.pos];
                a.buf[(size_t) a.pos] = flush(sum + b * 0.5f);
                if (++a.pos >= (int) a.buf.size()) a.pos = 0;
                sum = b - sum;
            }
            out[side] = sum;
        }

        left[i] += out[0] * wetGain;
        right[i] += out[1] * wetGain;
    }
}

//============================================================================== FLANGER

void Flanger::prepare(double sampleRate)
{
    rate = sampleRate;
    line.assign((size_t) std::max(32.0, rate * 0.025), 0.0f);
    clear();
}

void Flanger::clear()
{
    std::fill(line.begin(), line.end(), 0.0f);
    write = 0; phase = 0.0; feedbackSample = 0.0f;
}

void Flanger::process(float* dry, float* routed, int n, float depth, float speed)
{
    if (line.size() < 8) return;
    const int size = (int) line.size();
    constexpr double twoPi = 6.283185307179586;
    for (int i = 0; i < n; ++i)
    {
        smoothDepth += (std::clamp(depth, 0.0f, 1.0f) - smoothDepth) * 0.0015f;
        smoothSpeed += (std::clamp(speed, 0.0f, 1.0f) - smoothSpeed) * 0.0015f;
        const double hz = 0.05 * std::pow(200.0, (double) smoothSpeed); // 0.05 to 10 Hz
        phase += twoPi * hz / rate;
        if (phase >= twoPi) phase -= twoPi;

        auto tap = [&] (double p)
        {
            const double lfo = 0.5 + 0.5 * std::sin(p);
            const double delay = rate * (0.0007 + (0.0003 + 0.0055 * smoothDepth) * lfo);
            double read = (double) write - delay;
            while (read < 0.0) read += size;
            const int a = (int) read, b = a + 1 < size ? a + 1 : 0;
            const float f = (float) (read - a);
            return line[(size_t) a] + (line[(size_t) b] - line[(size_t) a]) * f;
        };

        const float wetL = tap(phase), wetR = tap(phase + 1.5707963267948966);
        const float feedback = 0.18f + 0.42f * smoothDepth;
        const float input = routed[i];
        const float bypass = dry[i];
        line[(size_t) write] = std::tanh(input + feedbackSample * feedback);
        if (++write == size) write = 0;
        feedbackSample = 0.5f * (wetL + wetR);

        const float mix = 0.08f + 0.62f * smoothDepth;
        dry[i] = bypass + input * (1.0f - mix) + wetL * mix;
        routed[i] = bypass + input * (1.0f - mix) + wetR * mix;
    }
}

//============================================================================== SPRING REVERB

void SpringReverb::prepare(double sampleRate)
{
    rate = sampleRate;
    const float tankMs[2][4] = { { 29.7f, 41.3f, 55.9f, 71.1f }, { 33.1f, 46.7f, 61.7f, 76.3f } };
    const float allpassMs[2][6] = { { 0.43f, 0.79f, 1.31f, 2.03f, 3.17f, 4.61f },
                                    { 0.53f, 0.97f, 1.49f, 2.29f, 3.53f, 5.03f } };
    for (int s = 0; s < 2; ++s)
    {
        for (int i = 0; i < 4; ++i)
            tank[s][i].data.assign((size_t) std::max(2.0, rate * tankMs[s][i] / 1000.0), 0.0f);
        for (int i = 0; i < 6; ++i)
        {
            dispersion[s][i].data.assign((size_t) std::max(2.0, rate * allpassMs[s][i] / 1000.0), 0.0f);
        }
    }
    pre.assign((size_t) (rate * maxPreDelay) + 2, 0.0f);
    clear();
}

void SpringReverb::clear()
{
    for (auto& side : tank) for (auto& d : side) { std::fill(d.data.begin(), d.data.end(), 0.0f); d.at = 0; d.damp = 0.0f; }
    for (auto& side : dispersion) for (auto& a : side) { std::fill(a.data.begin(), a.data.end(), 0.0f); a.at = 0; }
    for (auto& side : modes) for (auto& m : side) m = {};
    std::fill(pre.begin(), pre.end(), 0.0f); preAt = 0;
    previousInput = inputLow = inputHigh = transientEnvelope = 0.0f;
    outputLow[0] = outputLow[1] = outputDc[0] = outputDc[1] = 0.0f;
    crossFeedback[0] = crossFeedback[1] = wanderPhase = 0.0f;
    coefficientCountdown = 0;
}

void SpringReverb::process(const float* input, float* left, float* right, int n,
                           float decay, float tension, float preDelay)
{
    if (pre.size() < 2) return;
    const int preSize = (int) pre.size();
    const int delay = std::clamp((int) (std::clamp(preDelay, 0.0f, 1.0f) * maxPreDelay * rate), 0, preSize - 1);
    const float hpCoef = onePole(150.0f, (float) rate);
    const float lpCoef = onePole(7000.0f, (float) rate);
    const float outHpCoef = onePole(105.0f, (float) rate);
    const float outLpCoef = onePole(7600.0f, (float) rate);
    constexpr float modeHz[2][5] = { { 397.0f, 641.0f, 1031.0f, 1693.0f, 2731.0f },
                                     { 421.0f, 709.0f, 1129.0f, 1811.0f, 2593.0f } };
    for (int sample = 0; sample < n; ++sample)
    {
        smoothDecay += (std::clamp(decay, 0.0f, 1.0f) - smoothDecay) * 0.001f;
        smoothTension += (std::clamp(tension, 0.0f, 1.0f) - smoothTension) * 0.001f;

        // Two evaluations per sample tame aliasing in the asymmetric germanium-like drive.
        // It is deliberately before the tank: hard drum transients excite the spring rather
        // than merely distorting the finished return.
        auto saturate = [] (float x)
        {
            constexpr float bias = 0.075f, drive = 1.85f;
            return (std::tanh(drive * (x + bias)) - std::tanh(drive * bias)) * 0.72f;
        };
        const float current = input[sample];
        float driven = 0.5f * (saturate(0.5f * (previousInput + current)) + saturate(current));
        previousInput = current;
        inputLow += (driven - inputLow) * hpCoef;
        driven -= inputLow;
        inputHigh += (driven - inputHigh) * lpCoef;

        pre[(size_t) preAt] = inputHigh;
        int read = preAt - delay; if (read < 0) read += preSize;
        const float excitation = pre[(size_t) read];
        if (++preAt == preSize) preAt = 0;

        const float magnitude = std::fabs(excitation);
        const float splash = std::max(0.0f, magnitude - transientEnvelope);
        transientEnvelope += (magnitude - transientEnvelope) * (magnitude > transientEnvelope ? 0.025f : 0.00035f);

        // Retune the damped mechanical modes slowly. Tiny sub-cent wander avoids a static,
        // comb-like note without turning the tank into a chorus.
        if (--coefficientCountdown <= 0)
        {
            coefficientCountdown = 32;
            wanderPhase += (float) (32.0 * 2.0 * pi * 0.17 / rate);
            if (wanderPhase > 2.0f * pi) wanderPhase -= 2.0f * pi;
            const float tailSeconds = 0.55f + 6.0f * smoothDecay * smoothDecay;
            for (int side = 0; side < 2; ++side)
                for (int i = 0; i < 5; ++i)
                {
                    const float instability = 1.0f + 0.0007f * std::sin(wanderPhase + side * 1.7f + i * 0.83f);
                    const float hz = modeHz[side][i] * (0.83f + 0.34f * smoothTension) * instability;
                    const float modeTail = tailSeconds * (1.0f - 0.09f * i);
                    const float radius = std::exp(-3.0f / std::max(0.08f, modeTail * (float) rate));
                    modes[side][i].a1 = 2.0f * radius * std::cos(2.0f * pi * hz / (float) rate);
                    modes[side][i].a2 = -radius * radius;
                }
        }

        float output[2] {};
        for (int side = 0; side < 2; ++side)
        {
            float x = excitation + splash * (0.75f + 0.35f * smoothTension)
                    + crossFeedback[1 - side] * 0.10f;
            const float apGain = 0.56f + 0.24f * smoothTension;
            for (auto& a : dispersion[side])
            {
                const float delayed = a.data[(size_t) a.at];
                const float y = delayed - apGain * x;
                a.data[(size_t) a.at] = x + apGain * y;
                if (++a.at == (int) a.data.size()) a.at = 0;
                x = y;
            }

            float paths = 0.0f;
            const float feedback = 0.72f + 0.245f * smoothDecay;
            const float damping = 0.10f + 0.34f * (1.0f - smoothTension);
            for (int i = 0; i < 4; ++i)
            {
                auto& d = tank[side][i];
                const float y = d.data[(size_t) d.at];
                d.damp += (y - d.damp) * (1.0f - damping);
                const float neighbour = i == 0 ? crossFeedback[1 - side] : tank[side][i - 1].damp;
                d.data[(size_t) d.at] = flush(x * (0.42f - i * 0.045f) + neighbour * 0.055f + d.damp * feedback);
                if (++d.at == (int) d.data.size()) d.at = 0;
                paths += y * (i & 1 ? -0.72f : 1.0f);
            }
            crossFeedback[side] = flush(paths * 0.23f);

            float ringing = 0.0f;
            for (int i = 0; i < 5; ++i)
            {
                auto& m = modes[side][i];
                const float drive = x * (0.012f - i * 0.0013f) + splash * (0.022f - i * 0.002f);
                const float y = flush(drive + m.a1 * m.y1 + m.a2 * m.y2);
                m.y2 = m.y1; m.y1 = y;
                ringing += y * (i & 1 ? -0.14f : 0.18f);
            }

            float wet = paths * 0.62f + ringing;
            outputLow[side] += (wet - outputLow[side]) * outLpCoef;
            outputDc[side] += (outputLow[side] - outputDc[side]) * outHpCoef;
            wet = outputLow[side] - outputDc[side];
            // Calibrated wet-return make-up. Soft saturation controls stacked sends without
            // pumping or normalising the decaying tail.
            output[side] = std::tanh(wet * 1.55f) * 1.12f;
        }
        left[sample] += output[0];
        right[sample] += output[1];
    }
}

} // namespace debirth
