#pragma once

#include <JuceHeader.h>

class FunctionGenerator
{
public:
    struct Modulation
    {
        float riseCv = 0.0f;
        float fallCv = 0.0f;
        float breakpointCv = 0.0f;
    };

    struct OutputFrame
    {
        float normal = 0.0f;
        float inverted = 0.0f;
        float endOfRiseTrigger = 0.0f;
        float endOfFallTrigger = 0.0f;
        float endOfCycleTrigger = 0.0f;
        bool rising = false;
        bool falling = false;
    };

    struct Settings
    {
        float riseMs = 120.0f;
        float fallMs = 180.0f;
        float breakpoint = 0.75f;
        float riseCurve = 0.0f;
        float fallCurve = 0.0f;
        bool cycle = false;
        float depth = 1.0f;
    };

    void prepare(double sampleRateToUse) noexcept;
    void reset(float startValue = 0.0f) noexcept;
    void setSettings(const Settings& newSettings) noexcept;

    void noteOn(float velocity) noexcept;
    void noteOff() noexcept;
    void trigger(float strength = 1.0f) noexcept;

    OutputFrame processSample() noexcept { return processSample(Modulation {}); }
    OutputFrame processSample(const Modulation& modulation) noexcept;
    float getCurrentValue() const noexcept { return currentValue * currentSettings.depth; }
    bool isActive() const noexcept;

private:
    enum class Stage
    {
        idle,
        rise,
        fall
    };

    float advanceToward(float start, float target, float timeMs, float curve) const noexcept;
    float timeMsToCoefficient(float timeMs, float curve) const noexcept;
    float applyTimeMod(float baseTimeMs, float cv) const noexcept;
    float pulseValue(int& samplesRemaining) noexcept;

    double sampleRate = 44100.0;
    Settings currentSettings;
    Stage stage = Stage::idle;
    float currentValue = 0.0f;
    float targetPeak = 1.0f;
    float lastVelocity = 1.0f;
    float cyclePeak = 1.0f;
    int endOfRiseSamplesRemaining = 0;
    int endOfFallSamplesRemaining = 0;
    int endOfCycleSamplesRemaining = 0;
};
