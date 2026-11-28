// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

// Rebirth1000 bank edition: retains the release and organ gate settings used in shipped projects.
#include "J106/Banks.h"

#include <sstream>
#include <vector>

namespace j106
{

namespace
{
    //
    // A patch as a line of the 106's own panel: its switches, then its sixteen sliders in the
    // order the machine sends them.
    //
    //   switches   saw, pulse        the waveforms on
    //              16, 8, 4          the range
    //              pm                PWM manual (otherwise the LFO sweeps it)
    //              inv               the VCF envelope inverted
    //              gate              the VCA on the gate (otherwise the envelope)
    //              h0 .. h3          the HPF
    //              c0, c1, c2        chorus off, I, II
    //
    //   sliders    LFO rate, delay | DCO LFO, PWM, sub, noise | VCF freq, res, env, LFO,
    //              kybd | VCA level | attack, decay, sustain, release      (all 0-10)
    //
    struct Row
    {
        const char* name;
        const char* switches;
        double v[16];
    };

    Patch make(const Row& r)
    {
        Settings s;
        s.saw = s.pulse = false;
        s.range = Range::Feet8;
        s.pwmMode = PwmMode::Lfo;
        s.envInvert = false;
        s.vcaMode = VcaMode::Env;
        s.hpf = 1;
        s.chorus = Chorus::Off;

        std::istringstream in(r.switches);
        std::string t;
        while (in >> t)
        {
            if (t == "saw") s.saw = true;
            else if (t == "pulse") s.pulse = true;
            else if (t == "16") s.range = Range::Feet16;
            else if (t == "8") s.range = Range::Feet8;
            else if (t == "4") s.range = Range::Feet4;
            else if (t == "pm") s.pwmMode = PwmMode::Manual;
            else if (t == "inv") s.envInvert = true;
            else if (t == "gate") s.vcaMode = VcaMode::Gate;
            else if (t.size() == 2 && t[0] == 'h') s.hpf = t[1] - '0';
            else if (t.size() == 2 && t[0] == 'c') s.chorus = t[1] - '0';
        }

        float Settings::* const order[16] = {
            &Settings::lfoRate, &Settings::lfoDelay, &Settings::dcoLfo, &Settings::pwm, &Settings::sub,
            &Settings::noise, &Settings::cutoff, &Settings::res, &Settings::vcfEnv, &Settings::vcfLfo,
            &Settings::kybd, &Settings::level, &Settings::attack, &Settings::decay, &Settings::sustain,
            &Settings::release
        };
        for (int i = 0; i < 16; ++i) s.*order[i] = (float) r.v[i];
        return Patch::from(s, r.name);
    }

    //                                                        LFO        DCO                  VCF                       VCA  ENV
    //                                                        rate dly | lfo  pwm  sub  noi | frq  res  env  lfo  kyb | lvl | A    D    S    R
    const Row rows[128] = {
        // A1 - BASSES
        { "FAT BASS",      "saw 16 h1 c0",               { 5, 0,   0,   0,   8,   0,   2.6, 1.5, 5.5, 0,   5,   7,   0,   4.2, 2.5, 3.5 } },
        { "SUB BASS",      "pulse pm 16 h0 c0",          { 5, 0,   0,   0,   10,  0,   1.8, 0,   3,   0,   4,   7,   0,   5,   5,   3.5 } },
        { "PLUCK BASS",    "saw 8 h1 c0",                { 5, 0,   0,   0,   6,   0,   1.6, 3.5, 6.5, 0,   5,   7,   0,   3,   0,   1.5 } },
        { "RUBBER BASS",   "pulse pm 16 h1 c0",          { 5, 0,   0,   3,   6,   0,   2.2, 4,   6,   0,   4,   7,   0,   3.6, 1,   1.5 } },
        { "SQUELCH",       "saw 16 h2 c0",               { 5, 0,   0,   0,   4,   0,   1.4, 7,   7,   0,   5,   7,   0,   3.4, 1.5, 1.2 } },
        { "PWM BASS",      "pulse 16 h1 c1",             { 4.5, 0, 0,   5,   7,   0,   2.5, 2,   4.5, 0,   5,   7,   0,   4.5, 3,   1.5 } },
        { "HOUSE BASS",    "saw pulse pm 16 h1 c0",      { 5, 0,   0,   2,   5,   0,   2.8, 2.5, 5,   0,   5,   7,   0,   3.2, 0.5, 1.4 } },
        { "DEEP BASS",     "saw 16 h0 c0",               { 5, 0,   0,   0,   9,   0,   1.2, 1,   2.5, 0,   3,   7.5, 0,   6,   6,   2 } },

        // A2 - BRASS
        { "JUNO BRASS",    "saw 8 h1 c1",                { 5.5, 4, 0.8, 0,   3,   0,   3.4, 1,   5.2, 0,   5,   6.5, 2.6, 5,   6.5, 3 } },
        { "SYNTH BRASS",   "saw 8 h1 c2",                { 5.5, 4, 0,   0,   4,   0,   2.8, 2,   6,   0,   5,   6.5, 3,   5.5, 5,   3 } },
        { "SOFT HORNS",    "saw 8 h2 c2",                { 5, 5,   0.6, 0,   2,   0,   2.5, 0.5, 4,   0,   4,   6,   4,   6,   7,   4 } },
        { "STAB BRASS",    "saw pulse pm 8 h1 c1",       { 5, 0,   0,   3,   4,   0,   3,   2,   6,   0,   5,   7,   1.5, 4,   3,   2 } },
        { "BRASS SWELL",   "saw 8 h1 c2",                { 5, 0,   0,   0,   3,   0,   1.8, 1.5, 6.5, 0,   5,   6.5, 6,   7,   7,   4 } },
        { "OCTAVE BRASS",  "saw 16 h1 c1",               { 5.5, 4, 0.7, 0,   6,   0,   3.2, 1.5, 5,   0,   5,   6.5, 2.5, 5,   6,   3 } },
        { "FANFARE",       "saw pulse pm 4 h2 c1",       { 5.5, 4, 0.8, 2,   3,   0,   3.6, 1,   5,   0,   6,   6,   2,   5,   6,   3 } },
        { "POLY BRASS",    "saw 8 h1 c0",                { 5, 0,   0,   0,   2,   0,   3,   2,   5.5, 0,   5,   6.5, 2.2, 4.6, 5.5, 2.8 } },

        // A3 - STRINGS
        { "STRINGS",       "saw pulse 8 h2 c2",          { 4.6, 0, 0,   5,   0,   0,   5.5, 0.5, 2,   0,   4,   6,   4.5, 5,   8,   5.5 } },
        { "SLOW STRINGS",  "saw pulse 8 h2 c2",          { 4.2, 0, 0,   6,   0,   0,   4.8, 0.5, 2.5, 0,   4,   6,   6.5, 6,   8,   6.5 } },
        { "STRING ENS",    "pulse 8 h2 c1",              { 5, 0,   0,   6.5, 0,   0,   5.8, 0,   1.5, 0,   4,   6,   4,   5,   9,   5 } },
        { "CELLOS",        "saw 16 h1 c2",               { 4.6, 5, 0.6, 0,   2,   0,   4,   0.5, 2.5, 0,   4,   6,   4,   5,   8,   5 } },
        { "VIOLINS",       "saw 4 h3 c2",                { 5.4, 5, 0.7, 0,   0,   0,   6,   0.5, 2,   0,   5,   6,   3.8, 5,   8,   4.5 } },
        { "PIZZICATO",     "saw 8 h2 c2",                { 5, 0,   0,   0,   2,   0,   3,   1,   5,   0,   5,   6.5, 0,   3.2, 0,   3.5 } },
        { "STRING PAD",    "saw pulse 8 h1 c2",          { 4, 0,   0,   5,   3,   0,   4.5, 0.5, 1.5, 0,   4,   6,   5.5, 6,   8,   6 } },
        { "ORCHESTRA",     "saw pulse 16 h1 c2",         { 4.6, 4, 0.5, 5,   4,   0,   5,   1,   3,   0,   4,   6,   4,   5,   8,   5.5 } },

        // A4 - PADS
        { "WARM PAD",      "pulse 8 h1 c2",              { 4, 0,   0,   6,   4,   0,   3.8, 1,   2.5, 0,   3,   6,   5.5, 6,   8,   6.5 } },
        { "DREAM PAD",     "saw pulse 8 h1 c2",          { 3.5, 0, 0,   6,   0,   0,   4,   2,   3,   1.5, 3,   6,   6.5, 7,   7,   7 } },
        { "SWEEP PAD",     "saw 8 h1 c2",                { 2, 0,   0,   0,   3,   0,   2.5, 4,   4,   4,   3,   6,   6,   7,   7,   7 } },
        { "GLASS PAD",     "pulse pm 4 h3 c2",           { 5, 0,   0,   6,   0,   0,   6,   3,   2,   0,   5,   6,   5,   6,   7,   6.5 } },
        { "DARK PAD",      "pulse 16 h0 c2",             { 4, 0,   0,   5,   6,   0,   2.5, 1,   2,   0,   2,   6.5, 6,   7,   8,   7 } },
        { "BREATHY PAD",   "saw 8 h2 c2",                { 4, 0,   0,   0,   0,   3,   3.5, 2,   3,   0,   3,   6,   6,   6,   7,   6.5 } },
        { "SPACE PAD",     "pulse 8 h1 c1",              { 3, 0,   0,   7,   3,   1,   3,   5,   3,   2,   3,   6,   7,   7,   7,   8 } },
        { "EVOLVE",        "saw pulse 8 h1 c2",          { 1.5, 0, 0,   7,   3,   0,   2.8, 3,   5,   3,   3,   6,   7.5, 8,   6,   7.5 } },

        // A5 - KEYS AND ORGANS
        { "E.PIANO",       "pulse pm 8 h2 c1",           { 5, 0,   0,   4,   4,   0,   3.6, 0.5, 4.5, 0,   6,   6.5, 0,   6,   2,   4.5 } },
        { "WAH PIANO",     "pulse pm 8 h2 c1",           { 6, 0,   0,   4,   4,   0,   3.6, 1,   4.5, 1.5, 6,   6.5, 0,   6,   2,   4.5 } },
        { "ORGAN",         "pulse pm 8 h1 c2",           { 5, 0,   0,   0,   7,   0,   6.5, 0,   0,   0,   5,   6,   0,   0,   10,  3 } },
        { "PERC ORGAN",    "pulse pm 4 h1 c2",           { 5, 0,   0,   0,   8,   0,   5.5, 1,   3,   0,   5,   6,   0,   4,   7,   1 } },
        { "CLAV",          "pulse pm 8 h3 c0",           { 5, 0,   0,   7,   0,   0,   3,   4,   6,   0,   6,   7,   0,   3.5, 1.5, 1.5 } },
        { "HARPSICHORD",   "saw pulse pm 4 h3 c1",       { 5, 0,   0,   6,   0,   0,   4,   2,   5,   0,   6,   6.5, 0,   4.5, 0,   3.8 } },
        { "SYNTH PIANO",   "saw 8 h2 c1",                { 5, 0,   0,   0,   3,   0,   3.4, 1.5, 5.5, 0,   6,   6.5, 0,   5.5, 1,   4 } },
        { "CHORD STAB",    "saw pulse pm 8 h2 c2",       { 5, 0,   0,   3,   3,   0,   3.2, 2.5, 6,   0,   5,   6.5, 0,   3.5, 0.5, 2.5 } },

        // A6 - LEADS
        { "SAW LEAD",      "saw 8 h1 c1",                { 5.5, 5, 0.8, 0,   4,   0,   5,   2.5, 3,   0,   5,   6.5, 0,   5,   8,   3.5 } },
        { "SQUARE LEAD",   "pulse pm 8 h1 c1",           { 5.5, 5, 0.8, 0,   5,   0,   4.5, 2,   3,   0,   5,   6.5, 0,   5,   8,   3.5 } },
        { "RESO SWEEP",    "saw 4 h2 c0",                { 5, 0,   0,   0,   3,   0,   3,   7,   5,   0,   6,   6.5, 0,   4,   6,   2 } },
        { "WHISTLE",       "pulse pm 4 h3 c1",           { 5.8, 4, 0.9, 0,   0,   0,   3,   8.5, 1,   0,   8,   5.5, 0.5, 5,   9,   2.5 } },
        { "SOLO PWM",      "pulse 8 h1 c1",              { 5.5, 4, 0.7, 5,   6,   0,   4.5, 2,   3.5, 0,   5,   6.5, 0,   5,   7,   2.5 } },
        { "RESO LEAD",     "saw 8 h2 c0",                { 5, 0,   0,   0,   2,   0,   2.4, 6.5, 5.5, 0,   6,   6.5, 0,   4.5, 4,   2 } },
        { "FLUTE",         "pulse pm 8 h2 c1",           { 5.2, 6, 0.7, 0,   0,   1.5, 3.4, 1,   2,   0,   6,   6,   1.5, 4,   8,   2.5 } },
        { "HOLLOW LEAD",   "pulse pm 4 h2 c2",           { 5.5, 5, 0.8, 1,   5,   0,   4,   3,   2.5, 0,   5,   6,   0,   5,   8,   3 } },

        // A7 - PLUCKS AND BELLS
        { "PLUCK",         "pulse pm 8 h2 c1",           { 5, 0,   0,   3,   2,   0,   2.4, 3,   6,   0,   6,   7,   0,   3.2, 0,   3.2 } },
        { "KALIMBA",       "pulse pm 8 h2 c2",           { 5, 0,   0,   0,   0,   0,   2.8, 6,   5,   0,   6,   6.5, 0,   3,   0,   3 } },
        { "BELL",          "pulse pm 4 h3 c2",           { 5, 0,   0,   6,   0,   0,   4.5, 7.5, 4,   0,   8,   6,   0,   5.5, 0,   5.5 } },
        { "MARIMBA",       "pulse pm 8 h2 c1",           { 5, 0,   0,   0,   4,   0,   2.2, 3,   5,   0,   6,   7,   0,   2.8, 0,   2.8 } },
        { "GUITAR",        "saw pulse pm 8 h2 c1",       { 5, 0,   0,   4,   2,   0,   3,   2,   5.5, 0,   6,   6.5, 0,   4.2, 1,   3.5 } },
        { "HARP",          "saw 8 h2 c2",                { 5, 0,   0,   0,   0,   0,   2.6, 2,   6,   0,   6,   6.5, 0,   5,   0,   5 } },
        { "STEEL DRUM",    "pulse pm 8 h2 c1",           { 5, 0,   0,   2,   0,   0,   3,   5.5, 5,   0,   7,   6.5, 0,   3.8, 0,   3.6 } },
        { "MUSIC BOX",     "pulse pm 4 h3 c2",           { 5, 0,   0,   5,   0,   0,   3.5, 5,   4,   0,   8,   6,   0,   4.5, 0,   4.5 } },

        // A8 - EFFECTS
        { "WIND",          "h2 c2",                      { 3, 0,   0,   0,   0,   10,  4,   3,   0,   4,   0,   8,   6,   7,   10,  7 } },
        { "SURF",          "h1 c2",                      { 1, 0,   0,   0,   0,   10,  2.5, 3,   3,   5,   0,   6,   7,   8,   6,   8 } },
        { "LASER",         "saw pulse 4 h2 c0",          { 8, 0,   10,  0,   0,   0,   5,   6,   2,   0,   5,   6.5, 0,   3,   0,   2 } },
        { "SIREN",         "saw 8 h1 c1",                { 2, 0,   9,   0,   0,   0,   5,   1,   0,   0,   5,   6,   0,   5,   10,  3 } },
        { "ZAPPER",        "pulse pm 8 h2 c0",           { 9, 0,   6,   5,   0,   0,   4,   8,   6,   3,   5,   6,   0,   2.5, 0,   2 } },
        { "UFO",           "saw pulse 8 h1 c2",          { 7, 2,   4,   6,   0,   0,   3.5, 6,   2,   5,   5,   6,   3,   6,   8,   6 } },
        { "RAIN",          "h3 c2",                      { 7.5, 0, 0,   0,   0,   10,  6,   4,   0,   5,   0,   8,   0,   2,   0,   2 } },
        { "NOISE HIT",     "h2 c0",                      { 5, 0,   0,   0,   0,   10,  6,   3,   4,   0,   0,   7,   0,   3,   0,   3 } },

        // B1 - BASSES 2
        { "ACID BASS",     "saw 8 h1 c0",                { 5, 0,   0,   0,   0,   0,   1.6, 7.5, 6,   0,   5,   7,   0,   3.2, 0,   1.5 } },
        { "SYNTH BASS",    "saw pulse pm 16 h1 c0",      { 5, 0,   0,   4,   5,   0,   2.4, 2,   5,   0,   5,   7,   0,   3.8, 1.5, 4 } },
        { "ROUND BASS",    "saw 16 h0 c0",               { 5, 0,   0,   0,   7,   0,   2,   3,   5,   0,   5,   7,   0,   4,   3,   1.6 } },
        { "PICKED BASS",   "pulse pm 16 h2 c0",          { 5, 0,   0,   6,   4,   0,   2.6, 1.5, 6,   0,   5,   7,   0,   3.2, 1,   1.5 } },
        { "WOBBLE BASS",   "saw 16 h1 c0",               { 5.8, 0, 0,   0,   6,   0,   2,   4,   1,   5,   4,   7,   0,   5,   8,   1.5 } },
        { "OCTAVE BASS",   "saw 8 h1 c0",                { 5, 0,   0,   0,   10,  0,   2.6, 2,   5,   0,   5,   7,   0,   4,   2,   1.5 } },
        { "FUNK BASS",     "pulse pm 8 h2 c0",           { 5, 0,   0,   5,   6,   0,   2,   4,   6.5, 0,   6,   7,   0,   3,   0.5, 1.3 } },
        { "DUB BASS",      "pulse pm 16 h0 c0",          { 5, 0,   0,   0,   8,   0,   1.5, 1,   2,   0,   3,   7.5, 0,   6,   7,   2 } },

        // B2 - POLY SYNTHS
        { "POLY SAW",      "saw 8 h1 c2",                { 5, 0,   0,   0,   0,   0,   5,   1,   3,   0,   5,   6,   0,   5,   7,   3.5 } },
        { "POLY PWM",      "pulse 8 h1 c2",              { 4.8, 0, 0,   6,   3,   0,   4.5, 1,   3,   0,   5,   6,   0.5, 5,   7,   4 } },
        { "HOUSE CHORD",   "saw 8 h2 c1",                { 5, 0,   0,   0,   0,   0,   3.8, 3,   5,   0,   5,   6.5, 0,   3.6, 1,   2.4 } },
        { "SYNTH STAB",    "saw pulse pm 8 h2 c2",       { 5, 0,   0,   4,   3,   0,   3.4, 3.5, 6.5, 0,   5,   6.5, 0,   3.2, 0,   2.2 } },
        { "BRIGHT POLY",   "saw pulse 8 h2 c2",          { 5, 0,   0,   5,   0,   0,   6.5, 1.5, 2,   0,   5,   6,   0,   5,   8,   3.5 } },
        { "EIGHTIES POLY", "saw 8 h1 c1",                { 5, 0,   0,   0,   4,   0,   4.2, 2,   4,   0,   5,   6.5, 0.5, 5,   6,   3.5 } },
        { "ARP SYNTH",     "pulse pm 8 h2 c1",           { 5, 0,   0,   3,   2,   0,   2.8, 4,   6,   0,   6,   6.5, 0,   3,   0,   2.2 } },
        { "RAVE SYNTH",    "saw pulse 16 h1 c2",         { 6, 0,   3,   7,   8,   0,   4.5, 2,   4,   0,   4,   6.5, 1,   5,   8,   4 } },

        // B3 - PADS 2
        { "CHOIR PAD",     "pulse 8 h2 c2",              { 4.5, 5, 0.5, 5,   0,   1,   3.6, 3,   2,   0,   4,   6,   5.5, 6,   8,   6 } },
        { "AIR PAD",       "saw 4 h3 c2",                { 4, 0,   0,   0,   0,   2,   4.5, 2,   2,   1,   4,   6,   6.5, 7,   8,   7 } },
        { "MELLOW PAD",    "pulse 8 h1 c2",              { 4, 0,   0,   5,   5,   0,   3,   0.5, 1.5, 0,   3,   6,   6,   7,   8,   7 } },
        { "SHIMMER",       "pulse 4 h3 c2",              { 5.5, 0, 0,   7,   0,   0,   5.5, 3,   2,   1,   5,   6,   5,   7,   7,   7 } },
        { "SLOW SWEEP",    "saw pulse 8 h1 c2",          { 1, 0,   0,   5,   3,   0,   2,   4,   6,   0,   3,   6,   8,   8.5, 6,   8 } },
        { "NIGHT PAD",     "saw 16 h0 c2",               { 3, 0,   0,   0,   5,   0,   2.6, 2,   2,   1.5, 3,   6,   7,   7,   8,   7.5 } },
        { "VOX PAD",       "pulse 8 h2 c2",              { 4.6, 0, 0,   4,   0,   0,   3.4, 5,   1.5, 0,   5,   6,   5.5, 6,   8,   6.5 } },
        { "PULSAR",        "pulse 8 h1 c1",              { 6.5, 0, 0,   8,   4,   0,   3.5, 3,   2,   2,   4,   6,   4,   6,   7,   6 } },

        // B4 - STRINGS AND VOICES 2
        { "STRINGS 2",     "saw pulse 8 h2 c2",          { 5, 0,   0,   4,   0,   0,   6,   0,   1,   0,   4,   6,   4,   5,   8,   5 } },
        { "WARM STRINGS",  "saw 8 h1 c2",                { 4.6, 5, 0.5, 0,   3,   0,   4.2, 0.5, 2,   0,   4,   6,   5,   6,   8,   6 } },
        { "DISCO STRINGS", "saw pulse 8 h3 c2",          { 4.8, 0, 0,   5,   0,   0,   6.5, 1,   2,   0,   5,   6,   2.5, 4,   8,   3.5 } },
        { "CHOIR",         "pulse 8 h2 c2",              { 4.6, 5, 0.4, 3,   0,   1,   3.2, 4,   1.5, 0,   4,   6,   5,   6,   8,   6 } },
        { "SOLO STRING",   "saw 8 h2 c1",                { 5.4, 5, 0.9, 0,   0,   0,   4.8, 1,   2.5, 0,   5,   6,   3,   5,   8,   4 } },
        { "LOW STRINGS",   "saw 16 h1 c2",               { 4.6, 4, 0.5, 0,   4,   0,   3.6, 0.5, 2,   0,   4,   6,   4.5, 5,   8,   5 } },
        { "TREMOLO STR",   "saw 8 h2 c2",                { 7.5, 0, 0,   0,   0,   0,   4.2, 1,   1,   2.5, 4,   6,   3.5, 5,   8,   5 } },
        { "STRING SWELL",  "saw pulse 8 h2 c2",          { 4.6, 0, 0,   5,   0,   0,   3,   1,   6,   0,   4,   6,   7,   8,   8,   6 } },

        // B5 - LEADS 2
        { "LEAD 2",        "saw pulse 8 h1 c1",          { 5.5, 5, 0.8, 4,   3,   0,   5,   2,   3,   0,   5,   6.5, 0,   5,   8,   3.5 } },
        { "SCREAMER",      "saw 4 h2 c0",                { 5.5, 5, 0.9, 0,   0,   0,   4.5, 6.5, 3,   0,   7,   6,   0,   4,   7,   2 } },
        { "MONO SYNTH",    "saw 8 h1 c0",                { 5, 0,   0,   0,   6,   0,   3,   4,   5,   0,   5,   7,   0,   4.5, 3,   2 } },
        { "SOFT LEAD",     "pulse pm 8 h2 c2",           { 5.5, 6, 0.7, 1,   0,   0,   3.6, 1,   2,   0,   5,   6,   1.5, 5,   8,   3 } },
        { "THIN LEAD",     "pulse pm 4 h3 c1",           { 5.5, 5, 0.8, 8,   0,   0,   5,   2,   2,   0,   6,   6,   0,   5,   8,   2.5 } },
        { "OCTAVE LEAD",   "saw 4 h1 c1",                { 5.5, 5, 0.8, 0,   10,  0,   4.5, 2.5, 3,   0,   5,   6.5, 0,   5,   8,   2.5 } },
        { "VIBRATO LEAD",  "pulse 8 h1 c1",              { 6, 2,   1.2, 5,   4,   0,   4.5, 2,   3,   0,   5,   6.5, 0,   5,   8,   2.5 } },
        { "FUZZ LEAD",     "saw pulse pm 8 h2 c0",       { 5, 0,   0,   9,   8,   1,   5.5, 5,   2,   0,   5,   7,   0,   5,   8,   2 } },

        // B6 - SEQUENCES AND PLUCKS
        { "SEQ PLUCK",     "saw 8 h2 c1",                { 5, 0,   0,   0,   3,   0,   2,   5,   6,   0,   6,   7,   0,   2.8, 0,   2 } },
        { "BLIP",          "pulse pm 4 h3 c1",           { 5, 0,   0,   5,   0,   0,   2.6, 4,   6.5, 0,   7,   7,   0,   2.2, 0,   1.8 } },
        { "PERC SYNTH",    "saw pulse pm 8 h2 c2",       { 5, 0,   0,   4,   2,   0,   2.4, 5,   6.5, 0,   6,   7,   0,   3,   0,   2.6 } },
        { "TECHNO STAB",   "saw 8 h2 c2",                { 5, 0,   0,   0,   0,   0,   3,   6,   6,   0,   5,   6.5, 0,   3,   0,   2 } },
        { "ARP PULSE",     "pulse 8 h2 c1",              { 5.5, 0, 0,   6,   3,   0,   2.8, 3,   5.5, 0,   6,   7,   0,   3.2, 0.5, 2.4 } },
        { "DIGI PLUCK",    "pulse pm 4 h3 c2",           { 5, 0,   0,   7,   0,   0,   3.8, 6,   5,   0,   8,   6.5, 0,   3.5, 0,   3 } },
        { "FALLING ZAP",   "saw 8 inv h2 c1",            { 5, 0,   0,   0,   4,   0,   7,   5,   5,   0,   5,   7,   0,   2.5, 0,   2 } },
        { "DRIP",          "pulse pm 8 h3 c2",           { 5, 0,   0,   0,   0,   0,   2,   8,   6,   0,   7,   6.5, 0,   2,   0,   2.5 } },

        // B7 - PERCUSSION: a short pulse through a snapping filter, and noise
        { "KICK",          "pulse pm 16 h0 c0",          { 5, 0,   0,   0,   10,  0,   0.8, 6,   7,   0,   3,   8,   0,   2.8, 0,   2.6 } },
        { "SNARE",         "h2 c0",                      { 5, 0,   0,   0,   0,   10,  5.5, 3,   3,   0,   0,   7,   0,   2.6, 0,   2.4 } },
        { "CLOSED HAT",    "h3 c0",                      { 5, 0,   0,   0,   0,   10,  8.5, 2,   1,   0,   0,   6.5, 0,   1.6, 0,   1.4 } },
        { "OPEN HAT",      "h3 c0",                      { 5, 0,   0,   0,   0,   10,  8.5, 2,   1,   0,   0,   6.5, 0,   4,   0,   4 } },
        { "TOM",           "pulse pm 8 h1 c0",           { 5, 0,   0,   0,   6,   1,   1.2, 6,   6,   0,   5,   7.5, 0,   3.2, 0,   3 } },
        { "CLAP",          "h2 c1",                      { 5, 0,   0,   0,   0,   10,  5,   5,   2,   0,   0,   7,   0,   2.8, 0,   2.8 } },
        { "COWBELL",       "pulse pm 4 h3 c0",           { 5, 0,   0,   0,   0,   0,   5,   5,   2,   0,   0,   6.5, 0,   2.6, 0,   2.2 } },
        { "ZAP DRUM",      "saw 16 h1 c0",               { 5, 0,   0,   0,   4,   0,   1,   8,   7.5, 0,   3,   7.5, 0,   2.5, 0,   2.4 } },

        // B8 - TEXTURES
        { "DRONE",         "saw pulse 16 h1 c2",         { 1, 0,   0,   6,   6,   0,   3,   3,   0,   2,   3,   6,   6,   8,   10,  8 } },
        { "HAUNTED",       "pulse 8 h2 c2",              { 2, 0,   1,   8,   0,   2,   3,   6,   1,   3,   3,   6,   7,   8,   8,   8 } },
        { "OCEAN",         "h1 c2",                      { 0.5, 0, 0,   0,   0,   10,  3,   4,   0,   5,   0,   6,   8,   8,   10,  8 } },
        { "BRIGHT HISS",   "h3 c2",                      { 5, 0,   0,   0,   0,   10,  7,   1,   0,   0,   0,   5.5, 5,   6,   10,  6 } },
        { "WARBLE",        "pulse 8 h1 c2",              { 8, 0,   2,   7,   3,   0,   4,   3,   2,   2,   4,   6,   3,   6,   8,   6 } },
        { "TUNED NOISE",   "h2 c2",                      { 5, 0,   0,   0,   0,   10,  4,   9,   2,   0,   10,  6,   0,   4,   6,   4 } },
        { "CRYSTAL",       "pulse pm 4 h3 c2",           { 6, 0,   0,   0,   0,   0,   4,   8,   3,   1,   8,   6,   0,   6,   3,   6 } },
        { "INIT PATCH",    "saw 8 h1 c2",                { 5, 0,   0,   0,   0,   0,   10,  0,   0,   0,   0,   5,   0,   3,   10,  2 } },
    };
}

const Bank& factoryBank()
{
    static const Bank bank = []
    {
        Bank b;
        for (int i = 0; i < 128; ++i) b.patches[(size_t) i] = make(rows[i]);
        return b;
    }();
    return bank;
}

} // namespace j106
