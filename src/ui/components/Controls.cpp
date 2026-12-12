#include "ui/components/Controls.h"

namespace nami::ui
{
void showMenu(juce::PopupMenu& menu, juce::Component& target, std::function<void(int)> onResult, bool atMousePosition)
{
    menu.setLookAndFeel(&target.getLookAndFeel());
    auto options = juce::PopupMenu::Options().withTargetComponent(&target).withMinimumWidth(
        atMousePosition ? 0 : target.getWidth());
    if (atMousePosition)
        options = options.withMousePosition();
    menu.showMenuAsync(options, [safe = juce::Component::SafePointer<juce::Component>(&target),
                                 cb = std::move(onResult)](int result) {
        if (safe != nullptr && cb)
            cb(result);
    });
}

juce::String formatParamValue(P param, double plainValue)
{
    const auto& spec = paramSpec(param);
    const auto v = static_cast<float>(plainValue);
    const auto a = std::abs(v);
    auto signedText = [](float x, int decimals) {
        auto t = juce::String(x, decimals);
        return x > 0.0f && t.getFloatValue() != 0.0f ? "+" + t : t;
    };
    if (spec.kind == ParamKind::Int)
    {
        const int i = juce::roundToInt(v);
        auto t = spec.min < 0.0f && i > 0 ? "+" + juce::String(i) : juce::String(i);
        return spec.unit.isEmpty() ? t : t + " " + spec.unit;
    }
    if (spec.kind != ParamKind::Float)
        return juce::String(v);

    const auto& unit = spec.unit;
    if (unit == "Hz")
    {
        if (a >= 999.5f) // "1000 Hz" reads as "1.00 kHz"
            return juce::String(v / 1000.0f, a >= 9995.0f ? 1 : 2) + " kHz";
        return juce::String(v, a < 10.0f ? 2 : (a < 100.0f ? 1 : 0)) + " Hz";
    }
    if (unit == "ms")
    {
        if (a >= 999.5f)
            return juce::String(v / 1000.0f, 2) + " s";
        return juce::String(v, a < 10.0f ? 1 : 0) + " ms";
    }
    if (unit == "s")
        return juce::String(v, a < 10.0f ? 2 : 1) + " s";
    if (unit == "dB")
        return (spec.min < 0.0f && spec.max > 0.0f ? signedText(v, 1) : juce::String(v, 1)) + " dB";
    if (unit.isNotEmpty())
        return (spec.min < 0.0f ? signedText(v, a < 10.0f ? 1 : 0) : juce::String(v, a < 10.0f ? 2 : 1)) + " " + unit;

    // Unitless: amounts are percentages, the rest plain numbers.
    if (spec.min >= -1.0f && spec.max <= 1.0f)
    {
        const float pc = v * 100.0f;
        return (spec.min < 0.0f ? signedText(pc, 0) : juce::String(juce::roundToInt(pc))) + " %";
    }
    if (spec.name.endsWith("Ratio"))
        return juce::String(v, 1) + ":1";
    return juce::String(v, a < 10.0f ? 2 : 1);
}

// ------------------------------------------------------------------------------------
IconButton::IconButton(theme::Icon i, const juce::String& tooltip) : juce::Button(tooltip), icon(i)
{
    setTooltip(tooltip);
    setTitle(tooltip);
    setWantsKeyboardFocus(false);
}

void IconButton::setIcon(theme::Icon newIcon)
{
    if (newIcon != icon)
    {
        icon = newIcon;
        repaint();
    }
}

void IconButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{
    const auto& p = kotoba::paletteFor(*this);
    getLookAndFeel().drawButtonBackground(g, *this, p.bg, highlighted, down);
    auto colour = p.text;
    const auto variant = kotoba::getVariant(*this);
    if (variant == kotoba::ButtonVariant::ink || (getToggleState() && variant == kotoba::ButtonVariant::outline))
        colour = p.inkText;
    if (!isEnabled())
        colour = p.textMuted;
    auto area = getLocalBounds().toFloat();
    if (down && isEnabled())
        area.translate(0.0f, 1.0f);
    theme::drawIcon(g, icon, area, colour);
}

// ------------------------------------------------------------------------------------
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
    b.knob->setValueFormatter([param](double v) { return formatParamValue(param, v); });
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
            showMenu(menu, *knob, [&state](int result) {
                if (result > 0)
                    routing::clear(state, result - 1);
            }, true);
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
                rings.push_back({ static_cast<ModSource>(src[s]), amt[s], rings.empty() ? live : -1.0f });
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
        prev = std::make_unique<IconButton>(theme::Icon::ChevronLeft, "Previous");
        next = std::make_unique<IconButton>(theme::Icon::ChevronRight, "Next");
        prev->onClick = [this] { step(-1); };
        next->onClick = [this] { step(1); };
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
        b.removeFromRight(b.getHeight() * 2.0f - 2.0f);
    return b;
}

void ChoiceSelector::resized()
{
    if (prev == nullptr)
        return;
    // The step buttons share their borders with the field: one ink frame, hairline joints.
    auto b = getLocalBounds();
    const int h = b.getHeight();
    next->setBounds(b.removeFromRight(h));
    prev->setBounds(b.removeFromRight(h - 1).withWidth(h));
}

void ChoiceSelector::paint(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    const auto r = pillBounds();
    const bool enabled = isEnabled();

    g.setColour(enabled && isMouseOver(true) ? p.bgHover : p.bg);
    g.fillRect(r);
    g.setColour(enabled ? p.frame : p.lineSubtle);
    g.drawRect(r, static_cast<float>(kotoba::size::border));
    if (hasKeyboardFocus(false))
    {
        g.setColour(p.text);
        g.drawRect(r.expanded(2.0f), 1.0f);
    }

    auto text = r.reduced(static_cast<float>(kotoba::space::sm) + 2.0f, 0.0f);
    theme::drawIcon(g, theme::Icon::ChevronDown, text.removeFromRight(12.0f), enabled ? p.text : p.textMuted);
    text.removeFromRight(4.0f);

    if (caption.isNotEmpty())
    {
        const auto capW = theme::textWidth(*this, caption, kotoba::type::caption) + 8.0f;
        theme::drawText(g, *this, caption, text.removeFromLeft(capW), juce::Justification::centredLeft, p.textMuted,
                        kotoba::type::caption);
    }
    const auto label = textFunction ? textFunction(index) : choices[index];
    auto style = kotoba::type::body;
    if (theme::isValueText(label))
    {
        style = kotoba::type::value;
        style.size = kotoba::type::body.size;
    }
    theme::drawText(g, *this, label, text,
                    caption.isNotEmpty() ? juce::Justification::centredRight : juce::Justification::centredLeft,
                    enabled ? p.text : p.textMuted, style);
}

void ChoiceSelector::mouseDown(const juce::MouseEvent& e)
{
    if (isEnabled() && pillBounds().contains(e.position))
        openMenu();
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
        openMenu();
    else if (code == juce::KeyPress::upKey || code == juce::KeyPress::leftKey)
        step(-1);
    else if (code == juce::KeyPress::downKey || code == juce::KeyPress::rightKey)
        step(1);
    else
        return false;
    return true;
}

void ChoiceSelector::openMenu()
{
    juce::PopupMenu menu;
    if (menuBuilder)
        menu = menuBuilder(index);
    else
        for (int i = 0; i < count; ++i)
            menu.addItem(i + 1, textFunction ? textFunction(i) : choices[i], true, i == index);
    showMenu(menu, *this, [this](int result) {
        if (result > 0)
            setIndex(result - 1);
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
        juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { openMenu(); }),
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
    const auto& p = kotoba::paletteFor(*this);
    const auto b = getLocalBounds().toFloat();
    const bool down = isMouseButtonDown();
    g.setColour(down ? p.ink : (isMouseOver() ? p.bgHover : p.bg));
    g.fillRect(b);
    g.setColour(p.frame);
    g.drawRect(b, static_cast<float>(kotoba::size::border));
    theme::drawIcon(g, theme::Icon::Move, b, down ? p.inkText : p.text);
}

void ModSourceHandle::mouseDrag(const juce::MouseEvent& e)
{
    if (source == ModSource::None || e.getDistanceFromDragStart() < 3)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this);
        container != nullptr && !container->isDragAndDropActive())
    {
        // Drag image: an ink tag with the source's short name ("E1", "L2"...).
        const auto& p = kotoba::paletteFor(*this);
        const int w = 34, h = 22;
        juce::Image img(juce::Image::ARGB, w, h, true);
        {
            juce::Graphics ig(img);
            ig.fillAll(p.ink);
            ig.setColour(p.inkText);
            ig.setFont(kotoba::fontFor(*this, kotoba::type::valueSm));
            ig.drawText(theme::shortSourceName(source), 0, 0, w, h, juce::Justification::centred);
        }
        container->startDragging(Knob::descriptionFor(source), this, juce::ScaledImage(img), true, nullptr,
                                 &e.source);
    }
}
} // namespace nami::ui
