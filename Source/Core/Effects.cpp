// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Effects.h"
#include "Rebirth1000Assets.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>

namespace rebirth1000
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
        { "delayFeedback", "FB",   0,   1, &S::delayFeedback },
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
        { "sendSteps", "STEPS", 1, 16, nullptr, &S::sendSteps },
        { "sendTriplet", "TRIPLET", 0, 1, nullptr, &S::sendTriplet, "OFF|ON" },
        { "sendFeedback", "FB", 0, 1, &S::sendFeedback },
        { "sendPan", "PAN", -1, 1, &S::sendPan },
        { "sendSpringDecay", "DECAY", 0, 1, &S::sendSpringDecay },
        { "sendSpringTension", "TENSION", 0, 1, &S::sendSpringTension },
        { "sendSpringPre", "PRE", 0, 1, &S::sendSpringPre },
        { "sendToSpring", "TO RVB", 0, 1, &S::sendToSpring },
        { "sendSpringHPF", "HPF", 0, 1, &S::sendSpringHPF },
        { "sendSpringRes", "RES", 0, 1, &S::sendSpringRes },
        { "sendSpringLFO", "LFO", 0, 1, nullptr, &S::sendSpringLFO, "OFF|ON" },
        { "sendSpringRate", "RATE", 0, 1, &S::sendSpringRate },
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

float SpringSendInput::cutoffHz(float v) { return 20.f * std::pow(375.f, v); }
float SpringSendInput::rateHz(float v) { return 0.05f * std::pow(160.f, v); }

void SpringSendInput::prepare(double sampleRate)
{
    *this = SpringSendInput{};
    rate = sampleRate;
    slew = 1.f - std::exp(-1.f / (0.008f * (float)rate));
}

void SpringSendInput::process(float* direct, const float* echoes, int count, const EffectSettings& s)
{
    const float send = s.sendToSpring * s.sendToSpring;
    if (send == 0 && delayGain == 0 && s.sendSpringHPF == 0 && filterMix == 0) return;
    for (int i = 0; i < count; ++i)
    {
        delayGain += slew * (send - delayGain);
        if (send == 0 && delayGain < 1.e-7f) delayGain = 0;
        const float input = direct[i] + echoes[i] * delayGain;
        direct[i] = input;
        filterMix += slew * ((s.sendSpringHPF > 0 ? 1.f : 0.f) - filterMix);
        if (s.sendSpringHPF == 0 && filterMix < 1.e-7f)
        {
            filterMix = band = low = 0;
            continue;
        }
        cutoff += slew * (s.sendSpringHPF - cutoff);
        resonance += slew * (s.sendSpringRes - resonance);
        modulation += slew * ((s.sendSpringLFO ? 1.f : 0.f) - modulation);
        speed += slew * (s.sendSpringRate - speed);
        phase += rateHz(speed) / rate;
        if (phase >= 1)
        {
            phase -= 1;
            previous = next;
            randomState = 1664525u * randomState + 1013904223u;
            next = (float)(randomState >> 8) / 8388608.f - 1.f;
        }
        const float p = (float)phase;
        const float random = previous + (next - previous) * p*p*(3.f - 2.f*p);
        const float hz = cutoffHz(std::clamp(cutoff + .22f * modulation * random, 0.f, 1.f));
        const float g = std::tan(pi * std::min(hz / (float)rate, .45f));
        const float k = 1.4142f - 1.08f * resonance;
        // Topology-preserving state-variable high pass. Both integrators track the moving cutoff.
        const float hp = (input - (k + g)*band - low) / (1.f + g*(k + g));
        const float bp = g*hp + band;
        band += 2.f*g*hp;
        low += 2.f*g*bp;
        direct[i] = input + filterMix * (hp - input);
    }
}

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
                        double delaySamples, float feedback, float pan, float* wetTap)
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

        if (wetTap) wetTap[i] = y;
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
    constexpr double stereoOffset = 0.523598775598299; // preserve the original feedback-tap spacing
    const float smoothing = 1.0f - std::exp(-1.0f / (0.020f * (float) rate));
    for (int i = 0; i < n; ++i)
    {
        smoothDepth += (std::clamp(depth, 0.0f, 1.0f) - smoothDepth) * smoothing;
        smoothSpeed += (std::clamp(speed, 0.0f, 1.0f) - smoothSpeed) * smoothing;
        const double hz = 0.05 * std::pow(100.0, (double) smoothSpeed); // 0.05 to 5 Hz
        phase += twoPi * hz / rate;
        if (phase >= twoPi) phase -= twoPi;

        auto tap = [&] (double p)
        {
            const double lfo = 0.5 + 0.5 * std::sin(p);
            // At full DEPTH the sweep spans the classic 0.5--10 ms flanger region. At low
            // settings it remains a narrow comb rather than turning into a chorus.
            const double delayMs = 0.5 + (0.35 + 9.15 * smoothDepth) * lfo;
            const double delay = rate * delayMs * 0.001;
            double read = (double) write - delay;
            while (read < 0.0) read += size;
            const int b = (int) read;
            const float f = (float) (read - b);
            auto at = [&] (int index)
            {
                while (index < 0) index += size;
                while (index >= size) index -= size;
                return line[(size_t) index];
            };
            // Four-point Hermite interpolation keeps the moving tap smooth at slow,
            // exposed sweep rates without allocating or changing the delay-line topology.
            const float xm1 = at(b - 1), x0 = at(b), x1 = at(b + 1), x2 = at(b + 2);
            const float c0 = x0;
            const float c1 = 0.5f * (x1 - xm1);
            const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
            const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
            return ((c3 * f + c2) * f + c1) * f + c0;
        };

        const float wetL = tap(phase), wetR = tap(phase + stereoOffset);
        const float feedback = 0.50f + 0.18f * smoothDepth;
        const float input = routed[i];
        const float bypass = dry[i];
        // Bound the recirculating signal before writing the next delay sample.
        line[(size_t) write] = std::tanh(input + feedbackSample * feedback);
        if (++write == size) write = 0;
        feedbackSample = 0.5f * (wetL + wetR);

        const float mix = 0.28f + 0.22f * smoothDepth;
        // Retain the attack on the routed bus. Narrow only the delayed component.
        const float mid = 0.8f * wetL + 0.2f * wetR;
        auto coloured = [&](float tapValue)
        {
            const float x = input + 1.10f * mix * (mid + 0.14f * (tapValue - mid));
            return std::tanh(x * 0.92f) * 1.13f;
        };
        dry[i] = bypass + coloured(wetL);
        routed[i] = bypass + coloured(wetR);
    }
}

//============================================================================== SPRING REVERB

struct SpringReverb::Impl : public juce::Thread
{
    struct Prepared
    {
        Prepared(juce::AudioBuffer<float>&& b, int value) : buffer(std::move(b)), bin(value) {}
        juce::AudioBuffer<float> buffer;
        int bin = 0;
        Prepared* next = nullptr;
    };

    explicit Impl(bool send) : Thread("Spring IR decay"), convolution(juce::dsp::Convolution::NonUniform { send ? 2048 : 256 }), blockSize(send ? 128 : 2048) {}
    ~Impl() override
    {
        stopThread(2000);
        delete pending.exchange(nullptr);
        clearGarbage();
    }

    juce::AudioBuffer<float> shape(int bin) const
    {
        const float amount = std::clamp(bin / 64.0f, 0.0f, 1.0f);
        const double fullSeconds = original.getNumSamples() / originalRate;
        const double targetSeconds = amount >= 0.999f
            ? fullSeconds
            : 0.5 * std::pow(std::max(1.0, fullSeconds / 0.5), amount);
        const int target = std::clamp((int) std::ceil(targetSeconds * originalRate), 1, original.getNumSamples());
        juce::AudioBuffer<float> result(original.getNumChannels(), target);
        for (int channel = 0; channel < result.getNumChannels(); ++channel)
        {
            const float* source = original.getReadPointer(channel);
            float* dest = result.getWritePointer(channel);
            for (int i = 0; i < target; ++i)
            {
                float envelope = 1.0f;
                if (amount < 0.999f)
                {
                    const double seconds = i / originalRate;
                    constexpr double attack = 0.035;
                    if (seconds > attack)
                    {
                        const double progress = std::clamp((seconds - attack) / std::max(0.001, targetSeconds - attack), 0.0, 1.0);
                        // Smoothly reaches -100 dB at the selected end while leaving the
                        // captured spring splash untouched.
                        envelope = (float) std::exp(-11.512925464970229 * progress * progress);
                    }
                }
                dest[i] = source[i] * envelope;
            }
        }
        return result;
    }

    void request(float decay) noexcept
    {
        requested.store(std::clamp((int) std::lround(decay * 64.0f), 0, 64), std::memory_order_release);
    }

    void consumeReady() noexcept
    {
        if (auto* ready = pending.exchange(nullptr, std::memory_order_acq_rel))
        {
            ++loads;
            convolution.loadImpulseResponse(std::move(ready->buffer), originalRate,
                                             juce::dsp::Convolution::Stereo::no,
                                             juce::dsp::Convolution::Trim::no,
                                             juce::dsp::Convolution::Normalise::no);
            // Destruction is returned to the worker rather than performed in process().
            auto* head = garbage.load(std::memory_order_relaxed);
            do { ready->next = head; }
            while (! garbage.compare_exchange_weak(head, ready, std::memory_order_release,
                                                    std::memory_order_relaxed));
        }
    }

    void clearGarbage()
    {
        auto* item = garbage.exchange(nullptr, std::memory_order_acq_rel);
        while (item != nullptr)
        {
            auto* next = item->next;
            delete item;
            item = next;
        }
    }

    void run() override
    {
        while (! threadShouldExit())
        {
            clearGarbage();
            const int wanted = requested.load(std::memory_order_acquire);
            if (wanted >= 0 && wanted != built)
            {
                auto* ready = new Prepared(shape(wanted), wanted);
                if (auto* superseded = pending.exchange(ready, std::memory_order_acq_rel)) delete superseded;
                built = wanted;
            }
            wait(25); // coalesces rapid automation/knob gestures without involving audio
        }
    }

    juce::dsp::Convolution convolution;
    juce::AudioBuffer<float> block;
    juce::AudioBuffer<float> original;
    double originalRate = 44100.0;
    std::atomic<int> requested { -1 };
    std::atomic<Prepared*> pending { nullptr }, garbage { nullptr };
    std::atomic<unsigned> loads {0};
    int built = -1;
    const int blockSize;
};

SpringReverb::SpringReverb(bool send) : impl(std::make_unique<Impl>(send)) {}
SpringReverb::~SpringReverb() = default;

void SpringReverb::prepare(double sampleRate)
{
    impl->stopThread(2000);
    delete impl->pending.exchange(nullptr);
    impl->clearGarbage();
    impl->requested.store(-1);
    impl->built = -1;
    rate = sampleRate;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(
        new juce::MemoryInputStream(Rebirth1000Assets::Fender_Reverb_Tank_Dwell_08_Tone_08_wav,
                                    (size_t) Rebirth1000Assets::Fender_Reverb_Tank_Dwell_08_Tone_08_wavSize,
                                    false), true));
    if (reader == nullptr) return;

    juce::AudioBuffer<float> decoded(1, (int) reader->lengthInSamples);
    reader->read(&decoded, 0, decoded.getNumSamples(), 0, true, false);
    constexpr float trimThreshold = 0.0001f; // JUCE Convolution's -80 dB trimming threshold
    int first = 0, last = decoded.getNumSamples();
    while (first < last && std::fabs(decoded.getSample(0, first)) < trimThreshold) ++first;
    while (last > first && std::fabs(decoded.getSample(0, last - 1)) < trimThreshold) --last;
    impl->original.setSize(1, std::max(1, last - first));
    impl->original.copyFrom(0, 0, decoded, 0, first, impl->original.getNumSamples());
    impl->originalRate = reader->sampleRate;

    double energy = 0.0;
    for (int i = 0; i < impl->original.getNumSamples(); ++i)
    {
        const double x = impl->original.getSample(0, i);
        energy += x * x;
    }
    const float fixedNormalisation = energy > 1.0e-8 ? (float) (0.125 / std::sqrt(energy)) : 1.0f;
    impl->original.applyGain(fixedNormalisation);

    auto initial = impl->shape(35); // existing 0.55 default
    ++impl->loads;
    impl->convolution.loadImpulseResponse(std::move(initial), impl->originalRate,
                                          juce::dsp::Convolution::Stereo::no,
                                          juce::dsp::Convolution::Trim::no,
                                          juce::dsp::Convolution::Normalise::no);
    impl->convolution.prepare({ sampleRate, (juce::uint32) impl->blockSize, 1 });
    impl->block.setSize(1, impl->blockSize, false, false, true);
    impl->built = 35;
    impl->requested.store(35);
    if (! impl->isThreadRunning()) impl->startThread(juce::Thread::Priority::low);
    pre.assign((size_t) (rate * maxPreDelay) + 2, 0.0f);
    stereoDelay.assign((size_t) std::max(2.0, rate * 0.00073), 0.0f);
    clear();
}

void SpringReverb::clear()
{
    impl->convolution.reset();
    impl->block.clear();
    std::fill(pre.begin(), pre.end(), 0.0f); preAt = 0;
    std::fill(stereoDelay.begin(), stereoDelay.end(), 0.0f); stereoAt = 0;
    tensionLow[0] = tensionLow[1] = tensionDc[0] = tensionDc[1] = 0.0f;
}

int SpringReverb::maximumTailSamples() const
{
    // Longest installed IR, maximum pre-delay, stereo tap and filter settling.
    return (int)std::ceil(rate * (impl->original.getNumSamples() / impl->originalRate + maxPreDelay + 0.5));
}

unsigned SpringReverb::impulseLoadCount() const { return impl->loads.load(); }

int SpringReverb::impulseSamples() const
{
    return impl->convolution.getCurrentIRSize();
}

void SpringReverb::process(const float* input, float* left, float* right, int n,
                           float decay, float tension, float preDelay)
{
    if (pre.size() < 2 || n <= 0) return;
    impl->request(std::clamp(decay, 0.0f, 1.0f));
    const int preSize = (int) pre.size();
    const int delay = std::clamp((int) (std::clamp(preDelay, 0.0f, 1.0f) * maxPreDelay * rate), 0, preSize - 1);
    int done = 0;
    while (done < n)
    {
        impl->consumeReady();
        const int count = std::min(impl->blockSize, n - done);
        auto* inL = impl->block.getWritePointer(0);
        for (int i = 0; i < count; ++i)
        {
            // A mild asymmetric drive before the tank gives hard percussion a little of the
            // gritty input-transformer character in the captured unit, without imposing a
            // synthetic resonator on the IR.
            const float x = input[done + i];
            constexpr float bias = 0.045f;
            const float driven = (std::tanh(1.55f * (x + bias)) - std::tanh(1.55f * bias)) / 0.93f;
            pre[(size_t) preAt] = driven;
            int read = preAt - delay; if (read < 0) read += preSize;
            const float wetInput = pre[(size_t) read];
            if (++preAt == preSize) preAt = 0;
            inL[i] = wetInput;
        }

        juce::dsp::AudioBlock<float> audio(impl->block);
        auto active = audio.getSubBlock(0, (size_t) count);
        impl->convolution.process(juce::dsp::ProcessContextReplacing<float>(active));

        for (int i = 0; i < count; ++i)
        {
            smoothTension += (std::clamp(tension, 0.0f, 1.0f) - smoothTension) * 0.001f;

            const float lpHz = 3200.0f * std::pow(3.6f, smoothTension);
            const float lp = onePole(lpHz, (float) rate);
            const float hp = onePole(75.0f + 90.0f * smoothTension, (float) rate);
            float* output[2] = { left, right };
            for (int side = 0; side < 2; ++side)
            {
                float wet = impl->block.getSample(0, i);
                tensionLow[side] += (wet - tensionLow[side]) * lp;
                tensionDc[side] += (tensionLow[side] - tensionDc[side]) * hp;
                wet = tensionLow[side] - tensionDc[side];
                // JUCE's energy normalisation deliberately leaves long IRs conservative.
                // Fixed make-up makes this low-level capture present without any adaptive
                // gain or dry leakage; tanh catches coincident full sends without pumping.
                wet = std::tanh(wet * 26.0f) * 0.45f;
                if (side == 1 && ! stereoDelay.empty())
                {
                    const float decorrelated = stereoDelay[(size_t) stereoAt];
                    stereoDelay[(size_t) stereoAt] = wet;
                    wet = wet * 0.72f + decorrelated * 0.28f;
                }
                output[side][done + i] += wet;
            }
            if (++stereoAt == (int) stereoDelay.size()) stereoAt = 0;
        }
        done += count;
    }
}

} // namespace rebirth1000
