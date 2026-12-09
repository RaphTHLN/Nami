#include "ui/components/Controls.h"

namespace nami::ui
{
namespace routing
{
void setParam(juce::AudioProcessorValueTreeState& state, P p, float plainValue)
{
    auto* param = state.getParameter(paramSpec(p).id);
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->convertTo0to1(plainValue));
    param->endChangeGesture();
}

float getParam(juce::AudioProcessorValueTreeState& state, P p)
{
    return state.getRawParameterValue(paramSpec(p).id)->load();
}

juce::String sourceName(ModSource s)
{
    return juce::StringArray::fromTokens(kModSourceNames, "|", "")[static_cast<int>(s)];
}

juce::String destinationName(int destIndex)
{
    if (destIndex <= 0 || destIndex >= kNumModDestinations)
        return "None";
    return paramSpec(kModDestinations[destIndex]).name;
}

namespace
{
juce::String destinationGroup(int destIndex)
{
    const auto& id = paramSpec(kModDestinations[destIndex]).id;
    if (id.startsWith("osc_a")) return "Oscillator A";
    if (id.startsWith("osc_b")) return "Oscillator B";
    if (id.startsWith("sub") || id.startsWith("noise")) return "Sub / Noise";
    if (id.startsWith("filter")) return "Filter";
    if (id.startsWith("lfo")) return "LFO";
    if (id.startsWith("env")) return "Envelopes";
    return "Effects";
}
} // namespace

juce::PopupMenu destinationMenu(int current)
{
    juce::PopupMenu menu;
    menu.addItem(1, "None", true, current == 0);
    juce::StringArray groups;
    std::vector<juce::PopupMenu> subs;
    for (int d = 1; d < kNumModDestinations; ++d)
    {
        const auto group = destinationGroup(d);
        int g = groups.indexOf(group);
        if (g < 0)
        {
            groups.add(group);
            subs.emplace_back();
            g = groups.size() - 1;
        }
        subs[static_cast<size_t>(g)].addItem(d + 1, destinationName(d), true, d == current);
    }
    for (int g = 0; g < groups.size(); ++g)
        menu.addSubMenu(groups[g], subs[static_cast<size_t>(g)], true, nullptr,
                        current > 0 && destinationGroup(current) == groups[g]);
    return menu;
}

juce::PopupMenu sourceMenu(int current, bool allowNone)
{
    juce::PopupMenu menu;
    const auto names = juce::StringArray::fromTokens(kModSourceNames, "|", "");
    for (int s = allowNone ? 0 : 1; s < kNumModSources; ++s)
    {
        if (s == static_cast<int>(ModSource::Velocity) || s == static_cast<int>(ModSource::ModWheel)
            || s == static_cast<int>(ModSource::Macro1) || s == static_cast<int>(ModSource::Random))
            menu.addSeparator();
        menu.addItem(s + 1, names[s], true, s == current);
    }
    return menu;
}

int add(juce::AudioProcessorValueTreeState& state, ModSource src, int destIndex, float amount)
{
    int free = -1;
    for (int s = 0; s < kNumModSlots; ++s)
    {
        const int slotSrc = juce::roundToInt(getParam(state, modParam(s, ModField::Source)));
        const int slotDest = juce::roundToInt(getParam(state, modParam(s, ModField::Dest)));
        if (slotSrc == static_cast<int>(src) && slotDest == destIndex)
            return s;
        if (free < 0 && slotSrc == 0 && slotDest == 0)
            free = s;
    }
    if (free < 0)
        return -1;
    setParam(state, modParam(free, ModField::Source), static_cast<float>(src));
    setParam(state, modParam(free, ModField::Dest), static_cast<float>(destIndex));
    setParam(state, modParam(free, ModField::Amount), amount);
    return free;
}

void clear(juce::AudioProcessorValueTreeState& state, int slot)
{
    setParam(state, modParam(slot, ModField::Source), 0.0f);
    setParam(state, modParam(slot, ModField::Aux), 0.0f);
    setParam(state, modParam(slot, ModField::Dest), 0.0f);
    setParam(state, modParam(slot, ModField::Amount), 0.0f);
    setParam(state, modParam(slot, ModField::Curve), 0.0f);
    setParam(state, modParam(slot, ModField::Bipolar), 0.0f);
}

std::vector<int> slotsFor(juce::AudioProcessorValueTreeState& state, int destIndex)
{
    std::vector<int> slots;
    for (int s = 0; s < kNumModSlots; ++s)
        if (juce::roundToInt(getParam(state, modParam(s, ModField::Source))) != 0
            && juce::roundToInt(getParam(state, modParam(s, ModField::Dest))) == destIndex)
            slots.push_back(s);
    return slots;
}
} // namespace routing

// ------------------------------------------------------------------------------------
BoundKnob makeKnob(juce::AudioProcessorValueTreeState& state, P param, const juce::String& label, Knob::Size size)
{
    const auto& spec = paramSpec(param);
    BoundKnob b;
    b.param = param;
    b.knob = std::make_unique<Knob>(label, size, spec.min < 0.0f && spec.max > 0.0f);
    b.knob->setUnit(spec.unit);
    b.knob->setDefaultProportion(paramRange(param).convertTo0to1(spec.def));
    b.knob->setDescription(spec.name);
    b.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, spec.id, *b.knob);

    if (const int dest = modDestinationIndex(param); dest > 0)
    {
        b.knob->onModSourceDropped = [&state, dest](ModSource src) { routing::add(state, src, dest); };
        b.knob->onContextMenu = [&state, dest, name = spec.name, knob = b.knob.get()] {
            juce::PopupMenu menu;
            menu.addSectionHeader(name);
            const auto slots = routing::slotsFor(state, dest);
            for (int slot : slots)
            {
                const auto src = static_cast<ModSource>(
                    juce::roundToInt(routing::getParam(state, modParam(slot, ModField::Source))));
                const float amount = routing::getParam(state, modParam(slot, ModField::Amount));
                menu.addItem(slot + 1, "Remove " + routing::sourceName(src) + " ("
                                           + juce::String(juce::roundToInt(amount * 100.0f)) + " %)");
            }
            if (slots.empty())
                menu.addItem(-1, "Drag a modulation source here to route it", false, false);
            // Attached to the knob, so the menu closes (result 0) if the editor is deleted
            // while it is open; `state` belongs to the processor and may be gone by then.
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(knob).withMousePosition(),
                               [&state, safe = juce::Component::SafePointer<Knob>(knob)](int result) {
                                   if (safe != nullptr && result > 0)
                                       routing::clear(state, result - 1);
                               });
        };
    }
    return b;
}

void updateModRings(NamiProcessor& proc, const std::vector<BoundKnob*>& knobs)
{
    const auto& engine = proc.getEngine();

    // One pass over the matrix, then per-knob lookups.
    std::array<int, kNumModSlots> src {}, dst {};
    std::array<float, kNumModSlots> amt {};
    for (int s = 0; s < kNumModSlots; ++s)
    {
        src[static_cast<size_t>(s)] = juce::roundToInt(proc.paramValue(modParam(s, ModField::Source)));
        dst[static_cast<size_t>(s)] = juce::roundToInt(proc.paramValue(modParam(s, ModField::Dest)));
        amt[static_cast<size_t>(s)] = proc.paramValue(modParam(s, ModField::Amount));
    }

    for (auto* bk : knobs)
    {
        const int destIndex = modDestinationIndex(bk->param);
        std::vector<Knob::ModRing> rings;
        if (destIndex > 0)
        {
            const float live = engine.getLiveModValue(destIndex);
            for (size_t s = 0; s < static_cast<size_t>(kNumModSlots); ++s)
            {
                if (src[s] == 0 || dst[s] != destIndex || std::abs(amt[s]) < 1e-4f)
                    continue;
                rings.push_back({ theme::modSourceColour(static_cast<ModSource>(src[s])), amt[s],
                                  rings.empty() ? live : -1.0f });
                if (rings.size() == 3)
                    break;
            }
        }
        bk->knob->setModRings(std::move(rings));
    }
}

BoundToggle makeToggle(juce::AudioProcessorValueTreeState& state, P param, const juce::String& text)
{
    BoundToggle t;
    t.button = std::make_unique<juce::TextButton>(text);
    t.button->setClickingTogglesState(true);
    t.button->setTooltip(paramSpec(param).name);
    t.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state, paramSpec(param).id,
                                                                                         *t.button);
    return t;
}

BoundPower makePower(juce::AudioProcessorValueTreeState& state, P param)
{
    BoundPower p;
    p.button = std::make_unique<juce::ToggleButton>();
    p.button->setTitle(paramSpec(param).name);
    p.button->setTooltip(paramSpec(param).name);
    p.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state, paramSpec(param).id,
                                                                                         *p.button);
    return p;
}

// ------------------------------------------------------------------------------------
ChoiceSelector::ChoiceSelector(juce::AudioProcessorValueTreeState& state, P param, bool withArrows,
                               const juce::String& captionText)
    : parameter(*state.getParameter(paramSpec(param).id)),
      attachment(parameter, [this](float v) {
          index = juce::roundToInt(v - paramSpec(paramFromId(parameter.getParameterID())).min);
          repaint();
      }),
      caption(captionText)
{
    const auto& spec = paramSpec(param);
    choices = paramChoices(param);
    count = static_cast<int>(spec.max - spec.min) + 1;
    if (choices.isEmpty())
        for (int i = 0; i < count; ++i)
            choices.add(juce::String(static_cast<int>(spec.min) + i));

    if (withArrows)
    {
        prev = std::make_unique<juce::TextButton>(juce::CharPointer_UTF8("\xe2\x80\xb9"));
        next = std::make_unique<juce::TextButton>(juce::CharPointer_UTF8("\xe2\x80\xba"));
        prev->onClick = [this] { step(-1); };
        next->onClick = [this] { step(1); };
        prev->setTooltip("Previous");
        next->setTooltip("Next");
        prev->setWantsKeyboardFocus(false);
        next->setWantsKeyboardFocus(false);
        addAndMakeVisible(*prev);
        addAndMakeVisible(*next);
    }
    setWantsKeyboardFocus(true);
    setTitle(spec.name);
    setTooltip(spec.name);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    attachment.sendInitialUpdate();
}

ChoiceSelector::~ChoiceSelector() = default;

void ChoiceSelector::setIndex(int newIndex)
{
    newIndex = std::clamp(newIndex, 0, count - 1);
    attachment.setValueAsCompleteGesture(paramSpec(paramFromId(parameter.getParameterID())).min
                                         + static_cast<float>(newIndex));
}

void ChoiceSelector::step(int delta)
{
    setIndex(((index + delta) % count + count) % count);
}

juce::Rectangle<float> ChoiceSelector::pillBounds() const
{
    auto b = getLocalBounds().toFloat();
    if (prev != nullptr)
        b.removeFromRight(b.getHeight() * 2.0f);
    return b;
}

void ChoiceSelector::resized()
{
    if (prev == nullptr)
        return;
    auto b = getLocalBounds();
    next->setBounds(b.removeFromRight(b.getHeight()));
    prev->setBounds(b.removeFromRight(b.getHeight()));
}

void ChoiceSelector::paint(juce::Graphics& g)
{
    using namespace theme;
    const auto r = pillBounds().reduced(3.0f);
    juce::Path pill;
    pill.addRoundedRectangle(r, std::min(r.getHeight() * 0.5f, 12.0f));
    materials::insetRounded(g, r, 12.0f, 2.5f);
    if (hasKeyboardFocus(false))
    {
        g.setColour(colour::accent.withAlpha(0.6f));
        g.strokePath(pill, juce::PathStrokeType(1.2f));
    }

    auto text = r.reduced(r.getHeight() * 0.45f, 0.0f);
    // Small chevron on the right: "this opens a list".
    const auto chev = text.removeFromRight(8.0f).withSizeKeepingCentre(7.0f, 4.0f);
    juce::Path v;
    v.startNewSubPath(chev.getX(), chev.getY());
    v.lineTo(chev.getCentreX(), chev.getBottom());
    v.lineTo(chev.getRight(), chev.getY());
    g.setColour(colour::textDim);
    g.strokePath(v, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    text.removeFromRight(4.0f);

    if (caption.isNotEmpty())
    {
        const auto capW = juce::GlyphArrangement::getStringWidth(font(Face::Label, kLabelSize), caption.toUpperCase())
                          + caption.length() * kLabelTracking * kLabelSize + 8.0f;
        materials::drawText(g, caption, text.removeFromLeft(capW), juce::Justification::centredLeft, colour::textDim);
    }
    const auto label = textFunction ? textFunction(index) : choices[index];
    const float size = std::min(12.5f, r.getHeight() * 0.48f);
    materials::drawText(g, label, text, caption.isNotEmpty() ? juce::Justification::centredRight
                                                               : juce::Justification::centredLeft,
                        isEnabled() ? colour::textStrong : colour::textDim, Face::Title, size, false);
}

void ChoiceSelector::mouseDown(const juce::MouseEvent& e)
{
    if (isEnabled() && pillBounds().contains(e.position))
        showMenu();
}

void ChoiceSelector::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    wheelAccumulator += (std::abs(w.deltaY) > std::abs(w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (std::abs(wheelAccumulator) >= 0.12f)
    {
        step(wheelAccumulator > 0.0f ? -1 : 1);
        wheelAccumulator = 0.0f;
    }
}

bool ChoiceSelector::keyPressed(const juce::KeyPress& k)
{
    const int code = k.getKeyCode();
    if (code == juce::KeyPress::returnKey || code == juce::KeyPress::spaceKey)
        showMenu();
    else if (code == juce::KeyPress::upKey || code == juce::KeyPress::leftKey)
        step(-1);
    else if (code == juce::KeyPress::downKey || code == juce::KeyPress::rightKey)
        step(1);
    else
        return false;
    return true;
}

void ChoiceSelector::showMenu()
{
    juce::PopupMenu menu;
    if (menuBuilder)
        menu = menuBuilder(index);
    else
        for (int i = 0; i < count; ++i)
            menu.addItem(i + 1, textFunction ? textFunction(i) : choices[i], true, i == index);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(getWidth()),
                       [safe = juce::Component::SafePointer<ChoiceSelector>(this)](int result) {
                           if (safe != nullptr && result > 0)
                               safe->setIndex(result - 1);
                       });
}

std::unique_ptr<juce::AccessibilityHandler> ChoiceSelector::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value(ChoiceSelector& o) : owner(o) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return owner.choices[owner.index]; }
        void setValueAsString(const juce::String&) override {}
        ChoiceSelector& owner;
    };
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::comboBox,
        juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { showMenu(); }),
        juce::AccessibilityHandler::Interfaces { std::make_unique<Value>(*this) });
}

// ------------------------------------------------------------------------------------
ModSourceHandle::ModSourceHandle(ModSource s) : source(s)
{
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setSource(s);
}

void ModSourceHandle::setSource(ModSource s)
{
    source = s;
    setTooltip("Drag " + routing::sourceName(s) + " onto a knob to modulate it");
    setTitle(routing::sourceName(s) + " modulation handle");
    repaint();
}

void ModSourceHandle::paint(juce::Graphics& g)
{
    using namespace theme;
    const auto b = getLocalBounds().toFloat();
    const float d = std::min(b.getWidth(), b.getHeight()) - 8.0f;
    const auto disc = juce::Rectangle<float>(d, d).withCentre(b.getCentre());
    juce::Path p;
    p.addEllipse(disc);
    const auto c = modSourceColour(source);
    if (isMouseButtonDown())
        materials::inset(g, p, 2.0f, colour::surface);
    else
        materials::raised(g, p, isMouseOver() ? kElevationSmall + 1.0f : kElevationSmall, true);

    // Four-way "move" glyph in the source colour.
    const auto ctr = disc.getCentre();
    const float a = d * 0.26f;
    juce::Path cross;
    cross.startNewSubPath(ctr.x - a, ctr.y);
    cross.lineTo(ctr.x + a, ctr.y);
    cross.startNewSubPath(ctr.x, ctr.y - a);
    cross.lineTo(ctr.x, ctr.y + a);
    materials::strokeWithGlow(g, cross, c, 1.8f, 4.0f, 0.3f);
    g.setColour(c);
    g.fillEllipse(juce::Rectangle<float>(d * 0.18f, d * 0.18f).withCentre(ctr));
}

void ModSourceHandle::mouseDrag(const juce::MouseEvent& e)
{
    if (source == ModSource::None || e.getDistanceFromDragStart() < 3)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this);
        container != nullptr && !container->isDragAndDropActive())
    {
        // Drag image: a glowing dot in the source colour.
        const int sz = 26;
        juce::Image img(juce::Image::ARGB, sz, sz, true);
        {
            juce::Graphics ig(img);
            const auto c = theme::modSourceColour(source);
            ig.setColour(c.withAlpha(0.25f));
            ig.fillEllipse(1.0f, 1.0f, sz - 2.0f, sz - 2.0f);
            ig.setColour(c);
            ig.fillEllipse(8.0f, 8.0f, sz - 16.0f, sz - 16.0f);
        }
        container->startDragging(Knob::descriptionFor(source), this, juce::ScaledImage(img), true, nullptr,
                                 &e.source);
    }
}
} // namespace nami::ui
