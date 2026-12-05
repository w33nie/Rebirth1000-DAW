// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "DrumRack.h"

using namespace rebirth1000;

int paintDrumStepRange(DrumPattern& pattern, int row, int firstStep, int lastStep, bool on)
{
    if (row < 0 || row >= DrumPattern::rows) return 0;
    firstStep = juce::jlimit(0, stepsPerPattern - 1, firstStep);
    lastStep = juce::jlimit(0, stepsPerPattern - 1, lastStep);
    if (firstStep > lastStep) std::swap(firstStep, lastStep);

    int changed = 0;
    for (int step = firstStep; step <= lastStep; ++step)
    {
        if (pattern.get(row, step) == on) continue;
        pattern.set(row, step, on);
        ++changed;
    }
    return changed;
}

DrumRack::DrumRack(Track<DrumPattern>& t, DrumEffects& effects, Channel& c, std::function<bool()> p,
                   const Theme& th, std::vector<VoiceSpec> list, Palette pal, Rack& rack, int owner)
    : track(t), rack(rack), owner(owner), drumEffects(effects), playing(p), theme(th), palette(std::move(pal)),
      patterns(t, c, p), voiceList(std::move(list)), automation(rack, t, owner, true), strip(c, th.name)
{
    patterns.setTrackName(th.name);
    patterns.onChange = [this] { this->rack.publishPatternAutomation(this->owner, patterns.patternIndex()); automation.refresh(); repaint(); };
    const int pads = (int) voiceList.size() + 1;
    for (int pad = 0; pad < pads; ++pad)
    {
        auto v = std::make_unique<Pad>(pad == 0 ? "AC" : voiceList[(size_t) pad - 1].code);
        v->setTooltip(pad == 0 ? juce::String("Accent: every instrument struck on these steps is accented.")
                               : juce::String(voiceList[(size_t) pad - 1].name));
        v->setFace(palette.selectFace, palette.selectInk);
        v->setCentredText(true);
        v->setMarkedColour(palette.markedColour);
        v->onPress = [this, pad] { selectVoice(pad); };
        addAndMakeVisible(*v);
        voices.push_back(std::move(v));
        auto mute = std::make_unique<Pad>(pad == 0 ? "UNMUTE ALL" : "M");
        mute->setShowsLed(false);
        mute->setLitFace(true);
        mute->setLedColour(colours::ledRed);
        mute->setCentredText(true);
        mute->setTooltip(pad == 0 ? "Unmute every voice in this pattern" : juce::String("Mute ") + voiceList[pad - 1].name + " in this pattern");
        mute->onPress = [this, pad]
        {
            const int index = track.selected.load();
            auto& mask = track.patterns[index].mutedVoices;
            const unsigned before = mask.load();
            const unsigned after = pad ? before ^ (1u << (pad - 1)) : 0;
            if (before == after) return;
            mask = after;
            track.rememberEdit({index, {}, {}, [&mask, before, after](bool redo) { mask = redo ? after : before; }});
            showRow();
        };
        addAndMakeVisible(*mute);
        mutes.push_back(std::move(mute));
    }

    for (int s = 0; s < stepsPerPattern; ++s)
    {
        steps[s].setFace(palette.stepFace(s), palette.stepInk);
        steps[s].setLedColour(palette.ledColour);
        steps[s].setLedOffColour(palette.ledOffColour);
        steps[s].setTooltip("Step " + juce::String(s + 1));
        steps[s].addMouseListener(this, false);
        addAndMakeVisible(steps[s]);
    }

    fold.setInk(th.ink);
    fold.setLabel("SOUND");   // the knobs: the steps under them stay
    fold.onToggle = [this]
    {
        for (auto& c : controls) c->setVisible(fold.isOpen());
        if (onFold) onFold();
    };
    addAndMakeVisible(fold);

    addAndMakeVisible(patterns);
    addAndMakeVisible(automation);
    master.setFace(palette.selectFace, palette.selectInk);
    master.setCentredText(true);
    master.onPress = [this] { selectMaster(); };
    addAndMakeVisible(master);
    addAndMakeVisible(strip);
    showRow();
    updateAutomationContext(-2);
}

void DrumRack::configureFlSwitches()
{
    for (size_t voice = 0; voice < voiceList.size(); ++voice)
    {
        const int column = voiceList[voice].column;
        if (! juce::isPositiveAndBelow(column, (int) columns.size() - 1)) continue;
        auto& col = columns[(size_t) column];
        if (col.activeVoice < 0) col.activeVoice = (int) voice;
        if (col.fl == nullptr)
        {
            col.fl = std::make_unique<Pad>("FL");
            col.fl->setLedColour(colours::ledGreen);
            col.fl->setTooltip("Route the selected drum instrument through this machine's shared FLANGER.");
            auto* pad = col.fl.get();
            pad->onPress = [this, column]
            {
                auto& target = columns[(size_t) column];
                if (target.activeVoice < 0) return;
                const bool on = ! drumEffects.fl[target.activeVoice].load();
                drumEffects.fl[target.activeVoice] = on;
                ControlHooks::move(&drumEffects, 2 + target.activeVoice, on ? 1.0f : 0.0f);
                refreshFlSwitches();
            };
            addAndMakeVisible(*pad);
            auto voiceIndex = [this, column] { return columns[(size_t) column].activeVoice; };
            auto makeSend = [&](const char* label, auto& gains, int bank)
            {
                auto param = [this, voiceIndex, bank] { return 2 + bank * (int)voiceList.size() + voiceIndex(); };
                auto knob = std::make_unique<Knob>(label, 0.f, 1.f, 0.f,
                    [&gains, voiceIndex] { return gains[voiceIndex()].load(); },
                    [this, &gains, voiceIndex, param](float value)
                    {
                        gains[voiceIndex()] = value;
                        ControlHooks::move(&drumEffects, param(), value);
                    });
                knob->setName(label);
                knob->setTooltip(bank == 1 ? "Delay send for this drum voice" : "Spring reverb send for this drum voice");
                knob->setColours(colours::pad, colours::stepOrange, theme.ink);
                knob->onHeld = [this, param](bool held) { ControlHooks::hold(&drumEffects, param(), held); };
                knob->onAutomation = [this, param](bool clear) { ControlHooks::select(&drumEffects, param(), clear); };
                knob->hasAutomation = [this, param] { return ControlHooks::hasAutomation(&drumEffects, param()); };
                addAndMakeVisible(*knob);
                return knob;
            };
            col.send = makeSend("DLY", drumEffects.send, 1);
            col.rvb = makeSend("RVB", drumEffects.rvb, 2);
        }
    }
    refreshFlSwitches();
    automation.refresh();
}

void DrumRack::selectVoice(int pad)
{
    row = rowOfPad(pad);
    if (pad > 0)
    {
        const int voice = pad - 1;
        const int column = voiceList[(size_t) voice].column;
        if (juce::isPositiveAndBelow(column, (int) columns.size())) columns[(size_t) column].activeVoice = voice;
    }
    updateAutomationContext(pad - 1);
    showRow();
}

void DrumRack::selectMaster()
{
    updateAutomationContext(-1);
    showRow();
}

void DrumRack::selectAutomationParameter(const std::string& id, bool clear)
{
    int context = -1;
    if (rack.typeOf(owner) == rebirth1000::Rack::M909)
    {
        const unsigned mask = rack.automationVoices909(id);
        if (id == "accent") context = -2;
        for (int v = 0; v < (int)voiceList.size(); ++v)
            if (mask & (1u << v))
            {
                const int active = columns[(size_t)voiceList[(size_t)v].column].activeVoice;
                context = active >= 0 && (mask & (1u << active)) ? active : v;
                break;
            }
    }
    else if (id.rfind("dly", 0) == 0 || id.rfind("rvb", 0) == 0)
    {
        for (int v = 0; v < (int)voiceList.size(); ++v)
            if (id.substr(3) == voiceList[v].code) { context = v; break; }
    }
    else if (id == "accent") context = -2;
    else if (id.rfind("mix", 0) != 0 && id.rfind("send", 0) != 0 && id != "volume" && id != "flDepth" && id != "flSpeed")
    {
        context = automationVoice >= 0 ? automationVoice : 0;
        bool resolved = false;
        if (automationVoice >= 0 && automationVoice < (int) voiceList.size())
        {
            const int activeColumn = voiceList[(size_t) automationVoice].column;
            for (int v = 0; v < (int) voiceList.size(); ++v)
                if (voiceList[(size_t) v].column == activeColumn)
                {
                    std::string prefix = voiceList[(size_t) v].code;
                    std::transform(prefix.begin(), prefix.end(), prefix.begin(), [] (unsigned char c) { return (char) std::tolower(c); });
                    resolved |= id.rfind(prefix, 0) == 0;
                }
        }
        if (! resolved)
            for (int v = 0; v < (int) voiceList.size(); ++v)
            {
                std::string prefix = voiceList[(size_t) v].code;
                std::transform(prefix.begin(), prefix.end(), prefix.begin(), [] (unsigned char c) { return (char) std::tolower(c); });
                if (id.rfind(prefix, 0) == 0 || id == "fl" + std::string(voiceList[(size_t) v].code)) { context = v; break; }
            }
        else if (id.rfind("fl", 0) == 0)
        {
            for (int v = 0; v < (int) voiceList.size(); ++v)
                if (id == "fl" + std::string(voiceList[(size_t) v].code)) { context = v; break; }
        }
    }
    updateAutomationContext(context);
    automation.selectParameter(id);
    if (clear) automation.clearSelectedParameter();
}

void DrumRack::updateAutomationContext(int voice)
{
    automationVoice = voice;
    std::vector<int> filtered;
    std::string prefix;
    int column = -1;
    if (voice >= 0 && voice < (int) voiceList.size())
    {
        column = voiceList[(size_t) voice].column;
        prefix = voiceList[(size_t) voice].code;
        std::transform(prefix.begin(), prefix.end(), prefix.begin(), [] (unsigned char c) { return (char) std::tolower(c); });
    }
    for (int i = 0; i < rack.paramCount(owner); ++i)
    {
        const auto id = rack.paramId(owner, i);
        bool include = false;
        if (voice == -2) include = id.rfind("accent", 0) == 0;
        else if (voice == -1)
            include = id.rfind("send", 0) == 0 || id == "volume" || id == "mixLevel" || id == "mixPan" || id == "mixDelay"
                   || id == "mixReverb" || id == "mixMute" || id == "mixDist" || id == "mixPcf"
                   || id == "mixComp" || id == "flDepth" || id == "flSpeed";
        else if (rack.typeOf(owner) == rebirth1000::Rack::M909)
            include = (rack.automationVoices909(id) & (1u << voice)) != 0;
        else
        {
            include = id == "rvb" + std::string(voiceList[(size_t) voice].code) || id == "dly" + std::string(voiceList[(size_t) voice].code) || id.rfind(prefix, 0) == 0 || id == "fl" + std::string(voiceList[(size_t) voice].code);
            // Hardware-paired voices share their physical sound controls; show those controls
            // in both contexts while retaining each voice's independent FL route.
            if (! include && column >= 0)
                for (int v = 0; v < (int) voiceList.size(); ++v)
                    if (voiceList[(size_t) v].column == column)
                    {
                        std::string p = voiceList[(size_t) v].code;
                        std::transform(p.begin(), p.end(), p.begin(), [] (unsigned char c) { return (char) std::tolower(c); });
                        include |= id.rfind(p, 0) == 0;
                    }
        }
        if (include) filtered.push_back(i);
    }
    automation.setParameterFilter(filtered);
    for (const int i : filtered)
        if (automation.parameterAutomated(rack.paramId(owner, i)))
        {
            automation.selectParameter(rack.paramId(owner, i));
            break;
        }
    master.setLit(voice == -1);
}

void DrumRack::refreshFlSwitches()
{
    for (auto& col : columns)
        if (col.fl != nullptr && col.activeVoice >= 0)
        {
            col.fl->setLit(drumEffects.fl[col.activeVoice].load());
            col.send->refresh();
            col.rvb->refresh();
        }
}

// which pattern row each select pad shows: AC first, then the instruments
int DrumRack::rowOfPad(int pad) const { return pad == 0 ? DrumPattern::accentRow : pad - 1; }

int DrumRack::stepOf(const juce::Component* component) const
{
    for (int step = 0; step < stepsPerPattern; ++step)
        if (component == &steps[step]) return step;
    return -1;
}

void DrumRack::mouseDown(const juce::MouseEvent& e)
{
    const int step = stepOf(e.eventComponent);
    if (step < 0 || e.mods.isPopupMenu()) return;

    paintPattern = track.selected.load();
    finishSteps = track.beginWordEdit<DrumPattern::rows>(paintPattern, track.patterns[paintPattern].hits);
    paintRow = row;
    paintOn = ! track.patterns[paintPattern].get(paintRow, step);
    painting = true;
    paintedSteps.reset();
    paintedSteps.set((size_t) step);
    paintLastX = e.getEventRelativeTo(this).position.x;
    paintDrumStepRange(track.patterns[paintPattern], paintRow, step, step, paintOn);
    showRow();
}

void DrumRack::applyPaintedSteps(float fromX, float toX)
{
    if (! painting || track.selected.load() != paintPattern || row != paintRow)
    {
        finishPainting();
        return;
    }

    const float left = juce::jmin(fromX, toX), right = juce::jmax(fromX, toX);
    int first = stepsPerPattern, last = -1;
    for (int step = 0; step < stepsPerPattern; ++step)
    {
        const auto bounds = steps[step].getBounds().toFloat();
        if (right < bounds.getX() || left > bounds.getRight()) continue;
        first = juce::jmin(first, step);
        last = juce::jmax(last, step);
    }
    if (last < first) return; // the pointer moved only within a gap

    bool changed = false;
    for (int step = first; step <= last; ++step)
    {
        if (paintedSteps.test((size_t) step)) continue;
        paintedSteps.set((size_t) step);
        changed |= paintDrumStepRange(track.patterns[paintPattern], paintRow, step, step, paintOn) != 0;
    }
    if (changed) showRow();
}

void DrumRack::mouseDrag(const juce::MouseEvent& e)
{
    if (! painting) return;
    const float x = e.getEventRelativeTo(this).position.x;
    applyPaintedSteps(paintLastX, x);
    paintLastX = x;
}

void DrumRack::mouseUp(const juce::MouseEvent&)
{
    finishPainting();
}

void DrumRack::finishPainting()
{
    if (finishSteps) { finishSteps(); finishSteps = {}; }
    painting = false;
    paintPattern = paintRow = -1;
    paintedSteps.reset();
}

void DrumRack::showRow()
{
    const auto& pat = track.edited();
    const int length = pat.len();

    for (size_t pad = 0; pad < voices.size(); ++pad)
    {
        mutes[pad]->setLit(pad && (pat.mutedVoices.load() & (1u << (pad - 1))));
        voices[pad]->setLit(automationVoice != -1 && rowOfPad((int) pad) == row);
        voices[pad]->setMarked(! pat.rowIsEmpty(rowOfPad((int) pad)));
    }

    for (int s = 0; s < stepsPerPattern; ++s)
    {
        steps[s].setLit(pat.get(row, s));
        steps[s].setAlpha(s < length ? 1.0f : 0.4f);
    }
}

void DrumRack::follow()
{
    for (auto& c : controls) refreshControl(*c);
    strip.refresh();
    refreshFlSwitches();
}

void DrumRack::refresh()
{
    for (auto& c : controls) refreshControl(*c);
    strip.refresh();
    showRow();
    refreshFlSwitches();
    automation.refresh();
}

void DrumRack::tick(bool blinkPhase)
{
    if (painting && (! juce::ModifierKeys::getCurrentModifiersRealtime().isLeftButtonDown()
                     || track.selected.load() != paintPattern || row != paintRow))
        finishPainting();
    patterns.tick(blinkPhase);
    strip.tick();
    showRow();

    const int pos = playing() && track.current == track.selected ? track.position.load() : -1;
    for (int s = 0; s < stepsPerPattern; ++s)
        steps[s].setMarked(s == pos);
}

int DrumRack::preferredHeight() const
{
    const int knobs = isFolded() ? 0 : maxKnobs * knobHeight + labelHeight + 4 + 2 * sendHeight;
    const int height = 8 + 30 + FoldBar::height + 4 + knobs + 8 + 16 + 24 + 8 + 44 + 4
                     + RackAutomationLane::drumHeight + 10;
    return isFolded() ? juce::jmax(foldedMinimum, height) : height;
}

void DrumRack::setFolded(bool f)
{
    if (f == isFolded()) return;
    fold.setOpen(! f);
    for (auto& c : controls) c->setVisible(! f);
}

void DrumRack::resized()
{
    const bool folded = isFolded();
    patterns.setCompact(folded);
    strip.setCompact(folded);

    auto r = getLocalBounds();
    patterns.setBounds(r.removeFromLeft(168).withHeight(folded ? PatternPanel::compactHeight : PatternPanel::height));
    r.removeFromLeft(6);
    strip.setBounds(r.removeFromRight(84));
    r.removeFromRight(6);
    face = r;

    auto inner = r.reduced(10, 8);
    inner.removeFromTop(30);   // the name
    fold.setBounds(inner.removeFromTop(FoldBar::height));
    inner.removeFromTop(4);

    // the knob columns, the label under each - none, folded
    auto knobArea = inner.removeFromTop(folded ? 0 : maxKnobs * knobHeight + labelHeight);
    if (! folded) inner.removeFromTop(4);
    const int w = knobArea.getWidth() / juce::jmax(1, (int) columns.size());
    for (auto& col : columns)
    {
        col.area = knobArea.removeFromLeft(w);
        auto k = col.area;
        for (auto* c : col.controls)
            c->setBounds(k.removeFromTop(knobHeight).withSizeKeepingCentre(juce::jmin(w, 56), knobHeight));
        if (col.fl != nullptr)
        {
            col.fl->setVisible(! folded);
            col.send->setVisible(! folded);
            col.rvb->setVisible(! folded);
            col.send->setBounds(col.area.withY(col.area.getBottom()).withHeight(sendHeight).withSizeKeepingCentre(34, sendHeight));
            col.rvb->setBounds(col.send->getBounds().translated(0, sendHeight));
            auto band = col.area.withTrimmedTop(col.area.getHeight() - labelHeight);
            if (! folded) col.fl->setBounds(band.withSizeKeepingCentre(34, 18));
        }
    }

    inner.removeFromTop(8);
    if (! folded) inner.removeFromTop(2 * sendHeight);
    auto muteRow = inner.removeFromTop(14);
    inner.removeFromTop(2);
    auto select = inner.removeFromTop(24);
    for (size_t pad = 0; pad < voices.size(); ++pad)
    {
        const int column = pad == 0 ? 0 : voiceList[pad - 1].column;
        if (! juce::isPositiveAndBelow(column, (int) columns.size())) continue;
        int count = pad == 0 ? 1 : (int) std::count_if(voiceList.begin(), voiceList.end(),
                                                       [column] (const auto& voice) { return voice.column == column; });
        int index = 0;
        if (pad > 0)
            for (size_t i = 0; i + 1 < pad; ++i) if (voiceList[i].column == column) ++index;
        auto area = columns[(size_t) column].area.withY(select.getY()).withHeight(select.getHeight()).reduced(2, 0);
        constexpr int selectGap = 3;
        const int width = juce::jmax(1, (area.getWidth() - selectGap * (count - 1)) / count);
        mutes[pad]->setBounds(area.getX() + index * (width + selectGap), muteRow.getY(), width, muteRow.getHeight());
        voices[pad]->setBounds(area.getX() + index * (width + selectGap), area.getY(), width, area.getHeight());
    }
    if (! columns.empty())
    {
        auto area = columns.back().area.withY(select.getY()).withHeight(select.getHeight()).reduced(2, 0);
        master.setBounds(area);
    }

    inner.removeFromTop(8);
    auto keys = inner.removeFromTop(juce::jmin(inner.getHeight(), 44));
    const float kw = (float) keys.getWidth() / (float) stepsPerPattern;
    for (int s = 0; s < stepsPerPattern; ++s)
        steps[s].setBounds(keys.getX() + juce::roundToInt(kw * (float) s) + 1, keys.getY(),
                           juce::roundToInt(kw) - 3, keys.getHeight());
    inner.removeFromTop(4);
    automation.layoutInRow(inner.removeFromTop(RackAutomationLane::drumHeight), patterns.getBounds());
}

void DrumRack::paint(juce::Graphics& g)
{
    theme.drawFace(g, face);
    theme.drawTitle(g, face.reduced(12, 8).removeFromTop(26));

    // a coloured band under each column's knobs, with its name, as on the hardware
    const int n = isFolded() ? 0 : (int) columns.size();
    for (int c = 0; c < n; ++c)
    {
        const auto& col = columns[(size_t) c];
        if (c == 0)
        {
            auto label = col.area.withTrimmedTop(col.area.getHeight() - labelHeight).reduced(3, 0);
            g.setColour(palette.band(c, n));
            g.fillRoundedRectangle(label.toFloat(), 2.0f);
            g.setColour(theme.ink);
            g.setFont(fonts::bold(8.5f));
            g.drawFittedText(col.label, label, juce::Justification::centred, 2, 0.7f);
        }

        if (c > 0)
        {
            g.setColour(theme.ink.withAlpha(0.18f));
            g.fillRect(col.area.getX(), col.area.getY(), 1, col.area.getHeight() - labelHeight - 2);
        }
    }


}
