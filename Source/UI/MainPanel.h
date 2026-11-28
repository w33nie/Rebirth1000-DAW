// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Arrange/ArrangeView.h"
#include "DrumRack.h"
#include "EffectsBar.h"
#include "MonoRack.h"
#include "FmRack.h"
#include "JunoRack.h"
#include "SamplerRack.h"
#include "ScaleSelector.h"
#include "Processor.h"

//
// Along the top: PLAY, STOP and REC, the tempo with DRAG and PUSH beside it, the shuffle, the
// master level, and the files. The space bar plays and stops too, and the left and right
// arrow keys drag and push while they are held.
//
class TransportBar final : public juce::Component
{
public:
    explicit TransportBar(RebirthProcessor&);

    void tick();
    void refresh();

    // PLAY, from the button or the space bar: with REC on, a take from the song cursor
    void start();

    // the arrow keys' share of the nudge: -1 left held, +1 right, 0 neither or both
    void setKeyNudge(int dir);

    std::function<void()> onNew, onLoad, onSave, onToStart;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void nudge();

    RebirthProcessor& processor;

    Pad toStart { "|<" }, play { "PLAY" }, stop { "STOP" }, rec { "REC" };
    ScaleSelector scaleSelector;
    LedNumber tempo;
    Pad drag, push;
    int padNudge = 0, keyNudge = 0;
    Knob shuffle, master;
    Pad fresh { "NEW" }, open { "LOAD" }, save { "SAVE" };
};

//
// The × at the top of a machine's panel: takes it out of the rack, its patterns and knobs
// kept for when it comes back.
//
class RemoveButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onPress;

    void paint(juce::Graphics&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { repaint(); }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains(e.getPosition()) && onPress) onPress();
    }
};

//
// The machines, one above another, between wooden cheeks - taller than the window, so it
// scrolls under the transport.
//
class RackView final : public juce::Component
{
public:
    explicit RackView(RebirthProcessor&);

    void tick(bool blinkPhase);
    void refresh();
    void follow();   // every machine's knobs and switches read back, as automation moves them
    int preferredHeight() const;

    // where a machine's unit begins, to scroll to; and a moment's ring round it, to find it by
    int unitTop(int machine);
    void flash(int machine);
    int selectedMachine() const { return selected; }
    bool copySelectedPattern(bool paste);
    void selectAutomation(int owner, int param, bool clear);
    bool hasAutomation(int owner, int param) const;
    void remove(int machine);
    void mouseDown(const juce::MouseEvent&) override;

    // a step roll folded or unfolded: the rack is a different height
    std::function<void()> onHeightChanged;

    // a machine taken out by its ×: the rack and the tracks are different
    std::function<void()> onMachinesChanged;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    void folded();

    RebirthProcessor& processor;
    int flashing = -1, flashTicks = 0;
    int selected = -1;
    RemoveButton removers[rebirth1000::Rack::channels];

    // a panel for every slot: the first of each machine, then the second
    MonoRack synth303, synth101;
    DrumRack drum808, drum909;
    SamplerRack sampler950;
    FmRack synthDX7;
    JunoRack synth106;
    MonoRack synth303b, synth101b;
    DrumRack drum808b, drum909b;
    SamplerRack sampler950b;
    FmRack synthDX7b;
    JunoRack synth106b;

    std::vector<juce::Component*> units()
    {
        return { &synth303, &synth101, &drum808, &drum909, &sampler950, &synthDX7, &synth106,
                 &synth303b, &synth101b, &drum808b, &drum909b, &sampler950b, &synthDX7b, &synth106b };
    }

    // f with each slot's panel, as its own type, and the slot
    template <class F>
    void eachUnit(F&& f)
    {
        f(synth303, 0); f(synth101, 1); f(drum808, 2); f(drum909, 3); f(sampler950, 4); f(synthDX7, 5); f(synth106, 6);
        f(synth303b, 7); f(synth101b, 8); f(drum808b, 9); f(drum909b, 10); f(sampler950b, 11); f(synthDX7b, 12); f(synth106b, 13);
    }
    template <class F>
    void eachUnit(F&& f) const { const_cast<RackView*>(this)->eachUnit(std::forward<F>(f)); }
};

//
// The master's meter, and LIMIT, beside the tabs where both views see them: what the rack
// puts out, left and right, after the MASTER and LIMIT. LIMIT's light is green while it is
// on and doing nothing, and orange while it is taking something off - held a moment, so a
// single peak is seen.
//
class MasterSection final : public juce::Component
{
public:
    explicit MasterSection(RebirthProcessor&);

    void tick();      // from the panel's timer
    void refresh();   // after a load

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    RebirthProcessor& processor;
    LevelMeter meter;
    Pad limit { "LIMIT" };
    int limitIndex = -1;
    int limitingFor = 0;   // ticks left to show a reduction
};

//
// The whole window, at one design size: the transport, the effects units, and under them
// either the rack, scrolling, or the Arrange window - RACK and ARRANGE, toggled by Tab.
//
class MainPanel final : public juce::Component, private juce::Timer
{
public:
    explicit MainPanel(RebirthProcessor&);
    ~MainPanel() override;

    static constexpr int designWidth = 1280;
    static constexpr int designHeight = 860;
    static constexpr int cheek = 18;          // the wooden ends

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool isKeyDown) override;
    void focusLost(FocusChangeType) override;

    Look& getLook() { return look; }

private:
    void timerCallback() override;
    void refresh();
    void saveFile(std::function<void(bool saved)> done = {});
    bool writeRack(const juce::File&);
    void askToSave(std::function<void(bool keep)> quit);
    void loadFile();
    void exportFile();
    void showView(int view);   // View::Rack or View::Arrange
    void showMachine(int machine);
    void updateKeyNudge();
    bool perform(shortcuts::Action);

    RebirthProcessor& processor;
    Look look;

    TransportBar transport;
    EffectsBar effects;
    RackView rack;
    juce::Viewport viewport;
    arrange::ArrangeView arrangeView;
    Pad rackTab { "RACK" }, arrangeTab { "ARRANGE" }, songMode { "SONG MODE" };
    Pad machines { "+ INSTRUMENT" };   // a machine into the rack

    // in the rack, where the song is: a take's progress, the song playing, or the cursor
    arrange::LedText songPosition;
    MasterSection masterSection;

    // This version, and where to find the next: the project's page, between the tabs.

    std::unique_ptr<juce::FileChooser> chooser;
    int seenRackRevision = 0;
    int seenLoads = -1;
    int ticks = 0;
};

class RebirthEditor final : public juce::AudioProcessorEditor
{
public:
    explicit RebirthEditor(RebirthProcessor&);

    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int minHeight = 800;   // the window's, in pixels

private:
    RebirthProcessor& owner;
    MainPanel panel;
    juce::TooltipWindow tooltips { this, 700 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RebirthEditor)
};
