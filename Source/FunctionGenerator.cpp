#include "FunctionGenerator.h"

void FunctionGenerator::prepare(double sampleRateToUse) noexcept
{
    sampleRate = sampleRateToUse > 0.0 ? sampleRateToUse : 44100.0;
    reset();
}

void FunctionGenerator::reset(float startValue) noexcept
{
    currentValue = juce::jlimit(0.0f, 1.0f, startValue);
    targetPeak = 1.0f;
    cyclePeak = 1.0f;
    lastVelocity = 1.0f;
    stage = Stage::idle;
    endOfRiseSamplesRemaining = 0;
    endOfFallSamplesRemaining = 0;
    endOfCycleSamplesRemaining = 0;
}

void FunctionGenerator::setSettings(const Settings& newSettings) noexcept
{
    currentSettings = newSettings;
    currentSettings.riseMs = juce::jmax(0.5f, currentSettings.riseMs);
    currentSettings.fallMs = juce::jmax(0.5f, currentSettings.fallMs);
    currentSettings.breakpoint = juce::jlimit(0.001f, 1.0f, currentSettings.breakpoint);
    currentSettings.riseCurve = juce::jlimit(-1.0f, 1.0f, currentSettings.riseCurve);
    currentSettings.fallCurve = juce::jlimit(-1.0f, 1.0f, currentSettings.fallCurve);
    currentSettings.depth = juce::jlimit(-1.0f, 1.0f, currentSettings.depth);
}

void FunctionGenerator::noteOn(float velocity) noexcept
{
    lastVelocity = juce::jlimit(0.0f, 1.0f, velocity);
    cyclePeak = juce::jlimit(0.001f, 1.0f, currentSettings.breakpoint * juce::jmap(lastVelocity, 0.25f, 1.0f));
    trigger(lastVelocity);
}

void FunctionGenerator::noteOff() noexcept
{
    if (currentSettings.cycle)
        return;

    stage = Stage::fall;
}

void FunctionGenerator::trigger(float strength) noexcept
{
    const auto limitedStrength = juce::jlimit(0.0f, 1.5f, strength);
    targetPeak = juce::jlimit(0.001f, 1.0f, cyclePeak * juce::jmap(limitedStrength, 0.35f, 1.0f));
    stage = Stage::rise;
}

FunctionGenerator::OutputFrame FunctionGenerator::processSample(const Modulation& modulation) noexcept
{
    const auto dynamicRise = applyTimeMod(currentSettings.riseMs, modulation.riseCv);
    const auto dynamicFall = applyTimeMod(currentSettings.fallMs, modulation.fallCv);
    const auto dynamicBreakpoint = juce::jlimit(0.001f, 1.0f, currentSettings.breakpoint + modulation.breakpointCv);
    targetPeak = juce::jlimit(0.001f, 1.0f, dynamicBreakpoint * juce::jmap(lastVelocity, 0.25f, 1.0f));

    OutputFrame output;

    switch (stage)
    {
        case Stage::idle:
            break;

        case Stage::rise:
        {
            currentValue = advanceToward(currentValue, targetPeak, dynamicRise, currentSettings.riseCurve);

            if (std::abs(currentValue - targetPeak) < 0.0005f)
            {
                currentValue = targetPeak;
                stage = Stage::fall;
                endOfRiseSamplesRemaining = 8;
            }
            break;
        }

        case Stage::fall:
        {
            currentValue = advanceToward(currentValue, 0.0f, dynamicFall, currentSettings.fallCurve);

            if (std::abs(currentValue) < 0.0005f)
            {
                currentValue = 0.0f;
                endOfFallSamplesRemaining = 8;
                stage = currentSettings.cycle ? Stage::rise : Stage::idle;

                if (currentSettings.cycle)
                {
                    targetPeak = juce::jmax(0.001f, dynamicBreakpoint);
                    endOfCycleSamplesRemaining = 8;
                }
            }
            break;
        }
    }

    output.normal = getCurrentValue();
    output.inverted = -output.normal;
    output.endOfRiseTrigger = pulseValue(endOfRiseSamplesRemaining);
    output.endOfFallTrigger = pulseValue(endOfFallSamplesRemaining);
    output.endOfCycleTrigger = pulseValue(endOfCycleSamplesRemaining);
    output.rising = stage == Stage::rise;
    output.falling = stage == Stage::fall;
    return output;
}

bool FunctionGenerator::isActive() const noexcept
{
    return stage != Stage::idle || std::abs(currentValue) > 0.0001f;
}

float FunctionGenerator::advanceToward(float start, float target, float timeMs, float curve) const noexcept
{
    const auto coeff = timeMsToCoefficient(timeMs, curve);
    return target + (start - target) * coeff;
}

float FunctionGenerator::timeMsToCoefficient(float timeMs, float curve) const noexcept
{
    const auto shapedMs = timeMs * juce::jmap(curve, -1.0f, 1.0f, 0.35f, 2.5f);
    const auto samples = juce::jmax(1.0, shapedMs * 0.001 * sampleRate);
    return std::exp(-1.0f / static_cast<float>(samples));
}

float FunctionGenerator::applyTimeMod(float baseTimeMs, float cv) const noexcept
{
    const auto ratio = std::pow(2.0f, juce::jlimit(-2.5f, 2.5f, cv * 2.0f));
    return juce::jlimit(0.5f, 12000.0f, baseTimeMs * ratio);
}

float FunctionGenerator::pulseValue(int& samplesRemaining) noexcept
{
    if (samplesRemaining <= 0)
        return 0.0f;

    --samplesRemaining;
    return 1.0f;
}
