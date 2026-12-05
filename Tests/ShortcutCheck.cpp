// Free software under the GNU AGPL v3; see LICENSE.
#include "UI/MainPanel.h"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace
{
int failures = 0;
void check(bool condition, const char* description)
{
    std::cout << (condition ? "ok    " : "FAIL  ") << description << '\n';
    if (! condition) ++failures;
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    using namespace shortcuts;
    using K = juce::KeyPress;
    using A = Action;
    const auto directory = juce::File::getSpecialLocation(juce::File::tempDirectory)
                               .getNonexistentChildFile("Rebirth1000-shortcut-test", "", false);
    const auto file = directory.getChildFile("keys.xml");
    Map map(file);
    check(map.find(K(K::spaceKey), Rack) == A::TogglePlay, "Space toggles transport in Rack");
    check(map.find(K(K::spaceKey), Editor) == A::TogglePlay, "Space toggles transport in editor");
    check(map.find(K(K::tabKey), Rack) == A::ToggleRackArrange
          && map.find(K(K::tabKey), Arrange) == A::ToggleRackArrange
          && map.find(K(K::tabKey), Editor) == A::ToggleRackArrange,
          "Tab toggles views in Rack, Arrange, and Editor");
    check(map.find(K(K::leftKey), Rack) == A::Drag && map.find(K(K::rightKey), Arrange) == A::Push, "Held nudge defaults preserved");
    check(map.find(K('0'), Arrange) == A::ToggleClipMute
          && map.find(K(K::numberPad0), Arrange) == A::ToggleClipMute
          && map.find(K(K::numberPad0), Rack) == A::None,
          "Both zero keys toggle Arrange clips and Numpad 0 no longer stops transport");
    check(map.find(K(K::returnKey), Editor) == A::PlayCursor, "Enter plays from cursor in editor");
    check(map.find(K(K::numberPadDivide), Arrange) == A::Cycle && map.find(K(K::numberPadDecimalPoint), Editor) == A::ToStart, "Cycle and start defaults preserved");
    check(map.find(K('A'), Arrange) == A::ToggleAutomation, "A toggles Arrange automation lanes by default");
    const int ctrl = juce::ModifierKeys::ctrlModifier;
    check(map.find(K('D', ctrl, 0), Arrange) == A::Duplicate
          && map.find(K('D', ctrl, 0), Editor) == A::Duplicate
          && map.find(K('D', ctrl, 0), Rack) == A::None, "Duplicate shortcut is scoped to clips and notes");
    check(map.find(K('Z', ctrl, 0), Editor) == A::Undo && map.find(K('Y', ctrl, 0), Arrange) == A::Redo, "Undo/redo defaults preserved");
    check(map.find(K('C', ctrl, 0), Arrange) == A::Copy && map.find(K('V', ctrl, 0), Arrange) == A::Paste, "Copy/paste defaults preserved");
    check(map.find(K('C', ctrl, 0), Rack) == A::CopyPattern
          && map.find(K('V', ctrl, 0), Rack) == A::PastePattern,
          "Rack Ctrl+C and Ctrl+V use the pattern clipboard in their own context");
    check(map.find(K('C', ctrl, 0), Editor) == A::None, "Arrange copy does not intercept part editor");
    check(map.find(K('A', ctrl, 0), Editor) == A::SelectAll, "Editor select all preserved");
    check(map.find(K(K::deleteKey), Editor) == A::Delete && map.find(K(K::backspaceKey), Arrange) == A::Delete, "Both delete aliases preserved");
    check(map.find(K('Q'), Editor) == A::Quantize && map.find(K(K::escapeKey), Editor) == A::CloseEditor, "Editor Q and Escape defaults preserved");
    check(map.find(K('B'), Arrange) == A::Pencil && map.find(K('B'), Editor) == A::Pencil,
          "B toggles Brush in both editing views");
    check(map.assign(A::SoloTrack, K(K::spaceKey)).isNotEmpty(), "Global conflicts are rejected");
    check(map.assign(A::SoloTrack, K('Q')).isEmpty(), "Q may be reused in Arrange separately from editor");
    check(map.find(K('Q'), Arrange) == A::SoloTrack && map.find(K('Q'), Editor) == A::Quantize, "Shared keys dispatch by context");
    check(map.assign(A::TogglePlay, K('Q')).isNotEmpty(), "Global assignment cannot hide an editor key");
    check(map.assign(A::Pencil, K('Q')).isNotEmpty(), "Tool conflicts include part-editor scope");
    map.clear(A::TogglePlay);
    check(map.assign(A::TogglePlay, K('P', ctrl, 0)).isEmpty(), "Transport can be remapped");
    check(map.find(K(K::spaceKey), Rack) == A::None, "Cleared default no longer fires");
    check(map.find(K('P'), Rack) == A::None && map.find(K('P', ctrl, 0), Rack) == A::TogglePlay, "Modifier combinations match exactly");
    check(map.assign(A::Play, K('T', 0, 't')).isEmpty(), "Captured printable shortcut assigned");
    check(map.find(K('T', 0, 'T'), Rack) == A::Play, "Caps Lock does not change shortcut matching");
    check(map.assign(A::Record, K('T', 0, 'T')).isNotEmpty(), "Caps Lock cannot conceal a conflicting assignment");
    map.clear(A::Delete);
    check(map.save(), "Configuration saves to disk");
    Map restored(file);
    check(restored.find(K('P', ctrl, 0), Rack) == A::TogglePlay && restored.find(K(K::spaceKey), Rack) == A::None, "Custom binding persists across instances");
    check(restored.find(K(K::deleteKey), Editor) == A::None && restored.find(K(K::backspaceKey), Arrange) == A::None, "Explicitly unassigned actions persist");
    restored.restoreDefaults();
    check(restored.save(), "Restored defaults save");
    Map defaults(file);
    check(defaults.find(K(K::spaceKey), Rack) == A::TogglePlay && defaults.find(K('Q'), Arrange) == A::None, "Restore Defaults removes custom bindings");
    check(defaults.find(K(K::backspaceKey), Editor) == A::Delete, "Restore Defaults restores aliases");
    file.replaceWithText("<KeyboardShortcuts version=\"2\"><Action id=\"togglePlay\"><Key value=\"Q\"/></Action></KeyboardShortcuts>");
    Map invalid(file);
    check(invalid.find(K(K::spaceKey), Rack) == A::TogglePlay, "Conflicting persisted data is rejected as a whole");
    file.replaceWithText("not XML");
    Map corrupt(file);
    check(corrupt.find(K(K::tabKey), Rack) == A::ToggleRackArrange, "Corrupt settings fall back to defaults");

    file.replaceWithText("<KeyboardShortcuts version=\"1\">"
                         "<Action id=\"rack\"><Key value=\"F1\"/></Action>"
                         "<Action id=\"arrange\"><Key value=\"F2\"/></Action>"
                         "</KeyboardShortcuts>");
    Map legacyDefaults(file);
    check(legacyDefaults.find(K(K::tabKey), Rack) == A::ToggleRackArrange
          && legacyDefaults.find(K(K::F1Key), Rack) == A::None,
          "Legacy default view keys migrate to the new Tab command");
    file.replaceWithText("<KeyboardShortcuts version=\"1\">"
                         "<Action id=\"rack\"><Key value=\"F6\"/></Action>"
                         "<Action id=\"arrange\"><Key value=\"F7\"/></Action>"
                         "</KeyboardShortcuts>");
    Map legacyCustom(file);
    check(legacyCustom.find(K(K::F6Key), Rack) == A::ToggleRackArrange
          && legacyCustom.find(K(K::F7Key), Editor) == A::ToggleRackArrange
          && legacyCustom.find(K(K::tabKey), Rack) == A::None,
          "Customized legacy view keys migrate to the unified command");
    file.replaceWithText("<KeyboardShortcuts version=\"2\">"
                         "<Action id=\"stop\"><Key value=\"" + K(K::numberPad0).getTextDescription()
                         + "\"/><Key value=\"F8\"/></Action>"
                           "<Action id=\"muteTool\"><Key value=\"M\"/></Action>"
                           "</KeyboardShortcuts>");
    Map legacyMute(file);
    check(legacyMute.find(K(K::numberPad0), Arrange) == A::ToggleClipMute
          && legacyMute.find(K('0'), Arrange) == A::ToggleClipMute
          && legacyMute.find(K(K::F8Key), Rack) == A::Stop
          && legacyMute.find(K('M'), Arrange) == A::None,
          "Legacy Stop and obsolete Mute-tool bindings migrate without losing custom Stop keys");

    juce::Component root, outside, normal;
    juce::TextEditor text;
    root.addAndMakeVisible(normal);
    root.addAndMakeVisible(text);
    check(Map::permitsShortcuts(&normal, &root), "Normal application focus permits shortcuts");
    check(! Map::permitsShortcuts(&text, &root), "Text entry never triggers application shortcuts");
    check(! Map::permitsShortcuts(&outside, &root) && ! Map::permitsShortcuts(nullptr, &root), "Other windows and absent focus cannot trigger shortcuts");
    juce::Component modal;
    modal.enterModalState(false);
    check(! Map::permitsShortcuts(&normal, &root), "Modal dialogs suspend application shortcuts");
    modal.exitModalState(0);

    for (const auto [grid, expected] : std::initializer_list<std::pair<int, int>> {
             { rebirth1000::ticksPerQuarter, 4 }, { rebirth1000::ticksPerQuarter / 2, 8 },
             { rebirth1000::ticksPerStep, 16 }, { rebirth1000::ticksPerStep / 2, 32 }, { 64, 12 }, { 32, 24 } })
    {
        std::vector<rebirth1000::Note> painted;
        arrange::paintMidiNotes(painted, 0, rebirth1000::ticksPerBar - 1, grid, 42, grid, 100);
        check((int) painted.size() == expected, "MIDI painting follows each straight and triplet Q grid");
    }
    std::vector<rebirth1000::Note> swept;
    arrange::paintMidiNotes(swept, 4 * rebirth1000::ticksPerStep, 0, rebirth1000::ticksPerStep,
                            60, rebirth1000::ticksPerStep, 100);
    check(swept.size() == 5 && swept.front().tick == 0 && swept.back().tick == 4 * rebirth1000::ticksPerStep,
          "Painting left fills every intermediate grid position on the starting pitch");

    rebirth1000::Track<rebirth1000::BassPattern> patternTrack;
    rebirth1000::Channel patternChannel;
    PatternPanel patternPanel(patternTrack, patternChannel, [] { return false; });
    rebirth1000::BassStep copiedStep; copiedStep.gate = true; copiedStep.note = 7; copiedStep.accent = true;
    patternTrack.patterns[0].set(3, copiedStep);
    patternTrack.patterns[0].length = 12;
    patternTrack.patterns[0].automation = {
        { "cutoff", { { 0, 0.2f }, { 4 * rebirth1000::ticksPerStep, 0.8f } },
          rebirth1000::AutoLane::Interpolation::Linear, false, 5 },
        {"resonance", {}, rebirth1000::AutoLane::Interpolation::Step, false, 7}
    };
    rebirth1000::BassStep oldDestination; oldDestination.gate = true; oldDestination.note = 1;
    patternTrack.patterns[3].set(8, oldDestination);
    patternTrack.selected = 0;
    patternPanel.copySelected();
    patternTrack.selected = 3;
    patternPanel.pasteSelected();
    check(patternTrack.patterns[0].get(3).note == 7 && patternTrack.patterns[0].get(3).accent
          && patternTrack.patterns[3].get(3).note == 7 && patternTrack.patterns[3].get(3).accent
          && ! patternTrack.patterns[3].get(8).gate && patternTrack.patterns[3].len() == 12
          && patternTrack.patterns[3].automation == patternTrack.patterns[0].automation,
          "Pattern keyboard path replaces notes and automation without changing the source");
    check(patternTrack.undoAutomation(false) == 3 && patternTrack.patterns[3].get(8).gate
          && patternTrack.patterns[3].automation.empty() && patternTrack.undoAutomation(true) == 3
          && patternTrack.patterns[3].automation == patternTrack.patterns[0].automation,
          "One undo and redo restores pasted note data and all lane lengths");
    patternPanel.setBounds(0, 0, 168, PatternPanel::height);
    check(patternPanel.chainButtonBounds().getWidth() == patternPanel.editChainButtonBounds().getWidth()
          && patternPanel.chainButtonBounds().getHeight() == patternPanel.editChainButtonBounds().getHeight(),
          "Expanded Chain and Edit buttons share one size");
    patternPanel.setCompact(true);
    patternPanel.setBounds(0, 0, 168, PatternPanel::compactHeight);
    check(patternPanel.chainButtonBounds().getWidth() == patternPanel.editChainButtonBounds().getWidth()
          && patternPanel.chainButtonBounds().getHeight() == patternPanel.editChainButtonBounds().getHeight(),
          "Compact Chain and Edit buttons share the 808 reference size");
    const auto sweptOnce = swept;
    check(arrange::paintMidiNotes(swept, 0, 4 * rebirth1000::ticksPerStep, rebirth1000::ticksPerStep,
                                  60, rebirth1000::ticksPerStep, 127) == 0
          && swept == sweptOnce, "Backtracking over painted notes creates no duplicates or velocity changes");

    std::vector<rebirth1000::Note> existing { { rebirth1000::ticksPerStep, 2 * rebirth1000::ticksPerStep, 64, 73 },
                                           { rebirth1000::ticksPerStep, rebirth1000::ticksPerStep, 67, 91 } };
    const auto existingBefore = existing;
    arrange::paintMidiNotes(existing, 0, 4 * rebirth1000::ticksPerStep, rebirth1000::ticksPerStep,
                            64, rebirth1000::ticksPerStep, 100);
    check(std::find(existing.begin(), existing.end(), existingBefore[0]) != existing.end()
          && std::find(existing.begin(), existing.end(), existingBefore[1]) != existing.end()
          && existing.size() == 5,
          "Painting skips same-pitch overlaps without modifying existing notes or other pitches");

    rebirth1000::SongDocument paintDocument;
    auto paintSong = rebirth1000::defaultSong();
    paintSong.tracks[0].parts.push_back({ 0, rebirth1000::ticksPerBar, "Paint test" });
    paintDocument.replace(std::move(paintSong));
    auto paintedRun = paintDocument.song().tracks[0].parts[0].notes;
    arrange::paintMidiNotes(paintedRun, 0, rebirth1000::ticksPerBar - 1, rebirth1000::ticksPerStep,
                            60, rebirth1000::ticksPerStep, 100);
    paintDocument.edit([paintedRun] (rebirth1000::Song& song) { song.tracks[0].parts[0].notes = paintedRun; });
    check(paintDocument.song().tracks[0].parts[0].notes.size() == 16 && paintDocument.undo()
          && paintDocument.song().tracks[0].parts[0].notes.empty() && paintDocument.redo()
          && paintDocument.song().tracks[0].parts[0].notes.size() == 16,
          "One painted run is one undoable and redoable song edit");

    rebirth1000::DrumPattern drumPaint;
    drumPaint.length = 12;
    drumPaint.set(0, 1, true);
    drumPaint.set(0, 3, true);
    drumPaint.set(1, 2, true);
    drumPaint.set(rebirth1000::DrumPattern::accentRow, 2, true);
    check(paintDrumStepRange(drumPaint, 0, 0, 7, true) == 6
          && [&drumPaint]
             {
                 for (int step = 0; step <= 7; ++step) if (! drumPaint.get(0, step)) return false;
                 return true;
             }(),
          "808/909 painting on fills a mixed run without toggling existing hits off");
    check(paintDrumStepRange(drumPaint, 0, 7, 2, false) == 6
          && [&drumPaint]
             {
                 for (int step = 2; step <= 7; ++step) if (drumPaint.get(0, step)) return false;
                 return drumPaint.get(0, 0) && drumPaint.get(0, 1);
             }(),
          "Drum-step painting off works right-to-left with one fixed target state");
    const auto rowOneBefore = drumPaint.hits[1].load();
    const auto accentBefore = drumPaint.hits[rebirth1000::DrumPattern::accentRow].load();
    check(paintDrumStepRange(drumPaint, 0, 0, 15, true) == 14
          && paintDrumStepRange(drumPaint, 0, 0, 15, true) == 0
          && drumPaint.hits[1].load() == rowOneBefore
          && drumPaint.hits[rebirth1000::DrumPattern::accentRow].load() == accentBefore
          && drumPaint.len() == 12,
          "Rapid and repeated drum painting is idempotent and preserves other rows and pattern length");
    rebirth1000::Track<rebirth1000::DrumPattern> drumPatterns;
    drumPatterns.selected = 3;
    paintDrumStepRange(drumPatterns.edited(), 4, 0, 15, true);
    check(! drumPatterns.patterns[3].rowIsEmpty(4) && drumPatterns.patterns[2].rowIsEmpty(4),
          "Drum painting changes only the currently selected pattern");

    {
        using namespace rebirth1000;
        auto test = std::make_unique<RebirthProcessor>();
        test->rack.drum808.effects.fl[0] = true;
        test->rack.drum909b.effects.fl[1] = true;
        test->startAfresh(RebirthProcessor::Fresh::Empty);
        check(test->rack.drum808.effects.mask(Drum808::voices) == 0 && test->rack.drum909b.effects.mask(Drum909::voices) == 0,
              "New clears first and second machine FL routes");
        auto& rack = test->rack;
        rack.channel[Rack::M808].inRack = rack.channel[Rack::M909].inRack = true;
        check(rack.fx.get(rack.fx.indexOf("reverbType")) == 1, "New Empty Rack selects Spring Reverb");
        {
            using namespace tr909::Voice;
            check(Rack::automationVoices909("crTune") == (1u << CC)
                  && Rack::automationVoices909("rdLevel") == (1u << RC)
                  && Rack::automationVoices909("hhLevel") == ((1u << CH) | (1u << OH))
                  && Rack::automationVoices909("chDecay") == (1u << CH)
                  && Rack::automationVoices909("ohDecay") == (1u << OH)
                  && Rack::automationVoices909("rsLevel") == (1u << RS)
                  && Rack::automationVoices909("cpLevel") == (1u << CP), "909 shared and individual control ownership");
            RackView view(*test);
            auto& lanes = rack.drum909.track.edited().automation;
            bool selectable = true;
            for (int i = 0; i < rack.paramCount(Rack::M909); ++i)
            {
                const auto id = rack.paramId(Rack::M909, i);
                view.selectAutomation(Rack::M909, i, false);
                selectable &= lanes.empty();
                lanes = {{id, {{0, .5f}}, AutoLane::Interpolation::Step}};
                view.selectAutomation(Rack::M909, i, true);
                selectable &= lanes.empty();
                lanes.clear();
            }
            check(selectable, "Every registered 909 control selects and clears its own Rack lane");
        }
        auto& bd = rack.drum808.track.patterns[0];
        auto& sd = rack.drum909.track.patterns[0];
        for (int step = 0; step < 16; ++step) { bd.set(0, step, true); sd.set(0, step, true); }
        sd.automation = {{"dlyBD", {{0, .3f}, {ticksPerStep, .9f}, {3*ticksPerStep, .1f}}, AutoLane::Interpolation::Step}};
        rack.publishPatternAutomation(Rack::M909, 0);
        test->prepareToPlay(48000, 500);
        test->rec();
        test->play();
        auto advance = [&](int blocks)
        {
            float left[500], right[500];
            for (int i = 0; i < blocks; ++i) rack.render(left, right, 500);
        };
        auto tweakSend = [&](float value)
        {
            const auto* table = &rack.drum909.effects;
            for (int bank : {1, 2})
            {
                const int send = 2 + bank * Drum909::voices;
                test->controlHeld(table, send, true);
                test->controlMoved(table, send, value);
                test->controlHeld(table, send, false);
            }
        };
        advance(6); // halfway through step 1
        test->setTrackMuted(Rack::M909, true);
        tweakSend(.99f);
        advance(13);
        test->setTrackMuted(Rack::M909, false);
        advance(6);
        test->toggleTrackSolo(Rack::M808, false);
        advance(12);
        test->toggleTrackSolo(Rack::M909, true);
        advance(14);
        tweakSend(.8f);
        check(test->taking() && rack.playing, "Mute, exclusive Solo and additive Solo keep the take running");
        test->endTake();
        std::vector<int> drumTicks, autoTicks, springTicks;
        for (const auto& p : test->song.song().tracks[Rack::M909].parts)
        {
            for (const auto& n : p.notes) drumTicks.push_back(p.start + n.tick - p.sourceOffset);
            for (const auto& l : p.automation)
                for (const auto& point : l.points)
                    (l.param == "rvbBD" ? springTicks : autoTicks).push_back(p.start + point.tick - p.sourceOffset);
        }
        check(drumTicks == std::vector<int>{0, 2*ticksPerStep, 4*ticksPerStep}
              && autoTicks.size() == 2 && autoTicks.front() == 0 && autoTicks.back() > 4*ticksPerStep,
              "Muted and solo-excluded intervals print neither notes nor step automation; resumed notes keep their ticks");
        check(springTicks.size() == 1 && springTicks.front() == autoTicks.back(),
              "master recording captures the eligible manual RVB knob move at its song tick");
        rack.playing = false;

        // Drum editor at one pixel per tick: 150px keyboard, 8px inset, 12px scrollbar.
        arrange::State state(*test);
        const int kick = tr808::voiceInfo(0).note, snare = tr808::voiceInfo(1).note;
        test->song.edit([&](rebirth1000::Song& song)
        {
            Part p;
            p.notes = {{0,12,kick,85},{ticksPerStep,12,kick,77},{ticksPerStep,12,snare,91},{2*ticksPerStep,12,kick,99}};
            song.tracks[Rack::M808].parts = {p};
        });
        arrange::PartEditor editor(state, {Rack::M808, 0});
        editor.setBounds(0,0,ticksPerBar + 178,480);
        auto event = [&](float x, float y, int clicks)
        {
            const juce::Point<float> point{x,y};
            const auto time = juce::Time::getCurrentTime();
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), point,
                juce::ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
                &editor,&editor,time,point,time,clicks,false);
        };
        state.editorTool = arrange::Tool::Eraser;
        editor.mouseDown(event(158 + 2*ticksPerStep,51,1));
        editor.mouseDrag(event(158,51,1));
        editor.mouseUp(event(158,51,1));
        const auto& left = test->song.song().tracks[Rack::M808].parts[0].notes;
        check(left.size() == 1 && left.front().pitch == snare && left.front().velocity == 91,
              "Fast reverse Eraser stroke preserves notes on the adjacent row");
        check(test->song.undo() && test->song.song().tracks[Rack::M808].parts[0].notes.size() == 4,
              "One Undo restores every erased note");
        editor.tick();
        state.editorTool = arrange::Tool::Arrow;
        editor.mouseDown(event(158,51,2));
        editor.mouseUp(event(158,51,2));
        check(test->song.song().tracks[Rack::M808].parts[0].notes.size() == 3 && test->song.undo(),
              "Select double-click deletes one note and is undoable");
        editor.tick();
        const auto time = juce::Time::getCurrentTime();
        auto copyDragEvent = [&](float x, bool moved)
        {
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), {x,51},
                juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::ctrlModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, &editor, &editor, time, {158,51}, time, 1, moved);
        };
        editor.mouseDown(copyDragEvent(158, false));
        editor.mouseDrag(copyDragEvent(158 + ticksPerStep, true));
        editor.mouseUp(copyDragEvent(158 + ticksPerStep, true));
        const auto& movedCopy = test->song.song().tracks[Rack::M808].parts[0].notes;
        check(movedCopy.size() == 4 && std::count_if(movedCopy.begin(), movedCopy.end(), [&](const Note& n)
            { return n.pitch == kick && n.velocity == 85; }) == 2
            && std::any_of(movedCopy.begin(), movedCopy.end(), [&](const Note& n)
            { return n.pitch == snare && n.velocity == 91; }), "Ctrl-drag replaces only same-pitch destination hits");
        test->song.undo();
        editor.tick();
        editor.perform(A::SelectAll);
        editor.perform(A::Duplicate);
        editor.perform(A::Duplicate);
        check(test->song.song().tracks[Rack::M808].parts[0].notes.size() == 12,
              "Repeated Duplicate in Editor selects the new phrase");
        check(test->song.undo() && test->song.song().tracks[Rack::M808].parts[0].notes.size() == 8
              && test->song.redo(), "One Undo and Redo cover a complete duplicated phrase");

        test->song.edit([&](rebirth1000::Song& song)
        {
            Part source, destination;
            source.start = 10;
            source.length = 10;
            source.sourceOffset = 3;
            source.notes = {{4, 2, kick, 83}};
            source.automation = {{"sdSnappy", {{4, 5.f}}, AutoLane::Interpolation::Step}};
            source.colour = 2;
            destination.colour = 6;
            destination.length = 50;
            destination.notes = {{2, 2, kick, 70}, {25, 2, snare, 95}, {40, 2, kick, 80}};
            song.tracks[Rack::M808].parts = { destination, source };
            Part second = source;
            second.start += 4;
            second.length = 3;
            song.tracks[Rack::M909].parts = { second };
        });
        arrange::PartLane clips(state);
        state.selection = {{Rack::M808, 1}, {Rack::M909, 0}};
        clips.duplicateSelection();
        const auto& parts = test->song.song().tracks[Rack::M808].parts;
        check(parts.size() == 4 && parts[0].length == 20 && parts[2].start == 20
              && parts[0].colour == 6 && parts[2].colour == 2 && parts[3].colour == 6
              && parts[2].sourceOffset == 3 && parts[2].automation == parts[1].automation
              && parts[3].sourceOffset == 30 && parts[3].notes == parts[0].notes && parts[3].notes.size() == 3
              && state.selection.count({Rack::M808, 2}) && state.selection.count({Rack::M909, 1})
              && test->song.song().tracks[Rack::M909].parts[1].start == 24, "Duplicate splits destination while preserving source MIDI and automation");
        clips.duplicateSelection();
        check(state.selection.count({Rack::M808, 3}) && test->song.undo() && test->song.redo(),
              "Repeated clip duplication follows the copied clip and is undoable");
    }
    {
        using namespace rebirth1000;
        auto test = std::make_unique<RebirthProcessor>();
        auto& rack = test->rack;
        auto& track = rack.drum909.track;
        auto& pattern = track.patterns[0];
        const int slot = rebirth1000::Rack::M909;
        auto gesture = track.beginWordEdit<DrumPattern::rows>(0, pattern.hits);
        for (int i = 1; i <= 5; ++i) pattern.set(0, i, true);
        gesture();
        test->song.edit([slot](rebirth1000::Song& song)
        {
            Part clip;
            clip.colour = 4;
            song.tracks[slot].parts = {clip};
        });
        check(test->song.undo() && pattern.get(0, 5) && test->song.song().tracks[slot].parts.empty()
              && test->song.undo() && pattern.rowIsEmpty(0), "Undo clip edit then complete Rack paint gesture");
        check(test->song.redo() && test->song.redo() && pattern.get(0, 1)
              && test->song.song().tracks[slot].parts.front().colour == 4, "Redo preserves cross-view order and clip colour");
        const int knob = rack.paramIndex(slot, "crTune");
        const auto before = rack.paramGet(slot, knob);
        test->controlHeld(&rack.drum909.knobs, knob, true);
        rack.paramSet(slot, knob, 2);
        rack.paramSet(slot, knob, 3);
        test->controlHeld(&rack.drum909.knobs, knob, false);
        check(test->song.undo() && rack.paramGet(slot, knob) == before
              && test->song.redo() && rack.paramGet(slot, knob) == 3, "One undo entry for a knob drag");

        track.setChain({0, 1, 0});
        pattern.mutedVoices = (1u << tr909::Voice::CH);
        pattern.automation = {{"crTune", {{0, .5f}}, AutoLane::Interpolation::Step, false, 5}};
        rack.channel[slot].reverb = .6f;
        PatternPanel panel(track, rack.channel[slot], [] { return false; });
        panel.copySelected();
        track.selected = 1;
        track.edited().mutedVoices = 1u << tr909::Voice::OH;
        panel.pasteSelected();
        check(track.edited().mutedVoices == pattern.mutedVoices.load() && test->song.undo()
              && track.edited().mutedVoices == (1u << tr909::Voice::OH), "Drum clipboard replaces and undoes paired-voice mutes");
        test->setMachinePresent(slot, false);
        check(!rack.channel[slot].inRack, "Deleting the Arrange track removes the machine");
        pattern.clear();
        rack.channel[slot].reverb = 0;
        track.setChain({});
        check(test->song.undo() && rack.channel[slot].inRack && pattern.get(0, 5)
              && pattern.mutedVoices == (1u << tr909::Voice::CH) && pattern.automation.front().lengthSteps == 5
              && track.chain() == std::vector<int>{0,1,0} && rack.channel[slot].reverb == .6f
              && test->song.song().tracks[slot].parts.front().colour == 4,
              "Undo deletion restores populated instrument, chain, automation length, send, mute and clip appearance");
        check(test->song.redo() && !rack.channel[slot].inRack && test->song.undo(), "Redo removes restored track");
        auto saved = test->save();
        test->startAfresh(RebirthProcessor::Fresh::Empty);
        test->load(saved);
        check(pattern.mutedVoices == (1u << tr909::Voice::CH)
              && test->song.song().tracks[slot].parts.front().colour == 4, "Project restores drum mute mask and independent clip colour");
    }

    auto processor = std::make_unique<RebirthProcessor>();
    processor->startAfresh(RebirthProcessor::Fresh::AcidDemo);
    {
        auto& drum = processor->rack.drum909.track;
        const int selected = drum.selected.load();
        auto& pattern = drum.edited();
        auto original = pattern.automation;
        pattern.automation = {{"dlySD", {{0, .8f}, {rebirth1000::ticksPerStep, .3f}}},
                              {"dlyBD", {{0, .6f}}}};
        RackAutomationLane lane(processor->rack, drum, rebirth1000::Rack::M909, true);
        lane.setBounds(0, 0, 320, 90);
        lane.selectParameter("dlySD");
        auto click = [&](float x, int clicks)
        {
            juce::Point<float> point{x, 10.f};
            const auto now = juce::Time::getCurrentTime();
            juce::MouseEvent event(juce::Desktop::getInstance().getMainMouseSource(), point,
                juce::ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
                &lane, &lane, now, point, now, clicks, false);
            lane.mouseDown(event);
            lane.mouseUp(event);
        };
        const auto sendIndex = processor->rack.paramIndex(rebirth1000::Rack::M909, "dlySD");
        processor->rack.paramSet(rebirth1000::Rack::M909, sendIndex, .6f);
        click(45, 1);
        auto image = lane.createComponentSnapshot(lane.getLocalBounds());
        const auto red = juce::Colour(0xffe04444);
        check(image.getPixelAt(10, 25) == red && image.getPixelAt(10, 38) != red
              && image.getPixelAt(30, 38) == red && image.getPixelAt(30, 25) != red
              && image.getPixelAt(50, 25) != red && image.getPixelAt(50, 38) != red
              && pattern.automation[0].points.back().value == .6f
              && lane.getMouseCursor() == juce::MouseCursor::NormalCursor,
              "Rack fill is bipolar around the knob base and neutral is a stored event");
        click(45, 2);
        click(5, 1); click(5, 2);
        check(pattern.automation[0].points.size() == 1 && pattern.automation[1].points[0].value == .6f,
              "Rack double-click clears just one step on the selected drum send");
        check(processor->song.undo() && pattern.automation[0].points.size() == 2,
              "Undo restores the cleared send step");
        click(85, 1); click(85, 2);
        check(pattern.automation[0].points.size() == 2,
              "Double-clicking an empty send step leaves it empty");
        lane.setSequenceLength(1);
        click(25, 2);
        check(pattern.automation[0].points.size() == 2 && lane.sequenceLength() == 1,
              "Shortened lane protects the hidden second step from editing");
        lane.selectParameter("dlyBD");
        lane.setSequenceLength(7);
        lane.selectParameter("dlySD");
        lane.setSequenceLength(5);
        const int oldLength = pattern.len();
        pattern.length = 2;
        drum.position = 1;
        drum.automationPhase = 16;
        check(lane.playingStep() == 1 && lane.sequenceLength() == 5, "Length and displayed phase are independent of note length");
        lane.selectParameter("dlyBD");
        check(lane.playingStep() == 2 && lane.sequenceLength() == 7, "Switching voice parameters shows their own loop position");
        pattern.length = oldLength;
        drum.position = -1;
        drum.automationPhase = -1;
        pattern.automation = original;
        drum.automationUndo.clear();
        drum.automationRedo.clear();
        processor->rack.publishPatternAutomation(rebirth1000::Rack::M909, selected);
    }
    EffectsBar effectsLayout(processor->rack);
    effectsLayout.setBounds(0, 0, 1244, 92);
    check(effectsLayout.layoutIsContained(), "Every Effects-row control remains inside its content-sized box");
    check(effectsLayout.headerControlsAligned(), "Flanger selector and COMP switch share the common header height");
    check(processor->masterRoot() == 0 && processor->masterScale() == rebirth1000::ScaleType::Major
          && ! processor->trackScaleLocked(rebirth1000::Rack::M303),
          "New projects start in C Major with Scale Lock disabled");
    processor->setMasterRoot(6);
    processor->setMasterScale(rebirth1000::ScaleType::Dorian);
    processor->setTrackScaleLocked(rebirth1000::Rack::M303, true);
    processor->setTrackScaleLocked(rebirth1000::Rack::M101, false);
    processor->setTrackScaleLocked(rebirth1000::Rack::M808, true);
    processor->setTrackScaleLocked(rebirth1000::Rack::M909, true);
    check(processor->masterRoot() == 6 && processor->masterScale() == rebirth1000::ScaleType::Dorian
          && processor->trackScaleLocked(rebirth1000::Rack::M303)
          && ! processor->trackScaleLocked(rebirth1000::Rack::M101)
          && ! processor->trackScaleLocked(rebirth1000::Rack::M808)
          && ! processor->trackScaleLocked(rebirth1000::Rack::M909),
          "Master scale is shared while melodic Scale Locks remain independent and drums are excluded");
    check(processor->song.undo() && ! processor->trackScaleLocked(rebirth1000::Rack::M303)
          && processor->song.redo() && processor->trackScaleLocked(rebirth1000::Rack::M303),
          "Per-track Scale Lock uses the shared undoable Song state");
    processor->setTrackScaleLocked(rebirth1000::Rack::M303, false);
    RackView scaleRack(*processor);
    const int unlockedRackHeight = scaleRack.preferredHeight();
    scaleRack.refresh();
    scaleRack.setSize(1250, unlockedRackHeight);
    int checkedRows = 0;
    bool fits = true;
    for (auto* unit : scaleRack.getChildren())
    {
        if (!unit->isVisible()) continue;
        RackAutomationLane* lane = nullptr;
        PatternPanel* selectorPanel = nullptr;
        MixerStrip* strip = nullptr;
        for (auto* child : unit->getChildren())
        {
            if (auto* l = dynamic_cast<RackAutomationLane*>(child)) lane = l;
            if (auto* p = dynamic_cast<PatternPanel*>(child)) selectorPanel = p;
            if (auto* s = dynamic_cast<MixerStrip*>(child)) strip = s;
        }
        if (auto* drums = dynamic_cast<DrumRack*>(unit))
        {
            std::vector<juce::Rectangle<int>> delays, springs;
            for (auto* child : drums->getChildren())
            {
                if (child->getName() == "DLY") delays.push_back(child->getBounds());
                if (child->getName() == "RVB") springs.push_back(child->getBounds());
            }
            bool aligned = !delays.empty() && delays.size() == springs.size();
            for (auto area : delays)
                aligned &= std::find(springs.begin(), springs.end(), area.translated(0, area.getHeight())) != springs.end();
            check(aligned, "Every drum column has a same-size RVB knob directly beneath DLY");
            std::vector<Pad*> mutes;
            Pad* unmute = nullptr;
            for (auto* child : drums->getChildren())
                if (auto* pad = dynamic_cast<Pad*>(child))
                {
                    if (pad->getTooltip().startsWith("Mute ") && pad->getTooltip().endsWith(" in this pattern")) mutes.push_back(pad);
                    if (pad->getTooltip().startsWith("Unmute every voice")) unmute = pad;
                }
            const int owner = mutes.size() == rebirth1000::Drum808::voices ? rebirth1000::Rack::M808 : rebirth1000::Rack::M909;
            auto& track = static_cast<rebirth1000::Track<rebirth1000::DrumPattern>&>(processor->rack.track(owner));
            bool sendsRegistered = true;
            for (int v = 0; v < (int)mutes.size(); ++v)
            {
                const bool is909 = owner == rebirth1000::Rack::M909;
                const std::string id = std::string("rvb") + (is909 ? tr909::voiceInfo(v).code : tr808::voiceInfo(v).code);
                const int param = processor->rack.paramIndex(owner, id);
                sendsRegistered &= param >= 0 && !processor->rack.paramStepped(owner, param)
                    && (!is909 || processor->rack.automationVoices909(id) == (1u << v));
            }
            check(sendsRegistered, "Each voice exposes its own continuous spring-send automation ID");
            unsigned mask = 0;
            bool independent = unmute != nullptr && mutes.size() == (size_t)(owner == rebirth1000::Rack::M808 ? rebirth1000::Drum808::voices : rebirth1000::Drum909::voices);
            for (int i = 0; i < (int)mutes.size(); ++i)
            {
                mutes[i]->onPress();
                mask |= 1u << i;
                independent &= mutes[i]->isLit() && track.edited().mutedVoices == mask
                    && mutes[i]->getWidth() > 0 && mutes[i]->getHeight() == 14;
            }
            if (unmute) unmute->onPress();
            check(independent && !track.edited().mutedVoices && processor->song.undo()
                  && track.edited().mutedVoices == mask && processor->song.redo() && !track.edited().mutedVoices,
                  "Each drum mute has independent state and Unmute All is a single reversible gesture");
        }
        if (!lane || !selectorPanel || !strip) continue;
        ++checkedRows;
        fits &= lane->isVisible() && lane->getY() >= selectorPanel->getBottom()
             && lane->getX() == selectorPanel->getX() && lane->getNumChildComponents() == 1
             && lane->getChildComponent(0)->getRight() <= selectorPanel->getWidth()
             && strip->getHeight() == unit->getHeight();
    }
    for (auto* unit : scaleRack.getChildren())
        if (unit->isVisible() && dynamic_cast<SamplerRack*>(unit))
            for (auto* child : unit->getChildren())
                if (auto* roll = dynamic_cast<SampleRoll*>(child))
                {
                    roll->setLowest(54);
                    const int low = roll->lowest();
                    bool stable = true;
                    for (int i = 0; i < processor->rack.sampler950.knobs.size(); ++i)
                    {
                        scaleRack.selectAutomation(rebirth1000::Rack::M950, i, false);
                        stable &= roll->lowest() == low;
                    }
                    check(stable, "Selecting every 950 knob preserves the manually chosen octave");
                }
    check(checkedRows == rebirth1000::Rack::types && fits, "All seven Rack automation length panels fit below patterns beside equal-height mixers");
    processor->setTrackScaleLocked(rebirth1000::Rack::M303, true);
    check(scaleRack.preferredHeight() == unlockedRackHeight,
          "Scale Lock keeps the Rack unit and mixer-strip height unchanged");
    processor->setTrackMuted(rebirth1000::Rack::M808, true);
    check(processor->trackMuted(rebirth1000::Rack::M808)
          && processor->rack.channel[rebirth1000::Rack::M808].mute.load(),
          "Track Mute has one shared Arrange/Rack state");
    check(processor->song.undo() && ! processor->trackMuted(rebirth1000::Rack::M808)
          && ! processor->rack.channel[rebirth1000::Rack::M808].mute.load()
          && processor->song.redo() && processor->trackMuted(rebirth1000::Rack::M808)
          && processor->rack.channel[rebirth1000::Rack::M808].mute.load(),
          "Shared Track Mute follows the Song undo and redo history");
    processor->setTrackMuted(rebirth1000::Rack::M808, false);
    processor->setTrackSoloed(rebirth1000::Rack::M808, true);
    processor->setTrackSoloed(rebirth1000::Rack::M303, true);
    check(processor->trackSoloed(rebirth1000::Rack::M808) && processor->trackSoloed(rebirth1000::Rack::M303)
          && processor->rack.channel[rebirth1000::Rack::M808].solo.load()
          && processor->rack.channel[rebirth1000::Rack::M303].solo.load()
          && ! processor->trackMuted(rebirth1000::Rack::M808),
          "Shared Solo supports several tracks without altering explicit Mute");
    processor->toggleTrackSolo(rebirth1000::Rack::M303, false);
    check(processor->trackSoloed(rebirth1000::Rack::M303) && !processor->trackSoloed(rebirth1000::Rack::M808),
          "Clicking one member of a solo group keeps only that member");
    processor->toggleTrackSolo(rebirth1000::Rack::M808, true);
    processor->toggleTrackSolo(rebirth1000::Rack::M303, true);
    check(processor->trackSoloed(rebirth1000::Rack::M808) && !processor->trackSoloed(rebirth1000::Rack::M303),
          "Ctrl-click adds and removes individual solo members");
    processor->toggleTrackSolo(rebirth1000::Rack::M808, false);
    check(!processor->trackSoloed(rebirth1000::Rack::M808), "Clicking the only soloed track releases Solo");
    processor->setTrackSoloed(rebirth1000::Rack::M808, false);
    processor->setTrackSoloed(rebirth1000::Rack::M303, false);
    {
        arrange::State layout(*processor);
        check(layout.arrangeTool == arrange::Tool::Arrow && layout.editorTool == arrange::Tool::Arrow,
              "Arrange and Editor both start with implicit Arrow behavior");
        check(arrange::toggledTool(arrange::Tool::Arrow, arrange::Tool::Pencil) == arrange::Tool::Pencil
              && arrange::toggledTool(arrange::Tool::Pencil, arrange::Tool::Pencil) == arrange::Tool::Arrow
              && arrange::toggledTool(arrange::Tool::Pencil, arrange::Tool::Eraser) == arrange::Tool::Eraser,
              "Tool toggles activate, deactivate, and mutually exclude one another");
        const int first = layout.rowOfSlot(0), second = layout.rowOfSlot(1);
        check(first >= 0 && second >= 0 && layout.rowTop(second) - layout.rowTop(first)
              == arrange::trackHeight + arrange::automationHeight,
              "Each visible track reserves a separate automation lane below its clips");
        check(layout.inAutomation(first, layout.rowTop(first) + arrange::trackHeight + 1),
              "Automation lane hit testing is separate from the clip row");
        const std::vector<rebirth1000::AutoLane> indicatorLanes {
            { "volume", { { 0, 0.25f } } },
            { "empty", {} },
            { "cutoff", { { rebirth1000::ticksPerBar, 0.75f } } }
        };
        check(arrange::hasAutomation(indicatorLanes, "volume")
              && arrange::hasAutomation(indicatorLanes, "cutoff")
              && ! arrange::hasAutomation(indicatorLanes, "empty")
              && ! arrange::hasAutomation(indicatorLanes, "pan"),
              "Automation menu indicators follow actual points by stable parameter id");
        auto independentLanes = indicatorLanes;
        rebirth1000::deleteAutomationPoint(independentLanes, "volume", 0);
        check(! arrange::hasAutomation(independentLanes, "volume")
              && arrange::hasAutomation(indicatorLanes, "volume"),
              "Removing a last point clears only that track's automation indicator");
        layout.snap = arrange::Snap::Step;
        check(layout.snapped(70.0) == rebirth1000::ticksPerStep, "Automation point timing follows the Arrange snap grid");

        const int automationRow = first;
        const int automationOwner = layout.song().tracks[(size_t) automationRow].machine;
        const std::string automationParam = "mixLevel";
        layout.shownAutomation[(size_t) automationOwner] = automationParam;
        processor->song.edit([automationRow, automationParam] (rebirth1000::Song& song)
        {
            rebirth1000::replaceAutomation(song.tracks[(size_t) automationRow].automation, automationParam,
                                       { { 2 * rebirth1000::ticksPerStep, 0.5f },
                                         { 4 * rebirth1000::ticksPerStep, 0.5f } });
        });
        arrange::PartLane automationLane(layout);
        automationLane.setBounds(0, 0, 900, 500);
        const int automationIndex = processor->rack.paramIndex(automationOwner, automationParam);
        const float automationLo = processor->rack.paramLo(automationOwner, automationIndex);
        const float automationHi = processor->rack.paramHi(automationOwner, automationIndex);
        const float automationTop = (float) (layout.rowTop(automationRow) + arrange::trackHeight + 5);
        const float automationUsableHeight = (float) arrange::automationHeight - 10.0f;
        const float automationY = automationTop + automationUsableHeight
            * (1.0f - (0.5f - automationLo) / (automationHi - automationLo));
        auto automationEvent = [&] (juce::Point<float> position, juce::Point<float> down,
                                    int modifiers, juce::Time downTime)
        {
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), position,
                                    juce::ModifierKeys(modifiers), juce::MouseInputSource::defaultPressure,
                                    juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                    juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                                    &automationLane, &automationLane, juce::Time::getCurrentTime(), down, downTime, 1, false);
        };
        const juce::Point<float> firstPoint { (float) layout.xOf(2 * rebirth1000::ticksPerStep), automationY };
        auto downTime = juce::Time::getCurrentTime();
        automationLane.mouseDown(automationEvent(firstPoint, firstPoint, juce::ModifierKeys::leftButtonModifier, downTime));
        automationLane.mouseUp(automationEvent(firstPoint, firstPoint, 0, downTime));
        const auto unchanged = layout.song().tracks[(size_t) automationRow].automation;
        const auto unchangedLane = std::find_if(unchanged.begin(), unchanged.end(), [&] (const rebirth1000::AutoLane& lane)
        { return lane.param == automationParam; });
        check(automationLane.selectedAutomationPointCount() == 1
              && unchangedLane != unchanged.end()
              && unchangedLane->points[0].tick == 2 * rebirth1000::ticksPerStep
              && std::abs(unchangedLane->points[0].value - 0.5f) < 1.0e-6f,
              "Clicking an Arrange automation point selects it without moving or rewriting it");

        const juce::Point<float> marqueeFrom { (float) layout.xOf(rebirth1000::ticksPerStep),
                                                automationY - arrange::automationHeight / 3.0f };
        const juce::Point<float> marqueeTo { (float) layout.xOf(5 * rebirth1000::ticksPerStep),
                                              automationY + arrange::automationHeight / 3.0f };
        downTime = juce::Time::getCurrentTime();
        automationLane.mouseDown(automationEvent(marqueeTo, marqueeTo, juce::ModifierKeys::leftButtonModifier, downTime));
        automationLane.mouseDrag(automationEvent(marqueeFrom, marqueeTo, juce::ModifierKeys::leftButtonModifier, downTime));
        automationLane.mouseUp(automationEvent(marqueeFrom, marqueeTo, 0, downTime));
        check(automationLane.selectedAutomationPointCount() == 2,
              "Reverse-direction marquee selects multiple automation points without selecting clips");

        downTime = juce::Time::getCurrentTime();
        const juce::Point<float> movedPoint { (float) layout.xOf(3 * rebirth1000::ticksPerStep), automationY };
        automationLane.mouseDown(automationEvent(firstPoint, firstPoint, juce::ModifierKeys::leftButtonModifier, downTime));
        automationLane.mouseDrag(automationEvent(movedPoint, firstPoint, juce::ModifierKeys::leftButtonModifier, downTime));
        automationLane.mouseUp(automationEvent(movedPoint, firstPoint, 0, downTime));
        const auto& movedLanes = layout.song().tracks[(size_t) automationRow].automation;
        const auto movedLane = std::find_if(movedLanes.begin(), movedLanes.end(), [&] (const rebirth1000::AutoLane& lane)
        { return lane.param == automationParam; });
        const auto& movedAutomation = movedLane->points;
        check(movedAutomation.size() == 2
              && movedAutomation[0].tick == 3 * rebirth1000::ticksPerStep
              && movedAutomation[1].tick == 5 * rebirth1000::ticksPerStep,
              "Dragging one selected automation point moves the full selection from its original timing");

        automationLane.copySelection();
        processor->song.edit([] (rebirth1000::Song& song) { song.cursor = 2 * rebirth1000::ticksPerBar; });
        layout.track = automationRow;
        automationLane.paste();
        const auto& pastedLanes = layout.song().tracks[(size_t) automationRow].automation;
        const auto pastedLane = std::find_if(pastedLanes.begin(), pastedLanes.end(), [&] (const rebirth1000::AutoLane& lane)
        { return lane.param == automationParam; });
        check(pastedLane != pastedLanes.end() && pastedLane->points.size() == 4
              && pastedLane->points[2].tick == 2 * rebirth1000::ticksPerBar
              && pastedLane->points[3].tick == 2 * rebirth1000::ticksPerBar + 2 * rebirth1000::ticksPerStep,
              "Automation Copy/Paste preserves relative timing at the Arrange cursor");
        automationLane.deleteSelection();
        const auto afterDelete = std::find_if(layout.song().tracks[(size_t) automationRow].automation.begin(),
                                               layout.song().tracks[(size_t) automationRow].automation.end(),
                                               [&] (const rebirth1000::AutoLane& lane) { return lane.param == automationParam; });
        check(afterDelete != layout.song().tracks[(size_t) automationRow].automation.end()
              && afterDelete->points.size() == 2 && processor->song.undo(),
              "Deleting a pasted automation selection is one undoable edit");

        processor->song.edit([&] (rebirth1000::Song& song)
        {
            auto& track = song.tracks[(size_t)automationRow];
            track.parts.clear();
            rebirth1000::replaceAutomation(track.automation, automationParam,
                                       {{0, 0.25f}, {8 * rebirth1000::ticksPerStep, 0.75f}});
        });
        layout.arrangeTool = arrange::Tool::Pencil;
        const int step = rebirth1000::ticksPerStep;
        const juce::Point<float> strokeStart {(float)layout.xOf(2 * step), automationY};
        const juce::Point<float> strokeEnd {(float)layout.xOf(6 * step), automationTop};
        automationLane.mouseDown(automationEvent(strokeStart, strokeStart, juce::ModifierKeys::leftButtonModifier, downTime));
        automationLane.mouseDrag(automationEvent(strokeEnd, strokeStart, juce::ModifierKeys::leftButtonModifier, downTime));
        automationLane.mouseUp(automationEvent(strokeEnd, strokeStart, 0, downTime));
        const auto& drawn = layout.song().tracks[(size_t)automationRow].automation;
        const auto strokeLane = std::find_if(drawn.begin(), drawn.end(), [&] (const auto& lane) { return lane.param == automationParam; });
        bool filled = strokeLane != drawn.end();
        for (int cell = 2; filled && cell <= 6; ++cell)
            filled = std::any_of(strokeLane->points.begin(), strokeLane->points.end(),
                                 [=] (const auto& point) { return point.tick == cell * step; });
        check(filled && strokeLane->points.front().value == 0.25f && strokeLane->points.back().value == 0.75f,
              "A fast Pencil movement fills intermediate steps and retains the surrounding curve");
        check(processor->song.undo(), "The entire Pencil stroke can be undone together");
        processor->song.undo(); // restore the original track fixture
        layout.arrangeTool = arrange::Tool::Arrow;

        layout.automationVisible = false;
        check(layout.rowTop(second) - layout.rowTop(first) == arrange::trackHeight
              && ! layout.inAutomation(first, layout.rowTop(first) + arrange::trackHeight + 1),
              "Hiding automation collapses the extra lanes");

        layout.editorQuantum = 4;
        {
            arrange::PartEditor editor(layout, { 0, 0 });
            check(layout.editorQuantum == 4, "Opening Editor preserves its selected Pencil quantum");
        }
        {
            arrange::PartEditor editor(layout, { 0, 0 });
            check(layout.editorQuantum == 4, "Reopening Editor restores its Pencil quantum");
        }

        arrange::TrackList trackHeaders(layout);
        trackHeaders.setBounds(0, 0, 250, 500);
        int requestedMenu = -1, menuRequests = 0;
        trackHeaders.onTrackMenu = [&] (int row) { requestedMenu = row; ++menuRequests; };
        auto headerPoint = [&] (int row, int x, int down)
        {
            return juce::Point<float>((float) x, (float) (arrange::rulerHeight + layout.rowTop(row) + down));
        };
        auto clickHeader = [&] (juce::Point<float> point, int modifiers)
        {
            const auto now = juce::Time::getCurrentTime();
            trackHeaders.mouseDown(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), point,
                                   juce::ModifierKeys(modifiers), juce::MouseInputSource::defaultPressure,
                                   juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                   juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                                   &trackHeaders, &trackHeaders, now, point, now, 1, false));
        };
        auto doubleClickHeader = [&] (juce::Point<float> point)
        {
            const auto now = juce::Time::getCurrentTime();
            trackHeaders.mouseDoubleClick(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), point,
                                          juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),
                                          juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                          juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                                          juce::MouseInputSource::defaultTiltY, &trackHeaders, &trackHeaders,
                                          now, point, now, 2, false));
        };

        layout.track = 0;
        clickHeader(headerPoint(1, 50, 10), juce::ModifierKeys::leftButtonModifier);
        check(layout.track == 1 && menuRequests == 0,
              "Left-clicking a track name selects it without opening its menu");
        clickHeader(headerPoint(1, 50, 40), juce::ModifierKeys::leftButtonModifier);
        clickHeader(headerPoint(1, 5, 10), juce::ModifierKeys::leftButtonModifier);
        check(layout.track == 1 && menuRequests == 0,
              "Instrument label, empty header, and colour strip are selection-only on left-click");
        clickHeader(headerPoint(1, 50, 10), juce::ModifierKeys::leftButtonModifier);
        check(layout.track == 1 && menuRequests == 0,
              "Left-clicking the selected track leaves it selected without a menu");
        int shownMachine = -1;
        layout.showMachine = [&] (int machine) { shownMachine = machine; };
        doubleClickHeader(headerPoint(1, 50, 10));
        check(shownMachine == layout.song().tracks[1].machine,
              "Double-clicking a track name reuses Show in Rack for the correct instrument");

        clickHeader(headerPoint(2, 50, 40), juce::ModifierKeys::popupMenuClickModifier);
        check(layout.track == 2 && requestedMenu == 2 && menuRequests == 1,
              "Right-clicking an unselected header selects it and requests that track's menu");

        const bool muteBefore = layout.song().tracks[0].mute;
        clickHeader(headerPoint(0, 180, 10), juce::ModifierKeys::leftButtonModifier);
        const bool soloBefore = layout.song().tracks[0].solo;
        clickHeader(headerPoint(0, 204, 10), juce::ModifierKeys::leftButtonModifier);
        check(layout.song().tracks[0].mute != muteBefore && layout.song().tracks[0].solo != soloBefore,
              "Left-clicking Mute and Solo keeps their dedicated behavior");
        const bool muteAfter = layout.song().tracks[0].mute;
        clickHeader(headerPoint(0, 180, 10), juce::ModifierKeys::popupMenuClickModifier);
        check(layout.song().tracks[0].mute == muteAfter && requestedMenu == 0 && menuRequests == 2,
              "Right-clicking a header control opens its track menu without triggering the control");

        for (int tool = arrange::Tool::Arrow; tool < arrange::Tool::count; ++tool)
        {
            layout.arrangeTool = tool;
            clickHeader(headerPoint(1, 50, 10), juce::ModifierKeys::leftButtonModifier);
        }
        check(layout.track == 1 && menuRequests == 2,
              "Track-header selection is independent of the active Arrange tool");
    }
    {
        arrange::ArrangeView view(*processor);
        const int unchanged = processor->song.version();
        check(view.perform(A::ToggleClipMute) && processor->song.version() == unchanged,
              "Clip mute does nothing when no Arrange clips are selected");
        check(view.automationLanesVisible() && view.perform(A::ToggleAutomation)
              && ! view.automationLanesVisible() && view.perform(A::ToggleAutomation)
              && view.automationLanesVisible(), "Automation command toggles all Arrange lanes");
        view.setBounds(0, 0, 1200, 700);
        check(view.automationButtonBounds().getWidth() == view.automationButtonBounds().getHeight(),
              "Automation uses a compact A toggle inline with the Arrange tools");
        const bool wasSolo = processor->song.song().tracks[0].solo;
        check(view.perform(A::SoloTrack) && processor->song.song().tracks[0].solo != wasSolo, "Solo command edits the selected song track");
        view.perform(A::Undo);
        check(processor->song.song().tracks[0].solo == wasSolo, "Selected-track solo remains undoable");
        check(view.activeArrangeTool() == arrange::Tool::Arrow
              && ! view.arrangeToolButtonLit(arrange::Tool::Pencil),
              "Arrow mode leaves every Arrange tool toggle unlit");
        check(view.arrangeToolButtonIcon(arrange::Tool::Pencil) == Pad::Icon::Brush
              && view.arrangeToolButtonIcon(arrange::Tool::Eraser) == Pad::Icon::Eraser
              && view.arrangeToolButtonIcon(arrange::Tool::Scissors) == Pad::Icon::Scissors
              && view.arrangeToolButtonIcon(arrange::Tool::Glue) == Pad::Icon::Glue,
              "Arrange tool buttons use brush, eraser, scissors, and glue icons without a Mute tool");
        const auto beforeClipMute = processor->song.song();
        check(view.perform(A::SelectAll), "Arrange clips can be selected as a group");
        check(view.perform(A::ToggleClipMute)
              && std::all_of(processor->song.song().tracks.begin(), processor->song.song().tracks.end(), [] (const auto& track)
                 { return std::all_of(track.parts.begin(), track.parts.end(), [] (const auto& part) { return part.muted; }); }),
              "Clip mute mutes the whole selection when any selected clip is unmuted");
        check(view.perform(A::ToggleClipMute)
              && std::all_of(processor->song.song().tracks.begin(), processor->song.song().tracks.end(), [] (const auto& track)
                 { return std::all_of(track.parts.begin(), track.parts.end(), [] (const auto& part) { return ! part.muted; }); }),
              "Clip mute unmutes the whole selection when every selected clip is muted");
        view.perform(A::Undo);
        const bool undoMuted = std::all_of(processor->song.song().tracks.begin(), processor->song.song().tracks.end(), [] (const auto& track)
        { return std::all_of(track.parts.begin(), track.parts.end(), [] (const auto& part) { return part.muted; }); });
        view.perform(A::Redo);
        const bool redoUnmuted = std::all_of(processor->song.song().tracks.begin(), processor->song.song().tracks.end(), [] (const auto& track)
        { return std::all_of(track.parts.begin(), track.parts.end(), [] (const auto& part) { return ! part.muted; }); });
        check(undoMuted && redoUnmuted, "A group clip-mute operation is one undoable and redoable edit");
        processor->song.replace(beforeClipMute);
        check(view.perform(A::Pencil) && view.activeArrangeTool() == arrange::Tool::Pencil
              && view.arrangeToolButtonLit(arrange::Tool::Pencil),
              "Arrange brush activates and lights through the command path");
        check(view.perform(A::Pencil) && view.activeArrangeTool() == arrange::Tool::Arrow
              && ! view.arrangeToolButtonLit(arrange::Tool::Pencil),
              "Invoking the active Arrange brush again returns to Arrow");
        check(view.perform(A::Eraser) && view.perform(A::Scissors)
              && view.activeArrangeTool() == arrange::Tool::Scissors
              && ! view.arrangeToolButtonLit(arrange::Tool::Eraser)
              && view.arrangeToolButtonLit(arrange::Tool::Scissors),
              "Activating an Arrange tool deactivates the previous toggle");
        view.perform(A::Pencil);
        view.openPart({ 0, 0 });
        check(view.hasPartEditor() && view.perform(A::SelectAll), "Select all dispatches to open part editor");
        check(view.activeArrangeTool() == arrange::Tool::Pencil
              && view.activeEditorTool() == arrange::Tool::Arrow
              && ! view.editorToolButtonLit(arrange::Tool::Pencil),
              "Editor opens in its independent Arrow mode without changing Arrange");
        check(view.editorToolButtonIcon(arrange::Tool::Pencil) == Pad::Icon::Brush
              && view.editorToolButtonIcon(arrange::Tool::Eraser) == Pad::Icon::Eraser,
              "Editor uses the same brush and eraser icons as Arrange");
        check(view.perform(A::Eraser) && view.activeEditorTool() == arrange::Tool::Eraser
              && view.editorToolButtonLit(arrange::Tool::Eraser),
              "Editor tool commands update its own toolbar toggle");
        check(! view.perform(A::Scissors) && ! view.perform(A::SoloTrack), "Arrange-only actions do not leak into part editor");
        view.closeEditor();
        check(view.activeArrangeTool() == arrange::Tool::Pencil,
              "Returning to Arrange restores its previous tool");
        view.openPart({ 0, 0 });
        check(view.activeEditorTool() == arrange::Tool::Eraser
              && view.editorToolButtonLit(arrange::Tool::Eraser),
              "Reopening Editor restores its previous tool and highlight");
        check(view.perform(A::Eraser) && view.activeEditorTool() == arrange::Tool::Arrow
              && ! view.editorToolButtonLit(arrange::Tool::Eraser)
              && view.activeArrangeTool() == arrange::Tool::Pencil,
              "Toggling Editor's active tool off leaves Arrange unchanged");
        Map toolKeys(directory.getChildFile("tool-keys.xml"));
        check(toolKeys.assign(A::Pencil, K('B')).isEmpty()
              && toolKeys.find(K('B'), Editor) == A::Pencil
              && view.perform(toolKeys.find(K('B'), Editor))
              && view.activeEditorTool() == arrange::Tool::Pencil
              && view.perform(toolKeys.find(K('B'), Editor))
              && view.activeEditorTool() == arrange::Tool::Arrow,
              "A customized Editor shortcut uses the same toggle path as its toolbar");
        check(view.perform(A::Quantize), "Editor quantize remains available");
        view.closeEditor();
    }

    processor->song.edit([] (rebirth1000::Song& song)
    {
        rebirth1000::replaceAutomation(song.tracks[rebirth1000::Rack::M808].automation, "mixLevel",
                                   { { 0, 0.25f }, { rebirth1000::ticksPerBar, 0.75f } });
        rebirth1000::replaceAutomation(song.fx, "reverbDecay",
                                   { { rebirth1000::ticksPerStep, 0.2f }, { 2 * rebirth1000::ticksPerStep, 0.6f } });
        rebirth1000::Part trimmed;
        trimmed.name = "Source offset test";
        trimmed.start = 4 * rebirth1000::ticksPerBar;
        trimmed.length = 2 * rebirth1000::ticksPerBar;
        trimmed.sourceOffset = rebirth1000::ticksPerBar;
        trimmed.notes = { { 0, rebirth1000::ticksPerStep, 60, 100 },
                          { rebirth1000::ticksPerBar, rebirth1000::ticksPerStep, 62, 100 },
                          { 2 * rebirth1000::ticksPerBar, rebirth1000::ticksPerStep, 64, 100 } };
        trimmed.automation = {
            { "cutoff", { { rebirth1000::ticksPerBar, 0.25f },
                            { 2 * rebirth1000::ticksPerBar, 0.75f } },
              rebirth1000::AutoLane::Interpolation::Linear }
        };
        song.tracks[rebirth1000::Rack::M101].parts.push_back(std::move(trimmed));
    });
    processor->setTrackMuted(rebirth1000::Rack::M808, true);
    processor->setTrackSoloed(rebirth1000::Rack::M303, true);
    processor->rack.track(rebirth1000::Rack::M808).setChain({ 0, 1, 0, 3 });
    processor->rack.track(rebirth1000::Rack::M808).enableChain(true);
    auto& acid = processor->rack.track(rebirth1000::Rack::M303).acid;
    acid.seed = 987654321; acid.type = 73; acid.density = 81; acid.melody = 14; acid.rhythm = 9;
    acid.rate = 1; acid.gate = 66; acid.accent = 77; acid.slide = 48; acid.octaves = 3; acid.transpose = -7;
    acid.pitchLock = true; acid.gateLock = true;
    processor->rack.drum808.effects.depth = 0.73f;
    processor->rack.drum808.effects.speed = 0.31f;
    processor->rack.drum808.effects.fl[tr808::Voice::SD] = true;
    processor->rack.drum808.effects.fl[tr808::Voice::CH] = true;
    processor->rack.fx.set(processor->rack.fx.indexOf("reverbType"), 1.0f);
    processor->rack.fx.set(processor->rack.fx.indexOf("springDecay"), 0.81f);
    processor->rack.fx.set(processor->rack.fx.indexOf("springTension"), 0.29f);
    processor->rack.fx.set(processor->rack.fx.indexOf("springPre"), 0.12f);
    processor->rack.fx.set(processor->rack.fx.indexOf("compMaster"), 1.0f);
    auto& automatedPattern = processor->rack.track(rebirth1000::Rack::M303).pattern(2);
    const auto automatedParam = processor->rack.paramId(rebirth1000::Rack::M303, 0);
    automatedPattern.automation = { { automatedParam,
                                      { { 0, 0.2f }, { rebirth1000::ticksPerBar, 0.8f } },
                                      rebirth1000::AutoLane::Interpolation::Linear } };
    automatedPattern.automation[0].lengthSteps = 5;
    automatedPattern.automation.push_back({"mixPan", {}, rebirth1000::AutoLane::Interpolation::Step, false, 7});
    processor->rack.publishPatternAutomation(rebirth1000::Rack::M303, 2);
    processor->rack.sampler950.track.patterns[5].velocities[4] = 37;
    processor->rack.synth106.knobs.set(processor->rack.synth106.knobs.indexOf("freq"), -2.25f);
    processor->rack.drum808.effects.rvb[tr808::Voice::LT] = 0.67f;
    processor->rack.drum808.effects.rvb[tr808::Voice::LC] = 0.21f;
    processor->rack.fx.set(processor->rack.fx.indexOf("sendSpringDecay"), 0.37f);
    const char* sendControls[] = {"sendToSpring", "sendSpringHPF", "sendSpringRes", "sendSpringLFO", "sendSpringRate"};
    for (const auto* id : sendControls)
    {
        const auto index = processor->rack.paramIndex(rebirth1000::Rack::M808, id);
        check(index >= 0 && processor->rack.paramIndex(rebirth1000::Rack::M909, id) >= 0,
              "shared send parameter exists in both drums");
        processor->rack.paramSet(rebirth1000::Rack::M808, index, .8f);
    }
    const auto savedRack = processor->save();
    auto loaded = std::make_unique<RebirthProcessor>();
    loaded->load(savedRack);
    for (const auto* id : sendControls)
    {
        const int index = loaded->rack.fx.indexOf(id);
        check(loaded->rack.fx.get(index) == processor->rack.fx.get(index), "shared send setting survives project reload");
    }
    check(loaded->rack.drum808.effects.rvb[tr808::Voice::LT] == 0.67f
          && loaded->rack.drum808.effects.rvb[tr808::Voice::LC] == 0.21f
          && loaded->rack.fx.read().sendSpringDecay == 0.37f,
          "paired drum voices restore independent RVB sends and send-tank controls");
    check(loaded->rack.sampler950.track.patterns[5].velocityAt(4, 100, 127) == 37,
          "950 step velocities survive project reload");
    check(loaded->rack.synth106.currentFactory() && loaded->rack.synth106.knobs.read().freq == -2.25f,
          "Factory-bank revision and edited 106 cutoff survive project reload");
    check(loaded->trackMuted(rebirth1000::Rack::M808)
          && loaded->rack.channel[rebirth1000::Rack::M808].mute.load()
          && loaded->trackSoloed(rebirth1000::Rack::M303)
          && loaded->rack.channel[rebirth1000::Rack::M303].solo.load(),
          "Shared Mute and Solo survive project save and load in both views");
    check(loaded->rack.track(rebirth1000::Rack::M808).chainEnabled.load()
          && loaded->rack.track(rebirth1000::Rack::M808).chain() == std::vector<int>({ 0, 1, 0, 3 }),
          "Pattern chains, including repeated entries, survive project save and load");
    const auto& loadedPatternAutomation = loaded->rack.track(rebirth1000::Rack::M303).pattern(2).automation;
    check(loadedPatternAutomation.size() == 2 && loadedPatternAutomation[0].lengthSteps == 5
          && loadedPatternAutomation[1].lengthSteps == 7 && loadedPatternAutomation[1].points.empty() && loadedPatternAutomation[0].param == automatedParam
          && loadedPatternAutomation[0].points.size() == 2
          && loadedPatternAutomation[0].interpolation == rebirth1000::AutoLane::Interpolation::Linear,
          "Pattern-relative Rack automation points and interpolation survive project save and load");
    const auto& loadedAcid = loaded->rack.track(rebirth1000::Rack::M303).acid;
    check(loadedAcid.seed == acid.seed && loadedAcid.type == 73 && loadedAcid.density == 81
          && loadedAcid.melody == 14 && loadedAcid.rhythm == 9 && loadedAcid.rate == 1
          && loadedAcid.gate == 66 && loadedAcid.accent == 77 && loadedAcid.slide == 48
          && loadedAcid.octaves == 3 && loadedAcid.transpose == -7
          && loadedAcid.pitchLock && loadedAcid.gateLock && ! loadedAcid.rhythmLock,
          "Acid generator settings persist independently with the track");
    check(std::abs(loaded->rack.drum808.effects.depth.load() - 0.73f) < 1.0e-6f
          && std::abs(loaded->rack.drum808.effects.speed.load() - 0.31f) < 1.0e-6f
          && loaded->rack.drum808.effects.fl[tr808::Voice::SD].load()
          && loaded->rack.drum808.effects.fl[tr808::Voice::CH].load()
          && ! loaded->rack.drum808.effects.fl[tr808::Voice::BD].load(),
          "Per-drum-machine Flanger settings and independent voice routes survive save/load");
    check((int) loaded->rack.fx.get(loaded->rack.fx.indexOf("reverbType")) == 1
          && std::abs(loaded->rack.fx.get(loaded->rack.fx.indexOf("springDecay")) - 0.81f) < 1.0e-6f
          && std::abs(loaded->rack.fx.get(loaded->rack.fx.indexOf("springTension")) - 0.29f) < 1.0e-6f
          && std::abs(loaded->rack.fx.get(loaded->rack.fx.indexOf("springPre")) - 0.12f) < 1.0e-6f
          && loaded->rack.fx.get(loaded->rack.fx.indexOf("compMaster")) > 0.5f,
          "Spring Reverb settings, selected type, and COMP switch survive save/load");
    const auto& loadedParts = loaded->song.song().tracks[rebirth1000::Rack::M101].parts;
    const auto loadedTrim = std::find_if(loadedParts.begin(), loadedParts.end(), [] (const rebirth1000::Part& part)
    {
        return part.name == "Source offset test";
    });
    check(loadedTrim != loadedParts.end() && loadedTrim->start == 4 * rebirth1000::ticksPerBar
          && loadedTrim->length == 2 * rebirth1000::ticksPerBar && loadedTrim->sourceOffset == rebirth1000::ticksPerBar
          && loadedTrim->notes.size() == 3 && loadedTrim->automation.size() == 1
          && loadedTrim->automation[0].points.size() == 2
          && loadedTrim->automation[0].interpolation == rebirth1000::AutoLane::Interpolation::Linear,
          "A left-trimmed clip preserves source offset, hidden notes, and automation through save/load");
    check(loaded->masterRoot() == 6 && loaded->masterScale() == rebirth1000::ScaleType::Dorian
          && loaded->trackScaleLocked(rebirth1000::Rack::M303)
          && ! loaded->trackScaleLocked(rebirth1000::Rack::M101),
          "Master key, scale, and independent track Scale Locks survive project save and load");

    // Exercise every historical slot ID, including second instances and a user track name.
    {
        const char* const oldNames[] = { "Mz303", "Mz101", "Mz808", "Mz909", "Mz950", "Mz7", "Mz106" };
        const char* const labels[] = { "303", "101", "808", "909", "950", "dx7", "106" };
        auto oldProject = savedRack.createCopy();
        auto tracks = oldProject.getChildWithName("Song");
        int slot = 0;
        for (auto track : tracks)
        {
            if (!track.hasType("Track")) continue;
            const auto suffix = slot >= 7 ? " 2" : "";
            const auto oldName = juce::String(oldNames[slot % 7]) + suffix;
            track.setProperty("machine", oldName, nullptr);
            track.setProperty("name", slot == 1 ? juce::String("My Lead") : oldName, nullptr);
            ++slot;
        }
        auto migrated = std::make_unique<RebirthProcessor>();
        migrated->load(oldProject);
        bool correct = slot == rebirth1000::Rack::channels;
        for (int m = 0; m < slot; ++m)
        {
            const auto expected = std::string(labels[m % 7]) + (m >= 7 ? " 2" : "");
            const auto& track = migrated->song.song().tracks.at(m);
            correct &= expected == rebirth1000::machineName(m) && track.machine == m
                       && track.name == (m == 1 ? "My Lead" : expected);
        }
        check(correct, "Legacy instrument slots acquire the current labels and retain custom track names");
    }
    // Optional read-only smoke test against a real project from an earlier release.
    const auto legacyFile = juce::SystemStats::getEnvironmentVariable("REBIRTH1000_LEGACY_PROJECT", {});
    if (legacyFile.isNotEmpty())
    {
        const auto xml = juce::XmlDocument::parse(juce::File(legacyFile));
        const auto original = xml ? juce::ValueTree::fromXml(*xml) : juce::ValueTree{};
        auto project = std::make_unique<RebirthProcessor>();
        project->load(original);
        auto converted = project->save();
        auto tracks = original.getChildWithName("Song");
        bool intact = original.hasType("MzDebirth") && tracks.getNumChildren() > 0;
        for (const auto track : tracks)
        {
            if (!track.hasType("Track")) continue;
            const auto id = track.getProperty("machine").toString();
            auto label = id.substring(2);
            if (label == "7" || label == "7 2") label = "dx7" + label.substring(1);
            const auto convertedTrack = converted.getChildWithName("Song").getChildWithProperty("machine", label);
            intact &= convertedTrack.isValid() && convertedTrack.getNumChildren() == track.getNumChildren()
                   && convertedTrack.getProperty("name").toString() ==
                          (track.getProperty("name").toString() == id ? label : track.getProperty("name").toString());
        }
        project->load(converted);
        check(intact && project->save().isEquivalentTo(converted), "Real legacy project migrates and round-trips");
    }
    auto legacyScale = savedRack.createCopy();
    legacyScale.removeProperty("masterRoot", nullptr);
    legacyScale.removeProperty("masterScale", nullptr);
    auto legacyScaleSong = legacyScale.getChildWithName("Song");
    for (auto trackNode : legacyScaleSong)
        if (trackNode.hasType("Track")) trackNode.removeProperty("scaleLock", nullptr);
    for (auto machine : legacyScale)
        for (auto pattern : machine)
            if (pattern.hasType("Pattern"))
                for (auto lane : pattern)
                    if (lane.hasType("Automation")) lane.removeProperty("lengthSteps", nullptr);
    auto legacyScaleLoaded = std::make_unique<RebirthProcessor>();
    legacyScaleLoaded->load(legacyScale);
    const auto& legacyPattern = legacyScaleLoaded->rack.track(rebirth1000::Rack::M303).pattern(2);
    check(!legacyPattern.automation.empty() && legacyPattern.automation.front().lengthSteps == legacyPattern.len(),
          "A legacy Rack automation lane inherits its saved note length");
    bool legacyLocksOff = true;
    for (int machine = 0; machine < rebirth1000::Rack::channels; ++machine)
        legacyLocksOff &= ! legacyScaleLoaded->trackScaleLocked(machine);
    check(legacyScaleLoaded->masterRoot() == 0
          && legacyScaleLoaded->masterScale() == rebirth1000::ScaleType::Major && legacyLocksOff,
          "Older projects default safely to C Major with every Scale Lock disabled");

    auto legacyOffsets = savedRack.createCopy();
    if (auto songNode = legacyOffsets.getChildWithName("Song"); songNode.isValid())
        for (auto trackNode : songNode)
            for (auto partNode : trackNode)
                if (partNode.hasType("Part")) partNode.removeProperty("sourceOffset", nullptr);
    auto legacyOffsetsLoaded = std::make_unique<RebirthProcessor>();
    legacyOffsetsLoaded->load(legacyOffsets);
    bool offsetsZero = true;
    for (const auto& track : legacyOffsetsLoaded->song.song().tracks)
        for (const auto& part : track.parts) offsetsZero &= part.sourceOffset == 0;
    check(offsetsZero, "Older projects without source offsets load every clip from source tick zero");

    auto legacyChains = savedRack.createCopy();
    for (auto machine : legacyChains)
    {
        machine.removeProperty("chainEnabled", nullptr);
        machine.removeProperty("chain", nullptr);
    }
    auto legacyChainsLoaded = std::make_unique<RebirthProcessor>();
    legacyChainsLoaded->load(legacyChains);
    check(! legacyChainsLoaded->rack.track(rebirth1000::Rack::M808).chainEnabled.load()
          && legacyChainsLoaded->rack.track(rebirth1000::Rack::M808).chain().empty(),
          "Older projects load with pattern chaining disabled");

    auto legacyEffects = savedRack.createCopy();
    for (auto machine : legacyEffects)
    {
        machine.removeProperty("flDepth", nullptr); machine.removeProperty("flSpeed", nullptr);
        machine.removeProperty("flVoices", nullptr);
        for (int v = 0; v < rebirth1000::DrumEffects::maxVoices; ++v)
            machine.removeProperty("rvbSend" + juce::String(v), nullptr);
    }
    if (auto effects = legacyEffects.getChildWithName("Effects"); effects.isValid())
    {
        effects.removeProperty("reverbType", nullptr); effects.removeProperty("springDecay", nullptr);
        effects.removeProperty("springTension", nullptr); effects.removeProperty("springPre", nullptr);
    }
    auto legacyEffectsLoaded = std::make_unique<RebirthProcessor>();
    legacyEffectsLoaded->load(legacyEffects);
    check(legacyEffectsLoaded->rack.drum808.effects.rvb[tr808::Voice::LT] == 0.f,
          "older racks restore silent per-voice spring sends");
    bool allFlOff = true;
    for (int voice = 0; voice < tr808::Voice::count; ++voice) allFlOff &= ! legacyEffectsLoaded->rack.drum808.effects.fl[voice].load();
    check(allFlOff && legacyEffectsLoaded->rack.fx.get(legacyEffectsLoaded->rack.fx.indexOf("reverbType")) == 0.0f,
          "Older projects default every FL route off and retain standard Reverb");

    auto standard = savedRack.createCopy();
    standard.getChildWithName("Effects").setProperty("reverbType", 0, nullptr);
    legacyEffectsLoaded->load(standard);
    check(legacyEffectsLoaded->rack.fx.get(legacyEffectsLoaded->rack.fx.indexOf("reverbType")) == 0,
          "Explicit standard Reverb survives project loading");
    standard.removeChild(standard.getChildWithName("Effects"), nullptr);
    legacyEffectsLoaded->load(standard);
    check(legacyEffectsLoaded->rack.fx.get(legacyEffectsLoaded->rack.fx.indexOf("reverbType")) == 0,
          "Projects without any effects block retain standard Reverb");
    legacyEffectsLoaded->startAfresh(RebirthProcessor::Fresh::Empty);
    check(legacyEffectsLoaded->rack.fx.get(legacyEffectsLoaded->rack.fx.indexOf("reverbType")) == 1,
          "New after loading a room project restores Spring Reverb");

    const rebirth1000::Song notesBeforeScale = loaded->song.song();
    const auto playbackBeforeScale = rebirth1000::compile(notesBeforeScale, &loaded->rack);
    loaded->setMasterRoot(11);
    loaded->setMasterScale(rebirth1000::ScaleType::Blues);
    loaded->setTrackScaleLocked(rebirth1000::Rack::M303, false);
    loaded->setTrackScaleLocked(rebirth1000::Rack::M303, true);
    const auto playbackAfterScale = rebirth1000::compile(loaded->song.song(), &loaded->rack);
    const bool sameScaleEvents = playbackAfterScale.events.size() == playbackBeforeScale.events.size()
        && std::equal(playbackAfterScale.events.begin(), playbackAfterScale.events.end(), playbackBeforeScale.events.begin(),
                      [] (const rebirth1000::SongEvent& a, const rebirth1000::SongEvent& b)
                      {
                          return a.tick == b.tick && a.endTick == b.endTick && a.machine == b.machine
                              && a.key == b.key && a.velocity == b.velocity && a.slide == b.slide
                              && a.shuffle == b.shuffle && a.program == b.program;
                      });
    check(sameScaleEvents,
          "Changing visual scale filtering leaves MIDI playback events byte-for-byte unchanged");

    auto legacyConflict = savedRack.createCopy();
    auto legacySong = legacyConflict.getChildWithName("Song");
    for (auto trackNode : legacySong)
        if (trackNode.hasType("Track") && trackNode.getProperty("machine").toString() == rebirth1000::machineName(rebirth1000::Rack::M808))
            trackNode.setProperty("mute", false, nullptr);
    auto legacyMixer = legacyConflict.getChildWithName("Mixer");
    for (auto channelNode : legacyMixer)
        if (channelNode.getProperty("machine").toString() == rebirth1000::machineName(rebirth1000::Rack::M808))
            channelNode.setProperty("mute", true, nullptr);
    auto migrated = std::make_unique<RebirthProcessor>();
    migrated->load(legacyConflict);
    check(migrated->trackMuted(rebirth1000::Rack::M808)
          && migrated->rack.channel[rebirth1000::Rack::M808].mute.load(),
          "Legacy conflicting Rack/Song mute loads conservatively as one shared mute");
    const auto& loadedTrackLanes = loaded->song.song().tracks[rebirth1000::Rack::M808].automation;
    const auto& loadedFxLanes = loaded->song.song().fx;
    const auto trackLane = std::find_if(loadedTrackLanes.begin(), loadedTrackLanes.end(), [] (const rebirth1000::AutoLane& lane)
    {
        return lane.param == "mixLevel";
    });
    const auto fxLane = std::find_if(loadedFxLanes.begin(), loadedFxLanes.end(), [] (const rebirth1000::AutoLane& lane)
    {
        return lane.param == "reverbDecay";
    });
    check(trackLane != loadedTrackLanes.end() && trackLane->points.size() == 2
          && trackLane->points[0] == rebirth1000::AutoPoint { 0, 0.25f }
          && trackLane->points[1] == rebirth1000::AutoPoint { rebirth1000::ticksPerBar, 0.75f }
          && fxLane != loadedFxLanes.end() && fxLane->points.size() == 2,
          "Manually edited track and FX automation survives project save and load");
    const auto playback = rebirth1000::compile(loaded->song.song(), &loaded->rack);
    const int levelIndex = loaded->rack.paramIndex(rebirth1000::Rack::M808, "mixLevel");
    const auto playLane = std::find_if(playback.automation.begin(), playback.automation.end(), [levelIndex] (const rebirth1000::PlayLane& lane)
    {
        return lane.owner == rebirth1000::Rack::M808 && lane.index == levelIndex;
    });
    check(playLane != playback.automation.end() && ! playLane->stepped
          && std::abs(rebirth1000::automationAt(playLane->points, rebirth1000::ticksPerBar / 2, playLane->stepped) - 0.5f) < 1.0e-6f,
          "Loaded, manually drawn continuous automation compiles for linear playback");
    auto& track = processor->rack.track(0);
    auto& channel = processor->rack.channel[0];
    track.selected = 0; track.current = 0; channel.stopWanted = true;
    PatternPanel::chooseNumber(track, channel, false, false, 3);
    check(track.selected == 3 && track.current == 3 && ! channel.stopWanted, "Pattern selection while stopped updates current pattern and resumes machine");
    PatternPanel::chooseBank(track, true, 2);
    check(track.selected == 19 && track.current == 3, "Bank changes preserve pattern number and defer playback switch");
    PatternPanel::chooseNumber(track, channel, true, true, 4);
    check(track.selected == 20 && channel.liveWanted && track.current == 3, "Pattern selection during song requests live takeover");
    PatternPanel::chooseNumber(track, channel, true, true, 4);
    check(! channel.liveWanted, "Selecting same live pattern hands back to song");
    // Only the uniquely created test directory is removed; real settings are untouched.
    if (directory.isAChildOf(juce::File::getSpecialLocation(juce::File::tempDirectory))
        && directory.getFileName().startsWith("Rebirth1000-shortcut-test")) directory.deleteRecursively();
    std::cout << (failures == 0 ? "All shortcut checks passed\n" : "Shortcut checks failed\n");
    return failures == 0 ? 0 : 1;
}
