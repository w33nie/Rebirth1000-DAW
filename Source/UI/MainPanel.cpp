// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "MainPanel.h"

#include "Core/Bounce.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

using namespace rebirth1000;

namespace
{
    constexpr int transportHeight = 64;
    constexpr int effectsHeight = 92;
    constexpr int tabHeight = 26;
    const char* const fileSuffix = ".mzdebirth";

    ScaleBinding scaleFor(RebirthProcessor& processor, int machine)
    {
        return {
            [&processor] { return processor.masterRoot(); },
            [&processor] { return processor.masterScale(); },
            [&processor, machine] { return processor.trackScaleLocked(machine); },
            [&processor, machine] (bool on) { processor.setTrackScaleLocked(machine, on); },
            [&processor] { return processor.masterScaleRevision(); },
        };
    }
}

//============================================================================== TransportBar

TransportBar::TransportBar(RebirthProcessor& p)
    : processor(p),
      scaleSelector(p),
      tempo((int) Clock::minTempo * 10, (int) Clock::maxTempo * 10, 1200, 4,
            [&p] { return juce::roundToInt(p.rack.tempo.load() * 10.0f); },
            [&p] (int v) { p.rack.tempo = (float) v / 10.0f; }),
      shuffle("SHUFFLE", 0.0f, 1.0f, 0.0f,
              [&p] { return p.rack.shuffle.load(); }, [&p] (float v) { p.rack.shuffle = v; }),
      master("MASTER", 0.0f, 1.0f, 0.8f,
             [&p] { return p.rack.master.load(); }, [&p] (float v) { p.rack.master = v; })
{
    toStart.setShowsLed(false);
    toStart.setTooltip("Return to the start of the song (the keypad's . key).");
    toStart.onPress = [this] { if (onToStart) onToStart(); };
    play.setLedColour(colours::ledGreen);
    play.setTooltip("Play, from the top of each pattern. The space bar plays and stops.");
    play.onPress = [this] { start(); };
    stop.setTooltip("Stop.");
    stop.onPress = [this] { processor.rack.playing = false; };

    //
    // REC, as in ReBirth: on, it blinks, and PLAY records - every machine's
    // patterns, into its track of the song, from the bar the song cursor is on (or the next)
    // until STOP. Pressed again during the take, it ends the take there and plays on. Pressed
    // with the song playing, it overdubs - see RebirthProcessor::rec.
    //
    rec.setLedColour(colours::ledRed);
    rec.setTooltip("REC: on, PLAY records the rack into the song from the cursor's bar until STOP. "
                   "With the song playing it overdubs: patterns picked are recorded over their tracks "
                   "until REC is pressed again. Undo takes either back.");
    rec.onPress = [this] { processor.rec(); };
    for (auto* b : { &toStart, &play, &stop, &rec })
        addAndMakeVisible(*b);

    addAndMakeVisible(scaleSelector);

    tempo.setDecimals(1);
    tempo.setTooltip("Tempo, in beats a minute. Drag, or use the wheel - hold Shift for tenths; "
                     "double-click for 120.");
    tempo.setShown([&p] { return juce::roundToInt((p.rack.nudge.load() != 0 ? p.rack.tempoNow()
                                                                              : p.rack.tempo.load()) * 10.0f); });
    addAndMakeVisible(tempo);

    //
    // DRAG and PUSH, as on a CD deck: held, they slow the rack or hurry it, a little at once
    // and more the longer they are held, and let it go on release - the tempo is as it was,
    // the beat moved. The arrow keys do the same.
    //
    drag.setTooltip("DRAG: slows the rack while held, to pull it back into phase (or hold the left arrow key).");
    push.setTooltip("PUSH: hurries the rack while held, to pull it forward into phase (or hold the right arrow key).");
    drag.onPress   = [this] { padNudge = -1; nudge(); };
    push.onPress   = [this] { padNudge = +1; nudge(); };
    drag.onRelease = [this] { if (padNudge < 0) { padNudge = 0; nudge(); } };
    push.onRelease = [this] { if (padNudge > 0) { padNudge = 0; nudge(); } };
    drag.setArrow(-1);
    push.setArrow(+1);
    for (auto* b : { &drag, &push })
    {
        b->setLedColour(colours::stepOrange);
        addAndMakeVisible(*b);
    }

    shuffle.setColours(juce::Colour(0xff17181b), colours::stepOrange, colours::light);
    shuffle.setValueText([] (double v) { return juce::String(juce::roundToInt(v * 100.0)) + "%"; });
    shuffle.setTooltip("Holds back every other sixteenth, on the machines whose SHUFFLE is lit.");
    master.setColours(juce::Colour(0xff17181b), colours::light, colours::light);
    master.setValueText([] (double v)
    {
        return v <= 0.0 ? juce::String("-inf dB") : juce::String(juce::Decibels::gainToDecibels(v * v), 1) + " dB";
    });
    addAndMakeVisible(shuffle);
    addAndMakeVisible(master);

    fresh.setTooltip("Start a new Empty Rack project.");
    open.setTooltip("Load a rack saved before.");
    save.setTooltip("Save the rack - every pattern, knob and fader - to a file.");
    fresh.onPress = [this] { if (onNew) onNew(); };
    open.onPress = [this] { if (onLoad) onLoad(); };
    save.onPress = [this] { if (onSave) onSave(); };
    for (auto* b : { &fresh, &open, &save })
    {
        b->setShowsLed(false);
        addAndMakeVisible(*b);
    }

}

void TransportBar::start()
{
    processor.play();
}

void TransportBar::tick()
{
    const bool playing = processor.rack.playing.load();
    const bool recording = processor.taking();

    play.setLit(playing);
    scaleSelector.refresh();
    stop.setLit(! playing);
    const bool blink = (juce::Time::getMillisecondCounter() / 250) % 2 == 0;
    rec.setLit(recording ? (! processor.overdubEnding || blink) : (processor.recordReady && blink));
    tempo.repaint();
}

void TransportBar::setKeyNudge(int dir)
{
    if (dir == keyNudge) return;
    keyNudge = dir;
    nudge();
}

// the pads and the keys together; both ways at once is neither
void TransportBar::nudge()
{
    const int dir = juce::jlimit(-1, 1, padNudge + keyNudge);
    processor.rack.nudge = dir;
    drag.setLit(dir < 0);
    push.setLit(dir > 0);
    tempo.repaint();
}

void TransportBar::refresh()
{
    shuffle.refresh();
    master.refresh();
    scaleSelector.refresh();
    tempo.repaint();
}

void TransportBar::resized()
{
    auto r = getLocalBounds().reduced(10, 8);
    toStart.setBounds(r.removeFromLeft(40));
    r.removeFromLeft(6);
    play.setBounds(r.removeFromLeft(50));
    r.removeFromLeft(6);
    stop.setBounds(r.removeFromLeft(50));
    r.removeFromLeft(6);
    rec.setBounds(r.removeFromLeft(44));
    r.removeFromLeft(12);

    scaleSelector.setBounds(r.removeFromLeft(166).withSizeKeepingCentre(166, 30).translated(0, 6));
    r.removeFromLeft(6);
    tempo.setBounds(r.removeFromLeft(88).withSizeKeepingCentre(88, 34).translated(0, 6));
    r.removeFromLeft(6);
    drag.setBounds(r.removeFromLeft(30).withSizeKeepingCentre(30, 34).translated(0, 6));
    r.removeFromLeft(4);
    push.setBounds(r.removeFromLeft(30).withSizeKeepingCentre(30, 34).translated(0, 6));
    r.removeFromLeft(10);
    shuffle.setBounds(r.removeFromLeft(56));
    r.removeFromLeft(8);
    master.setBounds(r.removeFromLeft(56));

    save.setBounds(r.removeFromRight(52).withSizeKeepingCentre(52, 30));
    r.removeFromRight(6);
    open.setBounds(r.removeFromRight(52).withSizeKeepingCentre(52, 30));
    r.removeFromRight(6);
    fresh.setBounds(r.removeFromRight(52).withSizeKeepingCentre(52, 30));

}

void TransportBar::paint(juce::Graphics& g)
{
    drawFace(g, getLocalBounds().toFloat(), colours::metal);

    g.setColour(colours::light.withAlpha(0.75f));
    g.setFont(fonts::bold(9.5f));
    g.drawText("SCALE", scaleSelector.getBounds().withY(scaleSelector.getY() - 14).withHeight(12), juce::Justification::centredLeft);
    g.drawText("TEMPO", tempo.getBounds().withY(tempo.getY() - 14).withHeight(12), juce::Justification::centredLeft);
    g.drawText("DRAG", drag.getBounds().withY(drag.getY() - 14).withHeight(12), juce::Justification::centred);
    g.drawText("PUSH", push.getBounds().withY(push.getY() - 14).withHeight(12), juce::Justification::centred);
}

//============================================================================== MasterSection

MasterSection::MasterSection(RebirthProcessor& p) : processor(p)
{
    auto& fx = processor.rack.fx;
    limitIndex = fx.indexOf("limiter");

    meter.setVertical(false);
    meter.setTooltip("What the rack puts out, left and right, after the MASTER and LIMIT: green to -12 dB, "
                     "yellow to 0, red over it - where, without LIMIT, it would clip.");
    addAndMakeVisible(meter);

    limit.setTooltip("LIMIT: a limiter on the master, the last thing before the output, so the rack never "
                     "clips. Its light is green while it waits, orange while it is taking something off.");
    limit.onPress = [this]
    {
        auto& knobs = processor.rack.fx;
        knobs.set(limitIndex, knobs.get(limitIndex) > 0.5f ? 0.0f : 1.0f);
        ControlHooks::move(&knobs, limitIndex, knobs.get(limitIndex));
        refresh();
    };
    addAndMakeVisible(limit);
    refresh();
}

void MasterSection::tick()
{
    auto& rack = processor.rack;
    meter.push(rack.masterPeakL.exchange(0.0f), rack.masterPeakR.exchange(0.0f));
    rack.masterOver.exchange(0.0f);

    // a reduction of a tenth of a dB or more shows for half a second
    if (rack.limiting.exchange(0.0f) > 0.1f) limitingFor = 15;
    else if (limitingFor > 0) --limitingFor;
    refresh();
}

void MasterSection::refresh()
{
    const bool on = processor.rack.fx.get(limitIndex) > 0.5f;
    limit.setLedColour(on && limitingFor > 0 ? colours::stepOrange : colours::ledGreen);
    limit.setLit(on);
}

void MasterSection::resized()
{
    auto r = getLocalBounds();
    limit.setBounds(r.removeFromRight(64));
    r.removeFromRight(8);
    r.removeFromLeft(34);   // OUT
    meter.setBounds(r.withSizeKeepingCentre(r.getWidth(), 14));
}

void MasterSection::paint(juce::Graphics& g)
{
    g.setColour(colours::light.withAlpha(0.75f));
    g.setFont(fonts::bold(9.5f));
    g.drawText("OUT", getLocalBounds().removeFromLeft(30), juce::Justification::centredRight);
}

//============================================================================== the machines' looks

namespace
{
    Theme theme303()
    {
        return { "303", "BASS LINE", colours::silver, colours::ink, colours::inkDim, colours::ink,
                 juce::Colour(0xff1d1d1f), colours::light, true };
    }

    Theme theme101()
    {
        return { "101", "SYNTHESIZER", juce::Colour(0xff3d3f44), juce::Colour(0xffe6e6e2), juce::Colour(0xff9a9ca0),
                 juce::Colour(0xffe6e6e2), juce::Colour(0xff1c1d20), juce::Colour(0xfff0a030) };
    }

    Theme theme808()
    {
        return { "808", "RHYTHM COMPOSER", juce::Colour(0xff383634), colours::cream, colours::cream.withAlpha(0.7f),
                 colours::stepOrange, juce::Colour(0xff121212), colours::stepOrange };
    }

    const juce::Colour orange909 { 0xffe2571e };

    Theme theme909()
    {
        return { "909", "RHYTHM COMPOSER", juce::Colour(0xffc9cac5), juce::Colour(0xff1c1c1c), juce::Colour(0xff55575a),
                 orange909, juce::Colour(0xff2a2a2a), colours::light, true };
    }

    Theme theme950()
    {
        return { "950", "SAMPLER", juce::Colour(0xffcfcabd), juce::Colour(0xff222222), juce::Colour(0xff5c5a55),
                 juce::Colour(0xffc8281e), juce::Colour(0xff2b2b2b), colours::light };
    }

    Theme theme7()
    {
        return { "dx7", "DIGITAL FM SYNTHESIZER", juce::Colour(0xff2b2622), juce::Colour(0xffeadfd2), juce::Colour(0xff9a8b7d),
                 juce::Colour(0xff4cc3b0), juce::Colour(0xff161312), juce::Colour(0xffc8553d) };
    }

    Theme theme106()
    {
        return { "106", "POLYPHONIC SYNTHESIZER", juce::Colour(0xff2c2c2e), juce::Colour(0xffe9e7e1), juce::Colour(0xff8c8a85),
                 juce::Colour(0xffe0562c), juce::Colour(0xff151515), juce::Colour(0xffd23a2a) };
    }

    // a machine's second, as its first looks, its name numbered
    Theme second(Theme t)
    {
        t.name << " 2";
        return t;
    }

    std::vector<MonoRack::Row> layout303() { return { { { "", 8 } } }; }

    std::vector<MonoRack::Row> layout101()
    {
        return {
            { { "MODULATOR", 3 }, { "VCO", 4 }, { "SOURCE MIXER", 5 }, { "PORTAMENTO", 2 } },
            { { "VCF", 5 }, { "VCA  /  ENV", 6 }, { "OUTPUT", 3 } },
        };
    }

    std::vector<DrumRack::ColumnSpec> layout808()
    {
        return {
            { "ACCENT",  { "accent" } },
            { "BASS\nDRUM", { "bdLevel", "bdTone", "bdDecay" } },
            { "SNARE\nDRUM", { "sdLevel", "sdTone", "sdSnappy" } },
            { "LOW TOM\nLOW CONGA", { "ltLevel", "ltTuning" } },
            { "MID TOM\nMID CONGA", { "mtLevel", "mtTuning" } },
            { "HI TOM\nHI CONGA", { "htLevel", "htTuning" } },
            { "RIM SHOT\nCLAVES", { "rsLevel" } },
            { "HAND CLAP\nMARACAS", { "cpLevel" } },
            { "COW\nBELL", { "cbLevel" } },
            { "CYMBAL", { "cyLevel", "cyTone", "cyDecay" } },
            { "OPEN\nHIHAT", { "ohLevel", "ohDecay" } },
            { "CLSD\nHIHAT", { "chLevel" } },
            { "MASTER", { "volume" } },
        };
    }

    std::vector<DrumRack::ColumnSpec> layout909()
    {
        return {
            { "ACCENT",  { "accent" } },
            { "BASS\nDRUM", { "bdLevel", "bdTune", "bdAttack", "bdDecay" } },
            { "SNARE\nDRUM", { "sdLevel", "sdTune", "sdTone", "sdSnappy" } },
            { "LOW\nTOM", { "ltLevel", "ltTune", "ltDecay" } },
            { "MID\nTOM", { "mtLevel", "mtTune", "mtDecay" } },
            { "HI\nTOM", { "htLevel", "htTune", "htDecay" } },
            { "RIM SHOT\nHAND CLAP", { "rsLevel", "cpLevel" } },
            { "HI HAT", { "hhLevel", "chDecay", "ohDecay" } },
            { "CRASH", { "crLevel", "crTune" } },
            { "RIDE", { "rdLevel", "rdTune" } },
            { "MASTER", { "volume" } },
        };
    }

    template <class Info, size_t N>
    std::vector<DrumRack::VoiceSpec> voicesOf(int count, Info info, const std::array<int, N>& columns)
    {
        std::vector<DrumRack::VoiceSpec> v;
        jassert((size_t) count == columns.size());
        for (int i = 0; i < count; ++i) v.push_back({ info(i).code, info(i).name, columns[(size_t) i] });
        return v;
    }

    const std::array<int, tr808::Voice::count> columns808 { 1, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 9, 10, 11 };
    const std::array<int, tr909::Voice::count> columns909 { 1, 2, 3, 4, 5, 6, 6, 7, 7, 8, 9 };

    juce::Colour face808(int step)
    {
        static const juce::Colour faces[] = { colours::stepRed, colours::stepOrange, colours::stepYellow, colours::stepWhite };
        return faces[(step / 4) % 4];
    }

    DrumRack::Palette palette808()
    {
        return { face808, colours::ink, juce::Colour(0xff111113), colours::cream,
                 [] (int c, int n) { return c == 0 || c == n - 1 ? colours::metal : face808((c - 1) * 16 / (n - 2)); },
                 colours::ink, colours::ledBlue, colours::ledOff, colours::light };
    }

    DrumRack::Palette palette909()
    {
        return { [] (int step) { return (step / 4) % 2 == 0 ? juce::Colour(0xffeeeee9) : juce::Colour(0xffd9d9d3); },
                 colours::ink, juce::Colour(0xff2a2a2c), colours::light,
                 [] (int c, int n) { return c == 0 || c == n - 1 ? juce::Colour(0xffa3a39e) : orange909; },
                 juce::Colours::white, colours::ledRed, colours::ledOff, orange909 };
    }

    constexpr int gap = 8;
}

//============================================================================== RackView

void RackView::mouseDown(const juce::MouseEvent& event)
{
    eachUnit([&] (auto& unit, int machine)
    {
        if (event.eventComponent == &unit || unit.isParentOf(event.eventComponent)) selected = machine;
    });
}

bool RackView::copySelectedPattern(bool paste)
{
    if (selected < 0 || selected >= Rack::channels || ! processor.rack.channel[selected].inRack.load()) return false;
    bool handled = false;
    eachUnit([&] (auto& unit, int machine)
    {
        if (machine != selected) return;
        if (paste) unit.patternPanel().pasteSelected();
        else       unit.patternPanel().copySelected();
        handled = true;
    });
    return handled;
}

void RackView::selectAutomation(int owner, int param, bool clear)
{
    if (owner < 0 || owner >= Rack::channels || param < 0) return;
    const auto id = processor.rack.paramId(owner, param);
    eachUnit([&] (auto& unit, int machine)
    {
        if (machine == owner) unit.selectAutomationParameter(id, clear);
    });
    selected = owner;
    refresh();
}

bool RackView::hasAutomation(int owner, int param) const
{
    bool result = false;
    const auto id = processor.rack.paramId(owner, param);
    eachUnit([&] (auto& unit, int machine) { if (machine == owner) result = unit.hasAutomation(id); });
    return result;
}

RackView::RackView(RebirthProcessor& p)
    : processor(p),
      synth303(p.rack.synth303, p.rack.channel[Rack::M303], [&p] { return p.rack.playing.load(); },
            theme303(), layout303(), true, scaleFor(p, Rack::M303), p.rack, Rack::M303),
      synth101(p.rack.synth101, p.rack.channel[Rack::M101], [&p] { return p.rack.playing.load(); },
            theme101(), layout101(), false, scaleFor(p, Rack::M101), p.rack, Rack::M101),
      drum808(p.rack.drum808, p.rack.channel[Rack::M808], [&p] { return p.rack.playing.load(); },
            theme808(), layout808(), voicesOf(tr808::Voice::count, tr808::voiceInfo, columns808), palette808(), p.rack, Rack::M808),
      drum909(p.rack.drum909, p.rack.channel[Rack::M909], [&p] { return p.rack.playing.load(); },
            theme909(), layout909(), voicesOf(tr909::Voice::count, tr909::voiceInfo, columns909), palette909(), p.rack, Rack::M909),
      sampler950(p.rack.sampler950, p.rack.channel[Rack::M950], [&p] { return p.rack.playing.load(); }, theme950(), scaleFor(p, Rack::M950), p.rack, Rack::M950),
      synthDX7(p.rack.synthDX7, p.rack.channel[Rack::M7], [&p] { return p.rack.playing.load(); }, theme7(), scaleFor(p, Rack::M7), p.rack, Rack::M7),
      synth106(p.rack.synth106, p.rack.channel[Rack::M106], [&p] { return p.rack.playing.load(); }, theme106(), scaleFor(p, Rack::M106), p.rack, Rack::M106),
      synth303b(p.rack.synth303b, p.rack.channel[Rack::M303 + Rack::types], [&p] { return p.rack.playing.load(); },
             second(theme303()), layout303(), true, scaleFor(p, Rack::M303 + Rack::types), p.rack, Rack::M303 + Rack::types),
      synth101b(p.rack.synth101b, p.rack.channel[Rack::M101 + Rack::types], [&p] { return p.rack.playing.load(); },
             second(theme101()), layout101(), false, scaleFor(p, Rack::M101 + Rack::types), p.rack, Rack::M101 + Rack::types),
      drum808b(p.rack.drum808b, p.rack.channel[Rack::M808 + Rack::types], [&p] { return p.rack.playing.load(); },
             second(theme808()), layout808(), voicesOf(tr808::Voice::count, tr808::voiceInfo, columns808), palette808(), p.rack, Rack::M808 + Rack::types),
      drum909b(p.rack.drum909b, p.rack.channel[Rack::M909 + Rack::types], [&p] { return p.rack.playing.load(); },
             second(theme909()), layout909(), voicesOf(tr909::Voice::count, tr909::voiceInfo, columns909), palette909(), p.rack, Rack::M909 + Rack::types),
      sampler950b(p.rack.sampler950b, p.rack.channel[Rack::M950 + Rack::types], [&p] { return p.rack.playing.load(); }, second(theme950()), scaleFor(p, Rack::M950 + Rack::types), p.rack, Rack::M950 + Rack::types),
      synthDX7b(p.rack.synthDX7b, p.rack.channel[Rack::M7 + Rack::types], [&p] { return p.rack.playing.load(); }, second(theme7()), scaleFor(p, Rack::M7 + Rack::types), p.rack, Rack::M7 + Rack::types),
      synth106b(p.rack.synth106b, p.rack.channel[Rack::M106 + Rack::types], [&p] { return p.rack.playing.load(); }, second(theme106()), scaleFor(p, Rack::M106 + Rack::types), p.rack, Rack::M106 + Rack::types)
{
    for (auto* u : units()) addAndMakeVisible(u);
    addMouseListener(this, true);

    // the melodic machines' step rolls fold away, and the drum machines' knobs
    eachUnit([this] (auto& u, int) { u.onFold = [this] { folded(); }; });

    // a × on each, over its face, to take it out
    for (int m = 0; m < Rack::channels; ++m)
    {
        removers[m].setTooltip(juce::String("Take the ") + machineName(m) + " out of the rack. Its patterns and knobs "
                               "are kept: + INSTRUMENT puts it back as it was.");
        removers[m].onPress = [this, m] { remove(m); };
        addChildComponent(removers[m]);
    }

    // MIDI: a mixer strip's name plate, clicked, picks its machine for the keyboard, and is lit
    // while it is the one - the strip knows its channel, and the channel says which machine
    auto machineOf = [this] (const Channel& c) { return (int) (&c - processor.rack.channel); };
    MixerStrip::isMidi = [this, machineOf] (const Channel& c) { return processor.rack.midiMachine.load() == machineOf(c); };
    MixerStrip::pickMidi = [this, machineOf] (const Channel& c)
    {
        auto& midi = processor.rack.midiMachine;
        midi = midi.load() == machineOf(c) ? -1 : machineOf(c);
    };
    MixerStrip::isMuted = [this, machineOf] (const Channel& c) { return processor.trackMuted(machineOf(c)); };
    MixerStrip::isSoloed = [this, machineOf] (const Channel& c) { return processor.trackSoloed(machineOf(c)); };
    MixerStrip::setMuted = [this, machineOf] (const Channel& c, bool on) { processor.setTrackMuted(machineOf(c), on); };
    MixerStrip::setSoloed = [this, machineOf] (const Channel& c, bool on) { processor.toggleTrackSolo(machineOf(c), on); };
}

void RemoveButton::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    const bool over = isMouseOver();
    g.setColour(juce::Colours::black.withAlpha(over ? 0.55f : 0.3f));
    g.fillEllipse(r);
    g.setColour(over ? colours::ledRed : colours::light.withAlpha(0.8f));
    const auto x = r.reduced(r.getWidth() * 0.3f);
    g.drawLine(x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.6f);
    g.drawLine(x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.6f);
}

void RackView::remove(int machine)
{
    int in = 0;
    for (int m = 0; m < Rack::channels; ++m) in += processor.rack.channel[m].inRack.load() ? 1 : 0;
    if (in <= 1) return;   // the last one stays

    processor.setMachinePresent(machine, false);
    refresh();
    if (onMachinesChanged) onMachinesChanged();
}

void RackView::folded()
{
    eachUnit([this] (auto& u, int m) { processor.folded[(size_t) m] = u.isFolded(); });
    if (onHeightChanged) onHeightChanged();
}

int RackView::unitTop(int machine)
{
    const auto all = units();
    return all[(size_t) juce::jlimit(0, (int) all.size() - 1, machine)]->getY();
}

void RackView::flash(int machine)
{
    selected = machine;
    flashing = machine;
    flashTicks = 30;   // a second, at the panel's 30 a second
    repaint();
}

void RackView::paintOverChildren(juce::Graphics& g)
{
    if (flashing < 0 || flashTicks <= 0) return;

    const auto r = units()[(size_t) flashing]->getBounds().toFloat().expanded(3.0f);
    g.setColour(colours::ledGreen.withAlpha(0.9f * (float) flashTicks / 30.0f));
    g.drawRoundedRectangle(r, 5.0f, 3.0f);
}

int RackView::preferredHeight() const
{
    // the machines in the rack, each with a gap under it
    int h = gap;
    eachUnit([this, &h] (const auto& u, int m)
    {
        if (processor.rack.channel[m].inRack.load()) h += u.preferredHeight() + gap;
    });
    return h;
}

void RackView::tick(bool blinkPhase)
{
    eachUnit([this, blinkPhase] (auto& u, int m) { if (processor.rack.channel[m].inRack.load()) u.tick(blinkPhase); });
    if (flashTicks > 0 && --flashTicks >= 0) repaint();
}

void RackView::follow()
{
    eachUnit([this] (auto& u, int m) { if (processor.rack.channel[m].inRack.load()) u.follow(); });
}

void RackView::refresh()
{
    eachUnit([this] (auto& u, int m)
    {
        u.refresh();
        u.setFolded(processor.folded[(size_t) m]);
        u.setVisible(processor.rack.channel[m].inRack.load());   // only the machines in the rack
    });
    resized();
}

void RackView::resized()
{
    // in the rack's order, each machine's second under its first
    int heights[Rack::channels] {};
    eachUnit([&heights] (auto& u, int m) { heights[m] = u.preferredHeight(); });

    int in = 0;
    for (int m = 0; m < Rack::channels; ++m) in += processor.rack.channel[m].inRack.load() ? 1 : 0;

    auto r = getLocalBounds();
    r.removeFromTop(gap);
    const auto all = units();
    for (int i = 0; i < Rack::channels; ++i)
    {
        const int m = Rack::inOrder(i);
        const bool shown = processor.rack.channel[m].inRack.load();
        removers[m].setVisible(shown && in > 1);   // the last one can't be taken out
        if (! shown) continue;                     // out of the rack
        const auto unit = r.removeFromTop(heights[m]);
        all[(size_t) m]->setBounds(unit);
        r.removeFromTop(gap);

        // the ×: the top right of the face, clear of the mixer strip beside it
        removers[m].setBounds(unit.getRight() - 84 - 6 - 26, unit.getY() + 6, 20, 20);
        removers[m].toFront(false);
    }
}

void RackView::paint(juce::Graphics& g)
{
    g.fillAll(colours::rail);
}

//============================================================================== MainPanel

MainPanel::MainPanel(RebirthProcessor& p)
    : processor(p), transport(p), effects(p.rack), rack(p), arrangeView(p), masterSection(p)
{
    setLookAndFeel(&look);
    setWantsKeyboardFocus(true);
    PatternPanel::songPlaying = [&p] { return p.rack.playing.load() && p.rack.playingNow() == Mode::Song; };
    ControlHooks::moved = [&p] (const void* table, int i, float v) { p.controlMoved(table, i, v); };
    ControlHooks::held = [&p] (const void* table, int i, bool h) { p.controlHeld(table, i, h); };
    auto rackAddress = [this, &p](const void* table, int i, int& owner, int& param)
    {
        if (!p.controlAddress(table, i, owner, param)) return false;
        if (owner != Rack::FX) return true;
        const auto id = p.rack.paramId(owner, param);
        if (id.rfind("send", 0) != 0) return false;
        int selected = rack.selectedMachine();
        if (selected < 0 || (Rack::typeOf(selected) != Rack::M808 && Rack::typeOf(selected) != Rack::M909))
            selected = effects.selectedDrum();
        if (!p.rack.channel[selected].inRack) return false;
        param = p.rack.paramIndex(selected, id);
        owner = selected;
        return param >= 0;
    };
    ControlHooks::selected = [this, rackAddress] (const void* table, int i, bool clear)
    {
        int owner = -1, param = -1;
        if (rackAddress(table, i, owner, param)) rack.selectAutomation(owner, param, clear);
    };
    ControlHooks::automated = [this, rackAddress] (const void* table, int i)
    {
        int owner = -1, param = -1;
        return rackAddress(table, i, owner, param) && rack.hasAutomation(owner, param);
    };

    transport.onNew = [this]
    {
        using Fresh = RebirthProcessor::Fresh;
        enum { cancel, empty };
        auto* ask = new juce::AlertWindow("New Project", {}, juce::MessageBoxIconType::NoIcon, this);
        ask->addButton("Empty Rack", empty);
        ask->addButton("Cancel", cancel, juce::KeyPress(juce::KeyPress::escapeKey));
        ask->enterModalState(true, juce::ModalCallbackFunction::create([this] (int choice)
        {
            if (choice == cancel) return;
            processor.rack.playing = false;
            processor.startAfresh(Fresh::Empty);
            processor.rackFile = juce::File();   // a new rack, not saved anywhere yet
        }), true);
    };
    machines.setTooltip("Add an instrument to the rack - or a second of one already in. The × on an instrument's panel "
                        "takes it out again; one left out costs no CPU.");
    machines.setShowsLed(false);
    addAndMakeVisible(machines);
    machines.onPress = [this]
    {
        // the seven kinds: picking one puts in its first, or its second if the first is in
        static const char* const what[Rack::types] = { "bass line", "synthesizer", "rhythm composer", "rhythm composer",
                                                       "sampler", "digital FM synthesizer", "polyphonic synthesizer" };
        juce::PopupMenu m;
        m.addSectionHeader("Add to the rack");
        for (int t = 0; t < Rack::types; ++t)
        {
            const bool first = processor.rack.channel[t].inRack.load();
            const bool second = processor.rack.channel[t + Rack::types].inRack.load();
            const juce::String name = juce::String(machineName(t)) + "  -  " + what[t];
            m.addItem(t + 1, first && ! second ? name + "  (a second)" : name, ! (first && second));
        }
        juce::Component::SafePointer<MainPanel> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&machines),
            [safe] (int id)
            {
                if (safe == nullptr || id < 1 || id > Rack::types) return;
                const int t = id - 1;
                auto& ch = safe->processor.rack.channel;
                const int slot = ! ch[t].inRack.load() ? t : t + Rack::types;
                safe->processor.setMachinePresent(slot, true);
                safe->rack.refresh();
                safe->resized();
                safe->arrangeView.refresh();
                safe->showMachine(slot);   // there it is
            });
    };
    rack.onMachinesChanged = [this] { PatternPanel::closeOpenChainEditor(); resized(); arrangeView.refresh(); };
    transport.onLoad = [this] { loadFile(); };
    transport.onToStart = [this] { arrangeView.perform(shortcuts::Action::ToStart); };
    processor.onCloseRequested = [this] (std::function<void(bool)> quit) { askToSave(std::move(quit)); };
    transport.onSave = [this] { saveFile(); };
    addAndMakeVisible(transport);
    addAndMakeVisible(effects);

    viewport.setViewedComponent(&rack, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(12);
    viewport.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, colours::screw.withAlpha(0.7f));
    viewport.setSingleStepSizes(40, 40);
    addAndMakeVisible(viewport);
    addChildComponent(arrangeView);

    rack.onHeightChanged = [this] { resized(); };
    arrangeView.onShowMachine = [this] (int machine) { showMachine(machine); };
    arrangeView.onRemoveMachine = [this] (int machine) { rack.remove(machine); };
    arrangeView.onExport = [this] { exportFile(); };

    rackTab.setTooltip("The rack: the machines' panels, their patterns and the mixer (Tab toggles views).");
    arrangeTab.setTooltip("The Arrange window: the song, its tracks and parts (Tab toggles views).");
    rackTab.onPress = [this] { showView((int) RebirthProcessor::View::Rack); };
    arrangeTab.onPress = [this] { showView((int) RebirthProcessor::View::Arrange); };
    songMode.setTooltip("SONG MODE: the arrangement plays the machines. Off, as in ReBirth's PATTERN mode, "
                        "they play their patterns. Changed while playing, it waits for the bar.");
    songMode.onPress = [this]
    {
        auto& mode = processor.rack.mode;
        mode = mode.load() == Mode::Song ? Mode::Pattern : Mode::Song;
    };
    for (auto* t : { &rackTab, &arrangeTab, &songMode })
    {
        t->setLedColour(colours::ledGreen);
        addAndMakeVisible(*t);
    }

    songPosition.setTooltip("Where the song is, in bars, beats and ticks: how far a take has recorded, "
                            "where the song is playing, or the cursor.");
    addChildComponent(songPosition);
    addAndMakeVisible(masterSection);

    showView((int) processor.view);

    startTimerHz(30);
}

void MainPanel::showView(int v)
{
    const auto view = (RebirthProcessor::View) v;
    processor.view = view;
    const bool arranging = view == RebirthProcessor::View::Arrange;
    if (arranging) PatternPanel::closeOpenChainEditor();
    viewport.setVisible(! arranging);
    arrangeView.setVisible(arranging);
    songPosition.setVisible(! arranging);   // the Arrange window has its own
    rackTab.setLit(! arranging);
    arrangeTab.setLit(arranging);
    if (isShowing()) grabKeyboardFocus();
}

// From a track's RACK in the Arrange window: the rack, scrolled to that machine, which rings
// for a moment so the eye finds it.
void MainPanel::showMachine(int machine)
{
    showView((int) RebirthProcessor::View::Rack);
    viewport.setViewPosition(0, juce::jmax(0, rack.unitTop(machine) - gap));
    rack.flash(machine);
}

MainPanel::~MainPanel()
{
    PatternPanel::closeOpenChainEditor();
    processor.onCloseRequested = nullptr;
    MixerStrip::isMidi = nullptr;
    MixerStrip::pickMidi = nullptr;
    MixerStrip::isMuted = nullptr;
    MixerStrip::isSoloed = nullptr;
    MixerStrip::setMuted = nullptr;
    MixerStrip::setSoloed = nullptr;
    PatternPanel::songPlaying = nullptr;
    ControlHooks::moved = nullptr;
    ControlHooks::held = nullptr;
    ControlHooks::selected = nullptr;
    ControlHooks::automated = nullptr;
    setLookAndFeel(nullptr);
}

void MainPanel::timerCallback()
{
    updateKeyNudge();
    if (seenRackRevision != processor.song.rackHistoryRevision())
    {
        seenRackRevision = processor.song.rackHistoryRevision();
        rack.refresh();
        effects.refresh();
        resized();
        repaint();
    }
    if (processor.loadCount() != seenLoads)
    {
        seenLoads = processor.loadCount();
        refresh();
    }

    const bool blinkPhase = (++ticks / 8) % 2 == 0;
    transport.tick();
    masterSection.tick();
    effects.tick();

    // SONG MODE: lit when on; blinking while a change waits for the bar
    const bool playing = processor.rack.playing.load();
    const bool wanted = processor.rack.mode.load() == Mode::Song;
    const bool waiting = playing && wanted != (processor.rack.playingNow() == Mode::Song);
    songMode.setLit(waiting ? blinkPhase : wanted);

    if (arrangeView.isVisible()) arrangeView.tick();
    else                         rack.tick(blinkPhase);

    // the song playing, its automation turns the knobs: they follow, ten times a second
    if (playing && ticks % 3 == 0)
    {
        effects.follow();
        if (! arrangeView.isVisible()) rack.follow();
    }

    const double songAt = processor.rack.songPosition();
    songPosition.setText(arrange::position(songAt >= 0.0       ? songAt
                                           : processor.taking() ? (double) processor.takeReached()
                                                                : (double) processor.song.song().cursor));
}

void MainPanel::refresh()
{
    PatternPanel::closeOpenChainEditor();
    transport.refresh();
    masterSection.refresh();
    effects.refresh();
    rack.refresh();
    resized();   // the step rolls may have folded or unfolded with the load
    arrangeView.refresh();
    showView((int) processor.view);
}

bool MainPanel::keyPressed(const juce::KeyPress& key)
{
    if (! shortcuts::Map::permitsShortcuts(juce::Component::getCurrentlyFocusedComponent(), this)) return false;
    const int context = ! arrangeView.isVisible() ? shortcuts::Rack
                       : arrangeView.hasPartEditor() ? shortcuts::Editor : shortcuts::Arrange;
    return perform(processor.keyboardShortcuts.find(key, context));
}

bool MainPanel::perform(shortcuts::Action action)
{
    using A = shortcuts::Action;
    switch (action)
    {
        case A::TogglePlay:
            if (processor.rack.playing.load()) processor.rack.playing = false;
            else transport.start();
            return true;
        case A::Play: transport.start(); return true;
        case A::Stop: processor.rack.playing = false; return true;
        case A::Record: processor.rec(); return true;
        case A::CopyPattern: return rack.copySelectedPattern(false);
        case A::PastePattern: return rack.copySelectedPattern(true);
        case A::Undo:
            if (! arrangeView.isVisible()) return processor.song.undo();
            break;
        case A::Redo:
            if (! arrangeView.isVisible()) return processor.song.redo();
            break;
        case A::ToggleRackArrange:
            if (arrangeView.isVisible() && arrangeView.hasPartEditor()) arrangeView.closeEditor();
            else showView((int) (arrangeView.isVisible() ? RebirthProcessor::View::Rack : RebirthProcessor::View::Arrange));
            return true;
        case A::Drag:
        case A::Push: updateKeyNudge(); return true;
        default: break;
    }
    if (action >= A::Pattern1 && action <= A::BankD)
    {
        const int machine = arrangeView.isVisible() ? arrangeView.selectedMachine() : rack.selectedMachine();
        if (machine < 0 || machine >= Rack::channels || ! processor.rack.channel[machine].inRack.load()) return false;
        auto& track = processor.rack.track(machine);
        if (action <= A::Pattern8)
            PatternPanel::chooseNumber(track, processor.rack.channel[machine], processor.rack.playing.load(),
                                       processor.rack.playingNow() == Mode::Song && processor.rack.playing.load(),
                                       (int) action - (int) A::Pattern1);
        else PatternPanel::chooseBank(track, processor.rack.playing.load(), (int) action - (int) A::BankA);
        rack.refresh();
        return true;
    }
    return arrangeView.isVisible() && arrangeView.perform(action);
}

void MainPanel::updateKeyNudge()
{
    const bool allowed = shortcuts::Map::permitsShortcuts(juce::Component::getCurrentlyFocusedComponent(), this)
                         && juce::Process::isForegroundProcess();
    const bool left = allowed && processor.keyboardShortcuts.isDown(shortcuts::Action::Drag);
    const bool right = allowed && processor.keyboardShortcuts.isDown(shortcuts::Action::Push);
    transport.setKeyNudge((right ? 1 : 0) - (left ? 1 : 0));
}

bool MainPanel::keyStateChanged(bool)
{
    updateKeyNudge();
    return false;
}

// a key let go in another window would never be seen going up
void MainPanel::focusLost(FocusChangeType) { transport.setKeyNudge(0); }

static juce::File racksFolder()
{
    auto f = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("MzDebirth");
    f.createDirectory();
    return f;
}

// the rack to a file, which is then the rack's; false, and said so, if it couldn't be written
bool MainPanel::writeRack(const juce::File& file)
{
    if (auto xml = processor.save().createXml(); xml == nullptr || ! xml->writeTo(file))
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Not saved",
                                               "Could not write " + file.getFullPathName());
        return false;
    }
    processor.rackFile = file;
    processor.markSaved();
    return true;
}

// SAVE: always asks where, so it is SAVE AS too. done, if given, hears whether it was saved.
void MainPanel::saveFile(std::function<void(bool)> done)
{
    const auto start = processor.rackFile != juce::File() ? processor.rackFile : racksFolder();
    chooser = std::make_unique<juce::FileChooser>("Save the rack", start, juce::String("*") + fileSuffix);
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting,
        [this, done] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            const bool saved = file != juce::File() && writeRack(file.withFileExtension(fileSuffix));
            if (done) done(saved);
        });
}

//
// The window closing. Nothing changed since the rack was saved, loaded or started afresh: it
// just closes. Otherwise it asks - SAVE, to the rack's own file if it has one, or where you
// say; DON'T SAVE, and next time it opens as it was last saved; or CANCEL, and it stays open.
//
void MainPanel::askToSave(std::function<void(bool keep)> quit)
{
    if (! processor.hasUnsavedChanges()) { quit(true); return; }

    const auto name = processor.rackFile != juce::File() ? processor.rackFile.getFileNameWithoutExtension() : juce::String("the rack");
    juce::Component::SafePointer<MainPanel> safe(this);
    juce::AlertWindow::showYesNoCancelBox(juce::MessageBoxIconType::QuestionIcon, "Save before closing?",
        "There are changes to " + name + " that haven't been saved. Save them before closing?",
        "Save", "Don't save", "Cancel", this,
        juce::ModalCallbackFunction::create([safe, quit] (int choice)
        {
            if (safe == nullptr || choice == 0) return;              // CANCEL: stay open
            if (choice == 2) { quit(false); return; }                // DON'T SAVE
            auto& p = safe->processor;
            if (p.rackFile.existsAsFile())
            {
                if (safe->writeRack(p.rackFile)) quit(true);
                return;
            }
            safe->saveFile([quit] (bool saved) { if (saved) quit(true); });   // where, the first time
        }));
}

namespace
{
    //
    // EXPORT, on a thread of its own with a progress window: the song played on a copy of
    // the rack - patterns, knobs, disk and all - into a temporary file, which takes the
    // chosen one's place only once it is whole. Cancelled, nothing is left behind.
    //
    class ExportJob final : public juce::ThreadWithProgressWindow
    {
    public:
        ExportJob(RebirthProcessor& from, const juce::File& f)
            : ThreadWithProgressWindow("Exporting " + f.getFileName(), true, true), file(f)
        {
            copy = std::make_unique<RebirthProcessor>();
            copy->load(from.save());
            copy->prepareSongPatches();
            copy->prepareToPlay(rate, 512);
            copy->rack.sampler950.service();   // the samplers' programmes, handed over
            copy->rack.sampler950b.service();
        }

        void run() override
        {
            temp = std::make_unique<juce::TemporaryFile>(file);
            std::unique_ptr<juce::AudioFormat> format;
            if (file.hasFileExtension("flac")) format = std::make_unique<juce::FlacAudioFormat>();
            else                               format = std::make_unique<juce::WavAudioFormat>();

            std::unique_ptr<juce::OutputStream> out = temp->getFile().createOutputStream();
            if (out == nullptr) { error = "Could not write " + temp->getFile().getFullPathName(); return; }

            auto writer = format->createWriterFor(out, juce::AudioFormatWriterOptions()
                                                           .withSampleRate(rate)
                                                           .withNumChannels(2)
                                                           .withBitsPerSample(24));
            if (writer == nullptr) { error = "Could not make a " + format->getFormatName() + " file."; return; }

            setStatusMessage("Rendering the song...");
            finished = rebirth1000::bounce(copy->rack, copy->song.song(), rate, tail,
                [&] (const float* l, const float* r, int n, double done)
                {
                    const float* channels[] = { l, r };
                    if (! writer->writeFromFloatArrays(channels, 2, n)) { error = "Could not write the file."; return false; }
                    setProgress(done);
                    return ! threadShouldExit();
                });
            writer.reset();   // flushed and closed, before it is moved into place

            if (finished && error.isEmpty() && ! temp->overwriteTargetFileWithTemporary())
                error = "Could not write " + file.getFullPathName();
        }

        void threadComplete(bool cancelled) override
        {
            if (! cancelled && ! error.isEmpty())
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Not exported", error);
            delete this;
        }

    private:
        static constexpr double rate = 48000.0, tail = 4.0;
        juce::File file;
        std::unique_ptr<RebirthProcessor> copy;
        std::unique_ptr<juce::TemporaryFile> temp;
        juce::String error;
        bool finished = false;
    };
}

void MainPanel::exportFile()
{
    chooser = std::make_unique<juce::FileChooser>("Export the song", racksFolder().getChildFile("Song.wav"), "*.wav;*.flac");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting,
        [this] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == juce::File()) return;
            if (! file.hasFileExtension("wav;flac")) file = file.withFileExtension("wav");
            (new ExportJob(processor, file))->launchThread();
        });
}

void MainPanel::loadFile()
{
    chooser = std::make_unique<juce::FileChooser>("Load a rack", racksFolder(), juce::String("*") + fileSuffix);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file == juce::File()) return;

            const auto xml = juce::XmlDocument::parse(file);
            const auto tree = xml != nullptr ? juce::ValueTree::fromXml(*xml) : juce::ValueTree();
            if (! tree.hasType("MzDebirth"))
            {
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Not loaded",
                                                       file.getFileName() + " is not a Rebirth1000 rack.");
                return;
            }
            processor.load(tree);
            processor.rackFile = file;
        });
}

void MainPanel::resized()
{
    auto r = getLocalBounds().withTrimmedLeft(cheek).withTrimmedRight(cheek);
    r.removeFromTop(gap);
    transport.setBounds(r.removeFromTop(transportHeight));
    r.removeFromTop(gap);
    effects.setBounds(r.removeFromTop(effectsHeight));
    r.removeFromTop(gap);

    auto tabs = r.removeFromTop(tabHeight);
    rackTab.setBounds(tabs.removeFromLeft(110));
    tabs.removeFromLeft(4);
    arrangeTab.setBounds(tabs.removeFromLeft(110));
    tabs.removeFromLeft(4);
    machines.setBounds(tabs.removeFromLeft(126));
    songMode.setBounds(tabs.removeFromRight(120));
    tabs.removeFromRight(6);
    songPosition.setBounds(tabs.removeFromRight(130));
    tabs.removeFromRight(12);
    masterSection.setBounds(tabs.removeFromRight(250));
    r.removeFromTop(gap);

    viewport.setBounds(r);
    rack.setSize(r.getWidth() - viewport.getScrollBarThickness() - 4, rack.preferredHeight());
    arrangeView.setBounds(r.withTrimmedBottom(gap));
}

void MainPanel::paint(juce::Graphics& g)
{
    g.fillAll(colours::rail);

    // the wooden cheeks, with a grain
    juce::Random grain(338);
    for (auto side : { getLocalBounds().removeFromLeft(cheek), getLocalBounds().removeFromRight(cheek) })
    {
        g.setColour(colours::wood);
        g.fillRect(side);
        for (int i = 0; i < 24; ++i)
        {
            g.setColour(colours::woodGrain.withAlpha(0.4f + 0.4f * grain.nextFloat()));
            const float x = (float) side.getX() + grain.nextFloat() * (float) cheek;
            g.drawLine(x, 0.0f, x + grain.nextFloat() * 4.0f - 2.0f, (float) getHeight(), 0.6f + grain.nextFloat());
        }
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.drawRect(side);
    }

    // Share each six-pixel inter-panel gap between the two frames and a rail gutter.
    for (const auto group : { EffectsBar::Group::masterLeft, EffectsBar::Group::send, EffectsBar::Group::masterRight })
    {
        const auto panels = getLocalArea(&effects, effects.panelBounds(group));
        if (panels.isEmpty()) continue;
        const auto housing = panels.expanded(2, 4).withTop(panels.getY() - gap);
        const bool isSend = group == EffectsBar::Group::send;
        g.setColour(isSend ? juce::Colours::black : juce::Colour(0xff101b2d));
        g.fillRoundedRectangle(housing.toFloat(), 5.f);
        if (isSend)
        {
            g.setFont(fonts::bold(8.f));
            g.setColour(colours::light);
            g.drawText("SEND FX", housing.withBottom(panels.getY()), juce::Justification::centred);
        }
    }

    // a screw at each end of the transport
    for (int x : { cheek / 2, getWidth() - cheek / 2 })
    {
        const auto s = juce::Rectangle<float>(8.0f, 8.0f).withCentre({ (float) x, (float) transport.getY() + 12.0f });
        g.setColour(colours::screw);
        g.fillEllipse(s);
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.drawLine(s.getX() + 1.5f, s.getCentreY(), s.getRight() - 1.5f, s.getCentreY(), 1.2f);
    }
}

//============================================================================== RebirthEditor

RebirthEditor::RebirthEditor(RebirthProcessor& p)
    : AudioProcessorEditor(&p), owner(p), panel(p)
{
    tooltips.setLookAndFeel(&panel.getLook());
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, MainPanel::designWidth, MainPanel::designHeight);

    //
    // The width scales the panel, as it always has; the height is free. A taller window is a
    // taller panel - more of the rack, or of the song, to see at once - rather than a bigger
    // one. Never under 800, where the rack would be left a sliver.
    //
    // Read before the limits go on: setting them resizes the window to fit them, and resized()
    // would write that over the size the app was left at.
    const int w = p.windowWidth > 0 ? p.windowWidth : MainPanel::designWidth;
    const int h = p.windowHeight > 0 ? p.windowHeight : MainPanel::designHeight;

    setResizable(true, true);
    setResizeLimits(MainPanel::designWidth / 2, minHeight, 32768, 32768);
    setSize(juce::jlimit(MainPanel::designWidth / 2, MainPanel::designWidth * 2, w), juce::jmax(minHeight, h));
}

void RebirthEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::rail);
}

void RebirthEditor::resized()
{
    // scaled to the width; as tall, at that scale, as the window is
    const float scale = (float) getWidth() / (float) MainPanel::designWidth;
    panel.setBounds(0, 0, MainPanel::designWidth, juce::roundToInt((float) getHeight() / scale));
    panel.setTransform(juce::AffineTransform::scale(scale));

    if (auto* window = findParentComponentOfClass<juce::ResizableWindow>(); window && window->isFullScreen()) return;
    owner.windowWidth = getWidth();
    owner.windowHeight = getHeight();
}
