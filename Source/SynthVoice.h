#pragma once

#include <JuceHeader.h>
#include "FunctionGenerator.h"
#include "ModularPatch.h"

class SynthSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote(int) override { return true; }
    bool appliesToChannel(int) override { return true; }
};

class SynthVoice : public juce::SynthesiserVoice
{
public:
    static constexpr size_t numParameters = 98;
    using ParameterMap = std::array<std::atomic<float>*, numParameters>;

    void prepare(const juce::dsp::ProcessSpec& spec);
    void bindParameters(const ParameterMap& parameterPointers);
    void setPatchState(SharedPatchState* newPatchState) noexcept;
    void setVisualState(SharedVisualState* newVisualState) noexcept;
    void setTransportState(SharedTransportState* newTransportState) noexcept;

    bool canPlaySound(juce::SynthesiserSound* sound) override;
    void startNote(int midiNoteNumber, float velocity, juce::SynthesiserSound*, int currentPitchWheelPosition) override;
    void stopNote(float velocity, bool allowTailOff) override;
    void pitchWheelMoved(int newPitchWheelValue) override;
    void controllerMoved(int controllerNumber, int newControllerValue) override;
    void renderNextBlock(juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) override;

private:
    enum ParamIndex
    {
        ampAttack,
        ampRelease,
        masterGain,
        oscMix,
        oscDetune,
        ntoFine,
        ntoShape,
        ntoSlope,
        ntoFmIndex,
        ntoSync,
        noiseMix,
        auxOscMode,
        auxTune,
        auxFine,
        auxShape,
        auxFmIndex,
        clockRate,
        clockSwing,
        filterBase,
        resonance,
        filterDrive,
        filterPingDecay,
        waveshaperDrive,
        waveshaperBias,
        waveshaperMix,
        waveshaperMode,
        aggroShaperDrive,
        aggroShaperBias,
        aggroShaperMix,
        aggroShaperMode,
        tempoSync,
        ring1Mix,
        ring2Mix,
        smooth1Rate,
        smooth1Slew,
        smooth2Rate,
        smooth2Slew,
        stepped1Rate,
        stepped2Rate,
        seqRate,
        seqSpread,
        seqLength,
        seqMode,
        delayTime,
        delayFeedback,
        delayMix,
        seqA1,
        seqA2,
        seqA3,
        seqA4,
        seqA5,
        seqA6,
        seqA7,
        seqA8,
        seqB1,
        seqB2,
        seqB3,
        seqB4,
        seqB5,
        seqB6,
        seqB7,
        seqB8,
        seqGate1,
        seqGate2,
        seqGate3,
        seqGate4,
        seqGate5,
        seqGate6,
        seqGate7,
        seqGate8,
        fg1Rise,
        fg1Fall,
        fg1Break,
        fg1RiseCurve,
        fg1FallCurve,
        fg1Depth,
        fg1Cycle,
        fg2Rise,
        fg2Fall,
        fg2Break,
        fg2RiseCurve,
        fg2FallCurve,
        fg2Depth,
        fg2Cycle,
        fg3Rise,
        fg3Fall,
        fg3Break,
        fg3RiseCurve,
        fg3FallCurve,
        fg3Depth,
        fg3Cycle,
        fg4Rise,
        fg4Fall,
        fg4Break,
        fg4RiseCurve,
        fg4FallCurve,
        fg4Depth,
        fg4Cycle
    };

    struct SmoothGenerator
    {
        void prepare(double sampleRateToUse, int seedOffset) noexcept;
        void reset() noexcept;
        float process(float rateHz, float slewAmount) noexcept;

        double sampleRate = 44100.0;
        double phase = 0.0;
        float current = 0.0f;
        float target = 0.0f;
        juce::Random random;
    };

    struct SteppedGenerator
    {
        void prepare(double sampleRateToUse, int seedOffset) noexcept;
        void reset() noexcept;
        float process(float rateHz) noexcept;

        double sampleRate = 44100.0;
        double phase = 0.0;
        float current = 0.0f;
        juce::Random random;
    };

    float getParameter(ParamIndex index, float fallback = 0.0f) const noexcept;
    FunctionGenerator::Settings loadGeneratorSettings(int generatorIndex) const noexcept;
    float renderOscillator(float frequencyHz, float shapeMod, float slope, float harmonic, float fmAmount, float phaseOffset, float waveMix, float modulationSample, bool hardSync, bool& wrapped) noexcept;
    float renderAuxOscillator(float baseSample, float shapeMod, float harmonic, float noiseAmount) noexcept;
    float processSergeWaveshaper(float input, float driveCv, float biasCv, float mixCv) noexcept;
    float processAggroWaveshaper(float input, float driveCv, float biasCv, float mixCv) noexcept;
    float processSergeFilter(float input, float cutoffCv, float resonanceCv, float pingCv, float driveCv) noexcept;
    bool areGeneratorsActive() const noexcept;
    std::array<float, patchDestinationPrimaryCount> buildMergedDestinationValues(const std::vector<DspPatchCable>& cables) const noexcept;
    std::array<float, patchDestinationCount> buildRawDestinationValues(const std::vector<DspPatchCable>& cables) const noexcept;
    float transformSecondarySourceValue(PatchSource source, float value) const noexcept;
    void updateSourceValue(PatchSource source, float value) noexcept;
    void pushVisualFrame(const std::array<float, patchDestinationCount>* rawDestinationValues) noexcept;
    float syncRateToTempo(float freeRateHz) const noexcept;
    float syncTimeMsToTempo(float freeTimeMs) const noexcept;

    ParameterMap parameters {};
    SharedPatchState* patchState = nullptr;
    SharedVisualState* visualState = nullptr;
    SharedTransportState* transportState = nullptr;
    std::array<FunctionGenerator, 4> generators;
    std::array<FunctionGenerator::OutputFrame, 4> generatorOutputs {};
    std::array<float, patchSourceCount> sourceValues {};
    std::array<float, patchSourceCount> lastSourceValues {};
    std::array<float, 4> previousTriggerInputs {};
    int visualDecimationCounter = 0;
    std::array<SmoothGenerator, 2> smoothGenerators;
    std::array<SteppedGenerator, 2> steppedGenerators;
    std::vector<float> delayBuffer;

    double sampleRate = 44100.0;
    float baseFrequencyHz = 220.0f;
    float noteVelocity = 1.0f;
    float keytrackValue = 0.5f;
    float phaseA = 0.0f;
    float phaseB = 0.0f;
    float subPhase = 0.0f;
    float lastOscBSample = 0.0f;
    float slewValue = 0.0f;
    float sampleHoldValue = 0.0f;
    float previousLogicOr = 0.0f;
    double clockPhase = 0.0;
    int clockCount = 0;
    int clockPulseSamples = 0;
    int clockDiv2Samples = 0;
    int clockDiv4Samples = 0;
    int burstPulseSamples = 0;
    int burstStepsRemaining = 0;
    int burstIntervalSamples = 0;
    int burstCountdownSamples = 0;
    double seqPhase = 0.0;
    int seqIndex = 0;
    int seqTravelDirection = 1;
    int seqGateSamples = 0;
    int seqClockPulseSamples = 0;
    int seqEocPulseSamples = 0;
    float previousSeqResetInput = 0.0f;
    int delayWritePosition = 0;
    float delayState = 0.0f;
    float noiseState = 0.0f;
    float lp = 0.0f;
    float bp = 0.0f;
    float pingEnergy = 0.0f;
    float previousFilterOutput = 0.0f;
    juce::ADSR ampEnvelope;
    juce::ADSR::Parameters ampParameters;
    juce::Random random;
};
