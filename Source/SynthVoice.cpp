#include "SynthVoice.h"

namespace
{
constexpr std::array<float, 15> noteDivisionsBeats {
    0.0625f, 0.0833333f, 0.125f, 0.1666667f, 0.25f,
    0.3333333f, 0.5f, 0.6666667f, 0.75f, 1.0f,
    1.5f, 2.0f, 3.0f, 4.0f, 8.0f
};

constexpr std::array<float, 6> clockPulsesPerBeat {
    1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f
};

float sanitizeSample(float value, float fallback = 0.0f) noexcept
{
    return std::isfinite(value) ? juce::jlimit(-1.0f, 1.0f, value) : fallback;
}

float sanitizeControl(float value, float fallback = 0.0f, float minimum = -8.0f, float maximum = 8.0f) noexcept
{
    return std::isfinite(value) ? juce::jlimit(minimum, maximum, value) : fallback;
}

float rateFromCv(float baseRate, float cv)
{
    return juce::jlimit(0.02f, 40.0f, baseRate * std::pow(2.0f, juce::jlimit(-3.0f, 3.0f, cv * 2.0f)));
}

PatchSource fgNormalSource(int index) { return static_cast<PatchSource>(index * 5); }
PatchSource fgInvSource(int index) { return static_cast<PatchSource>(index * 5 + 1); }
PatchSource fgEorSource(int index) { return static_cast<PatchSource>(index * 5 + 2); }
PatchSource fgEofSource(int index) { return static_cast<PatchSource>(index * 5 + 3); }
PatchSource fgEocSource(int index) { return static_cast<PatchSource>(index * 5 + 4); }
PatchDestination fgTriggerDestination(int index) { return static_cast<PatchDestination>(static_cast<int>(PatchDestination::fg1Trigger) + index * 4); }
PatchDestination fgRiseDestination(int index) { return static_cast<PatchDestination>(static_cast<int>(PatchDestination::fg1Rise) + index * 4); }
PatchDestination fgFallDestination(int index) { return static_cast<PatchDestination>(static_cast<int>(PatchDestination::fg1Fall) + index * 4); }
PatchDestination fgBreakDestination(int index) { return static_cast<PatchDestination>(static_cast<int>(PatchDestination::fg1Break) + index * 4); }

bool isPulseLikeSource(PatchSource source)
{
    switch (getBasePatchSource(source))
    {
        case PatchSource::fg1Eor:
        case PatchSource::fg1Eof:
        case PatchSource::fg1Eoc:
        case PatchSource::fg2Eor:
        case PatchSource::fg2Eof:
        case PatchSource::fg2Eoc:
        case PatchSource::fg3Eor:
        case PatchSource::fg3Eof:
        case PatchSource::fg3Eoc:
        case PatchSource::fg4Eor:
        case PatchSource::fg4Eof:
        case PatchSource::fg4Eoc:
        case PatchSource::logicOr:
        case PatchSource::logicXor:
        case PatchSource::clock:
        case PatchSource::clockDiv2:
        case PatchSource::clockDiv4:
        case PatchSource::burst:
        case PatchSource::seqGate:
        case PatchSource::seqClockOut:
        case PatchSource::seqEoc:
            return true;

        default:
            return false;
    }
}
}

void SynthVoice::SmoothGenerator::prepare(double sampleRateToUse, int seedOffset) noexcept
{
    sampleRate = sampleRateToUse;
    random.setSeedRandomly();
    random.combineSeed(seedOffset * 77);
    reset();
}

void SynthVoice::SmoothGenerator::reset() noexcept
{
    phase = 0.0;
    current = random.nextFloat() * 2.0f - 1.0f;
    target = current;
}

float SynthVoice::SmoothGenerator::process(float rateHz, float slewAmount) noexcept
{
    phase += rateHz / sampleRate;
    if (phase >= 1.0)
    {
        phase -= 1.0;
        target = random.nextFloat() * 2.0f - 1.0f;
    }

    const auto coeff = std::exp(-1.0f / static_cast<float>(juce::jmax(1.0, sampleRate * juce::jmap(slewAmount, 0.02f, 0.6f))));
    current = target + (current - target) * coeff;
    return current;
}

void SynthVoice::SteppedGenerator::prepare(double sampleRateToUse, int seedOffset) noexcept
{
    sampleRate = sampleRateToUse;
    random.setSeedRandomly();
    random.combineSeed(seedOffset * 131);
    reset();
}

void SynthVoice::SteppedGenerator::reset() noexcept
{
    phase = 0.0;
    current = random.nextFloat() * 2.0f - 1.0f;
}

float SynthVoice::SteppedGenerator::process(float rateHz) noexcept
{
    phase += rateHz / sampleRate;
    if (phase >= 1.0)
    {
        phase -= 1.0;
        current = random.nextFloat() * 2.0f - 1.0f;
    }

    return current;
}

void SynthVoice::prepare(const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;
    visualDecimationCounter = 0;
    random.setSeedRandomly();
    ampEnvelope.setSampleRate(sampleRate);
    delayBuffer.assign(static_cast<size_t>(juce::jmax(2048.0, sampleRate * 2.5)), 0.0f);
    delayWritePosition = 0;
    delayState = 0.0f;

    for (int i = 0; i < static_cast<int>(generators.size()); ++i)
        generators[static_cast<size_t>(i)].prepare(sampleRate);

    for (int i = 0; i < static_cast<int>(smoothGenerators.size()); ++i)
        smoothGenerators[static_cast<size_t>(i)].prepare(sampleRate, i + 1);

    for (int i = 0; i < static_cast<int>(steppedGenerators.size()); ++i)
        steppedGenerators[static_cast<size_t>(i)].prepare(sampleRate, i + 5);
}

void SynthVoice::bindParameters(const ParameterMap& parameterPointers)
{
    for (size_t i = 0; i < parameterPointers.size(); ++i)
        parameters[i] = parameterPointers[i];
}

void SynthVoice::setPatchState(SharedPatchState* newPatchState) noexcept
{
    patchState = newPatchState;
}

void SynthVoice::setVisualState(SharedVisualState* newVisualState) noexcept
{
    visualState = newVisualState;
}

void SynthVoice::setTransportState(SharedTransportState* newTransportState) noexcept
{
    transportState = newTransportState;
}

bool SynthVoice::canPlaySound(juce::SynthesiserSound* sound)
{
    return dynamic_cast<SynthSound*>(sound) != nullptr;
}

void SynthVoice::startNote(int midiNoteNumber, float velocity, juce::SynthesiserSound*, int)
{
    baseFrequencyHz = static_cast<float>(juce::MidiMessage::getMidiNoteInHertz(midiNoteNumber));
    noteVelocity = velocity;
    keytrackValue = juce::jmap(static_cast<float>(midiNoteNumber), 24.0f, 96.0f, -1.0f, 1.0f);
    phaseA = 0.0f;
    phaseB = 0.0f;
    subPhase = 0.0f;
    lastOscBSample = 0.0f;
    slewValue = 0.0f;
    sampleHoldValue = 0.0f;
    previousLogicOr = 0.0f;
    clockPhase = 0.0;
    clockCount = 0;
    clockPulseSamples = 0;
    clockDiv2Samples = 0;
    clockDiv4Samples = 0;
    burstPulseSamples = 0;
    burstStepsRemaining = 0;
    burstIntervalSamples = 0;
    burstCountdownSamples = 0;
    seqPhase = 0.0;
    seqIndex = 0;
    seqTravelDirection = 1;
    seqGateSamples = 0;
    seqClockPulseSamples = 0;
    seqEocPulseSamples = 0;
    previousSeqResetInput = 0.0f;
    delayWritePosition = 0;
    delayState = 0.0f;
    noiseState = 0.0f;
    lp = 0.0f;
    bp = 0.0f;
    pingEnergy = 0.0f;
    previousFilterOutput = 0.0f;
    sourceValues.fill(0.0f);
    lastSourceValues.fill(0.0f);
    previousTriggerInputs.fill(0.0f);
    visualDecimationCounter = 0;
    generatorOutputs = {};

    ampParameters.attack = getParameter(ampAttack, 0.01f);
    ampParameters.decay = 0.02f;
    ampParameters.sustain = 1.0f;
    ampParameters.release = getParameter(ampRelease, 0.5f);
    ampEnvelope.setParameters(ampParameters);
    ampEnvelope.noteOn();

    for (int i = 0; i < static_cast<int>(generators.size()); ++i)
    {
        generators[static_cast<size_t>(i)].setSettings(loadGeneratorSettings(i));
        generators[static_cast<size_t>(i)].noteOn(velocity);
    }

    for (auto& generator : smoothGenerators)
        generator.reset();

    for (auto& generator : steppedGenerators)
        generator.reset();

    updateSourceValue(PatchSource::velocity, noteVelocity * 2.0f - 1.0f);
    updateSourceValue(PatchSource::keytrack, keytrackValue);

    if (transportState != nullptr)
    {
        const auto bpm = juce::jlimit(20.0f, 300.0f, transportState->bpm.load(std::memory_order_relaxed));
        const auto ppq = transportState->ppqPosition.load(std::memory_order_relaxed);
        const auto rateIndex = juce::jlimit(0, static_cast<int>(clockPulsesPerBeat.size()) - 1, static_cast<int>(std::lround(getParameter(clockRate, 3.0f))));
        const auto pulsesPerBeat = clockPulsesPerBeat[static_cast<size_t>(rateIndex)];
        const auto pulsePosition = ppq * pulsesPerBeat;
        clockCount = static_cast<int>(std::floor(pulsePosition));
        clockPhase = pulsePosition - std::floor(pulsePosition);
        burstIntervalSamples = static_cast<int>(juce::jmax(2.0, sampleRate * 0.0075 * (120.0 / bpm)));
    }
}

void SynthVoice::stopNote(float, bool allowTailOff)
{
    ampParameters.release = getParameter(ampRelease, 0.5f);
    ampEnvelope.setParameters(ampParameters);
    ampEnvelope.noteOff();

    for (auto& generator : generators)
        generator.noteOff();

    if (! allowTailOff)
    {
        ampEnvelope.reset();
        clearCurrentNote();
    }
}

void SynthVoice::pitchWheelMoved(int) {}
void SynthVoice::controllerMoved(int, int) {}

void SynthVoice::renderNextBlock(juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples)
{
    if (! isVoiceActive())
        return;

    const auto gain = juce::Decibels::decibelsToGain(getParameter(masterGain, -9.0f));
    static const auto emptyCables = std::make_shared<const std::vector<DspPatchCable>>();
    const auto cableSnapshot = patchState != nullptr ? patchState->getCompiledPatchesSnapshot() : emptyCables;
    const auto& cables = *cableSnapshot;
    const auto detuneSemitones = getParameter(oscDetune, 7.0f);
    const auto fineSemitones = getParameter(ntoFine, 0.0f);
    const auto oscMixBase = getParameter(oscMix, 0.45f);
    const auto ntoShapeBase = getParameter(ntoShape, 0.42f);
    const auto ntoSlopeBase = getParameter(ntoSlope, 0.0f);
    const auto ntoFmBase = getParameter(ntoFmIndex, 0.18f);
    const auto ntoSyncEnabled = getParameter(ntoSync, 0.0f) > 0.5f;
    const auto ring1Base = getParameter(ring1Mix, 0.2f);
    const auto ring2Base = getParameter(ring2Mix, 0.18f);
    const auto smooth1BaseRate = getParameter(smooth1Rate, 0.35f);
    const auto smooth1BaseSlew = getParameter(smooth1Slew, 0.3f);
    const auto smooth2BaseRate = getParameter(smooth2Rate, 0.75f);
    const auto smooth2BaseSlew = getParameter(smooth2Slew, 0.22f);
    const auto stepped1BaseRate = getParameter(stepped1Rate, 2.0f);
    const auto stepped2BaseRate = getParameter(stepped2Rate, 5.0f);
    const auto seqLengthBase = juce::jlimit(1, 8, static_cast<int>(std::lround(getParameter(seqLength, 8.0f))));
    const auto seqModeBase = juce::jlimit(0, 2, static_cast<int>(std::lround(getParameter(seqMode, 0.0f))));
    const auto noiseMixBase = getParameter(noiseMix, 0.0f);
    const auto clockRateIndex = juce::jlimit(0, static_cast<int>(clockPulsesPerBeat.size()) - 1, static_cast<int>(std::lround(getParameter(clockRate, 3.0f))));
    const auto clockSwingAmount = juce::jlimit(0.0f, 0.45f, getParameter(clockSwing, 0.0f));
    const auto tempoSyncEnabled = getParameter(tempoSync, 1.0f) > 0.5f;
    const auto blockBpm = transportState != nullptr ? juce::jlimit(20.0f, 300.0f, transportState->bpm.load(std::memory_order_relaxed)) : 120.0f;
    const auto blockBeatsPerSecond = blockBpm / 60.0f;
    const auto hasDelay = ! delayBuffer.empty();
    const auto delayBufferSize = static_cast<int>(delayBuffer.size());
    std::array<float, 8> seqRowAValues {};
    std::array<float, 8> seqRowBValues {};
    std::array<float, 8> seqGatePattern {};

    for (int i = 0; i < 8; ++i)
    {
        seqRowAValues[static_cast<size_t>(i)] = getParameter(static_cast<ParamIndex>(seqA1 + i), 0.0f);
        seqRowBValues[static_cast<size_t>(i)] = getParameter(static_cast<ParamIndex>(seqB1 + i), 0.0f);
        seqGatePattern[static_cast<size_t>(i)] = getParameter(static_cast<ParamIndex>(seqGate1 + i), 1.0f);
    }

    for (int i = 0; i < static_cast<int>(generators.size()); ++i)
        generators[static_cast<size_t>(i)].setSettings(loadGeneratorSettings(i));

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const auto mergedDestinations = buildMergedDestinationValues(cables);
        const auto rawDestinationValuesNeeded = visualState != nullptr && (((visualDecimationCounter + 1) & 63) == 0);
        const std::array<float, patchDestinationCount>* rawDestinationPtr = nullptr;
        std::array<float, patchDestinationCount> rawDestinationValues;
        if (rawDestinationValuesNeeded)
        {
            rawDestinationValues = buildRawDestinationValues(cables);
            rawDestinationPtr = &rawDestinationValues;
        }
        const auto bpm = blockBpm;
        const auto pulsesPerBeat = clockPulsesPerBeat[static_cast<size_t>(clockRateIndex)];
        const auto secondsPerPulse = 60.0 / (bpm * pulsesPerBeat);
        const auto swingScale = (clockCount & 1) == 0 ? (1.0 - clockSwingAmount * 0.5) : (1.0 + clockSwingAmount);
        clockPhase += 1.0 / juce::jmax(1.0, sampleRate * secondsPerPulse * swingScale);
        if (clockPhase >= 1.0)
        {
            clockPhase -= 1.0;
            ++clockCount;
            clockPulseSamples = 10;
            if ((clockCount & 1) == 0)
                clockDiv2Samples = 10;
            if ((clockCount & 3) == 0)
                clockDiv4Samples = 10;
            burstStepsRemaining = 3;
            burstPulseSamples = 10;
            burstCountdownSamples = burstIntervalSamples;
        }

        if (burstStepsRemaining > 0)
        {
            if (burstCountdownSamples <= 0)
            {
                --burstStepsRemaining;
                if (burstStepsRemaining > 0)
                {
                    burstPulseSamples = 8;
                    burstCountdownSamples = burstIntervalSamples;
                }
            }
            else
            {
                --burstCountdownSamples;
            }
        }

        updateSourceValue(PatchSource::clock, clockPulseSamples > 0 ? 1.0f : 0.0f);
        updateSourceValue(PatchSource::clockDiv2, clockDiv2Samples > 0 ? 1.0f : 0.0f);
        updateSourceValue(PatchSource::clockDiv4, clockDiv4Samples > 0 ? 1.0f : 0.0f);
        updateSourceValue(PatchSource::burst, burstPulseSamples > 0 ? 1.0f : 0.0f);
        if (clockPulseSamples > 0) --clockPulseSamples;
        if (clockDiv2Samples > 0) --clockDiv2Samples;
        if (clockDiv4Samples > 0) --clockDiv4Samples;
        if (burstPulseSamples > 0) --burstPulseSamples;

        for (int i = 0; i < static_cast<int>(generators.size()); ++i)
        {
            const auto triggerValue = mergedDestinations[static_cast<size_t>(getBasePatchDestination(fgTriggerDestination(i)))];
            if (triggerValue > 0.2f && previousTriggerInputs[static_cast<size_t>(i)] <= 0.2f)
                generators[static_cast<size_t>(i)].trigger(juce::jlimit(0.1f, 1.5f, triggerValue));
            previousTriggerInputs[static_cast<size_t>(i)] = triggerValue;

            FunctionGenerator::Modulation modulation;
            modulation.riseCv = mergedDestinations[static_cast<size_t>(getBasePatchDestination(fgRiseDestination(i)))];
            modulation.fallCv = mergedDestinations[static_cast<size_t>(getBasePatchDestination(fgFallDestination(i)))];
            modulation.breakpointCv = mergedDestinations[static_cast<size_t>(getBasePatchDestination(fgBreakDestination(i)))] * 0.25f;

            generatorOutputs[static_cast<size_t>(i)] = generators[static_cast<size_t>(i)].processSample(modulation);

            updateSourceValue(fgNormalSource(i), generatorOutputs[static_cast<size_t>(i)].normal);
            updateSourceValue(fgInvSource(i), generatorOutputs[static_cast<size_t>(i)].inverted);
            updateSourceValue(fgEorSource(i), generatorOutputs[static_cast<size_t>(i)].endOfRiseTrigger);
            updateSourceValue(fgEofSource(i), generatorOutputs[static_cast<size_t>(i)].endOfFallTrigger);
            updateSourceValue(fgEocSource(i), generatorOutputs[static_cast<size_t>(i)].endOfCycleTrigger);
        }

        const auto smooth1RateCv = mergedDestinations[static_cast<size_t>(PatchDestination::smooth1Rate)];
        const auto smooth2RateCv = mergedDestinations[static_cast<size_t>(PatchDestination::smooth2Rate)];
        const auto stepped1RateCv = mergedDestinations[static_cast<size_t>(PatchDestination::stepped1Rate)];
        const auto stepped2RateCv = mergedDestinations[static_cast<size_t>(PatchDestination::stepped2Rate)];
        const auto seqRateCv = mergedDestinations[static_cast<size_t>(PatchDestination::seqRate)];
        const auto seqSpreadCv = mergedDestinations[static_cast<size_t>(PatchDestination::seqSpread)];
        const auto seqResetCv = mergedDestinations[static_cast<size_t>(PatchDestination::seqReset)];
        const auto seqDirectionCv = mergedDestinations[static_cast<size_t>(PatchDestination::seqDirection)];
        const auto seqLengthCv = mergedDestinations[static_cast<size_t>(PatchDestination::seqLength)];
        const auto syncRate = [tempoSyncEnabled, blockBeatsPerSecond](float freeRateHz) noexcept
        {
            if (! tempoSyncEnabled)
                return freeRateHz;

            const auto targetDuration = 1.0f / juce::jmax(0.02f, freeRateHz);
            auto bestDivision = noteDivisionsBeats.front();
            auto bestDistance = std::abs(bestDivision / blockBeatsPerSecond - targetDuration);

            for (const auto division : noteDivisionsBeats)
            {
                const auto duration = division / blockBeatsPerSecond;
                const auto distance = std::abs(duration - targetDuration);
                if (distance < bestDistance)
                {
                    bestDistance = distance;
                    bestDivision = division;
                }
            }

            return blockBeatsPerSecond / bestDivision;
        };

        const auto smooth1 = smoothGenerators[0].process(syncRate(rateFromCv(smooth1BaseRate, smooth1RateCv)),
                                                         smooth1BaseSlew);
        const auto smooth2 = smoothGenerators[1].process(syncRate(rateFromCv(smooth2BaseRate, smooth2RateCv)),
                                                         smooth2BaseSlew);
        const auto stepped1 = steppedGenerators[0].process(syncRate(rateFromCv(stepped1BaseRate, stepped1RateCv)));
        const auto stepped2 = steppedGenerators[1].process(syncRate(rateFromCv(stepped2BaseRate, stepped2RateCv)));
        const auto seqLengthValue = juce::jlimit(1, 8, static_cast<int>(std::lround(static_cast<float>(seqLengthBase) + seqLengthCv * 3.0f)));
        const auto seqResetTrigger = seqResetCv > 0.4f && previousSeqResetInput <= 0.4f;
        previousSeqResetInput = seqResetCv;
        if (seqResetTrigger)
        {
            seqIndex = 0;
            seqTravelDirection = 1;
            seqGateSamples = 6;
            seqClockPulseSamples = 10;
        }

        const auto seqRateHz = syncRate(rateFromCv(getParameter(seqRate, 0.4f), seqRateCv));
        seqPhase += seqRateHz / sampleRate;
        if (seqPhase >= 1.0)
        {
            seqPhase -= 1.0;
            const auto forcedDirection = seqDirectionCv > 0.2f ? 1 : (seqDirectionCv < -0.2f ? -1 : 0);
            if (seqModeBase == 2)
            {
                seqIndex = random.nextInt(seqLengthValue);
                if (seqIndex == 0)
                    seqEocPulseSamples = 10;
            }
            else if (seqModeBase == 1)
            {
                auto direction = forcedDirection != 0 ? forcedDirection : seqTravelDirection;
                auto nextIndex = seqIndex + direction;
                if (nextIndex >= seqLengthValue || nextIndex < 0)
                {
                    seqTravelDirection = -direction;
                    direction = seqTravelDirection;
                    nextIndex = juce::jlimit(0, seqLengthValue - 1, seqIndex + direction);
                    seqEocPulseSamples = 10;
                }
                seqIndex = nextIndex;
            }
            else
            {
                const auto direction = forcedDirection != 0 ? forcedDirection : 1;
                auto nextIndex = seqIndex + direction;
                if (nextIndex >= seqLengthValue)
                {
                    nextIndex = 0;
                    seqEocPulseSamples = 10;
                }
                else if (nextIndex < 0)
                {
                    nextIndex = seqLengthValue - 1;
                    seqEocPulseSamples = 10;
                }
                seqIndex = nextIndex;
            }

            if (seqGatePattern[static_cast<size_t>(seqIndex)] > 0.5f)
                seqGateSamples = 24;
            seqClockPulseSamples = 10;
        }
        const auto seqSpreadAmount = juce::jlimit(0.0f, 1.0f, getParameter(SynthVoice::seqSpread, 0.28f) + seqSpreadCv * 0.25f);
        const auto seqPitch = seqRowAValues[static_cast<size_t>(seqIndex)] * seqSpreadAmount;
        const auto seqRowB = seqRowBValues[static_cast<size_t>(seqIndex)];
        const auto seqGate = seqGateSamples > 0 ? 1.0f : 0.0f;
        if (seqGateSamples > 0)
            --seqGateSamples;
        const auto seqClock = seqClockPulseSamples > 0 ? 1.0f : 0.0f;
        const auto seqEoc = seqEocPulseSamples > 0 ? 1.0f : 0.0f;
        if (seqClockPulseSamples > 0)
            --seqClockPulseSamples;
        if (seqEocPulseSamples > 0)
            --seqEocPulseSamples;
        const auto seqStep = juce::jmap(static_cast<float>(seqIndex), 0.0f, static_cast<float>(juce::jmax(1, seqLengthValue - 1)), -1.0f, 1.0f);

        updateSourceValue(PatchSource::smooth1, smooth1);
        updateSourceValue(PatchSource::smooth2, smooth2);
        updateSourceValue(PatchSource::stepped1, stepped1);
        updateSourceValue(PatchSource::stepped2, stepped2);
        updateSourceValue(PatchSource::seqPitch, seqPitch);
        updateSourceValue(PatchSource::seqGate, seqGate);
        updateSourceValue(PatchSource::seqStep, seqStep);
        updateSourceValue(PatchSource::seqRowB, seqRowB);
        updateSourceValue(PatchSource::seqClockOut, seqClock);
        updateSourceValue(PatchSource::seqEoc, seqEoc);

        const auto pitchCv = sanitizeControl(mergedDestinations[static_cast<size_t>(PatchDestination::oscPitch)] + generatorOutputs[1].normal * 0.18f + seqPitch, 0.0f, -4.0f, 4.0f);
        const auto shapeCv = sanitizeControl(mergedDestinations[static_cast<size_t>(PatchDestination::oscShape)] + generatorOutputs[3].normal * 0.25f, 0.0f, -2.0f, 2.0f);
        const auto harmonic = juce::jlimit(0.0f, 1.0f, ntoShapeBase + shapeCv * 0.5f);
        const auto slope = juce::jlimit(-1.0f, 1.0f, ntoSlopeBase + generatorOutputs[2].normal * 0.18f);
        const auto fmIndex = juce::jlimit(0.0f, 1.0f, ntoFmBase + smooth2 * 0.08f);
        const auto auxMode = juce::jlimit(0, 4, static_cast<int>(std::lround(getParameter(auxOscMode, 0.0f))));
        const auto auxTuneSemitones = getParameter(auxTune, 0.0f);
        const auto auxFineSemitones = getParameter(auxFine, 0.0f);
        const auto auxShapeBase = getParameter(auxShape, 0.38f);
        const auto auxFmBase = getParameter(auxFmIndex, 0.18f);
        const auto freqA = baseFrequencyHz * std::pow(2.0f, pitchCv + fineSemitones / 12.0f);
        const auto freqB = auxMode == 4
                               ? baseFrequencyHz * std::pow(2.0f, pitchCv + (auxTuneSemitones + auxFineSemitones) / 12.0f)
                               : baseFrequencyHz * std::pow(2.0f, (pitchCv + detuneSemitones / 12.0f) * 0.5f);
        const auto noiseTarget = random.nextFloat() * 2.0f - 1.0f;
        noiseState += (noiseTarget - noiseState) * 0.08f;
        updateSourceValue(PatchSource::noise, noiseState);

        const auto waveMix = juce::jlimit(0.0f, 1.0f, oscMixBase + smooth1 * 0.05f);
        bool masterWrapped = false;
        bool slaveWrapped = false;
        const auto oscFmCv = sanitizeControl(mergedDestinations[static_cast<size_t>(PatchDestination::oscFm)], 0.0f, -3.0f, 3.0f);
        const auto oscA = renderOscillator(freqA, shapeCv, slope, harmonic, fmIndex, 0.0f, waveMix, lastOscBSample + oscFmCv * 0.85f, false, masterWrapped);
        const auto auxShapeCv = auxMode == 4 ? (shapeCv * 0.42f + mergedDestinations[static_cast<size_t>(PatchDestination::oscShape)] * 0.18f) : shapeCv;
        const auto auxHarmonic = auxMode == 4 ? juce::jlimit(0.0f, 1.0f, auxShapeBase + auxShapeCv * 0.55f) : juce::jlimit(0.0f, 1.0f, harmonic * 0.7f);
        const auto auxFm = auxMode == 4 ? juce::jlimit(0.0f, 1.0f, auxFmBase + smooth1 * 0.05f) : 0.0f;
        const auto oscBRaw = renderOscillator(freqB,
                                              auxMode == 4 ? auxShapeCv : -shapeCv * 0.4f,
                                              auxMode == 4 ? slope * 0.18f : -slope * 0.35f,
                                              auxHarmonic,
                                              auxFm,
                                              0.31f,
                                              auxMode == 4 ? 0.52f : 1.0f - waveMix,
                                              auxMode == 4 ? (oscA + oscFmCv * 0.75f) : oscA,
                                              ntoSyncEnabled && masterWrapped,
                                              slaveWrapped);
        const auto oscB = auxMode == 4 ? oscBRaw : renderAuxOscillator(oscBRaw, shapeCv, harmonic, noiseMixBase);
        lastOscBSample = oscB;
        updateSourceValue(PatchSource::oscA, oscA);
        updateSourceValue(PatchSource::oscB, oscB);

        // Utilities are normal patch sources, built from the NTO variable output and trigger network.
        const auto logicOr = juce::jmax(juce::jmax(generatorOutputs[0].endOfCycleTrigger, generatorOutputs[1].endOfCycleTrigger),
                                        juce::jmax(generatorOutputs[2].endOfCycleTrigger, generatorOutputs[3].endOfCycleTrigger));
        const auto activePulseCount = (generatorOutputs[0].endOfCycleTrigger > 0.5f ? 1 : 0)
                                    + (generatorOutputs[1].endOfCycleTrigger > 0.5f ? 1 : 0)
                                    + (generatorOutputs[2].endOfCycleTrigger > 0.5f ? 1 : 0)
                                    + (generatorOutputs[3].endOfCycleTrigger > 0.5f ? 1 : 0);
        const auto logicXor = (activePulseCount & 1) != 0 ? 1.0f : 0.0f;
        const auto comparator = oscA >= 0.0f ? 1.0f : -1.0f;
        const auto slewCoeff = std::exp(-1.0f / static_cast<float>(juce::jmax(1.0, sampleRate * 0.006)));
        slewValue = oscA + (slewValue - oscA) * slewCoeff;
        if (logicOr > 0.5f && previousLogicOr <= 0.5f)
            sampleHoldValue = oscA;
        previousLogicOr = logicOr;

        updateSourceValue(PatchSource::slew, slewValue);
        updateSourceValue(PatchSource::comparator, comparator);
        updateSourceValue(PatchSource::sampleHold, sampleHoldValue);
        updateSourceValue(PatchSource::logicOr, logicOr);
        updateSourceValue(PatchSource::logicXor, logicXor);

        subPhase += (freqA * 0.5f) / static_cast<float>(sampleRate);
        while (subPhase >= 1.0f)
            subPhase -= 1.0f;
        const auto sub = std::sin(juce::MathConstants<float>::twoPi * subPhase);
        updateSourceValue(PatchSource::subOsc, sub);

        const auto ring1InputCv = sanitizeControl(mergedDestinations[static_cast<size_t>(PatchDestination::ring1Input)], 0.0f, -2.0f, 2.0f);
        const auto ring2InputCv = sanitizeControl(mergedDestinations[static_cast<size_t>(PatchDestination::ring2Input)], 0.0f, -2.0f, 2.0f);
        const auto ring1 = sanitizeSample(std::tanh((oscA + ring1InputCv * 0.85f) * oscB * 1.6f));
        const auto ring2 = sanitizeSample(std::tanh((oscB + ring2InputCv * 0.85f) * (sub + ring2InputCv * 0.35f) * 1.8f));
        updateSourceValue(PatchSource::ring1, ring1);
        updateSourceValue(PatchSource::ring2, ring2);

        const auto ring1Amt = juce::jlimit(0.0f, 1.0f, ring1Base + mergedDestinations[static_cast<size_t>(PatchDestination::ring1Mix)] * 0.5f);
        const auto ring2Amt = juce::jlimit(0.0f, 1.0f, ring2Base + mergedDestinations[static_cast<size_t>(PatchDestination::ring2Mix)] * 0.5f);
        const auto dry = (oscA * 0.55f) + (oscB * 0.35f);
        const auto preShape = sanitizeSample(dry + ring1 * ring1Amt + ring2 * ring2Amt);
        updateSourceValue(PatchSource::preFilter, preShape);
        const auto shaped = processSergeWaveshaper(preShape,
                                                   mergedDestinations[static_cast<size_t>(PatchDestination::waveshaperDrive)] + smooth2 * 0.12f,
                                                   mergedDestinations[static_cast<size_t>(PatchDestination::waveshaperBias)] + stepped2 * 0.08f,
                                                   mergedDestinations[static_cast<size_t>(PatchDestination::waveshaperMix)] + generatorOutputs[3].normal * 0.18f);
        const auto aggroShaped = processAggroWaveshaper(shaped,
                                                        mergedDestinations[static_cast<size_t>(PatchDestination::waveshaperDrive)] * 0.55f + oscA * 0.18f + ring2 * 0.1f,
                                                        mergedDestinations[static_cast<size_t>(PatchDestination::waveshaperBias)] * 0.35f + comparator * 0.16f,
                                                        mergedDestinations[static_cast<size_t>(PatchDestination::waveshaperMix)] * 0.3f + stepped1 * 0.09f);
        updateSourceValue(PatchSource::waveshaper, aggroShaped);

        const auto filtered = processSergeFilter(aggroShaped,
                                                 mergedDestinations[static_cast<size_t>(PatchDestination::filterCutoff)] + generatorOutputs[2].normal * 0.2f,
                                                 mergedDestinations[static_cast<size_t>(PatchDestination::filterResonance)] + stepped1 * 0.08f,
                                                 mergedDestinations[static_cast<size_t>(PatchDestination::filterPing)] + generatorOutputs[0].endOfCycleTrigger * 0.35f + stepped2 * 0.05f,
                                                 mergedDestinations[static_cast<size_t>(PatchDestination::filterDrive)]);
        updateSourceValue(PatchSource::filterOut, filtered);

        const auto ampCv = juce::jlimit(0.0f, 1.5f, 0.25f + mergedDestinations[static_cast<size_t>(PatchDestination::ampLevel)] + generatorOutputs[0].normal);
        auto value = sanitizeSample(filtered * ampEnvelope.getNextSample() * ampCv * gain);
        if (hasDelay)
        {
            const auto delayTimeCv = mergedDestinations[static_cast<size_t>(PatchDestination::delayTime)];
            const auto delayFeedbackCv = mergedDestinations[static_cast<size_t>(PatchDestination::delayFeedback)];
            const auto delayMixCv = mergedDestinations[static_cast<size_t>(PatchDestination::delayMix)];
            const auto delaySeconds = juce::jlimit(0.01f, 1.5f, getParameter(delayTime, 0.28f) * std::pow(2.0f, juce::jlimit(-2.0f, 2.0f, delayTimeCv * 1.5f)));
            const auto delaySamples = juce::jlimit(1, delayBufferSize - 1, static_cast<int>(delaySeconds * sampleRate));
            const auto readIndex = (delayWritePosition - delaySamples + delayBufferSize) % delayBufferSize;
            const auto delayed = delayBuffer[static_cast<size_t>(readIndex)];
            const auto feedback = juce::jlimit(0.0f, 0.96f, getParameter(delayFeedback, 0.32f) + delayFeedbackCv * 0.25f);
            const auto mix = juce::jlimit(0.0f, 1.0f, getParameter(delayMix, 0.18f) + delayMixCv * 0.35f);
            delayState += (delayed - delayState) * 0.18f;
            delayBuffer[static_cast<size_t>(delayWritePosition)] = sanitizeSample(value + delayState * feedback);
            delayWritePosition = (delayWritePosition + 1) % delayBufferSize;
            updateSourceValue(PatchSource::delayOut, delayState);
            value = sanitizeSample(juce::jmap(mix, value, delayState));
        }

        for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
            outputBuffer.addSample(channel, startSample + sample, value);

        if (visualState != nullptr && (((++visualDecimationCounter) & 63) == 0))
            pushVisualFrame(rawDestinationPtr);
        lastSourceValues = sourceValues;
    }

    if (! ampEnvelope.isActive() && ! areGeneratorsActive())
        clearCurrentNote();
}

float SynthVoice::getParameter(ParamIndex index, float fallback) const noexcept
{
    if (const auto* parameter = parameters[static_cast<size_t>(index)])
        return parameter->load();

    return fallback;
}

FunctionGenerator::Settings SynthVoice::loadGeneratorSettings(int generatorIndex) const noexcept
{
    const auto baseIndex = fg1Rise + generatorIndex * 7;

    FunctionGenerator::Settings settings;
    settings.riseMs = getParameter(static_cast<ParamIndex>(baseIndex), 120.0f);
    settings.fallMs = getParameter(static_cast<ParamIndex>(baseIndex + 1), 180.0f);
    settings.breakpoint = getParameter(static_cast<ParamIndex>(baseIndex + 2), 0.75f);
    settings.riseCurve = getParameter(static_cast<ParamIndex>(baseIndex + 3), 0.0f);
    settings.fallCurve = getParameter(static_cast<ParamIndex>(baseIndex + 4), 0.0f);
    settings.depth = getParameter(static_cast<ParamIndex>(baseIndex + 5), 1.0f);
    settings.cycle = getParameter(static_cast<ParamIndex>(baseIndex + 6), 0.0f) > 0.5f;

    if (getParameter(tempoSync, 1.0f) > 0.5f)
    {
        settings.riseMs = syncTimeMsToTempo(settings.riseMs);
        settings.fallMs = syncTimeMsToTempo(settings.fallMs);
    }

    return settings;
}

std::array<float, patchDestinationPrimaryCount> SynthVoice::buildMergedDestinationValues(const std::vector<DspPatchCable>& cables) const noexcept
{
    std::array<float, patchDestinationPrimaryCount> destinations {};

    for (const auto& cable : cables)
    {
        const auto sourceIndex = static_cast<size_t>(cable.sourceIndex);
        const auto destinationIndex = static_cast<size_t>(cable.mergedDestinationIndex);
        if (sourceIndex >= lastSourceValues.size() || destinationIndex >= destinations.size())
            continue;

        const auto sourceValue = lastSourceValues[sourceIndex] * cable.amount;
        if (cable.secondaryDestination)
            destinations[destinationIndex] += std::tanh(sourceValue * 1.35f) * 0.85f;
        else
            destinations[destinationIndex] += sourceValue;
    }

    return destinations;
}

std::array<float, patchDestinationCount> SynthVoice::buildRawDestinationValues(const std::vector<DspPatchCable>& cables) const noexcept
{
    std::array<float, patchDestinationCount> destinations {};

    for (const auto& cable : cables)
    {
        const auto sourceIndex = static_cast<size_t>(cable.sourceIndex);
        const auto destinationIndex = static_cast<size_t>(cable.destinationIndex);
        if (sourceIndex < lastSourceValues.size() && destinationIndex < destinations.size())
            destinations[destinationIndex] += lastSourceValues[sourceIndex] * cable.amount;
    }

    return destinations;
}

float SynthVoice::transformSecondarySourceValue(PatchSource source, float value) const noexcept
{
    if (isPulseLikeSource(source))
        return value > 0.2f ? 1.0f : 0.0f;

    const auto shaped = std::tanh(value * 1.7f);
    const auto base = getBasePatchSource(source);

    switch (base)
    {
        case PatchSource::noise:
        case PatchSource::oscA:
        case PatchSource::oscB:
        case PatchSource::subOsc:
        case PatchSource::preFilter:
        case PatchSource::filterOut:
        case PatchSource::ring1:
        case PatchSource::ring2:
        case PatchSource::waveshaper:
            return juce::jlimit(-1.0f, 1.0f, shaped * 0.75f + std::sin(value * juce::MathConstants<float>::pi) * 0.35f);

        default:
            return juce::jlimit(-1.0f, 1.0f, shaped);
    }
}

void SynthVoice::updateSourceValue(PatchSource source, float value) noexcept
{
    const auto index = static_cast<size_t>(source);
    sourceValues[index] = value;

    if (! isSecondaryPatchSource(source))
    {
        const auto secondaryIndex = index + static_cast<size_t>(patchSourcePrimaryCount);
        sourceValues[secondaryIndex] = transformSecondarySourceValue(source, value);
    }
}

float SynthVoice::renderOscillator(float frequencyHz, float shapeMod, float slope, float harmonic, float fmAmount, float phaseOffset, float waveMix, float modulationSample, bool hardSync, bool& wrapped) noexcept
{
    auto& phase = phaseOffset == 0.0f ? phaseA : phaseB;
    wrapped = false;

    frequencyHz = std::isfinite(frequencyHz) ? juce::jlimit(1.0f, static_cast<float>(sampleRate) * 0.45f, frequencyHz) : 220.0f;
    modulationSample = sanitizeControl(modulationSample, 0.0f, -4.0f, 4.0f);
    fmAmount = juce::jlimit(0.0f, 1.0f, std::isfinite(fmAmount) ? fmAmount : 0.0f);

    if (hardSync)
        phase = 0.0f;

    const auto fmPhaseOffset = juce::jlimit(-0.9f, 2.0f, modulationSample * fmAmount * 0.22f);
    phase += (frequencyHz / static_cast<float>(sampleRate)) * juce::jlimit(0.02f, 3.0f, 1.0f + fmPhaseOffset);

    while (phase >= 1.0f)
    {
        phase -= 1.0f;
        wrapped = true;
    }
    while (phase < 0.0f)
        phase += 1.0f;

    const auto localPhase = std::fmod(phase + phaseOffset, 1.0f);
    const auto skew = juce::jlimit(0.02f, 0.98f, 0.5f + slope * 0.35f);
    const auto warpedPhase = localPhase < skew
                                 ? 0.5f * (localPhase / skew)
                                 : 0.5f + 0.5f * ((localPhase - skew) / (1.0f - skew));
    const auto sine = std::sin(juce::MathConstants<float>::twoPi * warpedPhase);
    const auto triangle = 4.0f * std::abs(warpedPhase - 0.5f) - 1.0f;
    const auto pulseWidth = juce::jlimit(0.08f, 0.92f, 0.5f + shapeMod * 0.35f + slope * 0.12f);
    const auto pulse = localPhase < pulseWidth ? 1.0f : -1.0f;
    const auto saw = warpedPhase * 2.0f - 1.0f;
    const auto second = std::sin(juce::MathConstants<float>::twoPi * (warpedPhase * 2.0f + modulationSample * fmAmount * 0.04f));
    const auto third = std::sin(juce::MathConstants<float>::twoPi * (warpedPhase * 3.0f - slope * 0.08f));
    const auto harmonicBlend = sine * (1.0f - harmonic)
                             + second * harmonic * 0.55f
                             + third * harmonic * harmonic * 0.25f;
    const auto variableCore = juce::jmap(waveMix, harmonicBlend, triangle);
    const auto ntoish = variableCore * (1.0f - std::abs(shapeMod) * 0.15f)
                      + pulse * shapeMod * 0.33f
                      + saw * harmonic * 0.28f;
    return sanitizeSample(std::tanh(ntoish * (1.15f + harmonic * 0.7f)));
}

float SynthVoice::renderAuxOscillator(float baseSample, float shapeMod, float harmonic, float noiseAmount) noexcept
{
    const auto mode = juce::jlimit(0, 4, static_cast<int>(std::lround(getParameter(auxOscMode, 0.0f))));
    const auto phase = phaseB;
    const auto localPhase = std::fmod(phase + 0.31f, 1.0f);
    const auto pulse = localPhase < juce::jlimit(0.08f, 0.92f, 0.5f + shapeMod * 0.28f) ? 1.0f : -1.0f;
    const auto saw = localPhase * 2.0f - 1.0f;
    const auto folded = std::sin(juce::MathConstants<float>::twoPi * localPhase * (1.0f + harmonic * 2.5f));
    const auto noise = std::tanh(noiseState * (1.4f + noiseAmount * 3.0f));

    switch (mode)
    {
        case 1: return sanitizeSample(std::tanh((pulse * 0.85f + saw * 0.25f) * 1.2f));
        case 2: return sanitizeSample(std::tanh((folded * 0.8f + saw * 0.35f) * (1.1f + harmonic)));
        case 3: return sanitizeSample(juce::jmap(noiseAmount, baseSample * 0.35f, noise));
        case 4:
        case 0:
        default: return sanitizeSample(baseSample);
    }
}

float SynthVoice::processSergeWaveshaper(float input, float driveCv, float biasCv, float mixCv) noexcept
{
    const auto drive = juce::jlimit(0.5f, 8.0f, getParameter(waveshaperDrive, 2.4f) * std::pow(2.0f, juce::jlimit(-2.0f, 2.0f, driveCv * 1.5f)));
    const auto bias = juce::jlimit(-1.0f, 1.0f, getParameter(waveshaperBias, 0.0f) + biasCv);
    const auto mix = juce::jlimit(0.0f, 1.0f, getParameter(waveshaperMix, 0.55f) + mixCv * 0.5f);
    const auto mode = juce::jlimit(0, 2, static_cast<int>(std::lround(getParameter(waveshaperMode, 0.0f))));

    const auto driven = input * drive + bias;
    const auto foldedA = std::sin(driven * (1.2f + std::abs(drive) * 0.12f));
    const auto foldedB = std::tanh(driven - std::sin(driven * 0.75f) * 1.1f);
    const auto softFold = std::tanh((foldedA * 0.7f + foldedB * 0.95f - bias * 0.25f) * 1.4f);
    const auto hardFold = juce::jlimit(-1.0f, 1.0f, std::asin(std::sin(driven * 1.9f)) * 0.82f + foldedB * 0.42f);
    const auto rectify = std::tanh((std::abs(driven) - 0.3f) * 1.8f) * juce::jmap(bias, 0.45f, 1.0f);

    float sergeish = softFold;
    if (mode == 1)
        sergeish = hardFold;
    else if (mode == 2)
        sergeish = rectify;

    return sanitizeSample(juce::jmap(mix, input, sergeish));
}

float SynthVoice::processAggroWaveshaper(float input, float driveCv, float biasCv, float mixCv) noexcept
{
    const auto drive = juce::jlimit(0.75f, 14.0f, getParameter(aggroShaperDrive, 4.8f) * std::pow(2.0f, juce::jlimit(-2.5f, 2.5f, driveCv * 1.7f)));
    const auto bias = juce::jlimit(-1.0f, 1.0f, getParameter(aggroShaperBias, 0.1f) + biasCv);
    const auto mix = juce::jlimit(0.0f, 1.0f, getParameter(aggroShaperMix, 0.38f) + mixCv * 0.45f);
    const auto mode = juce::jlimit(0, 2, static_cast<int>(std::lround(getParameter(aggroShaperMode, 0.0f))));

    const auto driven = input * drive + bias;
    const auto folded = std::asin(std::sin(driven * (2.6f + drive * 0.08f))) * 0.92f;
    const auto diode = std::tanh((std::abs(driven + bias * 0.45f) + driven * 0.55f - 0.18f) * 2.4f);
    const auto splat = std::tanh((folded + std::sin(driven * 5.2f) * 0.32f + juce::jlimit(-1.0f, 1.0f, driven) * 0.85f) * 1.9f);

    float aggressive = splat;
    if (mode == 1)
        aggressive = diode;
    else if (mode == 2)
        aggressive = juce::jlimit(-1.0f, 1.0f, folded * 0.58f + diode * 0.67f + splat * 0.42f);

    aggressive = std::tanh(aggressive * (1.2f + mix * 0.9f));
    return sanitizeSample(juce::jmap(mix, input, aggressive));
}

float SynthVoice::processSergeFilter(float input, float cutoffCv, float resonanceCv, float pingCv, float driveCv) noexcept
{
    if (! std::isfinite(lp) || ! std::isfinite(bp) || ! std::isfinite(pingEnergy) || ! std::isfinite(previousFilterOutput))
    {
        lp = 0.0f;
        bp = 0.0f;
        pingEnergy = 0.0f;
        previousFilterOutput = 0.0f;
    }

    const auto cutoffBase = getParameter(filterBase, 1200.0f);
    const auto resonanceBase = getParameter(resonance, 0.55f);
    const auto drive = juce::jlimit(0.35f, 4.5f, getParameter(filterDrive, 1.6f) + driveCv);
    const auto pingDecay = getParameter(filterPingDecay, 0.92f);

    if (pingCv > 0.05f)
        pingEnergy += juce::jlimit(0.0f, 1.0f, pingCv);

    pingEnergy = juce::jlimit(0.0f, 4.0f, pingEnergy * juce::jlimit(0.7f, 0.9995f, pingDecay));

    const auto cutoffHz = juce::jlimit(18.0f, 16000.0f, cutoffBase * std::pow(2.0f, juce::jlimit(-5.0f, 5.0f, cutoffCv * 3.0f)));
    const auto normalized = juce::jlimit(0.005f, 0.92f, 2.0f * std::sin(juce::MathConstants<float>::pi * cutoffHz / static_cast<float>(sampleRate)));
    const auto resonanceValue = juce::jlimit(0.05f, 1.95f, resonanceBase + resonanceCv);
    const auto driven = std::tanh((input + pingEnergy * 0.9f - bp * resonanceValue) * drive);

    lp += normalized * bp;
    const auto high = driven - lp - (resonanceValue * bp);
    bp += normalized * high;
    lp = sanitizeControl(lp, 0.0f, -6.0f, 6.0f);
    bp = sanitizeControl(bp, 0.0f, -6.0f, 6.0f);

    previousFilterOutput = sanitizeSample(std::tanh((lp + bp * 0.22f) * 1.4f));
    return previousFilterOutput;
}

bool SynthVoice::areGeneratorsActive() const noexcept
{
    for (const auto& generator : generators)
    {
        if (generator.isActive())
            return true;
    }

    return false;
}

void SynthVoice::pushVisualFrame(const std::array<float, patchDestinationCount>* rawDestinationValues) noexcept
{
    if (visualState == nullptr)
        return;

    constexpr float decay = 0.91f;

    for (size_t i = 0; i < sourceValues.size(); ++i)
    {
        const auto current = visualState->sourceLevels[i].load(std::memory_order_relaxed);
        const auto next = juce::jmax(current * decay, std::abs(sourceValues[i]));
        visualState->sourceLevels[i].store(next, std::memory_order_relaxed);
    }

    if (rawDestinationValues != nullptr)
    {
        for (size_t i = 0; i < rawDestinationValues->size(); ++i)
        {
            const auto current = visualState->destinationLevels[i].load(std::memory_order_relaxed);
            const auto next = juce::jmax(current * decay, std::abs((*rawDestinationValues)[i]));
            visualState->destinationLevels[i].store(next, std::memory_order_relaxed);
        }
    }

    for (size_t i = 0; i < generators.size(); ++i)
    {
        visualState->generatorLevels[i].store(juce::jmax(visualState->generatorLevels[i].load(std::memory_order_relaxed) * decay,
                                                         std::abs(generatorOutputs[i].normal)),
                                              std::memory_order_relaxed);
        visualState->generatorRise[i].store(juce::jmax(visualState->generatorRise[i].load(std::memory_order_relaxed) * decay,
                                                       generatorOutputs[i].rising ? 1.0f : 0.0f),
                                            std::memory_order_relaxed);
        visualState->generatorFall[i].store(juce::jmax(visualState->generatorFall[i].load(std::memory_order_relaxed) * decay,
                                                       generatorOutputs[i].falling ? 1.0f : 0.0f),
                                            std::memory_order_relaxed);
        const auto pulse = juce::jmax(generatorOutputs[i].endOfRiseTrigger, juce::jmax(generatorOutputs[i].endOfFallTrigger, generatorOutputs[i].endOfCycleTrigger));
        visualState->generatorEndPulse[i].store(juce::jmax(visualState->generatorEndPulse[i].load(std::memory_order_relaxed) * decay, pulse),
                                                std::memory_order_relaxed);
    }
}

float SynthVoice::syncRateToTempo(float freeRateHz) const noexcept
{
    if (getParameter(tempoSync, 1.0f) <= 0.5f)
        return freeRateHz;

    const auto bpm = transportState != nullptr ? juce::jlimit(20.0f, 300.0f, transportState->bpm.load(std::memory_order_relaxed)) : 120.0f;
    const auto beatsPerSecond = bpm / 60.0f;
    const auto targetDuration = 1.0f / juce::jmax(0.02f, freeRateHz);

    auto bestDivision = noteDivisionsBeats.front();
    auto bestDistance = std::abs(bestDivision / beatsPerSecond - targetDuration);

    for (const auto division : noteDivisionsBeats)
    {
        const auto duration = division / beatsPerSecond;
        const auto distance = std::abs(duration - targetDuration);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestDivision = division;
        }
    }

    return beatsPerSecond / bestDivision;
}

float SynthVoice::syncTimeMsToTempo(float freeTimeMs) const noexcept
{
    if (getParameter(tempoSync, 1.0f) <= 0.5f)
        return freeTimeMs;

    const auto bpm = transportState != nullptr ? juce::jlimit(20.0f, 300.0f, transportState->bpm.load(std::memory_order_relaxed)) : 120.0f;
    const auto beatMs = 60000.0f / bpm;

    auto bestDivision = noteDivisionsBeats.front();
    auto bestDistance = std::abs(bestDivision * beatMs - freeTimeMs);

    for (const auto division : noteDivisionsBeats)
    {
        const auto durationMs = division * beatMs;
        const auto distance = std::abs(durationMs - freeTimeMs);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestDivision = division;
        }
    }

    return bestDivision * beatMs;
}
