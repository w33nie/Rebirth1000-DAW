// Rebirth1000 - pattern-relative Rack automation editor.
// Free software under the GNU AGPL v3; see LICENSE.

#include "RackAutomationLane.h"
#include "Widgets.h"

using namespace rebirth1000;

namespace
{
const juce::Colour back { 0xff17191d };
const juce::Colour grid { 0xff34373d };
const juce::Colour curve { 0xffe04444 };

std::unique_ptr<juce::Drawable> dot(bool present, bool selected)
{
    auto d = std::make_unique<juce::DrawablePath>();
    juce::Path p;
    if (present) p.addEllipse(2.0f, 2.0f, 7.0f, 7.0f);
    d->setPath(p);
    d->setFill(present ? curve : juce::Colours::transparentBlack);
    if (selected) d->setStrokeFill(colours::light);
    return d;
}
}

RackAutomationLane::RackAutomationLane(Rack& r, TrackBase& t, int o, bool selectorBelow, int labels)
    : rack(r), track(t), owner(o), below(selectorBelow), labelWidth(labels),
      lengthControl(1, stepsPerPattern, stepsPerPattern, 2,
          [this] { return sequenceLength(); }, [this](int n) { setSequenceLength(n); })
{
    addChildComponent(lengthControl);
    lengthControl.setWheelEnabled(false);
    lengthControl.onGesture = [this](bool begin)
    {
        if (begin)
        {
            lengthPattern = track.selected.load();
            lengthParameter = parameter;
            beforeLength = pattern().automation;
        }
        else if (lengthPattern >= 0)
        {
            track.rememberAutomationEdit(lengthPattern, std::move(beforeLength));
            lengthPattern = -1;
        }
    };
    lengthControl.setTooltip("Automation steps for this parameter. Drag to change the loop length.");
    setMouseCursor(juce::MouseCursor::NormalCursor);
    setTooltip("Pattern automation: paint step values; right-click to clear automation.");
    if (rack.paramCount(owner) > 0) parameter = rack.paramId(owner, 0);
}

void RackAutomationLane::layoutInRow(juce::Rectangle<int> bounds, juce::Rectangle<int> column)
{
    panelWidth = column.getWidth();
    gridLeft = bounds.getX() - column.getX();
    setBounds(bounds.withLeft(column.getX()));
    auto panel = getLocalBounds().withWidth(panelWidth).withHeight(laneHeight).reduced(8);
    lengthControl.setBounds(panel.removeFromRight(40).withSizeKeepingCentre(40, 24));
    lengthControl.setVisible(true);
}

int RackAutomationLane::sequenceLength() const
{
    if (const auto* l = lane(); l && l->lengthSteps) return l->lengthSteps;
    return pattern().len();
}

void RackAutomationLane::setSequenceLength(int length)
{
    if (selectedIndex() < 0) return;
    if (lengthPattern >= 0 && (lengthPattern != track.selected.load() || lengthParameter != parameter)) return;
    length = std::clamp(length, 1, stepsPerPattern);
    auto* l = lane();
    if (l && l->lengthSteps == length) return;
    std::vector<AutoLane> before;
    if (lengthPattern < 0) before = pattern().automation;
    if (l) l->lengthSteps = length;
    else pattern().automation.push_back({parameter, {}, AutoLane::Interpolation::Step, false, length});
    if (lengthPattern < 0) track.rememberAutomationEdit(track.selected.load(), std::move(before));
    publish();
}

int RackAutomationLane::playingStep() const
{
    if (track.position.load() < 0 || track.current.load() != track.selected.load()) return -1;
    const auto phase = track.automationPhase.load();
    return phase < 0 ? -1 : (int)(phase % sequenceLength());
}

juce::Rectangle<float> RackAutomationLane::selectorBounds() const
{
    auto r = getLocalBounds().withTrimmedLeft(gridLeft).toFloat();
    if (below)
    {
        auto bottom = r.removeFromBottom((float) selectorHeight);
        return bottom.removeFromLeft(juce::jmax(96.0f, bottom.getWidth() * 0.25f));
    }
    return r.removeFromLeft((float) labelWidth);
}

juce::Rectangle<float> RackAutomationLane::graphBounds() const
{
    auto r = getLocalBounds().withTrimmedLeft(gridLeft).toFloat();
    if (below) { r.removeFromBottom((float) selectorHeight + 4.0f); return r; }
    r.removeFromLeft((float) labelWidth);
    return r;
}

PatternBase& RackAutomationLane::pattern() const
{
    return track.pattern(std::clamp(track.selected.load(), 0, patternsPerTrack - 1));
}

int RackAutomationLane::selectedIndex() const { return rack.paramIndex(owner, parameter); }

AutoLane* RackAutomationLane::lane()
{
    auto& lanes = pattern().automation;
    auto found = std::find_if(lanes.begin(), lanes.end(), [this] (const AutoLane& l) { return l.param == parameter; });
    return found == lanes.end() ? nullptr : &*found;
}

const AutoLane* RackAutomationLane::lane() const
{
    const auto& lanes = pattern().automation;
    auto found = std::find_if(lanes.begin(), lanes.end(), [this] (const AutoLane& l) { return l.param == parameter; });
    return found == lanes.end() ? nullptr : &*found;
}

void RackAutomationLane::publish()
{
    const int index = selectedIndex();
    if (index >= 0) pattern().publishLane(index, parameter, rack.paramStepped(owner, index));
    repaint();
    // The owning instrument also paints automation dots on its knobs.
    if (auto* parent = getParentComponent()) parent->repaint();
    if (onAutomationChanged) onAutomationChanged();
}

std::vector<int> RackAutomationLane::availableParameters() const
{
    if (! parameterFilter.empty()) return parameterFilter;
    std::vector<int> result;
    for (int i = 0; i < rack.paramCount(owner); ++i) result.push_back(i);
    return result;
}

void RackAutomationLane::setParameterFilter(std::vector<int> filter)
{
    parameterFilter = std::move(filter);
    const auto available = availableParameters();
    if (std::find(available.begin(), available.end(), selectedIndex()) == available.end())
    {
        parameter.clear();
        for (const int i : available)
            if (parameterAutomated(rack.paramId(owner, i))) { parameter = rack.paramId(owner, i); break; }
        if (parameter.empty() && ! available.empty()) parameter = rack.paramId(owner, available.front());
    }
    repaint();
}

void RackAutomationLane::selectParameter(const std::string& id)
{
    const int index = rack.paramIndex(owner, id);
    const auto available = availableParameters();
    if (index >= 0 && std::find(available.begin(), available.end(), index) != available.end())
    {
        parameter = id;
        repaint();
    }
}

bool RackAutomationLane::parameterAutomated(const std::string& id) const
{
    const auto& lanes = pattern().automation;
    return std::any_of(lanes.begin(), lanes.end(), [&] (const AutoLane& l) { return l.param == id && ! l.points.empty(); });
}

void RackAutomationLane::refresh()
{
    if (selectedIndex() < 0 && rack.paramCount(owner) > 0) parameter = rack.paramId(owner, 0);
    const int selected = std::clamp(track.selected.load(), 0, patternsPerTrack - 1);
    const int position = playingStep();
    const int index = selectedIndex();
    const float base = index >= 0 ? rack.paramGet(owner, index) : 0;
    if (selected != shownPattern || position != shownPosition || base != shownBase || sequenceLength() != shownLength)
    {
        shownLength = sequenceLength();
        shownPattern = selected;
        shownPosition = position;
        shownBase = base;
        repaint();
        lengthControl.repaint();
    }
}

void RackAutomationLane::showParameterMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader("Pattern automation");
    for (const int i : availableParameters())
    {
        const auto id = rack.paramId(owner, i);
        const bool automated = parameterAutomated(id);
        juce::PopupMenu::Item item(rack.paramName(owner, i));
        item.itemID = i + 1;
        item.image = dot(automated, id == parameter);
        menu.addItem(std::move(item));
    }
    juce::Component::SafePointer<RackAutomationLane> safe(this);
    menu.setLookAndFeel(&getLookAndFeel());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [safe] (int id)
    {
        if (safe == nullptr || id <= 0 || id > safe->rack.paramCount(safe->owner)) return;
        safe->parameter = safe->rack.paramId(safe->owner, id - 1);
        safe->repaint();
    });
}

void RackAutomationLane::clearStep(int step)
{
    auto* active = lane();
    if (!active) return;
    auto points = active->points;
    points.erase(std::remove_if(points.begin(), points.end(), [step](const auto& p)
        { return p.tick / ticksPerStep == step; }), points.end());
    if (points.size() == active->points.size()) return;
    const auto before = pattern().automation;
    replaceAutomation(pattern().automation, parameter, points);
    track.rememberAutomationEdit(track.selected.load(), before);
    publish();
}

void RackAutomationLane::showClearMenu(int step, juce::Point<int> screen)
{
    juce::PopupMenu menu;
    menu.addItem(3, "Clear Step", lane() && std::any_of(lane()->points.begin(), lane()->points.end(),
        [step](const auto& p) { return p.tick / ticksPerStep == step; }));
    menu.addItem(1, "Clear Parameter", lane() != nullptr && ! lane()->points.empty());
    menu.addItem(2, "Clear All Automation", ! pattern().automation.empty());
    juce::Component::SafePointer<RackAutomationLane> safe(this);
    menu.setLookAndFeel(&getLookAndFeel());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea({screen.x, screen.y, 1, 1}), [safe, step, target = track.selected.load(), param = parameter] (int id)
    {
        if (safe == nullptr || safe->track.selected.load() != target || safe->parameter != param) return;
        if (id == 3) safe->clearStep(step);
        if (id == 1) safe->clearSelectedParameter();
        if (id == 2) safe->clearAll();
    });
}

float RackAutomationLane::valueAt(float y) const
{
    const auto b = graphBounds().reduced(0.0f, 5.0f);
    const int index = selectedIndex();
    const float lo = rack.paramLo(owner, index), hi = rack.paramHi(owner, index);
    const float base = rack.paramGet(owner, index);
    const float offset = std::clamp((b.getCentreY() - y) / (0.5f * b.getHeight()), -1.0f, 1.0f);
    float value = base + offset * (offset > 0 ? hi - base : base - lo);
    if (rack.paramStepped(owner, index)) value = std::round(value);
    return std::clamp(value, lo, hi);
}

int RackAutomationLane::stepAt(float x) const
{
    const auto b = graphBounds();
    return juce::jlimit(0, sequenceLength() - 1, (int) ((x - b.getX()) * stepsPerPattern / b.getWidth()));
}

void RackAutomationLane::putStep(int step, float value)
{
    step = std::clamp(step, 0, sequenceLength() - 1);
    auto* l = lane();
    if (l == nullptr)
    {
        pattern().automation.push_back({ parameter, {}, AutoLane::Interpolation::Step });
        l = lane();
    }
    setAutomationPoint(pattern().automation, parameter, { step * ticksPerStep, value });
    publish();
}

void RackAutomationLane::mouseDown(const juce::MouseEvent& e)
{
    if (selectorBounds().contains(e.position)) { showParameterMenu(); return; }
    if (! graphBounds().contains(e.position) || selectedIndex() < 0) return;
    if (e.position.x >= graphBounds().getX() + graphBounds().getWidth() * sequenceLength() / stepsPerPattern) return;
    const int step = stepAt(e.position.x);
    if (e.mods.isPopupMenu()) { showClearMenu(step, e.getScreenPosition()); return; }
    if (e.getNumberOfClicks() == 2)
    {
        // A first click on an empty cell painted a point. Cancel that click without
        // leaving an undo operation that could resurrect it.
        if (insertedStep == step && insertedPattern == track.selected.load() && insertedParameter == parameter
            && track.cancelProjectEdit && track.cancelProjectEdit(insertedEdit))
        {
            insertedStep = -1;
            repaint();
            return;
        }
        if (insertedStep == step && insertedPattern == track.selected.load() && insertedParameter == parameter
            && !track.automationUndo.empty())
        {
            const auto& edit = track.automationUndo.back();
            if (edit.pattern == insertedPattern && !edit.applyVelocity && edit.after == pattern().automation)
            {
                pattern().automation = edit.before;
                track.automationUndo.pop_back();
                publish();
            }
        }
        insertedStep = -1;
        clearStep(step);
        return;
    }
    insertedStep = -1;
    if (!lane() || std::none_of(lane()->points.begin(), lane()->points.end(),
                                [step](const auto& p) { return p.tick / ticksPerStep == step; }))
    {
        insertedStep = step;
        insertedPattern = track.selected.load();
        insertedParameter = parameter;
    }
    gesturePattern = std::clamp(track.selected.load(), 0, patternsPerTrack - 1);
    beforeGesture = pattern().automation;
    lastPaintedStep = stepAt(e.position.x);
    float value = rack.paramGet(owner, selectedIndex());
    if (rack.paramStepped(owner, selectedIndex())) value = std::round(value);
    if (const auto* l = lane())
        for (const auto& p : l->points) if (p.tick == lastPaintedStep * ticksPerStep) value = p.value;
    putStep(lastPaintedStep, value);
}

void RackAutomationLane::mouseDrag(const juce::MouseEvent& e)
{
    if (gesturePattern < 0) return;
    if (track.selected.load() != gesturePattern)
    {
        mouseUp(e);
        return;
    }
    if (! graphBounds().contains(e.position) || e.position.x >= graphBounds().getX()
        + graphBounds().getWidth() * sequenceLength() / stepsPerPattern) return;
    const int step = stepAt(e.position.x);
    insertedStep = -1;
    const float value = valueAt(e.position.y);
    if (step == lastPaintedStep) { putStep(step, value); return; }
    const int from = std::min(step, lastPaintedStep), to = std::max(step, lastPaintedStep);
    for (int s = from; s <= to; ++s) putStep(s, value);
    lastPaintedStep = step;
}

void RackAutomationLane::mouseUp(const juce::MouseEvent&)
{
    if (gesturePattern >= 0) insertedEdit = track.rememberAutomationEdit(gesturePattern, std::move(beforeGesture));
    lastPaintedStep = -1;
    gesturePattern = -1;
    beforeGesture.clear();
}

void RackAutomationLane::clearSelectedParameter()
{
    if (lane() == nullptr) return;
    const int editedPattern = std::clamp(track.selected.load(), 0, patternsPerTrack - 1);
    auto before = pattern().automation;
    replaceAutomation(pattern().automation, parameter, {});
    publish();
    track.rememberAutomationEdit(editedPattern, std::move(before));
}

void RackAutomationLane::clearAll()
{
    if (pattern().automation.empty()) return;
    const int editedPattern = std::clamp(track.selected.load(), 0, patternsPerTrack - 1);
    auto before = pattern().automation;
    pattern().automation.clear();
    rack.publishPatternAutomation(owner, editedPattern);
    track.rememberAutomationEdit(editedPattern, std::move(before));
    repaint();
    if (onAutomationChanged) onAutomationChanged();
}

void RackAutomationLane::paint(juce::Graphics& g)
{
    if (panelWidth > 0)
    {
        auto panel = getLocalBounds().withWidth(panelWidth).withHeight(laneHeight);
        drawFace(g, panel.toFloat(), colours::metal);
        g.setColour(colours::light);
        g.setFont(fonts::bold(10.0f));
        g.drawText("AUTOMATION STEPS", panel.reduced(8).withRight(lengthControl.getX() - 4),
                   juce::Justification::centredLeft);
    }
    const auto selector = selectorBounds();
    const auto graph = graphBounds();
    g.setColour(back); g.fillRoundedRectangle(selector, 3.0f); g.fillRect(graph);
    g.setColour(juce::Colours::black); g.drawRoundedRectangle(selector.reduced(0.5f), 3.0f, 1.0f); g.drawRect(graph);
    const int index = selectedIndex();
    g.setColour(colours::light.withAlpha(0.9f)); g.setFont(fonts::bold(9.0f));
    g.drawFittedText(index < 0 ? "AUTOMATION" : juce::String(rack.paramName(owner, index)), selector.toNearestInt().reduced(7, 2),
                     juce::Justification::centredLeft, 2, 0.75f);

    const int length = sequenceLength();
    for (int s = 0; s <= stepsPerPattern; ++s)
    {
        const float x = graph.getX() + graph.getWidth() * s / (float) stepsPerPattern;
        g.setColour(s % 4 == 0 ? juce::Colours::black.withAlpha(0.8f) : grid);
        g.drawVerticalLine(juce::roundToInt(x), graph.getY(), graph.getBottom());
    }
    if (length < stepsPerPattern)
    {
        const float x = graph.getX() + graph.getWidth() * length / (float) stepsPerPattern;
        g.setColour(juce::Colours::black.withAlpha(0.5f)); g.fillRect(x, graph.getY(), graph.getRight() - x, graph.getHeight());
    }

    const int playStep = playingStep();
    if (track.current.load() == track.selected.load() && playStep >= 0 && playStep < length)
    {
        const float x = graph.getX() + graph.getWidth() * playStep / (float) stepsPerPattern;
        g.setColour(curve.withAlpha(0.13f));
        g.fillRect(x, graph.getY(), graph.getWidth() / stepsPerPattern, graph.getHeight());
    }

    g.setColour(grid);
    g.drawHorizontalLine(juce::roundToInt(graph.getCentreY()), graph.getX(), graph.getRight());
    const auto* l = lane();
    if (l == nullptr || l->points.empty() || index < 0) return;
    const auto b = graph.reduced(0.0f, 5.0f);
    const float lo = rack.paramLo(owner, index), hi = rack.paramHi(owner, index);
    for (const auto& p : l->points)
    {
        const int step = p.tick / ticksPerStep;
        if (step < 0 || step >= length || p.tick != step * ticksPerStep) continue;
        const float x0 = graph.getX() + graph.getWidth() * step / (float) stepsPerPattern;
        const float x1 = graph.getX() + graph.getWidth() * (step + 1) / (float) stepsPerPattern;
        const float base = rack.paramGet(owner, index);
        const float delta = std::clamp(p.value, lo, hi) - base;
        if (delta == 0) continue;
        const float mid = b.getCentreY();
        const float y = mid - 0.5f * b.getHeight() * delta / (delta > 0 ? hi - base : base - lo);
        g.setColour(curve);
        g.fillRect(x0 + 1, std::min(y, mid), x1 - x0 - 2, std::abs(y - mid));
    }
}
