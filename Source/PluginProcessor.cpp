#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String fgParamId(int generator, const juce::String& suffix)
{
    return "fg" + juce::String(generator) + suffix;
}

void addFunctionGeneratorParameters(std::vector<std::unique_ptr<juce::RangedAudioParameter>>& parameters, int generator)
{
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(fgParamId(generator, "Rise"), "FG" + juce::String(generator) + " Rise", juce::NormalisableRange<float>(5.0f, 4000.0f, 1.0f, 0.35f), 120.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(fgParamId(generator, "Fall"), "FG" + juce::String(generator) + " Fall", juce::NormalisableRange<float>(5.0f, 4000.0f, 1.0f, 0.35f), 180.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(fgParamId(generator, "Break"), "FG" + juce::String(generator) + " Breakpoint", juce::NormalisableRange<float>(0.05f, 1.0f, 0.001f), 0.75f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(fgParamId(generator, "RiseCurve"), "FG" + juce::String(generator) + " Rise Curve", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(fgParamId(generator, "FallCurve"), "FG" + juce::String(generator) + " Fall Curve", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(fgParamId(generator, "Depth"), "FG" + juce::String(generator) + " Depth", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), generator == 1 ? 0.9f : 0.5f));
    parameters.push_back(std::make_unique<juce::AudioParameterBool>(fgParamId(generator, "Cycle"), "FG" + juce::String(generator) + " Cycle", generator == 4));
}

PatchCable makeCable(PatchSource source, PatchDestination destination, float amount, juce::uint32 colour)
{
    return { source, destination, amount, juce::Colour(colour) };
}

PatchSource sourceB(PatchSource source)
{
    return getSecondaryPatchSource(source);
}

PatchDestination destB(PatchDestination destination)
{
    return getSecondaryPatchDestination(destination);
}

void setFloatParam(juce::AudioProcessorValueTreeState& apvts, const juce::String& id, float value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

void setChoiceParam(juce::AudioProcessorValueTreeState& apvts, const juce::String& id, int index)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(index)));
}

void setBoolParam(juce::AudioProcessorValueTreeState& apvts, const juce::String& id, bool value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(value ? 1.0f : 0.0f);
}

void setSequencerRows(juce::AudioProcessorValueTreeState& apvts,
                      const std::array<float, 8>& rowA,
                      const std::array<float, 8>& rowB,
                      const std::array<bool, 8>& gates)
{
    for (int i = 0; i < 8; ++i)
    {
        setFloatParam(apvts, "seqA" + juce::String(i + 1), rowA[static_cast<size_t>(i)]);
        setFloatParam(apvts, "seqB" + juce::String(i + 1), rowB[static_cast<size_t>(i)]);
        setBoolParam(apvts, "seqGate" + juce::String(i + 1), gates[static_cast<size_t>(i)]);
    }
}

constexpr std::array<const char*, SynthVoice::numParameters> synthParameterIds()
{
    return {
        "ampAttack", "ampRelease", "masterGain", "oscMix", "oscDetune", "ntoFine", "ntoShape", "ntoSlope", "ntoFmIndex", "ntoSync",
        "noiseMix", "auxOscMode", "auxTune", "auxFine", "auxShape", "auxFmIndex", "clockRate", "clockSwing", "filterBase", "resonance",
        "filterDrive", "filterPingDecay", "waveshaperDrive", "waveshaperBias", "waveshaperMix", "waveshaperMode",
        "aggroShaperDrive", "aggroShaperBias", "aggroShaperMix", "aggroShaperMode", "tempoSync",
        "ring1Mix", "ring2Mix", "smooth1Rate", "smooth1Slew", "smooth2Rate", "smooth2Slew", "stepped1Rate", "stepped2Rate",
        "seqRate", "seqSpread", "seqLength", "seqMode", "delayTime", "delayFeedback", "delayMix",
        "seqA1", "seqA2", "seqA3", "seqA4", "seqA5", "seqA6", "seqA7", "seqA8",
        "seqB1", "seqB2", "seqB3", "seqB4", "seqB5", "seqB6", "seqB7", "seqB8",
        "seqGate1", "seqGate2", "seqGate3", "seqGate4", "seqGate5", "seqGate6", "seqGate7", "seqGate8",
        "fg1Rise", "fg1Fall", "fg1Break", "fg1RiseCurve", "fg1FallCurve", "fg1Depth", "fg1Cycle",
        "fg2Rise", "fg2Fall", "fg2Break", "fg2RiseCurve", "fg2FallCurve", "fg2Depth", "fg2Cycle",
        "fg3Rise", "fg3Fall", "fg3Break", "fg3RiseCurve", "fg3FallCurve", "fg3Depth", "fg3Cycle",
        "fg4Rise", "fg4Fall", "fg4Break", "fg4RiseCurve", "fg4FallCurve", "fg4Depth", "fg4Cycle"
    };
}
}

VariableBreakpointSynthAudioProcessor::VariableBreakpointSynthAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    patchState.setPatches(createDefaultPatchCables());
    visualState.reset();
    synth.clearVoices();
    synth.setNoteStealingEnabled(true);
    for (int i = 0; i < 2; ++i)
        synth.addVoice(new SynthVoice());

    synth.clearSounds();
    synth.addSound(new SynthSound());
}

void VariableBreakpointSynthAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(samplesPerBlock), static_cast<juce::uint32>(getTotalNumOutputChannels()) };
    synth.setCurrentPlaybackSampleRate(sampleRate);
    transportState.bpm.store(120.0f, std::memory_order_relaxed);
    transportState.ppqPosition.store(0.0f, std::memory_order_relaxed);
    transportState.isPlaying.store(false, std::memory_order_relaxed);

    for (int voiceIndex = 0; voiceIndex < synth.getNumVoices(); ++voiceIndex)
    {
        if (auto* voice = dynamic_cast<SynthVoice*>(synth.getVoice(voiceIndex)))
        {
            voice->prepare(spec);
            voice->setPatchState(&patchState);
            voice->setVisualState(voiceIndex == 0 ? &visualState : nullptr);
            voice->setTransportState(&transportState);

            SynthVoice::ParameterMap mappedParameters {};
            constexpr auto ids = synthParameterIds();
            for (size_t i = 0; i < ids.size(); ++i)
                mappedParameters[i] = apvts.getRawParameterValue(ids[i]);
            voice->bindParameters(mappedParameters);
        }
    }
}

void VariableBreakpointSynthAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool VariableBreakpointSynthAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}
#endif

void VariableBreakpointSynthAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    if (auto* playHead = getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            transportState.bpm.store(static_cast<float>(position->getBpm().orFallback(120.0)), std::memory_order_relaxed);
            transportState.ppqPosition.store(static_cast<float>(position->getPpqPosition().orFallback(0.0)), std::memory_order_relaxed);
            transportState.isPlaying.store(position->getIsPlaying(), std::memory_order_relaxed);
        }
    }

    buffer.clear();
    synth.renderNextBlock(buffer, midiMessages, 0, buffer.getNumSamples());
}

void VariableBreakpointSynthAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (const auto state = apvts.copyState(); state.isValid())
    {
        auto stateCopy = state;
        juce::ValueTree patchTree("PatchCables");
        for (const auto& cable : patchState.getPatches())
        {
            juce::ValueTree cableTree("Cable");
            cableTree.setProperty("source", static_cast<int>(cable.source), nullptr);
            cableTree.setProperty("destination", static_cast<int>(cable.destination), nullptr);
            cableTree.setProperty("amount", cable.amount, nullptr);
            cableTree.setProperty("colour", cable.colour.toString(), nullptr);
            patchTree.addChild(cableTree, -1, nullptr);
        }
        stateCopy.appendChild(patchTree, nullptr);

        std::unique_ptr<juce::XmlElement> xml(stateCopy.createXml());
        copyXmlToBinary(*xml, destData);
    }
}

void VariableBreakpointSynthAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto state = juce::ValueTree::fromXml(*xmlState);
        std::vector<PatchCable> restoredPatches;

        if (auto patchTree = state.getChildWithName("PatchCables"); patchTree.isValid())
        {
            for (int i = 0; i < patchTree.getNumChildren(); ++i)
            {
                const auto cableTree = patchTree.getChild(i);
                PatchCable cable;
                cable.source = static_cast<PatchSource>(static_cast<int>(cableTree.getProperty("source")));
                cable.destination = static_cast<PatchDestination>(static_cast<int>(cableTree.getProperty("destination")));
                cable.amount = static_cast<float>(cableTree.getProperty("amount"));
                cable.colour = juce::Colour::fromString(cableTree.getProperty("colour").toString());
                restoredPatches.push_back(cable);
            }

            state.removeChild(patchTree, nullptr);
        }

        apvts.replaceState(state);
        patchState.setPatches(restoredPatches.empty() ? createDefaultPatchCables() : restoredPatches);
    }
}

void VariableBreakpointSynthAudioProcessor::setPatchCables(std::vector<PatchCable> newPatches)
{
    patchState.setPatches(std::move(newPatches));
}

juce::AudioProcessorEditor* VariableBreakpointSynthAudioProcessor::createEditor()
{
    return new VariableBreakpointSynthAudioProcessorEditor(*this);
}

juce::AudioProcessorValueTreeState::ParameterLayout VariableBreakpointSynthAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> parameters;
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("ampAttack", "Amp Attack", juce::NormalisableRange<float>(0.001f, 2.0f, 0.001f, 0.25f), 0.01f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("ampRelease", "Amp Release", juce::NormalisableRange<float>(0.01f, 6.0f, 0.001f, 0.25f), 0.4f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("masterGain", "Master Gain", juce::NormalisableRange<float>(-30.0f, 6.0f, 0.1f), -9.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("oscMix", "Oscillator Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.45f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("oscDetune", "Osc Detune", juce::NormalisableRange<float>(0.0f, 12.0f, 0.01f), 7.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("ntoFine", "NTO Fine", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("ntoShape", "NTO Harmonics", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.42f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("ntoSlope", "NTO Slope", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("ntoFmIndex", "NTO FM", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.18f));
    parameters.push_back(std::make_unique<juce::AudioParameterBool>("ntoSync", "NTO Sync", false));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("noiseMix", "Noise Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterChoice>("auxOscMode", "Aux Osc Mode", juce::StringArray { "Variable", "Pulse", "Folded", "Noise", "VCO" }, 0));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("auxTune", "Aux Tune", juce::NormalisableRange<float>(-24.0f, 24.0f, 1.0f), 0.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("auxFine", "Aux Fine", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("auxShape", "Aux Shape", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.38f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("auxFmIndex", "Aux FM", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.18f));
    parameters.push_back(std::make_unique<juce::AudioParameterChoice>("clockRate", "Clock Rate", juce::StringArray { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("clockSwing", "Clock Swing", juce::NormalisableRange<float>(0.0f, 0.45f, 0.001f), 0.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("filterBase", "Filter Base", juce::NormalisableRange<float>(30.0f, 16000.0f, 1.0f, 0.25f), 950.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("resonance", "Resonance", juce::NormalisableRange<float>(0.05f, 1.8f, 0.001f), 0.78f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("filterDrive", "Filter Drive", juce::NormalisableRange<float>(0.4f, 3.5f, 0.001f), 1.65f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("filterPingDecay", "Filter Ping Decay", juce::NormalisableRange<float>(0.7f, 0.9995f, 0.0001f), 0.94f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("waveshaperDrive", "Waveshaper Drive", juce::NormalisableRange<float>(0.5f, 8.0f, 0.001f, 0.35f), 2.4f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("waveshaperBias", "Waveshaper Bias", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("waveshaperMix", "Waveshaper Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.55f));
    parameters.push_back(std::make_unique<juce::AudioParameterChoice>("waveshaperMode", "Waveshaper Mode", juce::StringArray { "Soft Fold", "Hard Fold", "Rectify" }, 0));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("aggroShaperDrive", "Aggro Shaper Drive", juce::NormalisableRange<float>(0.75f, 14.0f, 0.001f, 0.3f), 4.8f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("aggroShaperBias", "Aggro Shaper Bias", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.1f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("aggroShaperMix", "Aggro Shaper Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.38f));
    parameters.push_back(std::make_unique<juce::AudioParameterChoice>("aggroShaperMode", "Aggro Shaper Mode", juce::StringArray { "Splat", "Diode", "Destroy" }, 0));
    parameters.push_back(std::make_unique<juce::AudioParameterBool>("tempoSync", "Tempo Sync", true));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("ring1Mix", "Ring 1 Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.2f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("ring2Mix", "Ring 2 Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.18f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("smooth1Rate", "Smooth 1 Rate", juce::NormalisableRange<float>(0.02f, 20.0f, 0.001f, 0.35f), 0.35f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("smooth1Slew", "Smooth 1 Slew", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.3f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("smooth2Rate", "Smooth 2 Rate", juce::NormalisableRange<float>(0.02f, 20.0f, 0.001f, 0.35f), 0.8f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("smooth2Slew", "Smooth 2 Slew", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.2f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("stepped1Rate", "Stepped 1 Rate", juce::NormalisableRange<float>(0.05f, 40.0f, 0.001f, 0.35f), 2.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("stepped2Rate", "Stepped 2 Rate", juce::NormalisableRange<float>(0.05f, 40.0f, 0.001f, 0.35f), 5.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("seqRate", "Seq Rate", juce::NormalisableRange<float>(0.02f, 16.0f, 0.001f, 0.35f), 0.4f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("seqSpread", "Seq Spread", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.28f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("seqLength", "Seq Length", juce::NormalisableRange<float>(1.0f, 8.0f, 1.0f), 8.0f));
    parameters.push_back(std::make_unique<juce::AudioParameterChoice>("seqMode", "Seq Mode", juce::StringArray { "Forward", "Pendulum", "Random" }, 0));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("delayTime", "Delay Time", juce::NormalisableRange<float>(0.01f, 1.5f, 0.001f, 0.35f), 0.28f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("delayFeedback", "Delay Feedback", juce::NormalisableRange<float>(0.0f, 0.95f, 0.001f), 0.32f));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>("delayMix", "Delay Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.18f));

    for (int step = 1; step <= 8; ++step)
        parameters.push_back(std::make_unique<juce::AudioParameterFloat>("seqA" + juce::String(step), "Seq A " + juce::String(step), juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), step == 1 ? 0.0f : std::sin(step * 0.5f) * 0.4f));

    for (int step = 1; step <= 8; ++step)
        parameters.push_back(std::make_unique<juce::AudioParameterFloat>("seqB" + juce::String(step), "Seq B " + juce::String(step), juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), std::cos(step * 0.35f) * 0.25f));

    for (int step = 1; step <= 8; ++step)
        parameters.push_back(std::make_unique<juce::AudioParameterBool>("seqGate" + juce::String(step), "Seq Gate " + juce::String(step), (step % 2) == 1));

    for (int generator = 1; generator <= 4; ++generator)
        addFunctionGeneratorParameters(parameters, generator);

    return { parameters.begin(), parameters.end() };
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VariableBreakpointSynthAudioProcessor();
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createDefaultPatchCables()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.8f, 0xfff0b367),
        makeCable(sourceB(PatchSource::fg1), destB(PatchDestination::ampLevel), 0.32f, 0xffd38f61),
        makeCable(PatchSource::fg2, PatchDestination::oscPitch, 0.16f, 0xffd57a66),
        makeCable(PatchSource::fg3, PatchDestination::filterCutoff, 0.28f, 0xff7cb39c),
        makeCable(sourceB(PatchSource::fg3), destB(PatchDestination::filterCutoff), 0.24f, 0xff78c2a8),
        makeCable(PatchSource::fg4, PatchDestination::oscShape, 0.38f, 0xffc2d68f),
        makeCable(PatchSource::smooth2, PatchDestination::waveshaperDrive, 0.32f, 0xffb983d6),
        makeCable(sourceB(PatchSource::smooth2), destB(PatchDestination::waveshaperDrive), 0.22f, 0xffc68fe1),
        makeCable(PatchSource::stepped2, PatchDestination::waveshaperBias, 0.18f, 0xff8fc1c3),
        makeCable(PatchSource::fg1Eoc, PatchDestination::filterPing, 0.75f, 0xffe6d38a),
        makeCable(PatchSource::smooth1, PatchDestination::ring1Mix, 0.35f, 0xff77b1d9),
        makeCable(PatchSource::smooth2, PatchDestination::ring2Mix, 0.28f, 0xffa97fd1),
        makeCable(PatchSource::waveshaper, PatchDestination::filterCutoff, 0.16f, 0xfff08d62),
        makeCable(PatchSource::stepped1, PatchDestination::filterResonance, 0.18f, 0xffe78ca8),
        makeCable(PatchSource::stepped2, PatchDestination::filterPing, 0.26f, 0xff8fc1c3),
        makeCable(PatchSource::fg4Inv, PatchDestination::fg2Rise, 0.4f, 0xffb9a0e8),
        makeCable(PatchSource::fg2Eor, PatchDestination::fg3Trigger, 0.95f, 0xffe27d60),
        makeCable(PatchSource::fg3Eoc, PatchDestination::stepped1Rate, 0.5f, 0xff6fc6b1),
        makeCable(PatchSource::preFilter, PatchDestination::filterDrive, 0.2f, 0xff7db0df),
        makeCable(PatchSource::oscB, PatchDestination::waveshaperMix, 0.14f, 0xff5c96f2),
        makeCable(PatchSource::slew, PatchDestination::oscFm, 0.11f, 0xff5dd2b9),
        makeCable(PatchSource::sampleHold, PatchDestination::ring1Input, 0.22f, 0xff8d79d9),
        makeCable(PatchSource::seqPitch, PatchDestination::oscPitch, 0.18f, 0xffd0a464),
        makeCable(PatchSource::seqGate, PatchDestination::fg1Trigger, 0.94f, 0xffdcae58),
        makeCable(PatchSource::delayOut, PatchDestination::filterCutoff, 0.12f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createPercussivePatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.92f, 0xfff0b367),
        makeCable(PatchSource::seqGate, PatchDestination::fg1Trigger, 0.88f, 0xffdcae58),
        makeCable(PatchSource::seqStep, PatchDestination::oscPitch, 0.14f, 0xffe1c177),
        makeCable(sourceB(PatchSource::fg1Eor), destB(PatchDestination::filterPing), 0.88f, 0xfff8b25d),
        makeCable(PatchSource::fg1Eor, PatchDestination::filterPing, 0.95f, 0xfff39243),
        makeCable(PatchSource::fg2, PatchDestination::oscPitch, 0.36f, 0xffd57a66),
        makeCable(PatchSource::fg2Eor, PatchDestination::fg1Trigger, 0.95f, 0xffe27d60),
        makeCable(PatchSource::fg3Eoc, PatchDestination::fg2Trigger, 0.95f, 0xff7cb39c),
        makeCable(sourceB(PatchSource::stepped1), destB(PatchDestination::filterCutoff), 0.28f, 0xfff0a4b9),
        makeCable(PatchSource::stepped1, PatchDestination::filterCutoff, 0.24f, 0xffe78ca8),
        makeCable(PatchSource::smooth1, PatchDestination::ring1Mix, 0.2f, 0xff77b1d9),
        makeCable(PatchSource::waveshaper, PatchDestination::filterDrive, 0.28f, 0xfff08d62),
        makeCable(PatchSource::stepped2, PatchDestination::oscShape, 0.22f, 0xff8fc1c3),
        makeCable(PatchSource::ring1, PatchDestination::filterResonance, 0.16f, 0xff77b1d9),
        makeCable(PatchSource::sampleHold, PatchDestination::ring2Input, 0.28f, 0xff8d79d9),
        makeCable(PatchSource::delayOut, PatchDestination::filterCutoff, 0.16f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createChaoticPatch()
{
    return {
        makeCable(PatchSource::fg1Eoc, PatchDestination::fg2Trigger, 0.95f, 0xfff0b367),
        makeCable(PatchSource::seqGate, PatchDestination::fg4Trigger, 0.78f, 0xffdcae58),
        makeCable(PatchSource::seqPitch, PatchDestination::oscPitch, 0.18f, 0xffd0a464),
        makeCable(sourceB(PatchSource::seqStep), destB(PatchDestination::fg2Break), 0.24f, 0xffedd08d),
        makeCable(PatchSource::fg2Eor, PatchDestination::fg3Trigger, 0.95f, 0xffd57a66),
        makeCable(PatchSource::fg3Eoc, PatchDestination::fg4Trigger, 0.95f, 0xff7cb39c),
        makeCable(PatchSource::fg4Eof, PatchDestination::fg1Trigger, 0.95f, 0xffc2d68f),
        makeCable(sourceB(PatchSource::fg4Eof), destB(PatchDestination::fg1Trigger), 0.9f, 0xffd4e39a),
        makeCable(PatchSource::smooth1, PatchDestination::fg1Rise, 0.55f, 0xff77b1d9),
        makeCable(PatchSource::smooth2, PatchDestination::fg2Fall, 0.48f, 0xffa97fd1),
        makeCable(PatchSource::stepped2, PatchDestination::fg3Break, 0.42f, 0xff8fc1c3),
        makeCable(sourceB(PatchSource::stepped2), destB(PatchDestination::fg3Break), 0.34f, 0xff9ed4d6),
        makeCable(PatchSource::ring2, PatchDestination::fg4Rise, 0.3f, 0xffa97fd1),
        makeCable(PatchSource::stepped1, PatchDestination::filterCutoff, 0.42f, 0xffe78ca8),
        makeCable(PatchSource::stepped2, PatchDestination::waveshaperBias, 0.32f, 0xff8fc1c3),
        makeCable(PatchSource::filterOut, PatchDestination::oscShape, 0.25f, 0xff6fc6b1),
        makeCable(PatchSource::oscB, PatchDestination::filterDrive, 0.22f, 0xff5c96f2),
        makeCable(PatchSource::waveshaper, PatchDestination::oscPitch, 0.12f, 0xfff08d62),
        makeCable(PatchSource::logicXor, PatchDestination::oscFm, 0.24f, 0xffdcbf29),
        makeCable(PatchSource::comparator, PatchDestination::ring2Input, 0.34f, 0xffef8a3c),
        makeCable(PatchSource::delayOut, PatchDestination::waveshaperBias, 0.2f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createGlassPatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.8f, 0xfff0b367),
        makeCable(PatchSource::seqPitch, PatchDestination::oscPitch, 0.12f, 0xffd0a464),
        makeCable(PatchSource::fg2, PatchDestination::oscPitch, 0.14f, 0xffd57a66),
        makeCable(PatchSource::oscB, PatchDestination::waveshaperDrive, 0.22f, 0xff5c96f2),
        makeCable(sourceB(PatchSource::oscB), destB(PatchDestination::waveshaperDrive), 0.2f, 0xff74b1ff),
        makeCable(PatchSource::oscA, PatchDestination::waveshaperMix, 0.18f, 0xff5dd2b9),
        makeCable(sourceB(PatchSource::oscA), destB(PatchDestination::waveshaperMix), 0.16f, 0xff7ee0cb),
        makeCable(PatchSource::smooth1, PatchDestination::oscShape, 0.22f, 0xff77b1d9),
        makeCable(PatchSource::smooth2, PatchDestination::ring2Mix, 0.38f, 0xffa97fd1),
        makeCable(PatchSource::waveshaper, PatchDestination::filterCutoff, 0.25f, 0xfff08d62),
        makeCable(PatchSource::fg3Eor, PatchDestination::filterPing, 0.5f, 0xff46bc92),
        makeCable(PatchSource::subOsc, PatchDestination::filterDrive, 0.16f, 0xffc2d68f),
        makeCable(PatchSource::fg4Inv, PatchDestination::ring2Mix, 0.25f, 0xffb9a0e8),
        makeCable(PatchSource::slew, PatchDestination::oscFm, 0.08f, 0xff5dd2b9),
        makeCable(PatchSource::sampleHold, PatchDestination::waveshaperBias, 0.12f, 0xff8d79d9),
        makeCable(PatchSource::delayOut, PatchDestination::filterCutoff, 0.14f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createSelfCyclePatch()
{
    return {
        makeCable(PatchSource::fg1Eoc, PatchDestination::fg1Trigger, 1.0f, 0xfff0b367),
        makeCable(PatchSource::fg2Eoc, PatchDestination::fg2Trigger, 1.0f, 0xffd57a66),
        makeCable(PatchSource::fg3Eoc, PatchDestination::fg3Trigger, 1.0f, 0xff7cb39c),
        makeCable(PatchSource::fg4Eoc, PatchDestination::fg4Trigger, 1.0f, 0xffc2d68f),
        makeCable(sourceB(PatchSource::logicOr), destB(PatchDestination::fg4Trigger), 0.9f, 0xffe0c258),
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.62f, 0xfff0b367),
        makeCable(PatchSource::fg2, PatchDestination::oscPitch, 0.19f, 0xffd57a66),
        makeCable(PatchSource::fg3, PatchDestination::filterCutoff, 0.3f, 0xff7cb39c),
        makeCable(PatchSource::fg4, PatchDestination::waveshaperMix, 0.26f, 0xffc2d68f),
        makeCable(sourceB(PatchSource::fg4), destB(PatchDestination::waveshaperMix), 0.22f, 0xffdbeaa8),
        makeCable(PatchSource::smooth1, PatchDestination::fg2Fall, 0.42f, 0xff77b1d9),
        makeCable(PatchSource::smooth2, PatchDestination::fg3Rise, 0.38f, 0xffa97fd1),
        makeCable(PatchSource::stepped1, PatchDestination::fg4Break, 0.24f, 0xffe78ca8),
        makeCable(PatchSource::seqGate, PatchDestination::fg3Trigger, 0.64f, 0xffdcae58),
        makeCable(PatchSource::seqStep, PatchDestination::fg2Rise, 0.2f, 0xffe1c177),
        makeCable(PatchSource::logicOr, PatchDestination::fg4Trigger, 0.95f, 0xffdcbf29),
        makeCable(PatchSource::comparator, PatchDestination::ring1Input, 0.22f, 0xffef8a3c),
        makeCable(PatchSource::delayOut, PatchDestination::fg4Fall, 0.18f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createKeyboardBassPatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.96f, 0xfff0b367),
        makeCable(PatchSource::fg2, PatchDestination::filterCutoff, 0.28f, 0xffd57a66),
        makeCable(PatchSource::velocity, PatchDestination::ampLevel, 0.18f, 0xff5c96f2),
        makeCable(sourceB(PatchSource::velocity), destB(PatchDestination::ampLevel), 0.14f, 0xff8abfff),
        makeCable(PatchSource::keytrack, PatchDestination::filterCutoff, 0.12f, 0xff8fc1c3),
        makeCable(PatchSource::slew, PatchDestination::oscFm, 0.06f, 0xff5dd2b9),
        makeCable(PatchSource::seqPitch, PatchDestination::oscPitch, 0.08f, 0xffd0a464),
        makeCable(PatchSource::delayOut, PatchDestination::ampLevel, 0.08f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createKeyboardLeadPatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.88f, 0xfff0b367),
        makeCable(PatchSource::fg2, PatchDestination::oscShape, 0.24f, 0xffd57a66),
        makeCable(PatchSource::fg3, PatchDestination::filterCutoff, 0.18f, 0xff7cb39c),
        makeCable(PatchSource::velocity, PatchDestination::ampLevel, 0.24f, 0xff5c96f2),
        makeCable(sourceB(PatchSource::fg3), destB(PatchDestination::filterCutoff), 0.18f, 0xff8fd6ba),
        makeCable(PatchSource::smooth1, PatchDestination::oscFm, 0.08f, 0xff77b1d9),
        makeCable(PatchSource::oscA, PatchDestination::waveshaperBias, 0.08f, 0xff5dd2b9),
        makeCable(PatchSource::seqPitch, PatchDestination::oscPitch, 0.1f, 0xffd0a464),
        makeCable(PatchSource::delayOut, PatchDestination::filterCutoff, 0.1f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createKeyboardPadPatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.76f, 0xfff0b367),
        makeCable(PatchSource::fg2, PatchDestination::filterCutoff, 0.16f, 0xffd57a66),
        makeCable(PatchSource::fg4, PatchDestination::oscShape, 0.18f, 0xffc2d68f),
        makeCable(PatchSource::velocity, PatchDestination::ampLevel, 0.14f, 0xff5c96f2),
        makeCable(sourceB(PatchSource::smooth2), destB(PatchDestination::ring2Mix), 0.2f, 0xffbb97df),
        makeCable(PatchSource::smooth2, PatchDestination::ring2Mix, 0.16f, 0xffa97fd1),
        makeCable(PatchSource::sampleHold, PatchDestination::waveshaperBias, 0.06f, 0xff8d79d9),
        makeCable(PatchSource::delayOut, PatchDestination::filterCutoff, 0.12f, 0xff8cb5d9),
        makeCable(PatchSource::keytrack, PatchDestination::delayTime, 0.12f, 0xff8fc1c3)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createClockworkPulsePatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.94f, 0xfff0b367),
        makeCable(PatchSource::seqGate, PatchDestination::fg1Trigger, 0.86f, 0xffdcae58),
        makeCable(PatchSource::seqStep, PatchDestination::seqRate, 0.22f, 0xffe1c177),
        makeCable(PatchSource::seqClockOut, PatchDestination::seqReset, 0.34f, 0xfff0d56b),
        makeCable(PatchSource::seqEoc, PatchDestination::seqDirection, 0.72f, 0xffefe089),
        makeCable(PatchSource::clock, PatchDestination::fg1Trigger, 0.98f, 0xffdcbf29),
        makeCable(sourceB(PatchSource::clock), destB(PatchDestination::fg1Trigger), 0.98f, 0xfff0d56b),
        makeCable(PatchSource::clockDiv2, PatchDestination::fg2Trigger, 0.95f, 0xff77b1d9),
        makeCable(PatchSource::clockDiv4, PatchDestination::fg3Trigger, 0.95f, 0xff5dd2b9),
        makeCable(sourceB(PatchSource::clockDiv4), destB(PatchDestination::fg3Trigger), 0.9f, 0xff89e0cb),
        makeCable(PatchSource::burst, PatchDestination::fg4Trigger, 0.82f, 0xffd57a66),
        makeCable(PatchSource::seqRowB, PatchDestination::filterCutoff, 0.26f, 0xffd9a8ff),
        makeCable(sourceB(PatchSource::seqRowB), destB(PatchDestination::delayFeedback), 0.24f, 0xffe7bfff),
        makeCable(PatchSource::fg2, PatchDestination::oscPitch, 0.22f, 0xffd57a66),
        makeCable(PatchSource::fg3, PatchDestination::filterCutoff, 0.36f, 0xff7cb39c),
        makeCable(PatchSource::fg4, PatchDestination::ring1Mix, 0.34f, 0xffc2d68f),
        makeCable(PatchSource::logicOr, PatchDestination::filterPing, 0.88f, 0xffb8a35b),
        makeCable(PatchSource::stepped1, PatchDestination::stepped2Rate, 0.48f, 0xffe78ca8),
        makeCable(PatchSource::sampleHold, PatchDestination::waveshaperBias, 0.22f, 0xff8d79d9),
        makeCable(PatchSource::noise, PatchDestination::ring2Input, 0.24f, 0xffb78562),
        makeCable(PatchSource::delayOut, PatchDestination::filterPing, 0.18f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createMetallicDronePatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.64f, 0xfff0b367),
        makeCable(PatchSource::seqPitch, PatchDestination::oscFm, 0.1f, 0xffd0a464),
        makeCable(PatchSource::oscB, PatchDestination::oscFm, 0.34f, 0xff5c96f2),
        makeCable(sourceB(PatchSource::oscB), destB(PatchDestination::oscFm), 0.26f, 0xff7daeff),
        makeCable(PatchSource::filterOut, PatchDestination::oscShape, 0.28f, 0xff6fc6b1),
        makeCable(PatchSource::subOsc, PatchDestination::filterDrive, 0.32f, 0xffc2d68f),
        makeCable(PatchSource::ring1, PatchDestination::ring2Input, 0.38f, 0xff77b1d9),
        makeCable(PatchSource::ring2, PatchDestination::ring1Input, 0.34f, 0xffa97fd1),
        makeCable(PatchSource::smooth1, PatchDestination::waveshaperDrive, 0.28f, 0xff77b1d9),
        makeCable(PatchSource::smooth2, PatchDestination::filterResonance, 0.22f, 0xffa97fd1),
        makeCable(PatchSource::fg3, PatchDestination::filterCutoff, 0.24f, 0xff7cb39c),
        makeCable(PatchSource::fg4Inv, PatchDestination::oscPitch, 0.08f, 0xffb9a0e8),
        makeCable(PatchSource::preFilter, PatchDestination::waveshaperMix, 0.18f, 0xff7db0df),
        makeCable(PatchSource::noise, PatchDestination::waveshaperBias, 0.14f, 0xffb78562),
        makeCable(PatchSource::delayOut, PatchDestination::ring1Input, 0.16f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createBrokenRadioPatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.82f, 0xfff0b367),
        makeCable(PatchSource::seqStep, PatchDestination::oscPitch, 0.16f, 0xffe1c177),
        makeCable(PatchSource::noise, PatchDestination::ring1Input, 0.42f, 0xffb78562),
        makeCable(sourceB(PatchSource::noise), destB(PatchDestination::ring1Input), 0.34f, 0xffd49a72),
        makeCable(PatchSource::noise, PatchDestination::filterDrive, 0.18f, 0xffb78562),
        makeCable(PatchSource::sampleHold, PatchDestination::oscPitch, 0.26f, 0xff8d79d9),
        makeCable(PatchSource::stepped2, PatchDestination::filterCutoff, 0.44f, 0xff8fc1c3),
        makeCable(PatchSource::comparator, PatchDestination::filterPing, 0.72f, 0xffef8a3c),
        makeCable(PatchSource::logicXor, PatchDestination::ring2Mix, 0.36f, 0xffdcbf29),
        makeCable(PatchSource::burst, PatchDestination::fg2Trigger, 0.92f, 0xffd57a66),
        makeCable(PatchSource::fg2, PatchDestination::waveshaperBias, 0.34f, 0xffd57a66),
        makeCable(PatchSource::fg3Inv, PatchDestination::ring1Mix, 0.26f, 0xff7cb39c),
        makeCable(PatchSource::slew, PatchDestination::oscFm, 0.16f, 0xff5dd2b9),
        makeCable(PatchSource::waveshaper, PatchDestination::filterResonance, 0.18f, 0xfff08d62),
        makeCable(PatchSource::delayOut, PatchDestination::delayFeedback, 0.14f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createBloomSequencePatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.88f, 0xfff0b367),
        makeCable(PatchSource::seqPitch, PatchDestination::oscPitch, 0.22f, 0xffd0a464),
        makeCable(sourceB(PatchSource::seqPitch), destB(PatchDestination::oscPitch), 0.16f, 0xffe4c386),
        makeCable(PatchSource::seqGate, PatchDestination::fg1Trigger, 0.92f, 0xffdcae58),
        makeCable(PatchSource::seqRowB, PatchDestination::waveshaperBias, 0.28f, 0xffd9a8ff),
        makeCable(PatchSource::seqClockOut, PatchDestination::seqRate, 0.14f, 0xfff0d56b),
        makeCable(PatchSource::seqEoc, PatchDestination::seqLength, 0.22f, 0xffefe089),
        makeCable(PatchSource::stepped1, PatchDestination::oscPitch, 0.18f, 0xffe78ca8),
        makeCable(sourceB(PatchSource::stepped1), destB(PatchDestination::oscPitch), 0.16f, 0xfff1adbf),
        makeCable(PatchSource::stepped2, PatchDestination::filterCutoff, 0.34f, 0xff8fc1c3),
        makeCable(PatchSource::smooth1, PatchDestination::oscShape, 0.28f, 0xff77b1d9),
        makeCable(sourceB(PatchSource::smooth1), destB(PatchDestination::oscShape), 0.24f, 0xff99c8e8),
        makeCable(PatchSource::smooth2, PatchDestination::waveshaperMix, 0.22f, 0xffa97fd1),
        makeCable(PatchSource::clockDiv2, PatchDestination::fg2Trigger, 0.95f, 0xffdcbf29),
        makeCable(PatchSource::fg2, PatchDestination::fg3Trigger, 0.92f, 0xffd57a66),
        makeCable(PatchSource::fg3, PatchDestination::ring2Mix, 0.24f, 0xff7cb39c),
        makeCable(PatchSource::sampleHold, PatchDestination::stepped1Rate, 0.3f, 0xff8d79d9),
        makeCable(PatchSource::logicOr, PatchDestination::filterPing, 0.66f, 0xffb8a35b),
        makeCable(PatchSource::oscA, PatchDestination::waveshaperDrive, 0.16f, 0xff5dd2b9),
        makeCable(PatchSource::velocity, PatchDestination::ampLevel, 0.16f, 0xff5c96f2),
        makeCable(PatchSource::delayOut, PatchDestination::waveshaperMix, 0.16f, 0xff7db0df)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createHyperKeysPatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.9f, 0xfff0b367),
        makeCable(PatchSource::fg2, PatchDestination::filterCutoff, 0.24f, 0xffd57a66),
        makeCable(PatchSource::velocity, PatchDestination::ampLevel, 0.24f, 0xff5c96f2),
        makeCable(sourceB(PatchSource::velocity), destB(PatchDestination::filterCutoff), 0.18f, 0xff8abfff),
        makeCable(PatchSource::velocity, PatchDestination::filterCutoff, 0.14f, 0xff8fc1c3),
        makeCable(PatchSource::keytrack, PatchDestination::filterCutoff, 0.18f, 0xff8fc1c3),
        makeCable(PatchSource::smooth1, PatchDestination::oscFm, 0.12f, 0xff77b1d9),
        makeCable(sourceB(PatchSource::ring2), destB(PatchDestination::ring1Input), 0.18f, 0xffc099e8),
        makeCable(PatchSource::oscB, PatchDestination::waveshaperBias, 0.14f, 0xff5c96f2),
        makeCable(PatchSource::ring2, PatchDestination::ring1Input, 0.2f, 0xffa97fd1),
        makeCable(PatchSource::fg3, PatchDestination::oscShape, 0.22f, 0xff7cb39c),
        makeCable(PatchSource::fg4, PatchDestination::ring2Mix, 0.2f, 0xffc2d68f),
        makeCable(PatchSource::seqPitch, PatchDestination::oscPitch, 0.12f, 0xffd0a464),
        makeCable(PatchSource::keytrack, PatchDestination::seqSpread, 0.12f, 0xff8fc1c3),
        makeCable(PatchSource::delayOut, PatchDestination::filterCutoff, 0.1f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createRadigueDronePatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.84f, 0xfff0b367),
        makeCable(PatchSource::fg2, PatchDestination::filterCutoff, 0.14f, 0xffd57a66),
        makeCable(PatchSource::fg3Inv, PatchDestination::oscShape, 0.12f, 0xff7cb39c),
        makeCable(PatchSource::fg4, PatchDestination::waveshaperMix, 0.08f, 0xffc2d68f),
        makeCable(PatchSource::smooth1, PatchDestination::oscFm, 0.045f, 0xff77b1d9),
        makeCable(sourceB(PatchSource::smooth1), destB(PatchDestination::filterCutoff), 0.09f, 0xff99c8e8),
        makeCable(PatchSource::smooth2, PatchDestination::filterCutoff, 0.16f, 0xffa97fd1),
        makeCable(sourceB(PatchSource::smooth2), destB(PatchDestination::waveshaperBias), 0.08f, 0xffc29ae6),
        makeCable(PatchSource::sampleHold, PatchDestination::ring1Mix, 0.06f, 0xff8d79d9),
        makeCable(PatchSource::oscA, PatchDestination::waveshaperDrive, 0.05f, 0xff5dd2b9),
        makeCable(sourceB(PatchSource::oscB), destB(PatchDestination::ring2Input), 0.08f, 0xff76adff),
        makeCable(PatchSource::subOsc, PatchDestination::filterDrive, 0.06f, 0xffc2d68f),
        makeCable(PatchSource::preFilter, PatchDestination::waveshaperMix, 0.07f, 0xff7db0df),
        makeCable(PatchSource::filterOut, PatchDestination::fg2Fall, 0.08f, 0xff6fc6b1),
        makeCable(PatchSource::ring1, PatchDestination::fg3Rise, 0.07f, 0xff77b1d9),
        makeCable(PatchSource::velocity, PatchDestination::ampLevel, 0.1f, 0xff5c96f2),
        makeCable(PatchSource::keytrack, PatchDestination::filterCutoff, 0.07f, 0xff8fc1c3),
        makeCable(PatchSource::delayOut, PatchDestination::filterCutoff, 0.09f, 0xff8cb5d9)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createNodeConstellationPatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.86f, 0xfff0b367),
        makeCable(sourceB(PatchSource::fg1), destB(PatchDestination::ampLevel), 0.34f, 0xffd79d66),
        makeCable(PatchSource::fg2Eor, PatchDestination::fg3Trigger, 0.96f, 0xffd57a66),
        makeCable(sourceB(PatchSource::fg2Eor), destB(PatchDestination::fg4Trigger), 0.9f, 0xffee9a80),
        makeCable(PatchSource::fg3, PatchDestination::filterCutoff, 0.28f, 0xff7cb39c),
        makeCable(sourceB(PatchSource::fg3), destB(PatchDestination::filterCutoff), 0.26f, 0xff93d1b6),
        makeCable(PatchSource::fg4Inv, PatchDestination::oscShape, 0.22f, 0xffc2d68f),
        makeCable(sourceB(PatchSource::fg4Inv), destB(PatchDestination::oscFm), 0.16f, 0xffd9e7aa),
        makeCable(PatchSource::smooth1, PatchDestination::ring1Mix, 0.22f, 0xff77b1d9),
        makeCable(sourceB(PatchSource::smooth1), destB(PatchDestination::ring2Mix), 0.24f, 0xff9cc7e4),
        makeCable(PatchSource::smooth2, PatchDestination::waveshaperDrive, 0.24f, 0xffa97fd1),
        makeCable(sourceB(PatchSource::smooth2), destB(PatchDestination::waveshaperMix), 0.22f, 0xffc29ae6),
        makeCable(PatchSource::stepped1, PatchDestination::oscPitch, 0.18f, 0xffe78ca8),
        makeCable(sourceB(PatchSource::stepped1), destB(PatchDestination::filterResonance), 0.18f, 0xfff4afc3),
        makeCable(PatchSource::stepped2, PatchDestination::waveshaperBias, 0.18f, 0xff8fc1c3),
        makeCable(sourceB(PatchSource::stepped2), destB(PatchDestination::filterPing), 0.2f, 0xffa5d7d8),
        makeCable(PatchSource::slew, PatchDestination::fg2Rise, 0.24f, 0xff5dd2b9),
        makeCable(PatchSource::comparator, PatchDestination::ring2Input, 0.24f, 0xffef8a3c),
        makeCable(PatchSource::sampleHold, PatchDestination::ring1Input, 0.22f, 0xff8d79d9),
        makeCable(PatchSource::logicOr, PatchDestination::fg1Trigger, 0.9f, 0xffdcbf29),
        makeCable(PatchSource::logicXor, PatchDestination::fg2Break, 0.28f, 0xffd7bc64),
        makeCable(PatchSource::clockDiv2, PatchDestination::stepped2Rate, 0.42f, 0xff88dbe7),
        makeCable(PatchSource::seqPitch, PatchDestination::oscPitch, 0.16f, 0xffd0a464),
        makeCable(PatchSource::seqGate, PatchDestination::seqRate, 0.16f, 0xffdcae58),
        makeCable(PatchSource::seqRowB, PatchDestination::waveshaperBias, 0.22f, 0xffd9a8ff),
        makeCable(PatchSource::seqClockOut, PatchDestination::seqDirection, 0.4f, 0xfff0d56b),
        makeCable(PatchSource::seqEoc, PatchDestination::seqReset, 0.52f, 0xffefe089),
        makeCable(sourceB(PatchSource::seqStep), destB(PatchDestination::delayMix), 0.18f, 0xffedd08d),
        makeCable(PatchSource::burst, PatchDestination::fg4Rise, 0.3f, 0xfff08d62),
        makeCable(PatchSource::noise, PatchDestination::filterDrive, 0.18f, 0xffc79163),
        makeCable(sourceB(PatchSource::noise), destB(PatchDestination::waveshaperBias), 0.16f, 0xffe0a77d),
        makeCable(PatchSource::oscA, PatchDestination::waveshaperDrive, 0.14f, 0xff5dd2b9),
        makeCable(sourceB(PatchSource::oscB), destB(PatchDestination::ring1Input), 0.18f, 0xff76adff),
        makeCable(PatchSource::subOsc, PatchDestination::filterDrive, 0.16f, 0xffc2d68f),
        makeCable(PatchSource::preFilter, PatchDestination::waveshaperMix, 0.16f, 0xff7db0df),
        makeCable(PatchSource::filterOut, PatchDestination::fg1Fall, 0.18f, 0xff6fc6b1),
        makeCable(PatchSource::ring1, PatchDestination::fg3Rise, 0.18f, 0xff77b1d9),
        makeCable(PatchSource::ring2, PatchDestination::fg4Fall, 0.18f, 0xffa97fd1),
        makeCable(PatchSource::waveshaper, PatchDestination::filterCutoff, 0.18f, 0xfff08d62),
        makeCable(PatchSource::delayOut, PatchDestination::ring2Input, 0.18f, 0xff8cb5d9),
        makeCable(PatchSource::velocity, PatchDestination::ampLevel, 0.16f, 0xff5c96f2),
        makeCable(PatchSource::keytrack, PatchDestination::filterCutoff, 0.14f, 0xff8fc1c3)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createShadowMatrixPatch()
{
    return {
        makeCable(sourceB(PatchSource::fg1), destB(PatchDestination::ampLevel), 0.24f, 0xffd79d66),
        makeCable(sourceB(PatchSource::fg2), destB(PatchDestination::oscPitch), 0.1f, 0xffee9a80),
        makeCable(sourceB(PatchSource::fg3), destB(PatchDestination::filterCutoff), 0.16f, 0xff93d1b6),
        makeCable(sourceB(PatchSource::fg4), destB(PatchDestination::oscShape), 0.14f, 0xffd9e7aa),
        makeCable(sourceB(PatchSource::smooth1), destB(PatchDestination::smooth2Rate), 0.12f, 0xff9cc7e4),
        makeCable(sourceB(PatchSource::smooth2), destB(PatchDestination::waveshaperDrive), 0.12f, 0xffc29ae6),
        makeCable(sourceB(PatchSource::stepped1), destB(PatchDestination::fg1Break), 0.12f, 0xfff4afc3),
        makeCable(sourceB(PatchSource::stepped2), destB(PatchDestination::fg2Break), 0.12f, 0xffa5d7d8),
        makeCable(sourceB(PatchSource::slew), destB(PatchDestination::oscFm), 0.08f, 0xff7ce6d0),
        makeCable(sourceB(PatchSource::sampleHold), destB(PatchDestination::ring1Input), 0.1f, 0xffaa94e7),
        makeCable(sourceB(PatchSource::clockDiv2), destB(PatchDestination::fg2Trigger), 0.54f, 0xffa5e7f0),
        makeCable(sourceB(PatchSource::burst), destB(PatchDestination::filterPing), 0.18f, 0xffffaa80),
        makeCable(sourceB(PatchSource::noise), destB(PatchDestination::filterDrive), 0.08f, 0xffe0a77d),
        makeCable(sourceB(PatchSource::oscA), destB(PatchDestination::waveshaperMix), 0.1f, 0xff8de9d6),
        makeCable(sourceB(PatchSource::preFilter), destB(PatchDestination::filterResonance), 0.08f, 0xff95bde7),
        makeCable(sourceB(PatchSource::seqPitch), destB(PatchDestination::oscPitch), 0.08f, 0xffe4c386),
        makeCable(sourceB(PatchSource::seqGate), destB(PatchDestination::fg1Trigger), 0.24f, 0xffefd38e),
        makeCable(sourceB(PatchSource::seqRowB), destB(PatchDestination::waveshaperBias), 0.16f, 0xffebc0ff),
        makeCable(sourceB(PatchSource::seqClockOut), destB(PatchDestination::seqDirection), 0.34f, 0xfff4e2a1),
        makeCable(sourceB(PatchSource::seqEoc), destB(PatchDestination::seqReset), 0.28f, 0xfff7ebb5),
        makeCable(sourceB(PatchSource::seqStep), destB(PatchDestination::delayFeedback), 0.12f, 0xfff3dfac),
        makeCable(sourceB(PatchSource::delayOut), destB(PatchDestination::filterCutoff), 0.08f, 0xffaac8ea),
        makeCable(sourceB(PatchSource::velocity), destB(PatchDestination::ampLevel), 0.08f, 0xff89bfff),
        makeCable(sourceB(PatchSource::keytrack), destB(PatchDestination::filterCutoff), 0.08f, 0xffb1dfe1)
    };
}

std::vector<PatchCable> VariableBreakpointSynthAudioProcessor::createExpressiveMeshPatch()
{
    return {
        makeCable(PatchSource::fg1, PatchDestination::ampLevel, 0.82f, 0xfff0b367),
        makeCable(sourceB(PatchSource::fg1), destB(PatchDestination::ampLevel), 0.28f, 0xffd79d66),
        makeCable(PatchSource::velocity, PatchDestination::ampLevel, 0.22f, 0xff5c96f2),
        makeCable(sourceB(PatchSource::velocity), destB(PatchDestination::filterCutoff), 0.18f, 0xff89bfff),
        makeCable(PatchSource::keytrack, PatchDestination::filterCutoff, 0.18f, 0xff8fc1c3),
        makeCable(sourceB(PatchSource::keytrack), destB(PatchDestination::oscPitch), 0.12f, 0xffb1dfe1),
        makeCable(PatchSource::fg2, PatchDestination::oscShape, 0.22f, 0xffd57a66),
        makeCable(sourceB(PatchSource::fg2), destB(PatchDestination::waveshaperMix), 0.2f, 0xffee9a80),
        makeCable(PatchSource::fg3, PatchDestination::filterCutoff, 0.22f, 0xff7cb39c),
        makeCable(sourceB(PatchSource::fg3), destB(PatchDestination::filterResonance), 0.18f, 0xff93d1b6),
        makeCable(PatchSource::fg4Inv, PatchDestination::ring2Mix, 0.18f, 0xffc2d68f),
        makeCable(sourceB(PatchSource::fg4Inv), destB(PatchDestination::ring1Mix), 0.18f, 0xffd9e7aa),
        makeCable(PatchSource::smooth1, PatchDestination::oscFm, 0.1f, 0xff77b1d9),
        makeCable(sourceB(PatchSource::smooth1), destB(PatchDestination::oscFm), 0.12f, 0xff99c8e8),
        makeCable(PatchSource::smooth2, PatchDestination::waveshaperDrive, 0.22f, 0xffa97fd1),
        makeCable(sourceB(PatchSource::smooth2), destB(PatchDestination::fg2Rise), 0.18f, 0xffc29ae6),
        makeCable(PatchSource::stepped1, PatchDestination::oscPitch, 0.12f, 0xffe78ca8),
        makeCable(sourceB(PatchSource::stepped1), destB(PatchDestination::fg3Break), 0.18f, 0xfff4afc3),
        makeCable(PatchSource::sampleHold, PatchDestination::waveshaperBias, 0.12f, 0xff8d79d9),
        makeCable(sourceB(PatchSource::sampleHold), destB(PatchDestination::ring2Input), 0.18f, 0xffaa94e7),
        makeCable(PatchSource::seqPitch, PatchDestination::oscPitch, 0.12f, 0xffd0a464),
        makeCable(PatchSource::seqGate, PatchDestination::fg1Trigger, 0.52f, 0xffdcae58),
        makeCable(PatchSource::seqRowB, PatchDestination::filterCutoff, 0.18f, 0xffd9a8ff),
        makeCable(PatchSource::seqClockOut, PatchDestination::seqRate, 0.18f, 0xfff0d56b),
        makeCable(PatchSource::seqEoc, PatchDestination::delayFeedback, 0.12f, 0xffefe089),
        makeCable(PatchSource::delayOut, PatchDestination::waveshaperMix, 0.16f, 0xff8cb5d9),
        makeCable(PatchSource::oscA, PatchDestination::waveshaperDrive, 0.12f, 0xff5dd2b9),
        makeCable(sourceB(PatchSource::oscB), destB(PatchDestination::waveshaperBias), 0.12f, 0xff8bb6ff),
        makeCable(PatchSource::ring2, PatchDestination::ring1Input, 0.18f, 0xffa97fd1),
        makeCable(sourceB(PatchSource::waveshaper), destB(PatchDestination::filterPing), 0.22f, 0xffffb07a)
    };
}

juce::StringArray VariableBreakpointSynthAudioProcessor::getPatchPresetNames() const
{
    return { "Default NTO", "Percussive Bongo", "Chaotic Crossfire", "Glass Fold", "Self Cycling",
             "Keyboard Bass", "Keyboard Lead", "Keyboard Pad",
             "Clockwork Pulse", "Metallic Drone", "Broken Radio", "Bloom Sequence", "Hyper Keys", "Radigue Drone",
             "Node Constellation", "Shadow Matrix", "Expressive Mesh" };
}

void VariableBreakpointSynthAudioProcessor::loadPatchPreset(int presetIndex)
{
    switch (presetIndex)
    {
        case 1: setPatchCables(createPercussivePatch()); break;
        case 2: setPatchCables(createChaoticPatch()); break;
        case 3: setPatchCables(createGlassPatch()); break;
        case 4: setPatchCables(createSelfCyclePatch()); break;
        case 5: setPatchCables(createKeyboardBassPatch()); break;
        case 6: setPatchCables(createKeyboardLeadPatch()); break;
        case 7: setPatchCables(createKeyboardPadPatch()); break;
        case 8: setPatchCables(createClockworkPulsePatch()); break;
        case 9: setPatchCables(createMetallicDronePatch()); break;
        case 10: setPatchCables(createBrokenRadioPatch()); break;
        case 11: setPatchCables(createBloomSequencePatch()); break;
        case 12: setPatchCables(createHyperKeysPatch()); break;
        case 13: setPatchCables(createRadigueDronePatch()); break;
        case 14: setPatchCables(createNodeConstellationPatch()); break;
        case 15: setPatchCables(createShadowMatrixPatch()); break;
        case 16: setPatchCables(createExpressiveMeshPatch()); break;
        case 0:
        default:
            setPatchCables(createDefaultPatchCables());
            break;
    }

    applyPresetParameters(presetIndex);
}

void VariableBreakpointSynthAudioProcessor::applyPresetParameters(int presetIndex)
{
    setFloatParam(apvts, "seqRate", 0.4f);
    setFloatParam(apvts, "seqSpread", 0.28f);
    setFloatParam(apvts, "seqLength", 8.0f);
    setChoiceParam(apvts, "seqMode", 0);
    setFloatParam(apvts, "delayTime", 0.28f);
    setFloatParam(apvts, "delayFeedback", 0.32f);
    setFloatParam(apvts, "delayMix", 0.18f);
    setSequencerRows(apvts,
                     { 0.0f, 0.22f, 0.38f, 0.12f, 0.5f, 0.3f, 0.62f, 0.18f },
                     { -0.1f, 0.05f, 0.18f, -0.22f, 0.12f, -0.08f, 0.2f, -0.16f },
                     { true, false, true, false, true, true, false, true });

    switch (presetIndex)
    {
        case 1:
            setFloatParam(apvts, "oscMix", 0.34f);
            setFloatParam(apvts, "oscDetune", 1.2f);
            setFloatParam(apvts, "ntoFine", 0.05f);
            setFloatParam(apvts, "ntoShape", 0.12f);
            setFloatParam(apvts, "ntoSlope", -0.42f);
            setFloatParam(apvts, "ntoFmIndex", 0.02f);
            setBoolParam(apvts, "ntoSync", false);
            setChoiceParam(apvts, "auxOscMode", 1);
            setFloatParam(apvts, "auxTune", -12.0f);
            setFloatParam(apvts, "auxFine", -0.06f);
            setFloatParam(apvts, "auxShape", 0.24f);
            setFloatParam(apvts, "auxFmIndex", 0.08f);
            setFloatParam(apvts, "filterBase", 280.0f);
            setFloatParam(apvts, "resonance", 1.42f);
            setFloatParam(apvts, "filterDrive", 2.9f);
            setFloatParam(apvts, "waveshaperDrive", 0.8f);
            setFloatParam(apvts, "waveshaperMix", 0.05f);
            setChoiceParam(apvts, "waveshaperMode", 2);
            setFloatParam(apvts, "aggroShaperDrive", 1.6f);
            setFloatParam(apvts, "aggroShaperBias", -0.08f);
            setFloatParam(apvts, "aggroShaperMix", 0.12f);
            setChoiceParam(apvts, "aggroShaperMode", 1);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqRate", 1.6f);
            setFloatParam(apvts, "seqSpread", 0.18f);
            setFloatParam(apvts, "seqLength", 4.0f);
            setChoiceParam(apvts, "seqMode", 0);
            setFloatParam(apvts, "delayTime", 0.11f);
            setFloatParam(apvts, "delayFeedback", 0.18f);
            setFloatParam(apvts, "delayMix", 0.12f);
            setSequencerRows(apvts,
                             { 0.0f, 0.42f, -0.08f, 0.58f, 0.0f, 0.42f, -0.08f, 0.58f },
                             { 0.0f, 0.18f, 0.0f, 0.26f, 0.0f, 0.18f, 0.0f, 0.26f },
                             { true, false, true, false, true, false, true, false });
            break;

        case 2:
            setFloatParam(apvts, "oscMix", 0.78f);
            setFloatParam(apvts, "oscDetune", 11.8f);
            setFloatParam(apvts, "ntoFine", -0.12f);
            setFloatParam(apvts, "ntoShape", 0.98f);
            setFloatParam(apvts, "ntoSlope", 0.84f);
            setFloatParam(apvts, "ntoFmIndex", 0.82f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", 7.0f);
            setFloatParam(apvts, "auxFine", 0.17f);
            setFloatParam(apvts, "auxShape", 0.88f);
            setFloatParam(apvts, "auxFmIndex", 0.64f);
            setFloatParam(apvts, "filterBase", 1480.0f);
            setFloatParam(apvts, "resonance", 1.62f);
            setFloatParam(apvts, "filterDrive", 3.25f);
            setFloatParam(apvts, "waveshaperDrive", 5.6f);
            setFloatParam(apvts, "waveshaperBias", 0.36f);
            setFloatParam(apvts, "waveshaperMix", 0.92f);
            setChoiceParam(apvts, "waveshaperMode", 1);
            setFloatParam(apvts, "aggroShaperDrive", 10.5f);
            setFloatParam(apvts, "aggroShaperBias", 0.34f);
            setFloatParam(apvts, "aggroShaperMix", 0.78f);
            setChoiceParam(apvts, "aggroShaperMode", 2);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqRate", 1.2f);
            setFloatParam(apvts, "seqSpread", 0.58f);
            setFloatParam(apvts, "seqLength", 7.0f);
            setChoiceParam(apvts, "seqMode", 2);
            setFloatParam(apvts, "delayTime", 0.22f);
            setFloatParam(apvts, "delayFeedback", 0.36f);
            setFloatParam(apvts, "delayMix", 0.18f);
            setSequencerRows(apvts,
                             { -0.82f, 0.66f, -0.18f, 0.94f, -0.42f, 0.54f, 0.2f, 0.88f },
                             { 0.62f, -0.7f, 0.26f, -0.54f, 0.48f, -0.32f, 0.72f, -0.14f },
                             { true, true, false, true, false, true, true, false });
            break;

        case 3:
            setFloatParam(apvts, "oscMix", 0.26f);
            setFloatParam(apvts, "oscDetune", 11.6f);
            setFloatParam(apvts, "ntoFine", 0.18f);
            setFloatParam(apvts, "ntoShape", 0.72f);
            setFloatParam(apvts, "ntoSlope", -0.76f);
            setFloatParam(apvts, "ntoFmIndex", 0.12f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", 12.0f);
            setFloatParam(apvts, "auxFine", 0.04f);
            setFloatParam(apvts, "auxShape", 0.72f);
            setFloatParam(apvts, "auxFmIndex", 0.22f);
            setFloatParam(apvts, "filterBase", 4200.0f);
            setFloatParam(apvts, "resonance", 0.42f);
            setFloatParam(apvts, "filterDrive", 1.1f);
            setFloatParam(apvts, "waveshaperDrive", 3.4f);
            setFloatParam(apvts, "waveshaperBias", -0.08f);
            setFloatParam(apvts, "waveshaperMix", 0.76f);
            setChoiceParam(apvts, "waveshaperMode", 0);
            setFloatParam(apvts, "aggroShaperDrive", 4.2f);
            setFloatParam(apvts, "aggroShaperBias", 0.18f);
            setFloatParam(apvts, "aggroShaperMix", 0.34f);
            setChoiceParam(apvts, "aggroShaperMode", 0);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqRate", 0.32f);
            setFloatParam(apvts, "seqSpread", 0.24f);
            setFloatParam(apvts, "seqLength", 6.0f);
            setChoiceParam(apvts, "seqMode", 1);
            setFloatParam(apvts, "delayTime", 0.41f);
            setFloatParam(apvts, "delayFeedback", 0.3f);
            setFloatParam(apvts, "delayMix", 0.2f);
            setSequencerRows(apvts,
                             { -0.36f, -0.08f, 0.22f, 0.44f, 0.18f, -0.12f, -0.36f, 0.0f },
                             { -0.28f, 0.16f, -0.22f, 0.26f, -0.18f, 0.14f, -0.28f, 0.08f },
                             { true, false, true, true, false, true, false, false });
            break;

        case 4:
            setFloatParam(apvts, "oscMix", 0.58f);
            setFloatParam(apvts, "oscDetune", 0.6f);
            setFloatParam(apvts, "ntoFine", -0.22f);
            setFloatParam(apvts, "ntoShape", 0.94f);
            setFloatParam(apvts, "ntoSlope", 0.12f);
            setFloatParam(apvts, "ntoFmIndex", 0.28f);
            setBoolParam(apvts, "ntoSync", false);
            setChoiceParam(apvts, "auxOscMode", 2);
            setFloatParam(apvts, "auxTune", -5.0f);
            setFloatParam(apvts, "auxFine", 0.0f);
            setFloatParam(apvts, "auxShape", 0.64f);
            setFloatParam(apvts, "auxFmIndex", 0.12f);
            setFloatParam(apvts, "filterBase", 620.0f);
            setFloatParam(apvts, "resonance", 1.48f);
            setFloatParam(apvts, "filterDrive", 2.45f);
            setFloatParam(apvts, "waveshaperDrive", 1.9f);
            setFloatParam(apvts, "waveshaperBias", 0.24f);
            setFloatParam(apvts, "waveshaperMix", 0.28f);
            setChoiceParam(apvts, "waveshaperMode", 1);
            setFloatParam(apvts, "aggroShaperDrive", 6.0f);
            setFloatParam(apvts, "aggroShaperBias", 0.26f);
            setFloatParam(apvts, "aggroShaperMix", 0.44f);
            setChoiceParam(apvts, "aggroShaperMode", 1);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqRate", 0.9f);
            setFloatParam(apvts, "seqSpread", 0.34f);
            setFloatParam(apvts, "seqLength", 8.0f);
            setChoiceParam(apvts, "seqMode", 1);
            setFloatParam(apvts, "delayTime", 0.28f);
            setFloatParam(apvts, "delayFeedback", 0.38f);
            setFloatParam(apvts, "delayMix", 0.16f);
            setSequencerRows(apvts,
                             { 0.0f, 0.14f, 0.32f, 0.52f, 0.72f, 0.52f, 0.28f, 0.08f },
                             { -0.22f, 0.12f, -0.16f, 0.18f, -0.08f, 0.14f, -0.18f, 0.1f },
                             { true, true, true, false, true, false, true, true });
            break;

        case 5:
            setFloatParam(apvts, "oscMix", 0.32f);
            setFloatParam(apvts, "oscDetune", 0.18f);
            setFloatParam(apvts, "ntoFine", -0.08f);
            setFloatParam(apvts, "ntoShape", 0.22f);
            setFloatParam(apvts, "ntoSlope", -0.28f);
            setFloatParam(apvts, "ntoFmIndex", 0.04f);
            setBoolParam(apvts, "ntoSync", false);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", -12.0f);
            setFloatParam(apvts, "auxFine", 0.0f);
            setFloatParam(apvts, "auxShape", 0.18f);
            setFloatParam(apvts, "auxFmIndex", 0.02f);
            setFloatParam(apvts, "filterBase", 220.0f);
            setFloatParam(apvts, "resonance", 0.92f);
            setFloatParam(apvts, "filterDrive", 2.4f);
            setFloatParam(apvts, "waveshaperDrive", 1.1f);
            setFloatParam(apvts, "waveshaperBias", 0.0f);
            setFloatParam(apvts, "waveshaperMix", 0.12f);
            setChoiceParam(apvts, "waveshaperMode", 2);
            setFloatParam(apvts, "aggroShaperDrive", 2.8f);
            setFloatParam(apvts, "aggroShaperBias", -0.12f);
            setFloatParam(apvts, "aggroShaperMix", 0.18f);
            setChoiceParam(apvts, "aggroShaperMode", 1);
            setBoolParam(apvts, "tempoSync", false);
            setFloatParam(apvts, "seqRate", 0.18f);
            setFloatParam(apvts, "seqSpread", 0.12f);
            setFloatParam(apvts, "seqLength", 3.0f);
            setChoiceParam(apvts, "seqMode", 0);
            setFloatParam(apvts, "delayTime", 0.16f);
            setFloatParam(apvts, "delayFeedback", 0.14f);
            setFloatParam(apvts, "delayMix", 0.08f);
            setSequencerRows(apvts,
                             { 0.0f, -0.08f, 0.06f, 0.0f, -0.08f, 0.06f, 0.0f, -0.08f },
                             { -0.04f, 0.02f, -0.02f, -0.04f, 0.02f, -0.02f, -0.04f, 0.02f },
                             { true, false, false, true, false, false, true, false });
            break;

        case 6:
            setFloatParam(apvts, "oscMix", 0.54f);
            setFloatParam(apvts, "oscDetune", 6.2f);
            setFloatParam(apvts, "ntoFine", 0.12f);
            setFloatParam(apvts, "ntoShape", 0.64f);
            setFloatParam(apvts, "ntoSlope", 0.18f);
            setFloatParam(apvts, "ntoFmIndex", 0.16f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", 7.0f);
            setFloatParam(apvts, "auxFine", 0.08f);
            setFloatParam(apvts, "auxShape", 0.56f);
            setFloatParam(apvts, "auxFmIndex", 0.24f);
            setFloatParam(apvts, "filterBase", 1400.0f);
            setFloatParam(apvts, "resonance", 0.74f);
            setFloatParam(apvts, "filterDrive", 1.55f);
            setFloatParam(apvts, "waveshaperDrive", 2.0f);
            setFloatParam(apvts, "waveshaperBias", 0.08f);
            setFloatParam(apvts, "waveshaperMix", 0.34f);
            setChoiceParam(apvts, "waveshaperMode", 0);
            setFloatParam(apvts, "aggroShaperDrive", 5.4f);
            setFloatParam(apvts, "aggroShaperBias", 0.14f);
            setFloatParam(apvts, "aggroShaperMix", 0.3f);
            setChoiceParam(apvts, "aggroShaperMode", 0);
            setBoolParam(apvts, "tempoSync", false);
            setFloatParam(apvts, "seqRate", 0.38f);
            setFloatParam(apvts, "seqSpread", 0.16f);
            setFloatParam(apvts, "seqLength", 5.0f);
            setChoiceParam(apvts, "seqMode", 0);
            setFloatParam(apvts, "delayTime", 0.2f);
            setFloatParam(apvts, "delayFeedback", 0.18f);
            setFloatParam(apvts, "delayMix", 0.1f);
            setSequencerRows(apvts,
                             { -0.22f, 0.0f, 0.18f, 0.0f, 0.34f, -0.22f, 0.0f, 0.18f },
                             { 0.24f, -0.18f, 0.12f, -0.08f, 0.2f, 0.24f, -0.18f, 0.12f },
                             { true, false, true, false, true, false, true, false });
            break;

        case 7:
            setFloatParam(apvts, "oscMix", 0.42f);
            setFloatParam(apvts, "oscDetune", 8.8f);
            setFloatParam(apvts, "ntoFine", 0.0f);
            setFloatParam(apvts, "ntoShape", 0.48f);
            setFloatParam(apvts, "ntoSlope", -0.12f);
            setFloatParam(apvts, "ntoFmIndex", 0.08f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", 12.0f);
            setFloatParam(apvts, "auxFine", -0.04f);
            setFloatParam(apvts, "auxShape", 0.42f);
            setFloatParam(apvts, "auxFmIndex", 0.1f);
            setFloatParam(apvts, "filterBase", 1800.0f);
            setFloatParam(apvts, "resonance", 0.58f);
            setFloatParam(apvts, "filterDrive", 1.3f);
            setFloatParam(apvts, "waveshaperDrive", 1.5f);
            setFloatParam(apvts, "waveshaperBias", -0.04f);
            setFloatParam(apvts, "waveshaperMix", 0.18f);
            setChoiceParam(apvts, "waveshaperMode", 0);
            setFloatParam(apvts, "aggroShaperDrive", 3.2f);
            setFloatParam(apvts, "aggroShaperBias", 0.06f);
            setFloatParam(apvts, "aggroShaperMix", 0.2f);
            setChoiceParam(apvts, "aggroShaperMode", 0);
            setBoolParam(apvts, "tempoSync", false);
            setFloatParam(apvts, "seqLength", 8.0f);
            setChoiceParam(apvts, "seqMode", 1);
            setFloatParam(apvts, "delayTime", 0.42f);
            setFloatParam(apvts, "delayFeedback", 0.34f);
            setFloatParam(apvts, "delayMix", 0.18f);
            setSequencerRows(apvts,
                             { -0.12f, 0.08f, 0.28f, 0.46f, 0.62f, 0.46f, 0.28f, 0.08f },
                             { 0.0f, -0.14f, 0.08f, -0.18f, 0.1f, -0.12f, 0.06f, -0.16f },
                             { true, true, false, true, false, true, true, false });
            break;

        case 8:
            setFloatParam(apvts, "oscMix", 0.48f);
            setFloatParam(apvts, "oscDetune", 2.0f);
            setFloatParam(apvts, "ntoFine", 0.0f);
            setFloatParam(apvts, "ntoShape", 0.34f);
            setFloatParam(apvts, "ntoSlope", -0.22f);
            setFloatParam(apvts, "ntoFmIndex", 0.1f);
            setBoolParam(apvts, "ntoSync", false);
            setChoiceParam(apvts, "auxOscMode", 1);
            setFloatParam(apvts, "auxTune", -7.0f);
            setFloatParam(apvts, "auxFine", 0.03f);
            setFloatParam(apvts, "auxShape", 0.46f);
            setFloatParam(apvts, "auxFmIndex", 0.12f);
            setChoiceParam(apvts, "clockRate", 4);
            setFloatParam(apvts, "clockSwing", 0.22f);
            setFloatParam(apvts, "filterBase", 680.0f);
            setFloatParam(apvts, "resonance", 1.18f);
            setFloatParam(apvts, "filterDrive", 1.9f);
            setFloatParam(apvts, "waveshaperDrive", 1.6f);
            setFloatParam(apvts, "waveshaperBias", 0.04f);
            setFloatParam(apvts, "waveshaperMix", 0.22f);
            setChoiceParam(apvts, "waveshaperMode", 1);
            setFloatParam(apvts, "aggroShaperDrive", 3.6f);
            setFloatParam(apvts, "aggroShaperBias", 0.04f);
            setFloatParam(apvts, "aggroShaperMix", 0.18f);
            setChoiceParam(apvts, "aggroShaperMode", 1);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqRate", 2.0f);
            setFloatParam(apvts, "seqSpread", 0.22f);
            setFloatParam(apvts, "seqLength", 8.0f);
            setChoiceParam(apvts, "seqMode", 1);
            setFloatParam(apvts, "delayTime", 0.14f);
            setFloatParam(apvts, "delayFeedback", 0.24f);
            setFloatParam(apvts, "delayMix", 0.08f);
            setSequencerRows(apvts,
                             { 0.0f, 0.46f, 0.0f, 0.72f, 0.18f, 0.46f, -0.12f, 0.72f },
                             { 0.22f, -0.18f, 0.28f, -0.12f, 0.32f, -0.14f, 0.24f, -0.08f },
                             { true, false, true, false, true, true, false, true });
            break;

        case 9:
            setFloatParam(apvts, "oscMix", 0.72f);
            setFloatParam(apvts, "oscDetune", 10.5f);
            setFloatParam(apvts, "ntoFine", -0.16f);
            setFloatParam(apvts, "ntoShape", 0.92f);
            setFloatParam(apvts, "ntoSlope", 0.62f);
            setFloatParam(apvts, "ntoFmIndex", 0.46f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", -5.0f);
            setFloatParam(apvts, "auxFine", -0.09f);
            setFloatParam(apvts, "auxShape", 0.84f);
            setFloatParam(apvts, "auxFmIndex", 0.54f);
            setFloatParam(apvts, "filterBase", 540.0f);
            setFloatParam(apvts, "resonance", 1.34f);
            setFloatParam(apvts, "filterDrive", 3.15f);
            setFloatParam(apvts, "waveshaperDrive", 4.6f);
            setFloatParam(apvts, "waveshaperBias", 0.18f);
            setFloatParam(apvts, "waveshaperMix", 0.74f);
            setChoiceParam(apvts, "waveshaperMode", 1);
            setFloatParam(apvts, "aggroShaperDrive", 8.8f);
            setFloatParam(apvts, "aggroShaperBias", 0.26f);
            setFloatParam(apvts, "aggroShaperMix", 0.62f);
            setChoiceParam(apvts, "aggroShaperMode", 2);
            setBoolParam(apvts, "tempoSync", false);
            setFloatParam(apvts, "seqRate", 0.24f);
            setFloatParam(apvts, "seqSpread", 0.28f);
            setFloatParam(apvts, "seqLength", 7.0f);
            setChoiceParam(apvts, "seqMode", 2);
            setFloatParam(apvts, "delayTime", 0.48f);
            setFloatParam(apvts, "delayFeedback", 0.46f);
            setFloatParam(apvts, "delayMix", 0.22f);
            setSequencerRows(apvts,
                             { -0.74f, 0.14f, -0.22f, 0.88f, -0.58f, 0.32f, 0.76f, -0.1f },
                             { 0.68f, -0.46f, 0.22f, -0.62f, 0.54f, -0.18f, 0.74f, -0.4f },
                             { true, false, true, true, false, true, false, true });
            break;

        case 10:
            setFloatParam(apvts, "oscMix", 0.22f);
            setFloatParam(apvts, "oscDetune", 9.4f);
            setFloatParam(apvts, "ntoFine", 0.31f);
            setFloatParam(apvts, "ntoShape", 0.58f);
            setFloatParam(apvts, "ntoSlope", -0.66f);
            setFloatParam(apvts, "ntoFmIndex", 0.22f);
            setBoolParam(apvts, "ntoSync", false);
            setChoiceParam(apvts, "auxOscMode", 3);
            setFloatParam(apvts, "auxTune", 12.0f);
            setFloatParam(apvts, "auxFine", -0.18f);
            setFloatParam(apvts, "auxShape", 0.36f);
            setFloatParam(apvts, "auxFmIndex", 0.18f);
            setChoiceParam(apvts, "clockRate", 5);
            setFloatParam(apvts, "clockSwing", 0.08f);
            setFloatParam(apvts, "filterBase", 1240.0f);
            setFloatParam(apvts, "resonance", 1.26f);
            setFloatParam(apvts, "filterDrive", 2.8f);
            setFloatParam(apvts, "waveshaperDrive", 2.2f);
            setFloatParam(apvts, "waveshaperBias", -0.24f);
            setFloatParam(apvts, "waveshaperMix", 0.42f);
            setChoiceParam(apvts, "waveshaperMode", 2);
            setFloatParam(apvts, "aggroShaperDrive", 7.4f);
            setFloatParam(apvts, "aggroShaperBias", -0.18f);
            setFloatParam(apvts, "aggroShaperMix", 0.46f);
            setChoiceParam(apvts, "aggroShaperMode", 1);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqRate", 0.72f);
            setFloatParam(apvts, "seqSpread", 0.42f);
            setFloatParam(apvts, "seqLength", 8.0f);
            setChoiceParam(apvts, "seqMode", 0);
            setFloatParam(apvts, "delayTime", 0.18f);
            setFloatParam(apvts, "delayFeedback", 0.28f);
            setFloatParam(apvts, "delayMix", 0.16f);
            setSequencerRows(apvts,
                             { 0.0f, 0.18f, 0.34f, 0.5f, 0.66f, 0.5f, 0.3f, 0.12f },
                             { -0.34f, -0.12f, 0.08f, 0.28f, 0.14f, -0.06f, -0.22f, 0.04f },
                             { true, true, false, true, true, false, true, false });
            break;

        case 11:
            setFloatParam(apvts, "oscMix", 0.4f);
            setFloatParam(apvts, "oscDetune", 4.8f);
            setFloatParam(apvts, "ntoFine", 0.07f);
            setFloatParam(apvts, "ntoShape", 0.52f);
            setFloatParam(apvts, "ntoSlope", -0.08f);
            setFloatParam(apvts, "ntoFmIndex", 0.1f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 0);
            setFloatParam(apvts, "auxTune", 7.0f);
            setFloatParam(apvts, "auxFine", 0.02f);
            setFloatParam(apvts, "auxShape", 0.42f);
            setFloatParam(apvts, "auxFmIndex", 0.1f);
            setChoiceParam(apvts, "clockRate", 3);
            setFloatParam(apvts, "clockSwing", 0.16f);
            setFloatParam(apvts, "filterBase", 1720.0f);
            setFloatParam(apvts, "resonance", 0.88f);
            setFloatParam(apvts, "filterDrive", 1.45f);
            setFloatParam(apvts, "waveshaperDrive", 2.8f);
            setFloatParam(apvts, "waveshaperBias", 0.06f);
            setFloatParam(apvts, "waveshaperMix", 0.52f);
            setChoiceParam(apvts, "waveshaperMode", 0);
            setFloatParam(apvts, "aggroShaperDrive", 3.8f);
            setFloatParam(apvts, "aggroShaperBias", 0.08f);
            setFloatParam(apvts, "aggroShaperMix", 0.14f);
            setChoiceParam(apvts, "aggroShaperMode", 0);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqRate", 0.55f);
            setFloatParam(apvts, "seqSpread", 0.46f);
            setFloatParam(apvts, "seqLength", 8.0f);
            setChoiceParam(apvts, "seqMode", 1);
            setFloatParam(apvts, "delayTime", 0.34f);
            setFloatParam(apvts, "delayFeedback", 0.42f);
            setFloatParam(apvts, "delayMix", 0.24f);
            setSequencerRows(apvts,
                             { -0.12f, 0.12f, 0.42f, 0.68f, 0.42f, 0.12f, -0.08f, 0.2f },
                             { 0.28f, -0.08f, 0.22f, -0.18f, 0.14f, -0.04f, 0.18f, -0.12f },
                             { true, false, true, true, false, true, false, true });
            break;

        case 12:
            setFloatParam(apvts, "oscMix", 0.66f);
            setFloatParam(apvts, "oscDetune", 5.6f);
            setFloatParam(apvts, "ntoFine", 0.14f);
            setFloatParam(apvts, "ntoShape", 0.74f);
            setFloatParam(apvts, "ntoSlope", 0.24f);
            setFloatParam(apvts, "ntoFmIndex", 0.22f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", 12.0f);
            setFloatParam(apvts, "auxFine", 0.08f);
            setFloatParam(apvts, "auxShape", 0.62f);
            setFloatParam(apvts, "auxFmIndex", 0.28f);
            setFloatParam(apvts, "filterBase", 2100.0f);
            setFloatParam(apvts, "resonance", 0.66f);
            setFloatParam(apvts, "filterDrive", 1.7f);
            setFloatParam(apvts, "waveshaperDrive", 3.0f);
            setFloatParam(apvts, "waveshaperBias", 0.1f);
            setFloatParam(apvts, "waveshaperMix", 0.44f);
            setChoiceParam(apvts, "waveshaperMode", 0);
            setFloatParam(apvts, "aggroShaperDrive", 4.4f);
            setFloatParam(apvts, "aggroShaperBias", 0.12f);
            setFloatParam(apvts, "aggroShaperMix", 0.22f);
            setChoiceParam(apvts, "aggroShaperMode", 0);
            setBoolParam(apvts, "tempoSync", false);
            setFloatParam(apvts, "seqRate", 0.44f);
            setFloatParam(apvts, "seqSpread", 0.26f);
            setFloatParam(apvts, "seqLength", 4.0f);
            setChoiceParam(apvts, "seqMode", 0);
            setFloatParam(apvts, "delayTime", 0.24f);
            setFloatParam(apvts, "delayFeedback", 0.22f);
            setFloatParam(apvts, "delayMix", 0.12f);
            setSequencerRows(apvts,
                             { 0.0f, 0.24f, 0.12f, 0.38f, 0.0f, 0.24f, 0.12f, 0.38f },
                             { 0.08f, -0.06f, 0.12f, -0.04f, 0.08f, -0.06f, 0.12f, -0.04f },
                             { true, false, true, true, true, false, true, true });
            break;

        case 13:
            setFloatParam(apvts, "oscMix", 0.28f);
            setFloatParam(apvts, "oscDetune", 0.9f);
            setFloatParam(apvts, "ntoFine", -0.03f);
            setFloatParam(apvts, "ntoShape", 0.38f);
            setFloatParam(apvts, "ntoSlope", -0.14f);
            setFloatParam(apvts, "ntoFmIndex", 0.04f);
            setBoolParam(apvts, "ntoSync", false);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", 0.0f);
            setFloatParam(apvts, "auxFine", -0.01f);
            setFloatParam(apvts, "auxShape", 0.34f);
            setFloatParam(apvts, "auxFmIndex", 0.04f);
            setChoiceParam(apvts, "clockRate", 0);
            setFloatParam(apvts, "clockSwing", 0.0f);
            setFloatParam(apvts, "filterBase", 340.0f);
            setFloatParam(apvts, "resonance", 1.08f);
            setFloatParam(apvts, "filterDrive", 1.2f);
            setFloatParam(apvts, "waveshaperDrive", 1.1f);
            setFloatParam(apvts, "waveshaperBias", -0.02f);
            setFloatParam(apvts, "waveshaperMix", 0.14f);
            setChoiceParam(apvts, "waveshaperMode", 0);
            setFloatParam(apvts, "aggroShaperDrive", 1.2f);
            setFloatParam(apvts, "aggroShaperBias", 0.0f);
            setFloatParam(apvts, "aggroShaperMix", 0.04f);
            setChoiceParam(apvts, "aggroShaperMode", 0);
            setFloatParam(apvts, "ring1Mix", 0.08f);
            setFloatParam(apvts, "ring2Mix", 0.05f);
            setFloatParam(apvts, "smooth1Rate", 0.06f);
            setFloatParam(apvts, "smooth2Rate", 0.035f);
            setFloatParam(apvts, "stepped1Rate", 0.08f);
            setFloatParam(apvts, "stepped2Rate", 0.12f);
            setBoolParam(apvts, "tempoSync", false);
            setFloatParam(apvts, "delayTime", 0.62f);
            setFloatParam(apvts, "delayFeedback", 0.58f);
            setFloatParam(apvts, "delayMix", 0.28f);
            setFloatParam(apvts, "seqLength", 8.0f);
            setChoiceParam(apvts, "seqMode", 1);
            setSequencerRows(apvts,
                             { -0.18f, -0.12f, -0.04f, 0.02f, 0.08f, 0.12f, 0.18f, 0.22f },
                             { -0.28f, -0.2f, -0.14f, -0.08f, 0.0f, 0.06f, 0.1f, 0.14f },
                             { true, false, false, true, false, false, true, false });
            break;

        case 14:
            setFloatParam(apvts, "oscMix", 0.52f);
            setFloatParam(apvts, "oscDetune", 9.2f);
            setFloatParam(apvts, "ntoFine", 0.09f);
            setFloatParam(apvts, "ntoShape", 0.78f);
            setFloatParam(apvts, "ntoSlope", 0.22f);
            setFloatParam(apvts, "ntoFmIndex", 0.28f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", 7.0f);
            setFloatParam(apvts, "auxFine", 0.11f);
            setFloatParam(apvts, "auxShape", 0.68f);
            setFloatParam(apvts, "auxFmIndex", 0.32f);
            setChoiceParam(apvts, "clockRate", 3);
            setFloatParam(apvts, "clockSwing", 0.18f);
            setFloatParam(apvts, "filterBase", 1280.0f);
            setFloatParam(apvts, "resonance", 1.18f);
            setFloatParam(apvts, "filterDrive", 2.6f);
            setFloatParam(apvts, "waveshaperDrive", 3.8f);
            setFloatParam(apvts, "waveshaperBias", 0.12f);
            setFloatParam(apvts, "waveshaperMix", 0.58f);
            setChoiceParam(apvts, "waveshaperMode", 1);
            setFloatParam(apvts, "aggroShaperDrive", 6.8f);
            setFloatParam(apvts, "aggroShaperBias", 0.2f);
            setFloatParam(apvts, "aggroShaperMix", 0.46f);
            setChoiceParam(apvts, "aggroShaperMode", 2);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqRate", 0.86f);
            setFloatParam(apvts, "seqSpread", 0.52f);
            setFloatParam(apvts, "seqLength", 8.0f);
            setChoiceParam(apvts, "seqMode", 2);
            setFloatParam(apvts, "delayTime", 0.31f);
            setFloatParam(apvts, "delayFeedback", 0.44f);
            setFloatParam(apvts, "delayMix", 0.24f);
            setSequencerRows(apvts,
                             { -0.52f, 0.28f, 0.74f, -0.18f, 0.46f, -0.34f, 0.88f, 0.1f },
                             { 0.42f, -0.52f, 0.16f, 0.36f, -0.24f, 0.58f, -0.18f, 0.32f },
                             { true, true, false, true, true, false, true, true });
            break;

        case 15:
            setFloatParam(apvts, "oscMix", 0.44f);
            setFloatParam(apvts, "oscDetune", 4.2f);
            setFloatParam(apvts, "ntoFine", -0.08f);
            setFloatParam(apvts, "ntoShape", 0.58f);
            setFloatParam(apvts, "ntoSlope", -0.12f);
            setFloatParam(apvts, "ntoFmIndex", 0.12f);
            setBoolParam(apvts, "ntoSync", false);
            setChoiceParam(apvts, "auxOscMode", 0);
            setFloatParam(apvts, "auxTune", -7.0f);
            setFloatParam(apvts, "auxFine", -0.04f);
            setFloatParam(apvts, "auxShape", 0.42f);
            setFloatParam(apvts, "auxFmIndex", 0.1f);
            setChoiceParam(apvts, "clockRate", 1);
            setFloatParam(apvts, "clockSwing", 0.08f);
            setFloatParam(apvts, "filterBase", 920.0f);
            setFloatParam(apvts, "resonance", 0.84f);
            setFloatParam(apvts, "filterDrive", 1.55f);
            setFloatParam(apvts, "waveshaperDrive", 1.9f);
            setFloatParam(apvts, "waveshaperBias", -0.04f);
            setFloatParam(apvts, "waveshaperMix", 0.3f);
            setChoiceParam(apvts, "waveshaperMode", 0);
            setFloatParam(apvts, "aggroShaperDrive", 3.6f);
            setFloatParam(apvts, "aggroShaperBias", 0.08f);
            setFloatParam(apvts, "aggroShaperMix", 0.16f);
            setChoiceParam(apvts, "aggroShaperMode", 0);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqRate", 0.68f);
            setFloatParam(apvts, "seqSpread", 0.38f);
            setFloatParam(apvts, "seqLength", 6.0f);
            setChoiceParam(apvts, "seqMode", 1);
            setFloatParam(apvts, "delayTime", 0.26f);
            setFloatParam(apvts, "delayFeedback", 0.34f);
            setFloatParam(apvts, "delayMix", 0.16f);
            setSequencerRows(apvts,
                             { -0.08f, 0.12f, 0.36f, 0.54f, 0.26f, -0.04f, 0.18f, 0.42f },
                             { 0.14f, -0.18f, 0.1f, -0.22f, 0.18f, -0.12f, 0.08f, -0.16f },
                             { true, true, false, true, false, true, true, false });
            break;

        case 16:
            setFloatParam(apvts, "oscMix", 0.48f);
            setFloatParam(apvts, "oscDetune", 4.2f);
            setFloatParam(apvts, "ntoFine", 0.06f);
            setFloatParam(apvts, "ntoShape", 0.62f);
            setFloatParam(apvts, "ntoSlope", 0.06f);
            setFloatParam(apvts, "ntoFmIndex", 0.16f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 4);
            setFloatParam(apvts, "auxTune", 12.0f);
            setFloatParam(apvts, "auxFine", 0.04f);
            setFloatParam(apvts, "auxShape", 0.48f);
            setFloatParam(apvts, "auxFmIndex", 0.18f);
            setChoiceParam(apvts, "clockRate", 2);
            setFloatParam(apvts, "clockSwing", 0.1f);
            setFloatParam(apvts, "filterBase", 1640.0f);
            setFloatParam(apvts, "resonance", 0.92f);
            setFloatParam(apvts, "filterDrive", 1.9f);
            setFloatParam(apvts, "waveshaperDrive", 2.6f);
            setFloatParam(apvts, "waveshaperBias", 0.08f);
            setFloatParam(apvts, "waveshaperMix", 0.42f);
            setChoiceParam(apvts, "waveshaperMode", 0);
            setFloatParam(apvts, "aggroShaperDrive", 4.8f);
            setFloatParam(apvts, "aggroShaperBias", 0.14f);
            setFloatParam(apvts, "aggroShaperMix", 0.24f);
            setChoiceParam(apvts, "aggroShaperMode", 0);
            setBoolParam(apvts, "tempoSync", false);
            setFloatParam(apvts, "seqRate", 0.52f);
            setFloatParam(apvts, "seqSpread", 0.32f);
            setFloatParam(apvts, "seqLength", 8.0f);
            setChoiceParam(apvts, "seqMode", 0);
            setFloatParam(apvts, "delayTime", 0.22f);
            setFloatParam(apvts, "delayFeedback", 0.26f);
            setFloatParam(apvts, "delayMix", 0.18f);
            setSequencerRows(apvts,
                             { 0.0f, 0.16f, 0.32f, 0.48f, 0.26f, 0.08f, -0.06f, 0.14f },
                             { -0.12f, 0.18f, -0.08f, 0.24f, -0.14f, 0.16f, -0.1f, 0.2f },
                             { true, false, true, false, true, true, false, true });
            break;

        case 0:
        default:
            setFloatParam(apvts, "oscMix", 0.45f);
            setFloatParam(apvts, "oscDetune", 7.0f);
            setFloatParam(apvts, "ntoFine", 0.0f);
            setFloatParam(apvts, "ntoShape", 0.42f);
            setFloatParam(apvts, "ntoSlope", 0.0f);
            setFloatParam(apvts, "ntoFmIndex", 0.18f);
            setBoolParam(apvts, "ntoSync", true);
            setChoiceParam(apvts, "auxOscMode", 0);
            setFloatParam(apvts, "auxTune", 0.0f);
            setFloatParam(apvts, "auxFine", 0.0f);
            setFloatParam(apvts, "auxShape", 0.38f);
            setFloatParam(apvts, "auxFmIndex", 0.18f);
            setFloatParam(apvts, "filterBase", 950.0f);
            setFloatParam(apvts, "resonance", 0.78f);
            setFloatParam(apvts, "filterDrive", 1.65f);
            setFloatParam(apvts, "waveshaperDrive", 2.4f);
            setFloatParam(apvts, "waveshaperBias", 0.0f);
            setFloatParam(apvts, "waveshaperMix", 0.55f);
            setChoiceParam(apvts, "waveshaperMode", 0);
            setFloatParam(apvts, "aggroShaperDrive", 4.8f);
            setFloatParam(apvts, "aggroShaperBias", 0.1f);
            setFloatParam(apvts, "aggroShaperMix", 0.38f);
            setChoiceParam(apvts, "aggroShaperMode", 0);
            setBoolParam(apvts, "tempoSync", true);
            setFloatParam(apvts, "seqLength", 8.0f);
            setChoiceParam(apvts, "seqMode", 0);
            setSequencerRows(apvts,
                             { 0.0f, 0.2f, 0.34f, 0.12f, 0.5f, 0.28f, 0.62f, 0.18f },
                             { -0.08f, 0.04f, 0.16f, -0.18f, 0.12f, -0.06f, 0.2f, -0.14f },
                             { true, false, true, false, true, true, false, true });
            break;
    }
}
