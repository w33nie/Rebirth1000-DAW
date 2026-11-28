// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once
#include <map>

#include <juce_audio_utils/juce_audio_utils.h>

#include "Core/Rack.h"
#include "Core/Recorder.h"
#include "Core/Scale.h"
#include "UI/KeyboardShortcuts.h"

#include <array>

//
// The rack, as a JUCE processor - built only as a standalone app for now. It has no
// parameters for a host to see: the panel talks to the rack directly, and the whole of it,
// patterns and all, is saved as one tree.
//
class RebirthProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    RebirthProcessor();
    shortcuts::Map keyboardShortcuts;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Rebirth1000"; }
    bool acceptsMidi() const override  { return true; }   // a keyboard, to play the machine with its MIDI light lit
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void* data, int size) override;

    // the whole rack, as saved in a file
    juce::ValueTree save() const;
    void load(const juce::ValueTree&);
    // every pattern cleared - or filled with the factory grooves, and one of the demo songs
    enum class Fresh { Empty, AcidDemo, AmbientDemo, Restore };
    void startAfresh(Fresh);
    void setMachinePresent(int machine, bool present);

    //
    // THE RACK'S FILE, and whether anything in it has changed since it was saved, loaded or
    // started afresh - the song's cursor, the view and the folds aside, which are only where
    // you are. Closing asks to save if it has; see onCloseRequested.
    //
    juce::File rackFile;
    void markSaved();
    bool hasUnsavedChanges() const;

    // The app's window, closing: the panel asks to save, if there is anything to, then calls
    // quit - keep says whether the rack as it stands is the one to reopen with next time.
    std::function<void(std::function<void(bool keep)> quit)> onCloseRequested;
    void prepareSongPatches();   // the 950 programmes the song's parts change to, built ahead

private:
    juce::String fingerprint() const;
    juce::String savedPrint;

public:

    // bumped by every load, so the panel knows to read itself back
    int loadCount() const { return loads.load(); }

    rebirth1000::Rack rack;

    // The song the Arrange window edits - message thread only. Every change reaches the
    // rack as a new Playback.
    rebirth1000::SongDocument song;

    // The song track owns these explicit switches. Rack channels mirror them for the audio
    // thread, and both Rack and Arrange edit them through the same SongDocument history.
    bool trackMuted(int machine) const;
    bool trackSoloed(int machine) const;
    void setTrackMuted(int machine, bool);
    void setTrackSoloed(int machine, bool);
    void toggleTrackSolo(int machine, bool additive);

    // The project-wide visual note scale. It does not transform or filter playback; editors
    // use its revision to rebuild their visible pitch rows after a change.
    int masterRoot() const { return masterRootValue.load(); }
    rebirth1000::ScaleType masterScale() const { return (rebirth1000::ScaleType) masterScaleValue.load(); }
    uint32_t masterScaleRevision() const { return scaleRevision.load(); }
    void setMasterRoot(int);
    void setMasterScale(rebirth1000::ScaleType);
    bool trackScaleLocked(int machine) const;
    void setTrackScaleLocked(int machine, bool);

    //
    // RECORDING from the rack into the song - see Recorder. REC in the transport makes the
    // next PLAY, from either transport, a take: the machines play their patterns from the top,
    // and what every one plays goes into the song from the cursor's bar, there to be seen
    // as it is played. STOP, or REC again, ends it; one undo takes the whole take back.
    //
    //
    // With the song playing, REC OVERDUBS instead: each pattern picked in the rack takes its
    // machine over at the next bar, as it would anyway, and is recorded into its track from
    // there; REC again hands every machine back to the song at the next bar, and the song
    // carries on as it was from there.
    //
    bool recordReady = false;
    void play();
    void rec();
    void endTake();
    bool overdubbing() const;
    bool overdubEnding = false;   // REC pressed again: waiting for the bar

    //
    // AUTOMATION by hand, from the panel: a control moved, or taken hold of and let go - named
    // by the table it is in (a machine's knobs, the effects units', or a mixer channel) and its
    // place there. During a take or an overdub its moves go into the song, over what was there
    // from where the hand took hold to where it let go. Held, the song's automation leaves it.
    //
    void controlMoved(const void* table, int index, float value);
    void controlHeld(const void* table, int index, bool held);
    bool controlAddress(const void* table, int index, int& owner, int& param) const { return controlOf(table, index, owner, param); }
    bool taking() const { return rack.recording.load(); }
    int takeReached() const { return take.reached(); }   // where in the song a take has got to

    // which view the window shows, the rack or the Arrange window - saved with the rest
    enum class View { Rack, Arrange };
    View view = View::Rack;

    // which machines have their step rolls folded away in the rack - saved with the rest
    std::array<bool, rebirth1000::Rack::channels> folded {};

    // The window's size, as the app last left it; 0 until it has been. Kept with the app's own
    // state and not in a rack's file: loading a rack does not move anybody's window.
    int windowWidth = 0, windowHeight = 0;

private:
    void syncTrackSwitches(const rebirth1000::Song&);
    void timerCallback() override;   // the sampler's patch, handed over and collected
    void writeFactoryGrooves();
    void drainTake();   // the steps logged so far, into the take and the song

    // automation recorded by hand: each a run of one control's moves, in the order made
    struct Tweak { int owner, param; std::vector<rebirth1000::AutoPoint> points; bool open; };
    std::map<std::pair<int, int>, float> knobStarts;
    std::vector<Tweak> tweaks;
    bool tweaksChanged = false;
    bool controlOf(const void* table, int index, int& owner, int& param) const;
    double takeTick() const;   // where in the song a take or an overdub is; -1 if nowhere
    void editMixer(const std::function<void(rebirth1000::Song&)>&);
    bool recordEligible(int owner) const;
    void markRecordingEligibility(int tick);
    void putTweaks(rebirth1000::Song&) const;

    rebirth1000::Recorder take;
    rebirth1000::Song beforeTake;
    bool takeShown = false;    // the take is in the song, as an edit to undo
    int takeVersion = -1;      // the song as the take last left it
    int modeAfterTake = -1;    // the mode to go back to once the take is over and stopped

    std::atomic<int> loads { 0 };
    std::atomic<int> masterRootValue { 0 };
    std::atomic<int> masterScaleValue { (int) rebirth1000::ScaleType::Major };
    std::atomic<uint32_t> scaleRevision { 0 };
    std::vector<float> spare;   // a right channel to render into, when there is only a left

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RebirthProcessor)
};
