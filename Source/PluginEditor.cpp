#include "PluginEditor.h"

namespace
{
juce::String fgId(int generatorIndex, const juce::String& suffix)
{
    return "fg" + juce::String(generatorIndex) + suffix;
}

juce::Colour shellBlue() { return juce::Colour(0xff0d1114); }
juce::Colour shellBlueDark() { return juce::Colour(0xff161d22); }
juce::Colour panelBlue2() { return juce::Colour(0xff1a2329); }
juce::Colour lineBlue() { return juce::Colour(0xff40535d); }
juce::Colour ink() { return juce::Colour(0xffdbe7e4); }
juce::Colour accentIce() { return juce::Colour(0xff8ac2d8); }
juce::Colour accentMint() { return juce::Colour(0xff87c7aa); }
juce::Colour accentAmber() { return juce::Colour(0xffd1ab6c); }
juce::Colour cablePink() { return juce::Colour(0xffd96f9f); }
juce::Colour cableOrange() { return juce::Colour(0xffd78f57); }
juce::Colour cableYellow() { return juce::Colour(0xffd7bc64); }

void drawModuleFrame(juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& title)
{
    juce::ColourGradient fill(panelBlue2().brighter(0.08f), bounds.getTopLeft(),
                              shellBlueDark(), bounds.getBottomLeft(), false);
    g.setGradientFill(fill);
    g.fillRoundedRectangle(bounds, 9.0f);
    g.setColour(accentMint().withAlpha(0.035f));
    g.fillRoundedRectangle(bounds.reduced(1.0f), 8.0f);
    g.setColour(juce::Colours::black.withAlpha(0.28f));
    g.drawRoundedRectangle(bounds.translated(0.0f, 1.0f), 9.0f, 1.1f);
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.drawLine(bounds.getX() + 10.0f, bounds.getY() + 10.0f, bounds.getRight() - 10.0f, bounds.getY() + 10.0f, 0.8f);
    g.setColour(accentMint().withAlpha(0.24f));
    g.drawRoundedRectangle(bounds, 9.0f, 0.9f);

    auto titleBar = bounds.removeFromTop(22.0f);
    if (title.isNotEmpty())
    {
        g.setColour(ink().withAlpha(0.76f));
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(title, titleBar.toNearestInt().reduced(8, 1), juce::Justification::centredLeft);
    }
}

void drawLed(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, float level)
{
    const auto alpha = juce::jmap(juce::jlimit(0.0f, 1.0f, level), 0.18f, 1.0f);
    g.setColour(colour.withAlpha(alpha * 0.24f));
    g.fillEllipse(bounds.expanded(2.0f));
    g.setColour(colour.withAlpha(alpha));
    g.fillEllipse(bounds);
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
        { "Perf", { 42, 43 } }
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
        { "FG1", { 19, 20, 21, 22 } },
        { "FG2", { 23, 24, 25, 26 } },
        { "FG3", { 27, 28, 29, 30 } },
        { "FG4", { 31, 32, 33, 34 } }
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
        juce::ColourGradient sectionFill(shellBlueDark().brighter(0.08f), section.bounds.getTopLeft(),
                                         shellBlueDark().darker(0.12f), section.bounds.getBottomLeft(), false);
        g.setGradientFill(sectionFill);
        g.fillRoundedRectangle(section.bounds, 12.0f);
        g.setColour(accentMint().withAlpha(0.22f));
        g.drawRoundedRectangle(section.bounds, 12.0f, 0.8f);
        g.setColour(ink().withAlpha(0.82f));
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText(section.name, section.bounds.toNearestInt().reduced(12, 8).removeFromTop(12), juce::Justification::left);
    }

    for (const auto& section : destinationSections)
    {
        juce::ColourGradient sectionFill(shellBlueDark().brighter(0.08f), section.bounds.getTopLeft(),
                                         shellBlueDark().darker(0.12f), section.bounds.getBottomLeft(), false);
        g.setGradientFill(sectionFill);
        g.fillRoundedRectangle(section.bounds, 12.0f);
        g.setColour(accentMint().withAlpha(0.22f));
        g.drawRoundedRectangle(section.bounds, 12.0f, 0.8f);
        g.setColour(ink().withAlpha(0.82f));
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText(section.name, section.bounds.toNearestInt().reduced(12, 8).removeFromTop(12), juce::Justification::right);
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

        g.setColour(juce::Colours::black.withAlpha(i == static_cast<size_t>(selectedCableIndex) ? 0.28f : 0.16f));
        g.strokePath(cablePath, juce::PathStrokeType(i == static_cast<size_t>(selectedCableIndex) ? 5.0f : 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(i == static_cast<size_t>(selectedCableIndex) ? cable.colour.withMultipliedAlpha(0.92f) : cable.colour.withMultipliedAlpha(0.58f));
        g.strokePath(cablePath, juce::PathStrokeType(i == static_cast<size_t>(selectedCableIndex) ? 2.7f : 1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
        g.strokePath(dragCable, juce::PathStrokeType(4.2f));
        g.setColour(dragSource->colour.withMultipliedAlpha(0.88f));
        g.strokePath(dragCable, juce::PathStrokeType(2.4f));
    }

    g.setFont(juce::FontOptions(8.5f, juce::Font::plain));
    for (const auto& port : sourcePorts)
    {
        const auto level = visualState != nullptr ? visualState->sourceLevels[static_cast<size_t>(port.index)].load(std::memory_order_relaxed) : 0.0f;
        g.setColour(port.colour.withMultipliedAlpha(0.12f + juce::jlimit(0.0f, 0.26f, level)));
        if (level > 0.02f)
            g.fillEllipse(juce::Rectangle<float>(18.0f, 18.0f).withCentre(port.position));
        g.setColour(juce::Colours::black.withAlpha(0.28f));
        g.fillEllipse(juce::Rectangle<float>(11.0f, 11.0f).withCentre(port.position.translated(0.0f, 0.6f)));
        g.setColour(port.colour.withMultipliedAlpha(0.95f));
        g.fillEllipse(juce::Rectangle<float>(8.6f, 8.6f).withCentre(port.position));
        g.setColour(ink().withAlpha(0.82f));
        g.drawText(port.name, juce::Rectangle<int>(static_cast<int>(port.position.x + 12.0f), static_cast<int>(port.position.y - 6.0f), 124, 12), juce::Justification::left);
    }

    for (const auto& port : destinationPorts)
    {
        const auto level = visualState != nullptr ? visualState->destinationLevels[static_cast<size_t>(port.index)].load(std::memory_order_relaxed) : 0.0f;
        g.setColour(port.colour.withMultipliedAlpha(0.12f + juce::jlimit(0.0f, 0.26f, level)));
        if (level > 0.02f)
            g.fillEllipse(juce::Rectangle<float>(18.0f, 18.0f).withCentre(port.position));
        g.setColour(juce::Colours::black.withAlpha(0.28f));
        g.fillEllipse(juce::Rectangle<float>(11.0f, 11.0f).withCentre(port.position.translated(0.0f, 0.6f)));
        g.setColour(port.colour.withMultipliedAlpha(0.95f));
        g.fillEllipse(juce::Rectangle<float>(8.6f, 8.6f).withCentre(port.position));
        g.setColour(ink().withAlpha(0.82f));
        g.drawText(port.name, juce::Rectangle<int>(static_cast<int>(port.position.x - 136.0f), static_cast<int>(port.position.y - 6.0f), 124, 12), juce::Justification::right);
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
    sourcePorts.clear();
    destinationPorts.clear();
    sourceSections.clear();
    destinationSections.clear();

    const auto groupsTop = 14.0f;
    const auto groupsBottom = static_cast<float>(getHeight() - 12);
    const auto leftX = 20.0f;
    const auto rightX = static_cast<float>(getWidth() - 164);
    const auto gap = 12.0f;

    auto layoutGroups = [groupsTop, groupsBottom, gap](const std::vector<PatchGroup>& groups,
                                                        float sectionX,
                                                        bool isSource,
                                                        std::vector<Port>& ports,
                                                        std::vector<Section>& sections)
    {
        float totalWeight = 0.0f;
        for (const auto& group : groups)
            totalWeight += static_cast<float>(group.indices.size()) * 1.45f + 1.2f;

        auto y = groupsTop;
        const auto availableHeight = groupsBottom - groupsTop - gap * static_cast<float>(juce::jmax(0, static_cast<int>(groups.size()) - 1));

        for (const auto& group : groups)
        {
            const auto weight = static_cast<float>(group.indices.size()) * 1.45f + 1.2f;
            const auto height = availableHeight * (weight / totalWeight) * 0.98f;
            juce::Rectangle<float> sectionBounds(sectionX, y, 140.0f, height);
            sections.push_back({ group.name, sectionBounds, isSource });

            const auto topPadding = 22.0f;
            const auto minPortSpacing = 15.0f;
            const auto naturalSpacing = (height - topPadding - 12.0f) / static_cast<float>(juce::jmax(1, static_cast<int>(group.indices.size())));
            const auto portSpacing = juce::jmax(minPortSpacing, naturalSpacing);
            const auto clusterHeight = portSpacing * static_cast<float>(juce::jmax(1, static_cast<int>(group.indices.size()) - 1));
            const auto startY = y + topPadding + juce::jmax(0.0f, ((height - topPadding - 12.0f) - clusterHeight) * 0.5f);
            for (int i = 0; i < static_cast<int>(group.indices.size()); ++i)
            {
                const auto index = group.indices[static_cast<size_t>(i)];
                const auto portY = startY + portSpacing * static_cast<float>(i);
                ports.push_back({ isSource ? getPatchSourceName(static_cast<PatchSource>(index)) : getPatchDestinationName(static_cast<PatchDestination>(index)),
                                  { isSource ? sectionX + sectionBounds.getWidth() - 14.0f : sectionX + 14.0f, portY },
                                  isSource ? sourceColourForIndex(index) : juce::Colour(0xffa9b49a),
                                  isSource,
                                  index });
            }

            y += height + gap;
        }
    };

    layoutGroups(makeSourceGroups(), leftX, true, sourcePorts, sourceSections);
    layoutGroups(makeDestinationGroups(), rightX, false, destinationPorts, destinationSections);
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
    header.setText({}, juce::dontSendNotification);
    header.setJustificationType(juce::Justification::centredLeft);
    header.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    header.setColour(juce::Label::textColourId, ink());

    synthViewButton.setRadioGroupId(1001);
    patchViewButton.setRadioGroupId(1001);
    synthViewButton.setClickingTogglesState(true);
    patchViewButton.setClickingTogglesState(true);
    synthViewButton.setToggleState(true, juce::dontSendNotification);
    synthViewButton.onClick = [this] { setViewMode(ViewMode::synth); };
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

    shaperModeBox.addItemList({ "Soft Fold", "Hard Fold", "Rectify" }, 1);
    aggroModeBox.addItemList({ "Splat", "Diode", "Destroy" }, 1);
    auxOscModeBox.addItemList({ "Variable", "Pulse", "Folded", "Noise", "VCO" }, 1);
    clockRateBox.addItemList({ "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 1);
    for (auto* box : { &shaperModeBox, &aggroModeBox, &auxOscModeBox, &clockRateBox })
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
    drawModuleFrame(g, patchToolCardBounds.toFloat(), "Controls");
    drawModuleFrame(g, patchCardBounds.toFloat(), "Patch");

    g.setFont(juce::FontOptions(10.0f, juce::Font::plain));
    g.setColour(ink().withAlpha(0.82f));
    for (auto* box : { &auxOscModeBox, &clockRateBox, &shaperModeBox, &aggroModeBox })
    {
        if (box->isVisible())
        {
            const auto label = box == &auxOscModeBox ? "Aux Mode"
                              : box == &clockRateBox ? "Clock"
                              : box == &shaperModeBox ? "Shape Mode"
                              : "Aggro Mode";
            g.drawFittedText(label, box->getBounds().translated(0, -12), juce::Justification::centred, 1);
        }
    }

    g.setFont(juce::FontOptions(9.5f, juce::Font::plain));
    g.setColour(ink().withAlpha(0.66f));
    const std::array<juce::Slider*, 27> sliders {
        &gainSlider, &filterSlider, &ntoShapeSlider, &aggroMixSlider, &mixSlider, &detuneSlider, &ntoFineSlider, &ntoSlopeSlider, &noiseMixSlider,
        &auxTuneSlider, &auxFineSlider, &auxShapeSlider, &auxFmSlider, &clockSwingSlider,
        &resonanceSlider, &driveSlider, &pingSlider, &shaperDriveSlider, &shaperBiasSlider, &shaperMixSlider,
        &aggroDriveSlider, &aggroBiasSlider, &ring1Slider, &ring2Slider, &smooth1Slider, &smooth2Slider, &stepped1Slider
    };
    for (auto* slider : sliders)
    {
        if (slider->isVisible())
            g.drawText(slider->getName(), slider->getX(), slider->getY() - 11, slider->getWidth(), 10, juce::Justification::left);
    }
    if (stepped2Slider.isVisible())
        g.drawText(stepped2Slider.getName(), stepped2Slider.getX(), stepped2Slider.getY() - 11, stepped2Slider.getWidth(), 10, juce::Justification::left);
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
                          &smooth2Slider, &stepped1Slider, &stepped2Slider })
        hideComponent(*slider);
    for (auto* box : { &auxOscModeBox, &clockRateBox, &shaperModeBox, &aggroModeBox })
        hideComponent(*box);
    for (auto* button : { &fg1Button, &fg2Button, &fg3Button, &fg4Button })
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
            for (auto* slider : { &ring1Slider, &ring2Slider, &smooth1Slider, &smooth2Slider, &stepped1Slider, &stepped2Slider })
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
    const auto showSynth = currentViewMode == ViewMode::synth;

    const std::array<juce::Component*, 49> synthComponents {
        &gainSlider, &mixSlider, &detuneSlider, &ntoFineSlider, &ntoShapeSlider, &ntoSlopeSlider, &ntoFmSlider, &noiseMixSlider,
        &auxTuneSlider, &auxFineSlider, &auxShapeSlider, &auxFmSlider, &clockSwingSlider, &filterSlider, &resonanceSlider, &driveSlider, &pingSlider,
        &shaperDriveSlider, &shaperBiasSlider, &shaperMixSlider, &aggroDriveSlider, &aggroBiasSlider, &aggroMixSlider,
        &shaperModeBox, &aggroModeBox, &auxOscModeBox, &clockRateBox,
        &tempoSyncButton, &ntoSyncButton, &ring1Slider, &ring2Slider, &smooth1Slider, &smooth2Slider, &stepped1Slider, &stepped2Slider,
        &voiceSectionButton, &auxSectionButton, &shapeSectionButton, &motionSectionButton, &fgSectionButton,
        &fg1Button, &fg2Button, &fg3Button, &fg4Button,
        panels[0].get(), panels[1].get(), panels[2].get(), panels[3].get()
    };

    for (auto* component : synthComponents)
    {
        if (component != nullptr)
            component->setVisible(true);
    }

    patchAmountLabel.setVisible(! showSynth);
    patchAmountSlider.setVisible(! showSynth);
    selectedSourceLabel.setVisible(! showSynth);
    selectedDestinationLabel.setVisible(! showSynth);
    presetLabel.setVisible(! showSynth);
    presetBox.setVisible(! showSynth);
    removeCableButton.setVisible(! showSynth);
    patchBay.setVisible(! showSynth);

    synthViewButton.setToggleState(showSynth, juce::dontSendNotification);
    patchViewButton.setToggleState(! showSynth, juce::dontSendNotification);
    resized();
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
    button.setColour(juce::TextButton::buttonColourId, shellBlueDark().brighter(0.1f));
    button.setColour(juce::TextButton::buttonOnColourId, accentMint().withAlpha(0.22f));
    button.setColour(juce::TextButton::textColourOffId, ink().withAlpha(0.8f));
    button.setColour(juce::TextButton::textColourOnId, juce::Colours::white.withAlpha(0.96f));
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
