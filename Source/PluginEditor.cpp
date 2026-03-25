#include "PluginEditor.h"

namespace
{
juce::String fgId(int generatorIndex, const juce::String& suffix)
{
    return "fg" + juce::String(generatorIndex) + suffix;
}

juce::Colour shellBlue() { return juce::Colour(0xff0b0f12); }
juce::Colour shellBlueDark() { return juce::Colour(0xff13191d); }
juce::Colour panelBlue2() { return juce::Colour(0xff20292d); }
juce::Colour lineBlue() { return juce::Colour(0xff4a5c61); }
juce::Colour ink() { return juce::Colour(0xffd8e3cf); }
juce::Colour accentIce() { return juce::Colour(0xff86bdd0); }
juce::Colour accentMint() { return juce::Colour(0xff87c08f); }
juce::Colour accentAmber() { return juce::Colour(0xffd8ad61); }
juce::Colour cablePink() { return juce::Colour(0xffd96f9f); }
juce::Colour cableOrange() { return juce::Colour(0xffd78f57); }
juce::Colour cableYellow() { return juce::Colour(0xffd7bc64); }
juce::Colour softShadow() { return juce::Colours::black.withAlpha(0.18f); }

void drawModuleFrame(juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& title)
{
    g.setColour(softShadow());
    g.fillRoundedRectangle(bounds.translated(0.0f, 1.0f), 9.0f);
    g.setColour(panelBlue2());
    g.fillRoundedRectangle(bounds, 9.0f);
    g.setColour(shellBlueDark().brighter(0.04f));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 9.0f, 1.0f);
    g.setColour(accentMint().withAlpha(0.08f));
    g.drawRoundedRectangle(bounds.reduced(2.0f), 7.0f, 0.8f);

    auto titleBar = bounds.removeFromTop(22.0f);
    if (title.isNotEmpty())
    {
        g.setColour(shellBlueDark().brighter(0.05f));
        g.fillRoundedRectangle(titleBar.reduced(6, 3).toFloat(), 6.0f);
        g.setColour(ink().withAlpha(0.82f));
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(title, titleBar.toNearestInt().reduced(8, 1), juce::Justification::centredLeft);
    }
}

void drawLed(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, float level)
{
    const auto alpha = juce::jmap(juce::jlimit(0.0f, 1.0f, level), 0.18f, 1.0f);
    g.setColour(colour.withAlpha(alpha * 0.24f));
    g.fillEllipse(bounds.expanded(1.5f));
    g.setColour(colour.withAlpha(alpha));
    g.fillEllipse(bounds);
}

void drawSequencerCard(juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& title)
{
    drawModuleFrame(g, bounds, title);
    auto body = bounds.reduced(12.0f);
    body.removeFromTop(20.0f);
    g.setColour(shellBlueDark().withAlpha(0.22f));
    g.drawRoundedRectangle(body, 8.0f, 1.0f);
}

juce::Colour sourceColourForIndex(int index)
{
    static const std::array<juce::Colour, 8> colours {
        cablePink(), cableOrange(), juce::Colour(0xff52d3a4), juce::Colour(0xff63c5ee),
        juce::Colour(0xff9c89ef), cableYellow(), juce::Colour(0xff78dcc1), juce::Colour(0xff6da7ff)
    };

    return colours[static_cast<size_t>(index % static_cast<int>(colours.size()))];
}

struct PatchGroup
{
    juce::String name;
    std::vector<int> indices;
};

std::vector<PatchGroup> makeSourceGroups()
{
    return {
        { "FG1", { 0, 1, 2, 3, 4 } },
        { "FG2", { 5, 6, 7, 8, 9 } },
        { "FG3", { 10, 11, 12, 13, 14 } },
        { "FG4", { 15, 16, 17, 18, 19 } },
        { "Random", { 20, 21, 22, 23 } },
        { "Utilities", { 24, 25, 26, 27, 28 } },
        { "Rhythm", { 29, 30, 31, 32, 33 } },
        { "Audio", { 34, 35, 36, 37, 38, 39, 40, 41 } },
        { "Seq/Delay", { 42, 43, 44, 45, 46, 47, 48 } },
        { "Keys", { 49, 50 } }
    };
}

std::vector<PatchGroup> makeDestinationGroups()
{
    return {
        { "Voice", { 0, 1, 2, 3 } },
        { "Filter", { 4, 5, 6, 7 } },
        { "Shaper", { 8, 9, 10 } },
        { "Ring", { 11, 12, 13, 14 } },
        { "Random Rates", { 15, 16, 17, 18 } },
        { "Seq/Delay", { 19, 20, 21, 22, 23, 24, 25, 26 } },
        { "FG1", { 27, 28, 29, 30 } },
        { "FG2", { 31, 32, 33, 34 } },
        { "FG3", { 35, 36, 37, 38 } },
        { "FG4", { 39, 40, 41, 42 } }
    };
}

float distanceToSegment(juce::Point<float> point, juce::Point<float> a, juce::Point<float> b)
{
    const auto ab = b - a;
    const auto denominator = ab.x * ab.x + ab.y * ab.y;
    if (denominator <= 0.0f)
        return point.getDistanceFrom(a);

    const auto t = juce::jlimit(0.0f, 1.0f, ((point.x - a.x) * ab.x + (point.y - a.y) * ab.y) / denominator);
    const juce::Point<float> projection { a.x + ab.x * t, a.y + ab.y * t };
    return point.getDistanceFrom(projection);
}
}

FunctionGeneratorPanel::FunctionGeneratorPanel(juce::AudioProcessorValueTreeState& stateToUse, SharedVisualState& visualStateToUse, int generatorIndex)
    : state(stateToUse), visualState(visualStateToUse), index(generatorIndex)
{
    title.setText("FG" + juce::String(index), juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centredLeft);
    title.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    title.setColour(juce::Label::textColourId, ink());
    addAndMakeVisible(title);

    configureSlider(riseSlider, "Rise");
    configureSlider(fallSlider, "Fall");
    configureSlider(breakSlider, "Break");
    configureSlider(riseCurveSlider, "Rise Curve");
    configureSlider(fallCurveSlider, "Fall Curve");
    configureSlider(depthSlider, "Depth");

    addAndMakeVisible(cycleButton);
    cycleAttachment = std::make_unique<ButtonAttachment>(state, fgId(index, "Cycle"), cycleButton);

    riseAttachment = std::make_unique<SliderAttachment>(state, fgId(index, "Rise"), riseSlider);
    fallAttachment = std::make_unique<SliderAttachment>(state, fgId(index, "Fall"), fallSlider);
    breakAttachment = std::make_unique<SliderAttachment>(state, fgId(index, "Break"), breakSlider);
    riseCurveAttachment = std::make_unique<SliderAttachment>(state, fgId(index, "RiseCurve"), riseCurveSlider);
    fallCurveAttachment = std::make_unique<SliderAttachment>(state, fgId(index, "FallCurve"), fallCurveSlider);
    depthAttachment = std::make_unique<SliderAttachment>(state, fgId(index, "Depth"), depthSlider);
}

void FunctionGeneratorPanel::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(1.5f);
    drawModuleFrame(g, bounds, "Envelope " + juce::String(index));

    const auto ledY = 18.0f;
    const auto level = visualState.generatorLevels[static_cast<size_t>(index - 1)].load(std::memory_order_relaxed);
    const auto rise = visualState.generatorRise[static_cast<size_t>(index - 1)].load(std::memory_order_relaxed);
    const auto fall = visualState.generatorFall[static_cast<size_t>(index - 1)].load(std::memory_order_relaxed);
    const auto pulse = visualState.generatorEndPulse[static_cast<size_t>(index - 1)].load(std::memory_order_relaxed);

    g.setColour(ink().withAlpha(0.82f));
    g.setFont(juce::FontOptions(10.0f, juce::Font::plain));
    g.drawText("TRIG", 92, 10, 28, 14, juce::Justification::left);
    g.drawText("RISE", 126, 10, 28, 14, juce::Justification::left);
    g.drawText("FALL", 162, 10, 28, 14, juce::Justification::left);
    g.drawText("OUT", 198, 10, 24, 14, juce::Justification::left);

    drawLed(g, { 98.0f, ledY, 10.0f, 10.0f }, cableOrange(), pulse);
    drawLed(g, { 134.0f, ledY, 10.0f, 10.0f }, juce::Colour(0xff4fc47d), rise);
    drawLed(g, { 170.0f, ledY, 10.0f, 10.0f }, juce::Colour(0xff5fb0f2), fall);
    drawLed(g, { 202.0f, ledY, 10.0f, 10.0f }, cableYellow(), level);
}

void FunctionGeneratorPanel::resized()
{
    auto area = getLocalBounds().reduced(14, 12);
    auto top = area.removeFromTop(26);
    title.setBounds(top.removeFromLeft(72));
    cycleButton.setBounds(top.removeFromRight(86));

    area.removeFromTop(6);
    auto row1 = area.removeFromTop(34);
    auto row2 = area.removeFromTop(34);
    auto row3 = area.removeFromTop(34);
    area.removeFromTop(6);
    auto row4 = area.removeFromTop(34);
    auto row5 = area.removeFromTop(34);
    auto row6 = area.removeFromTop(34);

    riseSlider.setBounds(row1);
    fallSlider.setBounds(row2);
    breakSlider.setBounds(row3);
    riseCurveSlider.setBounds(row4);
    fallCurveSlider.setBounds(row5);
    depthSlider.setBounds(row6);
}

void FunctionGeneratorPanel::configureSlider(juce::Slider& slider, const juce::String& labelText)
{
    slider.setName(labelText);
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 16);
    slider.setColour(juce::Slider::backgroundColourId, juce::Colour(0x18000000));
    slider.setColour(juce::Slider::trackColourId, accentIce().withAlpha(0.88f));
    slider.setColour(juce::Slider::thumbColourId, accentAmber());
    slider.setColour(juce::Slider::textBoxTextColourId, ink());
    slider.setColour(juce::Slider::textBoxBackgroundColourId, shellBlueDark().withAlpha(0.9f));
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(slider);
}

PatchBayComponent::PatchBayComponent()
{
    rebuildPorts();
}

void PatchBayComponent::setVisualState(SharedVisualState* newVisualState) noexcept
{
    visualState = newVisualState;
}

void PatchBayComponent::setSwapLanes(bool shouldSwap) noexcept
{
    if (swapLanes == shouldSwap)
        return;

    swapLanes = shouldSwap;
    rebuildPorts();
    repaint();
}

void PatchBayComponent::setCables(std::vector<PatchCable> newCables)
{
    cables = std::move(newCables);
    selectedCableIndex = -1;
    repaint();
}

float PatchBayComponent::getSelectedCableAmount() const noexcept
{
    if (juce::isPositiveAndBelow(selectedCableIndex, static_cast<int>(cables.size())))
        return cables[static_cast<size_t>(selectedCableIndex)].amount;

    return 0.0f;
}

juce::String PatchBayComponent::getSelectedCableSourceName() const
{
    if (juce::isPositiveAndBelow(selectedCableIndex, static_cast<int>(cables.size())))
        return getPatchSourceName(cables[static_cast<size_t>(selectedCableIndex)].source);

    return "No cable selected";
}

juce::String PatchBayComponent::getSelectedCableDestinationName() const
{
    if (juce::isPositiveAndBelow(selectedCableIndex, static_cast<int>(cables.size())))
        return getPatchDestinationName(cables[static_cast<size_t>(selectedCableIndex)].destination);

    return "Choose a cable";
}

void PatchBayComponent::setSelectedCableAmount(float newAmount)
{
    if (! juce::isPositiveAndBelow(selectedCableIndex, static_cast<int>(cables.size())))
        return;

    cables[static_cast<size_t>(selectedCableIndex)].amount = juce::jlimit(-1.0f, 1.0f, newAmount);
    notifyChange();
}

void PatchBayComponent::removeSelectedCable()
{
    if (! juce::isPositiveAndBelow(selectedCableIndex, static_cast<int>(cables.size())))
        return;

    cables.erase(cables.begin() + selectedCableIndex);
    selectedCableIndex = -1;
    notifyChange();
    notifySelection();
}

void PatchBayComponent::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(2.0f);
    drawModuleFrame(g, bounds, {});

    for (const auto& section : sourceSections)
    {
        const auto isHub = section.name == "Seq/Delay" || section.name == "Keys";
        g.setColour((isHub ? shellBlueDark().brighter(0.08f) : shellBlueDark().brighter(0.02f)));
        g.fillEllipse(section.bounds);
        g.setColour((isHub ? accentMint() : lineBlue()).withAlpha(isHub ? 0.42f : 0.55f));
        g.drawEllipse(section.bounds, 1.0f);
        g.setColour((isHub ? accentAmber() : accentMint()).withAlpha(isHub ? 0.14f : 0.08f));
        g.drawEllipse(section.bounds.reduced(6.0f), isHub ? 1.1f : 0.8f);
        const auto titleBadge = section.bounds.withSizeKeepingCentre(section.bounds.getWidth() * 0.42f, 18.0f)
                                            .translated(0.0f, -section.bounds.getHeight() * 0.19f);
        g.setColour((isHub ? shellBlueDark().brighter(0.1f) : shellBlueDark().brighter(0.08f)).withAlpha(0.96f));
        g.fillRoundedRectangle(titleBadge, 6.0f);
        g.setColour((isHub ? juce::Colours::white : ink()).withAlpha(isHub ? 0.9f : 0.82f));
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText(section.name, titleBadge.toNearestInt(), juce::Justification::centred);
    }

    for (const auto& section : destinationSections)
    {
        const auto isHub = section.name == "Seq/Delay";
        g.setColour((isHub ? shellBlueDark().brighter(0.08f) : shellBlueDark().brighter(0.02f)));
        g.fillEllipse(section.bounds);
        g.setColour((isHub ? accentIce() : lineBlue()).withAlpha(isHub ? 0.42f : 0.55f));
        g.drawEllipse(section.bounds, 1.0f);
        g.setColour((isHub ? accentAmber() : accentIce()).withAlpha(isHub ? 0.14f : 0.08f));
        g.drawEllipse(section.bounds.reduced(6.0f), isHub ? 1.1f : 0.8f);
        const auto titleBadge = section.bounds.withSizeKeepingCentre(section.bounds.getWidth() * 0.42f, 18.0f)
                                            .translated(0.0f, -section.bounds.getHeight() * 0.19f);
        g.setColour((isHub ? shellBlueDark().brighter(0.1f) : shellBlueDark().brighter(0.08f)).withAlpha(0.96f));
        g.fillRoundedRectangle(titleBadge, 6.0f);
        g.setColour((isHub ? juce::Colours::white : ink()).withAlpha(isHub ? 0.9f : 0.82f));
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText(section.name, titleBadge.toNearestInt(), juce::Justification::centred);
    }

    for (size_t i = 0; i < cables.size(); ++i)
    {
        const auto& cable = cables[i];
        const auto source = sourcePorts[static_cast<size_t>(cable.source)];
        const auto destination = destinationPorts[static_cast<size_t>(cable.destination)];
        juce::Path cablePath;
        const auto start = source.position;
        const auto end = destination.position;
        const auto bend = juce::jmax(50.0f, std::abs(end.x - start.x) * 0.35f);
        cablePath.startNewSubPath(start);
        cablePath.cubicTo(start.translated(bend, 0.0f), end.translated(-bend, 0.0f), end);

        const auto isSelected = i == static_cast<size_t>(selectedCableIndex);
        const auto isSecondaryRoute = isSecondaryPatchSource(cable.source) || isSecondaryPatchDestination(cable.destination);
        g.setColour(juce::Colours::black.withAlpha(isSelected ? 0.3f : (isSecondaryRoute ? 0.1f : 0.16f)));
        g.strokePath(cablePath, juce::PathStrokeType(isSelected ? 5.72f : (isSecondaryRoute ? 2.64f : 3.3f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(isSelected ? cable.colour.withMultipliedAlpha(0.96f)
                               : cable.colour.withMultipliedAlpha(isSecondaryRoute ? 0.42f : 0.62f));
        g.strokePath(cablePath, juce::PathStrokeType(isSelected ? 3.19f : (isSecondaryRoute ? 1.43f : 2.09f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (isSelected)
        {
            g.setColour(cable.colour.withMultipliedAlpha(0.35f));
            g.fillEllipse(juce::Rectangle<float>(18.0f, 18.0f).withCentre(start));
            g.fillEllipse(juce::Rectangle<float>(18.0f, 18.0f).withCentre(end));
        }
    }

    if (dragSource.has_value())
    {
        juce::Path dragCable;
        const auto start = dragSource->position;
        const auto end = dragPosition;
        const auto bend = juce::jmax(50.0f, std::abs(end.x - start.x) * 0.35f);
        dragCable.startNewSubPath(start);
        dragCable.cubicTo(start.translated(bend, 0.0f), end.translated(-bend, 0.0f), end);
        g.setColour(juce::Colours::black.withAlpha(0.22f));
        g.strokePath(dragCable, juce::PathStrokeType(4.62f));
        g.setColour(dragSource->colour.withMultipliedAlpha(0.88f));
        g.strokePath(dragCable, juce::PathStrokeType(2.64f));
    }

    g.setFont(juce::FontOptions(8.5f, juce::Font::plain));
    for (const auto& port : sourcePorts)
    {
        const auto level = visualState != nullptr ? visualState->sourceLevels[static_cast<size_t>(port.index)].load(std::memory_order_relaxed) : 0.0f;
        const auto isHovered = hoveredPort.has_value() && hoveredPort->isSource && hoveredPort->index == port.index;
        g.setColour(port.colour.withMultipliedAlpha(0.12f + juce::jlimit(0.0f, 0.26f, level)));
        if (level > 0.02f)
            g.fillEllipse(juce::Rectangle<float>(16.0f, 16.0f).withCentre(port.position));
        if (isHovered)
        {
            g.setColour(port.colour.withMultipliedAlpha(0.24f));
            g.fillEllipse(juce::Rectangle<float>(20.0f, 20.0f).withCentre(port.position));
        }
        g.setColour(juce::Colours::black.withAlpha(0.28f));
        g.fillEllipse(juce::Rectangle<float>(10.0f, 10.0f).withCentre(port.position.translated(0.0f, 0.5f)));
        if (port.isSecondary)
        {
            g.setColour(port.colour.withMultipliedAlpha(0.92f));
            g.drawEllipse(juce::Rectangle<float>(8.0f, 8.0f).withCentre(port.position), 1.0f);
        }
        else
        {
            g.setColour(port.colour.withMultipliedAlpha(0.95f));
            g.fillEllipse(juce::Rectangle<float>(8.0f, 8.0f).withCentre(port.position));
        }
        if (! port.isSecondary)
        {
            const auto shouldShowLabel = hoveredPort.has_value()
                                      && hoveredPort->isSource
                                      && getBasePatchSource(static_cast<PatchSource>(hoveredPort->index)) == static_cast<PatchSource>(port.index);
            if (shouldShowLabel)
            {
                g.setColour(shellBlueDark().withAlpha(0.94f));
                g.fillRoundedRectangle(port.labelBounds.expanded(5.0f, 3.0f), 7.0f);
                g.setColour(ink().withAlpha(0.9f));
                g.drawText(port.name, port.labelBounds.toNearestInt(), port.labelJustification);
            }
        }
    }

    for (const auto& port : destinationPorts)
    {
        const auto level = visualState != nullptr ? visualState->destinationLevels[static_cast<size_t>(port.index)].load(std::memory_order_relaxed) : 0.0f;
        const auto isHovered = hoveredPort.has_value() && ! hoveredPort->isSource && hoveredPort->index == port.index;
        g.setColour(port.colour.withMultipliedAlpha(0.12f + juce::jlimit(0.0f, 0.26f, level)));
        if (level > 0.02f)
            g.fillEllipse(juce::Rectangle<float>(16.0f, 16.0f).withCentre(port.position));
        if (isHovered)
        {
            g.setColour(port.colour.withMultipliedAlpha(0.24f));
            g.fillEllipse(juce::Rectangle<float>(20.0f, 20.0f).withCentre(port.position));
        }
        g.setColour(juce::Colours::black.withAlpha(0.28f));
        g.fillEllipse(juce::Rectangle<float>(10.0f, 10.0f).withCentre(port.position.translated(0.0f, 0.5f)));
        if (port.isSecondary)
        {
            g.setColour(port.colour.withMultipliedAlpha(0.92f));
            g.drawEllipse(juce::Rectangle<float>(8.0f, 8.0f).withCentre(port.position), 1.0f);
        }
        else
        {
            g.setColour(port.colour.withMultipliedAlpha(0.95f));
            g.fillEllipse(juce::Rectangle<float>(8.0f, 8.0f).withCentre(port.position));
        }
        if (! port.isSecondary)
        {
            const auto shouldShowLabel = hoveredPort.has_value()
                                      && ! hoveredPort->isSource
                                      && getBasePatchDestination(static_cast<PatchDestination>(hoveredPort->index)) == static_cast<PatchDestination>(port.index);
            if (shouldShowLabel)
            {
                g.setColour(shellBlueDark().withAlpha(0.94f));
                g.fillRoundedRectangle(port.labelBounds.expanded(5.0f, 3.0f), 7.0f);
                g.setColour(ink().withAlpha(0.9f));
                g.drawText(port.name, port.labelBounds.toNearestInt(), port.labelJustification);
            }
        }
    }
}

void PatchBayComponent::resized()
{
    rebuildPorts();
}

void PatchBayComponent::mouseDown(const juce::MouseEvent& event)
{
    if (auto source = hitTestPort(event.position, true))
    {
        dragSource = source;
        dragPosition = event.position;
        return;
    }

    selectedCableIndex = hitTestCable(event.position);
    notifySelection();
    repaint();
}

void PatchBayComponent::mouseDrag(const juce::MouseEvent& event)
{
    if (dragSource.has_value())
    {
        dragPosition = event.position;
        repaint();
    }
}

void PatchBayComponent::mouseMove(const juce::MouseEvent& event)
{
    auto newHovered = hitTestPort(event.position, true);
    if (! newHovered.has_value())
        newHovered = hitTestPort(event.position, false);

    const auto changed = (! hoveredPort.has_value() != ! newHovered.has_value())
                      || (hoveredPort.has_value() && newHovered.has_value()
                          && (hoveredPort->index != newHovered->index || hoveredPort->isSource != newHovered->isSource));
    hoveredPort = newHovered;

    if (changed)
        repaint();
}

void PatchBayComponent::mouseUp(const juce::MouseEvent& event)
{
    if (dragSource.has_value())
    {
        if (auto destination = hitTestPort(event.position, false))
        {
            PatchCable cable;
            cable.source = static_cast<PatchSource>(dragSource->index);
            cable.destination = static_cast<PatchDestination>(destination->index);
            cable.amount = 0.5f;
            cable.colour = dragSource->colour;
            cables.push_back(cable);
            selectedCableIndex = static_cast<int>(cables.size()) - 1;
            notifyChange();
            notifySelection();
        }
    }

    dragSource.reset();
    repaint();
}

void PatchBayComponent::mouseExit(const juce::MouseEvent&)
{
    if (hoveredPort.has_value())
    {
        hoveredPort.reset();
        repaint();
    }
}

std::optional<PatchBayComponent::Port> PatchBayComponent::hitTestPort(juce::Point<float> position, bool sources) const
{
    const auto& ports = sources ? sourcePorts : destinationPorts;
    for (const auto& port : ports)
    {
        if (position.getDistanceFrom(port.position) <= 10.0f)
            return port;
    }

    return std::nullopt;
}

int PatchBayComponent::hitTestCable(juce::Point<float> position) const
{
    for (int i = static_cast<int>(cables.size()) - 1; i >= 0; --i)
    {
        const auto& cable = cables[static_cast<size_t>(i)];
        const auto source = sourcePorts[static_cast<size_t>(cable.source)].position;
        const auto destination = destinationPorts[static_cast<size_t>(cable.destination)].position;
        if (distanceToSegment(position, source, destination) < 10.0f)
            return i;
    }

    return -1;
}

void PatchBayComponent::rebuildPorts()
{
    sourcePorts.assign(static_cast<size_t>(patchSourceCount), {});
    destinationPorts.assign(static_cast<size_t>(patchDestinationCount), {});
    sourceSections.clear();
    destinationSections.clear();

    const auto groupsTop = 14.0f;
    const auto groupsBottom = static_cast<float>(getHeight() - 14);
    const auto leftX = 30.0f;
    const auto rightX = static_cast<float>(getWidth() - 152.0f);
    const auto gap = 16.0f;

    const auto patchCentreX = static_cast<float>(getWidth()) * 0.5f;
    constexpr float centralHubDiameter = 98.0f;
    constexpr float centralMiniDiameter = 72.0f;
    const auto patchMidY = groupsTop + (groupsBottom - groupsTop) * 0.56f;

    auto layoutGroups = [groupsTop, groupsBottom, gap, patchCentreX, patchMidY](const std::vector<PatchGroup>& groups,
                                                                                 float sectionX,
                                                                                 bool isSource,
                                                                                 std::vector<Port>& ports,
                                                                                 std::vector<Section>& sections,
                                                                                 bool shouldSwap)
    {
        constexpr float sectionWidth = 124.0f;
        constexpr float labelDistance = 18.0f;
        constexpr float laneAngularOffset = 0.11f;
        float totalWeight = 0.0f;
        for (const auto& group : groups)
        {
            if ((isSource && (group.name == "Seq/Delay" || group.name == "Keys")) || (! isSource && group.name == "Seq/Delay"))
                continue;
            totalWeight += static_cast<float>(group.indices.size()) * 1.55f + 1.3f;
        }

        auto y = groupsTop;
        const auto reservedCentralHeight = isSource ? (centralHubDiameter + centralMiniDiameter + 34.0f) : (centralHubDiameter + 10.0f);
        const auto normalGroupCount = std::count_if(groups.begin(), groups.end(), [isSource](const auto& group)
        {
            return ! ((isSource && (group.name == "Seq/Delay" || group.name == "Keys")) || (! isSource && group.name == "Seq/Delay"));
        });
        const auto availableHeight = (groupsBottom - groupsTop - reservedCentralHeight)
                                   - gap * static_cast<float>(juce::jmax(0L, normalGroupCount - 1));

        for (const auto& group : groups)
        {
            const auto isCentralSourceGroup = isSource && (group.name == "Seq/Delay" || group.name == "Keys");
            const auto isCentralDestinationGroup = (! isSource) && group.name == "Seq/Delay";

            if (isCentralSourceGroup || isCentralDestinationGroup)
                continue;

            const auto weight = static_cast<float>(group.indices.size()) * 1.55f + 1.3f;
            const auto height = availableHeight * (weight / totalWeight) * 0.985f;
            const auto diameter = juce::jmin(sectionWidth, height);
            const auto xOffset = isSource ? 0.0f : sectionWidth - diameter;
            auto sectionLeft = sectionX + xOffset;

            juce::Rectangle<float> sectionBounds(sectionLeft, y + (height - diameter) * 0.5f, diameter, diameter);
            sections.push_back({ group.name, sectionBounds, isSource });

            const auto centre = sectionBounds.getCentre();
            const auto portRadius = diameter * 0.42f;
            const auto logicalCount = juce::jmax(1, static_cast<int>(group.indices.size()));
            for (int i = 0; i < static_cast<int>(group.indices.size()); ++i)
            {
                const auto baseIndex = group.indices[static_cast<size_t>(i)];
                const auto secondaryIndex = baseIndex + (isSource ? patchSourcePrimaryCount : patchDestinationPrimaryCount);
                const auto baseAngle = -juce::MathConstants<float>::halfPi
                                     + juce::MathConstants<float>::twoPi * (static_cast<float>(i) / static_cast<float>(logicalCount));
                const auto angleA = baseAngle + (shouldSwap ? laneAngularOffset : -laneAngularOffset);
                const auto angleB = baseAngle + (shouldSwap ? -laneAngularOffset : laneAngularOffset);
                const auto pointForAngle = [centre, portRadius](float angle)
                {
                    return juce::Point<float>(centre.x + std::cos(angle) * portRadius,
                                              centre.y + std::sin(angle) * portRadius);
                };
                const auto labelForAngle = [](juce::Point<float> position, float angle)
                {
                    const auto cosAngle = std::cos(angle);
                    const auto sinAngle = std::sin(angle);
                    if (cosAngle > 0.3f)
                        return std::pair { juce::Rectangle<float>(position.x + labelDistance * 0.35f, position.y - 7.0f, 76.0f, 14.0f),
                                           juce::Justification::centredLeft };
                    if (cosAngle < -0.3f)
                        return std::pair { juce::Rectangle<float>(position.x - 76.0f - labelDistance * 0.35f, position.y - 7.0f, 76.0f, 14.0f),
                                           juce::Justification::centredRight };
                    if (sinAngle > 0.0f)
                        return std::pair { juce::Rectangle<float>(position.x - 34.0f, position.y + labelDistance * 0.25f, 68.0f, 14.0f),
                                           juce::Justification::centredTop };

                    return std::pair { juce::Rectangle<float>(position.x - 34.0f, position.y - 14.0f - labelDistance * 0.25f, 68.0f, 14.0f),
                                       juce::Justification::centredBottom };
                };
                const auto laneAPosition = pointForAngle(angleA);
                const auto laneBPosition = pointForAngle(angleB);
                const auto labelInfo = labelForAngle(laneAPosition, angleA);

                ports[static_cast<size_t>(baseIndex)] = {
                    isSource ? getPatchSourceName(static_cast<PatchSource>(baseIndex)) : getPatchDestinationName(static_cast<PatchDestination>(baseIndex)),
                    laneAPosition,
                    labelInfo.first,
                    labelInfo.second,
                    isSource ? sourceColourForIndex(baseIndex) : juce::Colour(0xffa9b49a),
                    isSource,
                    false,
                    baseIndex
                };

                ports[static_cast<size_t>(secondaryIndex)] = {
                    isSource ? getPatchSourceName(static_cast<PatchSource>(secondaryIndex)) : getPatchDestinationName(static_cast<PatchDestination>(secondaryIndex)),
                    laneBPosition,
                    {},
                    juce::Justification::centred,
                    isSource ? sourceColourForIndex(baseIndex) : juce::Colour(0xffa9b49a),
                    isSource,
                    true,
                    secondaryIndex
                };
            }

            y += height + gap;
        }

        const auto addCentralGroup = [&](const juce::String& name, const std::vector<int>& indices, juce::Rectangle<float> sectionBounds)
        {
            sections.push_back({ name, sectionBounds, isSource });
            const auto centre = sectionBounds.getCentre();
            const auto diameter = sectionBounds.getWidth();
            const auto portRadius = diameter * 0.42f;
            const auto logicalCount = juce::jmax(1, static_cast<int>(indices.size()));

            for (int i = 0; i < logicalCount; ++i)
            {
                const auto baseIndex = indices[static_cast<size_t>(i)];
                const auto secondaryIndex = baseIndex + (isSource ? patchSourcePrimaryCount : patchDestinationPrimaryCount);
                const auto baseAngle = -juce::MathConstants<float>::halfPi
                                     + juce::MathConstants<float>::twoPi * (static_cast<float>(i) / static_cast<float>(logicalCount));
                const auto angleA = baseAngle + (shouldSwap ? laneAngularOffset : -laneAngularOffset);
                const auto angleB = baseAngle + (shouldSwap ? -laneAngularOffset : laneAngularOffset);
                const auto pointForAngle = [centre, portRadius](float angle)
                {
                    return juce::Point<float>(centre.x + std::cos(angle) * portRadius,
                                              centre.y + std::sin(angle) * portRadius);
                };
                const auto laneAPosition = pointForAngle(angleA);
                const auto laneBPosition = pointForAngle(angleB);

                ports[static_cast<size_t>(baseIndex)] = {
                    isSource ? getPatchSourceName(static_cast<PatchSource>(baseIndex)) : getPatchDestinationName(static_cast<PatchDestination>(baseIndex)),
                    laneAPosition,
                    {},
                    juce::Justification::centred,
                    isSource ? sourceColourForIndex(baseIndex) : juce::Colour(0xffa9b49a),
                    isSource,
                    false,
                    baseIndex
                };

                ports[static_cast<size_t>(secondaryIndex)] = {
                    isSource ? getPatchSourceName(static_cast<PatchSource>(secondaryIndex)) : getPatchDestinationName(static_cast<PatchDestination>(secondaryIndex)),
                    laneBPosition,
                    {},
                    juce::Justification::centred,
                    isSource ? sourceColourForIndex(baseIndex) : juce::Colour(0xffa9b49a),
                    isSource,
                    true,
                    secondaryIndex
                };
            }
        };

        if (isSource)
        {
            addCentralGroup("Seq/Delay",
                            { 42, 43, 44, 45, 46, 47, 48 },
                            { patchCentreX - centralHubDiameter * 0.5f, patchMidY - centralHubDiameter * 0.5f, centralHubDiameter, centralHubDiameter });
            addCentralGroup("Keys",
                            { 49, 50 },
                            { patchCentreX - centralMiniDiameter * 0.5f, patchMidY + centralHubDiameter * 0.58f, centralMiniDiameter, centralMiniDiameter });
        }
        else
        {
            addCentralGroup("Seq/Delay",
                            { 19, 20, 21, 22, 23, 24, 25, 26 },
                            { patchCentreX - centralHubDiameter * 0.5f, patchMidY - centralHubDiameter * 1.18f, centralHubDiameter, centralHubDiameter });
        }
    };

    layoutGroups(makeSourceGroups(), leftX, true, sourcePorts, sourceSections, swapLanes);
    layoutGroups(makeDestinationGroups(), rightX, false, destinationPorts, destinationSections, swapLanes);
}

void PatchBayComponent::notifyChange()
{
    if (onChange != nullptr)
        onChange(cables);

    repaint();
}

void PatchBayComponent::notifySelection()
{
    if (onSelectionChanged != nullptr)
        onSelectionChanged(selectedCableIndex);
}

VariableBreakpointSynthAudioProcessorEditor::VariableBreakpointSynthAudioProcessorEditor(VariableBreakpointSynthAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(true);

    header.setText({}, juce::dontSendNotification);
    header.setJustificationType(juce::Justification::centredLeft);
    header.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    header.setColour(juce::Label::textColourId, ink());

    synthViewButton.setRadioGroupId(1001);
    patchViewButton.setRadioGroupId(1001);
    synthViewButton.setClickingTogglesState(true);
    patchViewButton.setClickingTogglesState(true);
    synthViewButton.setToggleState(true, juce::dontSendNotification);
    synthViewButton.setButtonText("Seq");
    patchViewButton.setButtonText("Patch");
    synthViewButton.onClick = [this] { setViewMode(ViewMode::sequencer); };
    patchViewButton.onClick = [this] { setViewMode(ViewMode::patch); };
    styleViewButton(synthViewButton);
    styleViewButton(patchViewButton);
    synthViewButton.setVisible(false);
    patchViewButton.setVisible(false);

    for (auto* button : { &voiceSectionButton, &auxSectionButton, &shapeSectionButton, &motionSectionButton, &fgSectionButton,
                          &fg1Button, &fg2Button, &fg3Button, &fg4Button })
    {
        button->setClickingTogglesState(true);
        styleViewButton(*button);
        addAndMakeVisible(*button);
    }

    voiceSectionButton.onClick = [this] { setSynthSection(SynthSection::voice); };
    auxSectionButton.onClick = [this] { setSynthSection(SynthSection::aux); };
    shapeSectionButton.onClick = [this] { setSynthSection(SynthSection::shape); };
    motionSectionButton.onClick = [this] { setSynthSection(SynthSection::motion); };
    fgSectionButton.onClick = [this] { setSynthSection(SynthSection::functionGenerators); };
    fg1Button.onClick = [this] { activeGeneratorPanel = 0; setSynthSection(currentSynthSection); };
    fg2Button.onClick = [this] { activeGeneratorPanel = 1; setSynthSection(currentSynthSection); };
    fg3Button.onClick = [this] { activeGeneratorPanel = 2; setSynthSection(currentSynthSection); };
    fg4Button.onClick = [this] { activeGeneratorPanel = 3; setSynthSection(currentSynthSection); };

    tempoSyncButton.setColour(juce::ToggleButton::textColourId, ink());
    tempoSyncButton.setColour(juce::ToggleButton::tickColourId, accentMint());
    tempoSyncButton.setColour(juce::ToggleButton::tickDisabledColourId, lineBlue());
    addAndMakeVisible(tempoSyncButton);
    ntoSyncButton.setColour(juce::ToggleButton::textColourId, ink());
    ntoSyncButton.setColour(juce::ToggleButton::tickColourId, accentMint());
    ntoSyncButton.setColour(juce::ToggleButton::tickDisabledColourId, lineBlue());
    addAndMakeVisible(ntoSyncButton);

    configureMainSlider(gainSlider, "Gain");
    configureMainSlider(mixSlider, "Osc Mix");
    configureMainSlider(detuneSlider, "Detune");
    configureMainSlider(ntoFineSlider, "NTO Fine");
    configureMainSlider(ntoShapeSlider, "NTO Harm");
    configureMainSlider(ntoSlopeSlider, "NTO Slope");
    configureMainSlider(ntoFmSlider, "NTO FM");
    configureMainSlider(noiseMixSlider, "Noise");
    configureMainSlider(auxTuneSlider, "Aux Tune");
    configureMainSlider(auxFineSlider, "Aux Fine");
    configureMainSlider(auxShapeSlider, "Aux Shape");
    configureMainSlider(auxFmSlider, "Aux FM");
    configureMainSlider(clockSwingSlider, "Swing");
    configureMainSlider(filterSlider, "Cutoff");
    configureMainSlider(resonanceSlider, "Res");
    configureMainSlider(driveSlider, "Drive");
    configureMainSlider(pingSlider, "Ping Dec");
    configureMainSlider(shaperDriveSlider, "Shape Drv");
    configureMainSlider(shaperBiasSlider, "Shape Bias");
    configureMainSlider(shaperMixSlider, "Shape Mix");
    configureMainSlider(aggroDriveSlider, "Aggro Drv");
    configureMainSlider(aggroBiasSlider, "Aggro Bias");
    configureMainSlider(aggroMixSlider, "Aggro Mix");
    configureMainSlider(ring1Slider, "Ring 1");
    configureMainSlider(ring2Slider, "Ring 2");
    configureMainSlider(smooth1Slider, "Smooth 1");
    configureMainSlider(smooth2Slider, "Smooth 2");
    configureMainSlider(stepped1Slider, "Step 1");
    configureMainSlider(stepped2Slider, "Step 2");
    configureMainSlider(seqRateSlider, "Seq Rate");
    configureMainSlider(seqSpreadSlider, "Seq Spread");
    configureMainSlider(seqLengthSlider, "Seq Length");
    configureMainSlider(delayTimeSlider, "Delay Time");
    configureMainSlider(delayFeedbackSlider, "Delay Fdbk");
    configureMainSlider(delayMixSlider, "Delay Mix");
    for (int i = 0; i < 8; ++i)
    {
        configureMainSlider(seqRowASliders[static_cast<size_t>(i)], "Row A " + juce::String(i + 1));
        configureMainSlider(seqRowBSliders[static_cast<size_t>(i)], "Row B " + juce::String(i + 1));
        seqGateButtons[static_cast<size_t>(i)].setButtonText("Gate " + juce::String(i + 1));
        seqGateButtons[static_cast<size_t>(i)].setColour(juce::ToggleButton::textColourId, ink());
        seqGateButtons[static_cast<size_t>(i)].setColour(juce::ToggleButton::tickColourId, accentMint());
        seqGateButtons[static_cast<size_t>(i)].setColour(juce::ToggleButton::tickDisabledColourId, lineBlue());
        addAndMakeVisible(seqGateButtons[static_cast<size_t>(i)]);
    }

    shaperModeBox.addItemList({ "Soft Fold", "Hard Fold", "Rectify" }, 1);
    aggroModeBox.addItemList({ "Splat", "Diode", "Destroy" }, 1);
    auxOscModeBox.addItemList({ "Variable", "Pulse", "Folded", "Noise", "VCO" }, 1);
    clockRateBox.addItemList({ "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 1);
    seqModeBox.addItemList({ "Forward", "Pendulum", "Random" }, 1);
    for (auto* box : { &shaperModeBox, &aggroModeBox, &auxOscModeBox, &clockRateBox, &seqModeBox })
    {
        box->setColour(juce::ComboBox::backgroundColourId, shellBlueDark().brighter(0.08f));
        box->setColour(juce::ComboBox::outlineColourId, accentMint().withAlpha(0.26f));
        box->setColour(juce::ComboBox::textColourId, ink());
        box->setColour(juce::ComboBox::arrowColourId, accentAmber());
        addAndMakeVisible(*box);
    }

    patchAmountLabel.setText("Cable Amt", juce::dontSendNotification);
    patchAmountLabel.setColour(juce::Label::textColourId, ink());
    addAndMakeVisible(patchAmountLabel);

    selectedSourceLabel.setText("Source: No cable selected", juce::dontSendNotification);
    selectedDestinationLabel.setText("Destination: Choose a cable", juce::dontSendNotification);
    presetLabel.setText("Preset", juce::dontSendNotification);
    for (auto* label : { &selectedSourceLabel, &selectedDestinationLabel, &presetLabel })
    {
        label->setColour(juce::Label::textColourId, ink());
        label->setFont(juce::FontOptions(11.0f, label == &presetLabel ? juce::Font::bold : juce::Font::plain));
        addAndMakeVisible(*label);
    }

    presetBox.addItemList(audioProcessor.getPatchPresetNames(), 1);
    presetBox.setSelectedId(1, juce::dontSendNotification);
    presetBox.setColour(juce::ComboBox::backgroundColourId, shellBlueDark().brighter(0.08f));
    presetBox.setColour(juce::ComboBox::outlineColourId, accentMint().withAlpha(0.26f));
    presetBox.setColour(juce::ComboBox::textColourId, ink());
    presetBox.setColour(juce::ComboBox::arrowColourId, accentAmber());
    presetBox.onChange = [this]
    {
        audioProcessor.loadPatchPreset(presetBox.getSelectedItemIndex());
        patchBay.setCables(audioProcessor.getPatchCables());
        syncPatchAmountFromSelection();
        syncPatchSelectionLabels();
    };
    addAndMakeVisible(presetBox);

    patchAmountSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    patchAmountSlider.setRange(-1.0, 1.0, 0.001);
    patchAmountSlider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 88, 26);
    patchAmountSlider.setColour(juce::Slider::textBoxTextColourId, ink());
    patchAmountSlider.setColour(juce::Slider::textBoxBackgroundColourId, shellBlueDark().withAlpha(0.92f));
    patchAmountSlider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    patchAmountSlider.setColour(juce::Slider::backgroundColourId, shellBlueDark().withAlpha(0.52f));
    patchAmountSlider.setColour(juce::Slider::trackColourId, accentIce().withAlpha(0.88f));
    patchAmountSlider.setColour(juce::Slider::thumbColourId, accentAmber());
    patchAmountSlider.onValueChange = [this]
    {
        patchBay.setSelectedCableAmount(static_cast<float>(patchAmountSlider.getValue()));
    };
    addAndMakeVisible(patchAmountSlider);

    removeCableButton.onClick = [this] { patchBay.removeSelectedCable(); };
    styleViewButton(removeCableButton);
    addAndMakeVisible(removeCableButton);

    swapLanesButton.setClickingTogglesState(true);
    styleViewButton(swapLanesButton);
    swapLanesButton.onClick = [this]
    {
        patchBay.setSwapLanes(swapLanesButton.getToggleState());
    };
    addAndMakeVisible(swapLanesButton);

    addAndMakeVisible(patchBay);
    patchBay.setVisualState(&audioProcessor.getVisualState());
    patchBay.setCables(audioProcessor.getPatchCables());
    patchBay.onChange = [this](const std::vector<PatchCable>& cables)
    {
        audioProcessor.setPatchCables(cables);
    };
    patchBay.onSelectionChanged = [this](int)
    {
        syncPatchAmountFromSelection();
        syncPatchSelectionLabels();
    };

    auto& state = audioProcessor.getValueTreeState();
    gainAttachment = std::make_unique<SliderAttachment>(state, "masterGain", gainSlider);
    mixAttachment = std::make_unique<SliderAttachment>(state, "oscMix", mixSlider);
    detuneAttachment = std::make_unique<SliderAttachment>(state, "oscDetune", detuneSlider);
    ntoFineAttachment = std::make_unique<SliderAttachment>(state, "ntoFine", ntoFineSlider);
    ntoShapeAttachment = std::make_unique<SliderAttachment>(state, "ntoShape", ntoShapeSlider);
    ntoSlopeAttachment = std::make_unique<SliderAttachment>(state, "ntoSlope", ntoSlopeSlider);
    ntoFmAttachment = std::make_unique<SliderAttachment>(state, "ntoFmIndex", ntoFmSlider);
    noiseMixAttachment = std::make_unique<SliderAttachment>(state, "noiseMix", noiseMixSlider);
    auxTuneAttachment = std::make_unique<SliderAttachment>(state, "auxTune", auxTuneSlider);
    auxFineAttachment = std::make_unique<SliderAttachment>(state, "auxFine", auxFineSlider);
    auxShapeAttachment = std::make_unique<SliderAttachment>(state, "auxShape", auxShapeSlider);
    auxFmAttachment = std::make_unique<SliderAttachment>(state, "auxFmIndex", auxFmSlider);
    clockSwingAttachment = std::make_unique<SliderAttachment>(state, "clockSwing", clockSwingSlider);
    filterAttachment = std::make_unique<SliderAttachment>(state, "filterBase", filterSlider);
    resonanceAttachment = std::make_unique<SliderAttachment>(state, "resonance", resonanceSlider);
    driveAttachment = std::make_unique<SliderAttachment>(state, "filterDrive", driveSlider);
    pingAttachment = std::make_unique<SliderAttachment>(state, "filterPingDecay", pingSlider);
    shaperDriveAttachment = std::make_unique<SliderAttachment>(state, "waveshaperDrive", shaperDriveSlider);
    shaperBiasAttachment = std::make_unique<SliderAttachment>(state, "waveshaperBias", shaperBiasSlider);
    shaperMixAttachment = std::make_unique<SliderAttachment>(state, "waveshaperMix", shaperMixSlider);
    shaperModeAttachment = std::make_unique<ComboBoxAttachment>(state, "waveshaperMode", shaperModeBox);
    aggroDriveAttachment = std::make_unique<SliderAttachment>(state, "aggroShaperDrive", aggroDriveSlider);
    aggroBiasAttachment = std::make_unique<SliderAttachment>(state, "aggroShaperBias", aggroBiasSlider);
    aggroMixAttachment = std::make_unique<SliderAttachment>(state, "aggroShaperMix", aggroMixSlider);
    aggroModeAttachment = std::make_unique<ComboBoxAttachment>(state, "aggroShaperMode", aggroModeBox);
    auxOscModeAttachment = std::make_unique<ComboBoxAttachment>(state, "auxOscMode", auxOscModeBox);
    clockRateAttachment = std::make_unique<ComboBoxAttachment>(state, "clockRate", clockRateBox);
    tempoSyncAttachment = std::make_unique<ButtonAttachment>(state, "tempoSync", tempoSyncButton);
    ntoSyncAttachment = std::make_unique<ButtonAttachment>(state, "ntoSync", ntoSyncButton);
    ring1Attachment = std::make_unique<SliderAttachment>(state, "ring1Mix", ring1Slider);
    ring2Attachment = std::make_unique<SliderAttachment>(state, "ring2Mix", ring2Slider);
    smooth1Attachment = std::make_unique<SliderAttachment>(state, "smooth1Rate", smooth1Slider);
    smooth2Attachment = std::make_unique<SliderAttachment>(state, "smooth2Rate", smooth2Slider);
    stepped1Attachment = std::make_unique<SliderAttachment>(state, "stepped1Rate", stepped1Slider);
    stepped2Attachment = std::make_unique<SliderAttachment>(state, "stepped2Rate", stepped2Slider);
    seqRateAttachment = std::make_unique<SliderAttachment>(state, "seqRate", seqRateSlider);
    seqSpreadAttachment = std::make_unique<SliderAttachment>(state, "seqSpread", seqSpreadSlider);
    seqLengthAttachment = std::make_unique<SliderAttachment>(state, "seqLength", seqLengthSlider);
    seqModeAttachment = std::make_unique<ComboBoxAttachment>(state, "seqMode", seqModeBox);
    delayTimeAttachment = std::make_unique<SliderAttachment>(state, "delayTime", delayTimeSlider);
    delayFeedbackAttachment = std::make_unique<SliderAttachment>(state, "delayFeedback", delayFeedbackSlider);
    delayMixAttachment = std::make_unique<SliderAttachment>(state, "delayMix", delayMixSlider);
    for (int i = 0; i < 8; ++i)
    {
        const auto idx = static_cast<size_t>(i);
        seqRowAAttachments[idx] = std::make_unique<SliderAttachment>(state, "seqA" + juce::String(i + 1), seqRowASliders[idx]);
        seqRowBAttachments[idx] = std::make_unique<SliderAttachment>(state, "seqB" + juce::String(i + 1), seqRowBSliders[idx]);
        seqGateAttachments[idx] = std::make_unique<ButtonAttachment>(state, "seqGate" + juce::String(i + 1), seqGateButtons[idx]);
    }

    for (int i = 0; i < 4; ++i)
    {
        panels[static_cast<size_t>(i)] = std::make_unique<FunctionGeneratorPanel>(state, audioProcessor.getVisualState(), i + 1);
        addAndMakeVisible(*panels[static_cast<size_t>(i)]);
    }

    setSize(980, 746);
    syncPatchAmountFromSelection();
    syncPatchSelectionLabels();
    setViewMode(ViewMode::patch);
    setSynthSection(SynthSection::voice);
    startTimerHz(24);
}

void VariableBreakpointSynthAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(shellBlue());
    g.setColour(juce::Colours::white.withAlpha(0.02f));
    g.drawLine(20.0f, 44.0f, static_cast<float>(getWidth() - 20), 44.0f, 1.0f);
    drawModuleFrame(g, patchToolCardBounds.toFloat(), "Controls");
    drawModuleFrame(g, patchCardBounds.toFloat(), currentViewMode == ViewMode::patch ? "Patch" : "Sequencer");
    g.setColour(shellBlueDark().withAlpha(0.26f));
    g.fillRoundedRectangle(patchToolCardBounds.toFloat().reduced(6.0f), 10.0f);
    g.setColour(shellBlueDark().withAlpha(0.16f));
    g.fillRoundedRectangle(patchCardBounds.toFloat().reduced(6.0f), 10.0f);
    g.setColour(accentMint().withAlpha(0.08f));
    g.drawLine(static_cast<float>(patchToolCardBounds.getX() + 12), static_cast<float>(patchToolCardBounds.getY() + 36),
               static_cast<float>(patchToolCardBounds.getRight() - 12), static_cast<float>(patchToolCardBounds.getY() + 36), 1.0f);

    if (currentViewMode == ViewMode::sequencer)
    {
        drawSequencerCard(g, sequencerHeaderBounds.toFloat(), "Clock / Structure");
        drawSequencerCard(g, sequencerRowABounds.toFloat(), "Pitch Row A");
        drawSequencerCard(g, sequencerGateBounds.toFloat(), "Gate Pattern");
        drawSequencerCard(g, sequencerRowBBounds.toFloat(), "Mod Row B");
    }

    g.setFont(juce::FontOptions(10.0f, juce::Font::plain));
    g.setColour(ink().withAlpha(0.82f));
    for (auto* box : { &auxOscModeBox, &clockRateBox, &shaperModeBox, &aggroModeBox, &seqModeBox })
    {
        if (box->isVisible())
        {
            const auto label = box == &auxOscModeBox ? "Aux Mode"
                              : box == &clockRateBox ? "Clock"
                              : box == &shaperModeBox ? "Shape Mode"
                              : box == &aggroModeBox ? "Aggro Mode"
                              : "Seq Mode";
            g.drawFittedText(label, box->getBounds().translated(0, -12), juce::Justification::centred, 1);
        }
    }

    g.setFont(juce::FontOptions(9.5f, juce::Font::plain));
    g.setColour(ink().withAlpha(0.66f));
    const std::vector<juce::Slider*> sliders {
        &gainSlider, &filterSlider, &ntoShapeSlider, &aggroMixSlider, &mixSlider, &detuneSlider, &ntoFineSlider, &ntoSlopeSlider, &noiseMixSlider,
        &auxTuneSlider, &auxFineSlider, &auxShapeSlider, &auxFmSlider, &clockSwingSlider,
        &resonanceSlider, &driveSlider, &pingSlider, &shaperDriveSlider, &shaperBiasSlider, &shaperMixSlider,
        &aggroDriveSlider, &aggroBiasSlider, &ring1Slider, &ring2Slider, &smooth1Slider, &smooth2Slider, &stepped1Slider,
        &stepped2Slider, &seqRateSlider, &seqSpreadSlider, &seqLengthSlider, &delayTimeSlider, &delayFeedbackSlider,
        &seqRowASliders[0], &seqRowASliders[1], &seqRowASliders[2], &seqRowASliders[3], &seqRowASliders[4], &seqRowASliders[5], &seqRowASliders[6], &seqRowASliders[7],
        &seqRowBSliders[0], &seqRowBSliders[1], &seqRowBSliders[2], &seqRowBSliders[3], &seqRowBSliders[4], &seqRowBSliders[5], &seqRowBSliders[6], &seqRowBSliders[7]
    };
    for (auto* slider : sliders)
    {
        if (slider->isVisible())
            g.drawText(slider->getName(), slider->getX(), slider->getY() - 11, slider->getWidth(), 10, juce::Justification::left);
    }
    if (delayMixSlider.isVisible())
        g.drawText(delayMixSlider.getName(), delayMixSlider.getX(), delayMixSlider.getY() - 11, delayMixSlider.getWidth(), 10, juce::Justification::left);
}

void VariableBreakpointSynthAudioProcessorEditor::resized()
{
    for (const auto& panel : panels)
    {
        if (panel == nullptr)
            return;
    }

    auto area = getLocalBounds().reduced(12);
    auto patchArea = area;

    const auto hideComponent = [](juce::Component& c) { c.setBounds({}); };
    for (auto* slider : { &gainSlider, &filterSlider, &ntoShapeSlider, &aggroMixSlider, &mixSlider, &detuneSlider, &ntoFineSlider, &ntoSlopeSlider, &noiseMixSlider,
                          &auxTuneSlider, &auxFineSlider, &auxShapeSlider, &auxFmSlider, &clockSwingSlider,
                          &resonanceSlider, &driveSlider, &pingSlider, &shaperDriveSlider, &shaperBiasSlider,
                          &aggroDriveSlider, &aggroBiasSlider, &ring1Slider, &ring2Slider, &smooth1Slider,
                          &smooth2Slider, &stepped1Slider, &stepped2Slider, &seqRateSlider, &seqSpreadSlider, &seqLengthSlider,
                          &delayTimeSlider, &delayFeedbackSlider, &delayMixSlider,
                          &seqRowASliders[0], &seqRowASliders[1], &seqRowASliders[2], &seqRowASliders[3], &seqRowASliders[4], &seqRowASliders[5], &seqRowASliders[6], &seqRowASliders[7],
                          &seqRowBSliders[0], &seqRowBSliders[1], &seqRowBSliders[2], &seqRowBSliders[3], &seqRowBSliders[4], &seqRowBSliders[5], &seqRowBSliders[6], &seqRowBSliders[7] })
        hideComponent(*slider);
    for (auto* box : { &auxOscModeBox, &clockRateBox, &shaperModeBox, &aggroModeBox, &seqModeBox })
        hideComponent(*box);
    for (auto* button : { &fg1Button, &fg2Button, &fg3Button, &fg4Button })
        hideComponent(*button);
    for (auto* button : { &seqGateButtons[0], &seqGateButtons[1], &seqGateButtons[2], &seqGateButtons[3], &seqGateButtons[4], &seqGateButtons[5], &seqGateButtons[6], &seqGateButtons[7] })
        hideComponent(*button);
    for (const auto& panel : panels)
        if (panel != nullptr)
            hideComponent(*panel);

    const auto showFgControls = currentSynthSection == SynthSection::functionGenerators;
    fg1Button.setVisible(showFgControls);
    fg2Button.setVisible(showFgControls);
    fg3Button.setVisible(showFgControls);
    fg4Button.setVisible(showFgControls);
    for (size_t i = 0; i < panels.size(); ++i)
        if (panels[i] != nullptr)
            panels[i]->setVisible(showFgControls && static_cast<int>(i) == activeGeneratorPanel);
    synthMacroBounds = {};
    synthSectionTabsBounds = {};
    synthDetailBounds = {};

    auto patchSidebar = patchArea.removeFromRight(308);
    patchArea.removeFromRight(10);
    patchCardBounds = patchArea.expanded(4, 4);
    patchBay.setBounds(patchArea);
    sequencerMainBounds = patchArea;

    patchToolCardBounds = patchSidebar.expanded(4, 4);
    auto side = patchSidebar.reduced(14, 14);

    auto presetRow = side.removeFromTop(26);
    presetLabel.setBounds(presetRow.removeFromLeft(42));
    presetBox.setBounds(presetRow.reduced(2, 0));

    side.removeFromTop(10);
    selectedSourceLabel.setBounds(side.removeFromTop(22));
    side.removeFromTop(4);
    selectedDestinationLabel.setBounds(side.removeFromTop(22));

    side.removeFromTop(12);
    patchAmountLabel.setBounds(side.removeFromTop(18));
    side.removeFromTop(2);
    patchAmountSlider.setBounds(side.removeFromTop(24));
    side.removeFromTop(8);
    removeCableButton.setBounds(side.removeFromTop(24).removeFromLeft(136));
    auto swapRow = side.removeFromTop(24);
    swapLanesButton.setBounds(swapRow.removeFromRight(132));

    side.removeFromTop(14);
    const auto sectionHeight = 24;
    voiceSectionButton.setBounds(side.removeFromTop(sectionHeight));
    side.removeFromTop(5);
    auxSectionButton.setBounds(side.removeFromTop(sectionHeight));
    side.removeFromTop(5);
    shapeSectionButton.setBounds(side.removeFromTop(sectionHeight));
    side.removeFromTop(5);
    motionSectionButton.setBounds(side.removeFromTop(sectionHeight));
    side.removeFromTop(5);
    fgSectionButton.setBounds(side.removeFromTop(sectionHeight));

    side.removeFromTop(14);
    auto controlColumn = side;
    const auto rowHeight = 24;
    const auto comboHeight = 24;

    auto placeSlider = [&controlColumn](juce::Slider& slider)
    {
        slider.setBounds(controlColumn.removeFromTop(rowHeight));
        controlColumn.removeFromTop(6);
    };

    auto placeCombo = [&controlColumn](juce::ComboBox& box)
    {
        box.setBounds(controlColumn.removeFromTop(comboHeight));
        controlColumn.removeFromTop(6);
    };

    if (currentViewMode == ViewMode::patch)
    {
        patchBay.setVisible(true);
        selectedSourceLabel.setVisible(true);
        selectedDestinationLabel.setVisible(true);
        patchAmountLabel.setVisible(true);
        patchAmountSlider.setVisible(true);
        removeCableButton.setVisible(true);
        swapLanesButton.setVisible(true);
        if (currentSynthSection == SynthSection::voice)
        {
            for (auto* slider : { &gainSlider, &filterSlider, &mixSlider, &detuneSlider, &ntoFineSlider, &ntoShapeSlider, &ntoSlopeSlider, &ntoFmSlider, &noiseMixSlider })
                placeSlider(*slider);
        }
        else if (currentSynthSection == SynthSection::aux)
        {
            for (auto* slider : { &auxTuneSlider, &auxFineSlider, &auxShapeSlider, &auxFmSlider, &clockSwingSlider })
                placeSlider(*slider);
            placeCombo(auxOscModeBox);
            placeCombo(clockRateBox);
        }
        else if (currentSynthSection == SynthSection::shape)
        {
            for (auto* slider : { &resonanceSlider, &driveSlider, &pingSlider, &shaperDriveSlider, &shaperBiasSlider, &shaperMixSlider, &aggroDriveSlider, &aggroBiasSlider, &aggroMixSlider })
                placeSlider(*slider);
            placeCombo(shaperModeBox);
            placeCombo(aggroModeBox);
        }
        else if (currentSynthSection == SynthSection::motion)
        {
            for (auto* slider : { &ring1Slider, &ring2Slider, &smooth1Slider, &smooth2Slider, &stepped1Slider, &stepped2Slider,
                                  &seqRateSlider, &seqSpreadSlider, &delayTimeSlider, &delayFeedbackSlider, &delayMixSlider })
                placeSlider(*slider);
        }
        else
        {
            auto fgRow = controlColumn.removeFromTop(22);
            const auto fgCell = fgRow.getWidth() / 4;
            fg1Button.setBounds(fgRow.removeFromLeft(fgCell).reduced(2, 0));
            fg2Button.setBounds(fgRow.removeFromLeft(fgCell).reduced(2, 0));
            fg3Button.setBounds(fgRow.removeFromLeft(fgCell).reduced(2, 0));
            fg4Button.setBounds(fgRow.removeFromLeft(fgCell).reduced(2, 0));
            controlColumn.removeFromTop(6);
            if (panels[static_cast<size_t>(activeGeneratorPanel)] != nullptr)
                panels[static_cast<size_t>(activeGeneratorPanel)]->setBounds(controlColumn);
        }
    }
    else
    {
        patchBay.setVisible(false);
        selectedSourceLabel.setVisible(false);
        selectedDestinationLabel.setVisible(false);
        patchAmountLabel.setVisible(false);
        patchAmountSlider.setVisible(false);
        removeCableButton.setVisible(false);
        swapLanesButton.setVisible(false);
        voiceSectionButton.setVisible(false);
        auxSectionButton.setVisible(false);
        shapeSectionButton.setVisible(false);
        motionSectionButton.setVisible(false);
        fgSectionButton.setVisible(false);

        placeSlider(seqRateSlider);
        placeSlider(seqSpreadSlider);
        placeSlider(seqLengthSlider);
        placeSlider(delayTimeSlider);
        placeSlider(delayFeedbackSlider);
        placeSlider(delayMixSlider);
        placeCombo(seqModeBox);

        auto main = sequencerMainBounds.reduced(18, 18);
        sequencerHeaderBounds = main.removeFromTop(86);
        main.removeFromTop(10);
        sequencerRowABounds = main.removeFromTop(154);
        main.removeFromTop(10);
        sequencerGateBounds = main.removeFromTop(90);
        main.removeFromTop(10);
        sequencerRowBBounds = main.removeFromTop(154);

        auto structure = sequencerHeaderBounds.reduced(18, 22);
        auto structureLeft = structure.removeFromLeft(structure.getWidth() / 2);
        tempoSyncButton.setBounds(structureLeft.removeFromTop(24));
        structureLeft.removeFromTop(8);
        ntoSyncButton.setBounds(structureLeft.removeFromTop(24));
        clockRateBox.setBounds(structure.removeFromTop(24).removeFromLeft(150));
        clockSwingSlider.setBounds(structure.removeFromTop(24));

        auto rowABody = sequencerRowABounds.reduced(18, 28);
        rowABody.removeFromTop(20);
        auto rowAColumnWidth = rowABody.getWidth() / 4;
        for (int i = 0; i < 8; ++i)
        {
            auto cell = juce::Rectangle<int>(rowABody.getX() + (i % 4) * rowAColumnWidth,
                                             rowABody.getY() + (i / 4) * 54,
                                             rowAColumnWidth,
                                             44).reduced(6, 0);
            seqRowASliders[static_cast<size_t>(i)].setBounds(cell);
        }

        auto gateBody = sequencerGateBounds.reduced(18, 24);
        gateBody.removeFromTop(18);
        const auto gateWidth = gateBody.getWidth() / 8;
        for (int i = 0; i < 8; ++i)
            seqGateButtons[static_cast<size_t>(i)].setBounds(gateBody.removeFromLeft(gateWidth).reduced(6, 0));

        auto rowBBody = sequencerRowBBounds.reduced(18, 28);
        rowBBody.removeFromTop(20);
        auto rowBColumnWidth = rowBBody.getWidth() / 4;
        for (int i = 0; i < 8; ++i)
        {
            auto cell = juce::Rectangle<int>(rowBBody.getX() + (i % 4) * rowBColumnWidth,
                                             rowBBody.getY() + (i / 4) * 54,
                                             rowBColumnWidth,
                                             44).reduced(6, 0);
            seqRowBSliders[static_cast<size_t>(i)].setBounds(cell);
        }
    }
}

bool VariableBreakpointSynthAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::tabKey)
    {
        setViewMode(currentViewMode == ViewMode::patch ? ViewMode::sequencer : ViewMode::patch);
        return true;
    }

    return juce::AudioProcessorEditor::keyPressed(key);
}

void VariableBreakpointSynthAudioProcessorEditor::configureMainSlider(juce::Slider& slider, const juce::String& name)
{
    slider.setName(name);
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 14);
    slider.setColour(juce::Slider::backgroundColourId, juce::Colour(0x18000000));
    slider.setColour(juce::Slider::trackColourId, accentIce().withAlpha(0.88f));
    slider.setColour(juce::Slider::thumbColourId, accentAmber());
    slider.setColour(juce::Slider::textBoxTextColourId, ink());
    slider.setColour(juce::Slider::textBoxBackgroundColourId, shellBlueDark().withAlpha(0.9f));
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxHighlightColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(slider);
}

void VariableBreakpointSynthAudioProcessorEditor::syncPatchAmountFromSelection()
{
    const auto hasSelection = patchBay.getSelectedCableIndex() >= 0;
    patchAmountSlider.setEnabled(hasSelection);
    removeCableButton.setEnabled(hasSelection);
    if (hasSelection)
        patchAmountSlider.setValue(patchBay.getSelectedCableAmount(), juce::dontSendNotification);
    else
        patchAmountSlider.setValue(0.0, juce::dontSendNotification);
}

void VariableBreakpointSynthAudioProcessorEditor::syncPatchSelectionLabels()
{
    selectedSourceLabel.setText("Source: " + patchBay.getSelectedCableSourceName(), juce::dontSendNotification);
    selectedDestinationLabel.setText("Destination: " + patchBay.getSelectedCableDestinationName(), juce::dontSendNotification);
}

void VariableBreakpointSynthAudioProcessorEditor::setViewMode(ViewMode newMode)
{
    currentViewMode = newMode;
    const auto showSequencer = currentViewMode == ViewMode::sequencer;

    const std::vector<juce::Component*> patchComponents {
        &gainSlider, &mixSlider, &detuneSlider, &ntoFineSlider, &ntoShapeSlider, &ntoSlopeSlider, &ntoFmSlider, &noiseMixSlider,
        &auxTuneSlider, &auxFineSlider, &auxShapeSlider, &auxFmSlider, &clockSwingSlider, &filterSlider, &resonanceSlider, &driveSlider, &pingSlider,
        &shaperDriveSlider, &shaperBiasSlider, &shaperMixSlider, &aggroDriveSlider, &aggroBiasSlider, &aggroMixSlider,
        &shaperModeBox, &aggroModeBox, &auxOscModeBox, &clockRateBox,
        &tempoSyncButton, &ntoSyncButton, &ring1Slider, &ring2Slider, &smooth1Slider, &smooth2Slider, &stepped1Slider, &stepped2Slider,
        &seqRateSlider, &seqSpreadSlider, &delayTimeSlider, &delayFeedbackSlider, &delayMixSlider,
        &seqLengthSlider, &seqModeBox,
        &seqRowASliders[0], &seqRowASliders[1], &seqRowASliders[2], &seqRowASliders[3], &seqRowASliders[4], &seqRowASliders[5], &seqRowASliders[6], &seqRowASliders[7],
        &seqRowBSliders[0], &seqRowBSliders[1], &seqRowBSliders[2], &seqRowBSliders[3], &seqRowBSliders[4], &seqRowBSliders[5], &seqRowBSliders[6], &seqRowBSliders[7],
        &seqGateButtons[0], &seqGateButtons[1], &seqGateButtons[2], &seqGateButtons[3], &seqGateButtons[4], &seqGateButtons[5], &seqGateButtons[6], &seqGateButtons[7],
        &voiceSectionButton, &auxSectionButton, &shapeSectionButton, &motionSectionButton, &fgSectionButton,
        &fg1Button, &fg2Button, &fg3Button, &fg4Button,
        panels[0].get(), panels[1].get(), panels[2].get(), panels[3].get()
    };

    for (auto* component : patchComponents)
    {
        if (component != nullptr)
            component->setVisible(true);
    }

    presetLabel.setVisible(true);
    presetBox.setVisible(true);
    patchAmountLabel.setVisible(! showSequencer);
    patchAmountSlider.setVisible(! showSequencer);
    selectedSourceLabel.setVisible(! showSequencer);
    selectedDestinationLabel.setVisible(! showSequencer);
    removeCableButton.setVisible(! showSequencer);
    swapLanesButton.setVisible(! showSequencer);
    patchBay.setVisible(! showSequencer);

    synthViewButton.setToggleState(showSequencer, juce::dontSendNotification);
    patchViewButton.setToggleState(! showSequencer, juce::dontSendNotification);
    resized();
    repaint();
}

void VariableBreakpointSynthAudioProcessorEditor::setSynthSection(SynthSection newSection)
{
    currentSynthSection = newSection;
    voiceSectionButton.setToggleState(currentSynthSection == SynthSection::voice, juce::dontSendNotification);
    auxSectionButton.setToggleState(currentSynthSection == SynthSection::aux, juce::dontSendNotification);
    shapeSectionButton.setToggleState(currentSynthSection == SynthSection::shape, juce::dontSendNotification);
    motionSectionButton.setToggleState(currentSynthSection == SynthSection::motion, juce::dontSendNotification);
    fgSectionButton.setToggleState(currentSynthSection == SynthSection::functionGenerators, juce::dontSendNotification);

    fg1Button.setToggleState(activeGeneratorPanel == 0, juce::dontSendNotification);
    fg2Button.setToggleState(activeGeneratorPanel == 1, juce::dontSendNotification);
    fg3Button.setToggleState(activeGeneratorPanel == 2, juce::dontSendNotification);
    fg4Button.setToggleState(activeGeneratorPanel == 3, juce::dontSendNotification);
    resized();
    repaint();
}

void VariableBreakpointSynthAudioProcessorEditor::styleViewButton(juce::TextButton& button)
{
    button.setColour(juce::TextButton::buttonColourId, shellBlueDark().brighter(0.04f));
    button.setColour(juce::TextButton::buttonOnColourId, accentMint().withAlpha(0.14f));
    button.setColour(juce::TextButton::textColourOffId, ink().withAlpha(0.8f));
    button.setColour(juce::TextButton::textColourOnId, juce::Colours::white.withAlpha(0.96f));
    button.setConnectedEdges({});
}

void VariableBreakpointSynthAudioProcessorEditor::timerCallback()
{
    audioProcessor.getVisualState().decay();

    for (const auto& panel : panels)
    {
        if (panel != nullptr)
            panel->repaint();
    }

    if (patchBay.isVisible())
        patchBay.repaint();
}
