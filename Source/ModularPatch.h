#pragma once

#include <JuceHeader.h>

enum class PatchSource : int
{
    fg1,
    fg1Inv,
    fg1Eor,
    fg1Eof,
    fg1Eoc,
    fg2,
    fg2Inv,
    fg2Eor,
    fg2Eof,
    fg2Eoc,
    fg3,
    fg3Inv,
    fg3Eor,
    fg3Eof,
    fg3Eoc,
    fg4,
    fg4Inv,
    fg4Eor,
    fg4Eof,
    fg4Eoc,
    smooth1,
    smooth2,
    stepped1,
    stepped2,
    slew,
    comparator,
    sampleHold,
    logicOr,
    logicXor,
    clock,
    clockDiv2,
    clockDiv4,
    burst,
    noise,
    oscA,
    oscB,
    subOsc,
    preFilter,
    filterOut,
    ring1,
    ring2,
    waveshaper,
    seqPitch,
    seqGate,
    seqStep,
    seqRowB,
    seqClockOut,
    seqEoc,
    delayOut,
    velocity,
    keytrack,
    countBase,
    count = static_cast<int>(countBase) * 2
};

enum class PatchDestination : int
{
    oscPitch,
    oscShape,
    oscFm,
    ampLevel,
    filterCutoff,
    filterResonance,
    filterPing,
    filterDrive,
    waveshaperDrive,
    waveshaperBias,
    waveshaperMix,
    ring1Mix,
    ring2Mix,
    ring1Input,
    ring2Input,
    smooth1Rate,
    smooth2Rate,
    stepped1Rate,
    stepped2Rate,
    seqRate,
    seqSpread,
    seqReset,
    seqDirection,
    seqLength,
    delayTime,
    delayFeedback,
    delayMix,
    fg1Trigger,
    fg1Rise,
    fg1Fall,
    fg1Break,
    fg2Trigger,
    fg2Rise,
    fg2Fall,
    fg2Break,
    fg3Trigger,
    fg3Rise,
    fg3Fall,
    fg3Break,
    fg4Trigger,
    fg4Rise,
    fg4Fall,
    fg4Break,
    countBase,
    count = static_cast<int>(countBase) * 2
};

struct PatchCable
{
    PatchSource source = PatchSource::fg1;
    PatchDestination destination = PatchDestination::oscPitch;
    float amount = 0.5f;
    juce::Colour colour = juce::Colour(0xfff3a65a);
};

struct DspPatchCable
{
    uint16_t sourceIndex = 0;
    uint16_t destinationIndex = 0;
    uint16_t mergedDestinationIndex = 0;
    float amount = 0.0f;
    bool secondaryDestination = false;
};

inline constexpr int patchSourcePrimaryCount = static_cast<int>(PatchSource::countBase);
inline constexpr int patchSourceCount = static_cast<int>(PatchSource::count);
inline constexpr int patchDestinationPrimaryCount = static_cast<int>(PatchDestination::countBase);
inline constexpr int patchDestinationCount = static_cast<int>(PatchDestination::count);

inline bool isSecondaryPatchSource(PatchSource source)
{
    return static_cast<int>(source) >= patchSourcePrimaryCount;
}

inline bool isSecondaryPatchDestination(PatchDestination destination)
{
    return static_cast<int>(destination) >= patchDestinationPrimaryCount;
}

inline PatchSource getBasePatchSource(PatchSource source)
{
    const auto index = static_cast<int>(source);
    return static_cast<PatchSource>(index >= patchSourcePrimaryCount ? index - patchSourcePrimaryCount : index);
}

inline PatchDestination getBasePatchDestination(PatchDestination destination)
{
    const auto index = static_cast<int>(destination);
    return static_cast<PatchDestination>(index >= patchDestinationPrimaryCount ? index - patchDestinationPrimaryCount : index);
}

inline PatchSource getSecondaryPatchSource(PatchSource source)
{
    return static_cast<PatchSource>(static_cast<int>(getBasePatchSource(source)) + patchSourcePrimaryCount);
}

inline PatchDestination getSecondaryPatchDestination(PatchDestination destination)
{
    return static_cast<PatchDestination>(static_cast<int>(getBasePatchDestination(destination)) + patchDestinationPrimaryCount);
}

inline DspPatchCable compilePatchCable(const PatchCable& cable)
{
    DspPatchCable compiled;
    compiled.sourceIndex = static_cast<uint16_t>(static_cast<int>(cable.source));
    compiled.destinationIndex = static_cast<uint16_t>(static_cast<int>(cable.destination));
    compiled.mergedDestinationIndex = static_cast<uint16_t>(static_cast<int>(getBasePatchDestination(cable.destination)));
    compiled.amount = cable.amount;
    compiled.secondaryDestination = isSecondaryPatchDestination(cable.destination);
    return compiled;
}

inline juce::String getPatchSourceName(PatchSource source)
{
    if (isSecondaryPatchSource(source))
        return getPatchSourceName(getBasePatchSource(source)) + " II";

    switch (source)
    {
        case PatchSource::fg1: return "FG1";
        case PatchSource::fg1Inv: return "FG1 INV";
        case PatchSource::fg1Eor: return "FG1 EOR";
        case PatchSource::fg1Eof: return "FG1 EOF";
        case PatchSource::fg1Eoc: return "FG1 EOC";
        case PatchSource::fg2: return "FG2";
        case PatchSource::fg2Inv: return "FG2 INV";
        case PatchSource::fg2Eor: return "FG2 EOR";
        case PatchSource::fg2Eof: return "FG2 EOF";
        case PatchSource::fg2Eoc: return "FG2 EOC";
        case PatchSource::fg3: return "FG3";
        case PatchSource::fg3Inv: return "FG3 INV";
        case PatchSource::fg3Eor: return "FG3 EOR";
        case PatchSource::fg3Eof: return "FG3 EOF";
        case PatchSource::fg3Eoc: return "FG3 EOC";
        case PatchSource::fg4: return "FG4";
        case PatchSource::fg4Inv: return "FG4 INV";
        case PatchSource::fg4Eor: return "FG4 EOR";
        case PatchSource::fg4Eof: return "FG4 EOF";
        case PatchSource::fg4Eoc: return "FG4 EOC";
        case PatchSource::smooth1: return "SMOOTH 1";
        case PatchSource::smooth2: return "SMOOTH 2";
        case PatchSource::stepped1: return "STEPPED 1";
        case PatchSource::stepped2: return "STEPPED 2";
        case PatchSource::slew: return "SLEW";
        case PatchSource::comparator: return "COMPARE";
        case PatchSource::sampleHold: return "S&H";
        case PatchSource::logicOr: return "LOGIC OR";
        case PatchSource::logicXor: return "LOGIC XOR";
        case PatchSource::clock: return "CLOCK";
        case PatchSource::clockDiv2: return "CLOCK /2";
        case PatchSource::clockDiv4: return "CLOCK /4";
        case PatchSource::burst: return "BURST";
        case PatchSource::noise: return "NOISE";
        case PatchSource::oscA: return "NTO VAR";
        case PatchSource::oscB: return "OSC B";
        case PatchSource::subOsc: return "SUB";
        case PatchSource::preFilter: return "PRE VCF";
        case PatchSource::filterOut: return "VCF OUT";
        case PatchSource::ring1: return "RING 1";
        case PatchSource::ring2: return "RING 2";
        case PatchSource::waveshaper: return "SHAPER";
        case PatchSource::seqPitch: return "SEQ PITCH";
        case PatchSource::seqGate: return "SEQ GATE";
        case PatchSource::seqStep: return "SEQ STEP";
        case PatchSource::seqRowB: return "SEQ ROW B";
        case PatchSource::seqClockOut: return "SEQ CLOCK";
        case PatchSource::seqEoc: return "SEQ EOC";
        case PatchSource::delayOut: return "DELAY OUT";
        case PatchSource::velocity: return "VELOCITY";
        case PatchSource::keytrack: return "KEYTRACK";
        case PatchSource::countBase:
        case PatchSource::count: break;
    }

    return {};
}

inline juce::String getPatchDestinationName(PatchDestination destination)
{
    if (isSecondaryPatchDestination(destination))
        return getPatchDestinationName(getBasePatchDestination(destination)) + " II";

    switch (destination)
    {
        case PatchDestination::oscPitch: return "OSC PITCH";
        case PatchDestination::oscShape: return "OSC SHAPE";
        case PatchDestination::oscFm: return "OSC FM";
        case PatchDestination::ampLevel: return "AMP";
        case PatchDestination::filterCutoff: return "VCF CUTOFF";
        case PatchDestination::filterResonance: return "VCF Q";
        case PatchDestination::filterPing: return "VCF PING";
        case PatchDestination::filterDrive: return "VCF DRIVE";
        case PatchDestination::waveshaperDrive: return "SHAPER DRIVE";
        case PatchDestination::waveshaperBias: return "SHAPER BIAS";
        case PatchDestination::waveshaperMix: return "SHAPER MIX";
        case PatchDestination::ring1Mix: return "RING 1 MIX";
        case PatchDestination::ring2Mix: return "RING 2 MIX";
        case PatchDestination::ring1Input: return "RING 1 IN";
        case PatchDestination::ring2Input: return "RING 2 IN";
        case PatchDestination::smooth1Rate: return "SMOOTH 1 RATE";
        case PatchDestination::smooth2Rate: return "SMOOTH 2 RATE";
        case PatchDestination::stepped1Rate: return "STEPPED 1 RATE";
        case PatchDestination::stepped2Rate: return "STEPPED 2 RATE";
        case PatchDestination::seqRate: return "SEQ RATE";
        case PatchDestination::seqSpread: return "SEQ SPREAD";
        case PatchDestination::seqReset: return "SEQ RESET";
        case PatchDestination::seqDirection: return "SEQ DIR";
        case PatchDestination::seqLength: return "SEQ LENGTH";
        case PatchDestination::delayTime: return "DELAY TIME";
        case PatchDestination::delayFeedback: return "DELAY FEEDBACK";
        case PatchDestination::delayMix: return "DELAY MIX";
        case PatchDestination::fg1Trigger: return "FG1 TRIG";
        case PatchDestination::fg1Rise: return "FG1 RISE";
        case PatchDestination::fg1Fall: return "FG1 FALL";
        case PatchDestination::fg1Break: return "FG1 BREAK";
        case PatchDestination::fg2Trigger: return "FG2 TRIG";
        case PatchDestination::fg2Rise: return "FG2 RISE";
        case PatchDestination::fg2Fall: return "FG2 FALL";
        case PatchDestination::fg2Break: return "FG2 BREAK";
        case PatchDestination::fg3Trigger: return "FG3 TRIG";
        case PatchDestination::fg3Rise: return "FG3 RISE";
        case PatchDestination::fg3Fall: return "FG3 FALL";
        case PatchDestination::fg3Break: return "FG3 BREAK";
        case PatchDestination::fg4Trigger: return "FG4 TRIG";
        case PatchDestination::fg4Rise: return "FG4 RISE";
        case PatchDestination::fg4Fall: return "FG4 FALL";
        case PatchDestination::fg4Break: return "FG4 BREAK";
        case PatchDestination::countBase:
        case PatchDestination::count: break;
    }

    return {};
}

class SharedPatchState
{
public:
    std::vector<PatchCable> getPatches() const
    {
        const juce::ScopedLock lock(guard);
        return patches;
    }

    std::shared_ptr<const std::vector<DspPatchCable>> getCompiledPatchesSnapshot() const noexcept
    {
        return std::atomic_load(&compiledPatchesSnapshot);
    }

    void setPatches(std::vector<PatchCable> newPatches)
    {
        std::vector<DspPatchCable> compiled;
        compiled.reserve(newPatches.size());
        for (const auto& patch : newPatches)
            compiled.push_back(compilePatchCable(patch));

        const juce::ScopedLock lock(guard);
        patches = std::move(newPatches);
        std::atomic_store(&compiledPatchesSnapshot, std::make_shared<const std::vector<DspPatchCable>>(std::move(compiled)));
    }

private:
    mutable juce::CriticalSection guard;
    std::vector<PatchCable> patches;
    std::shared_ptr<const std::vector<DspPatchCable>> compiledPatchesSnapshot { std::make_shared<const std::vector<DspPatchCable>>() };
};

class SharedVisualState
{
public:
    void decay(float amount = 0.88f) noexcept
    {
        for (auto& value : sourceLevels)
            value.store(value.load(std::memory_order_relaxed) * amount, std::memory_order_relaxed);

        for (auto& value : destinationLevels)
            value.store(value.load(std::memory_order_relaxed) * amount, std::memory_order_relaxed);

        for (auto& value : generatorLevels)
            value.store(value.load(std::memory_order_relaxed) * amount, std::memory_order_relaxed);

        for (auto& value : generatorRise)
            value.store(value.load(std::memory_order_relaxed) * amount, std::memory_order_relaxed);

        for (auto& value : generatorFall)
            value.store(value.load(std::memory_order_relaxed) * amount, std::memory_order_relaxed);

        for (auto& value : generatorEndPulse)
            value.store(value.load(std::memory_order_relaxed) * amount, std::memory_order_relaxed);
    }

    void reset() noexcept
    {
        for (auto& value : sourceLevels)
            value.store(0.0f, std::memory_order_relaxed);

        for (auto& value : destinationLevels)
            value.store(0.0f, std::memory_order_relaxed);

        for (auto& value : generatorLevels)
            value.store(0.0f, std::memory_order_relaxed);

        for (auto& value : generatorRise)
            value.store(0.0f, std::memory_order_relaxed);

        for (auto& value : generatorFall)
            value.store(0.0f, std::memory_order_relaxed);

        for (auto& value : generatorEndPulse)
            value.store(0.0f, std::memory_order_relaxed);
    }

    std::array<std::atomic<float>, patchSourceCount> sourceLevels {};
    std::array<std::atomic<float>, patchDestinationCount> destinationLevels {};
    std::array<std::atomic<float>, 4> generatorLevels {};
    std::array<std::atomic<float>, 4> generatorRise {};
    std::array<std::atomic<float>, 4> generatorFall {};
    std::array<std::atomic<float>, 4> generatorEndPulse {};
};

class SharedTransportState
{
public:
    std::atomic<float> bpm { 120.0f };
    std::atomic<float> ppqPosition { 0.0f };
    std::atomic<bool> isPlaying { false };
};
