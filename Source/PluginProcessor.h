#pragma once

#include <JuceHeader.h>
#include "ModularPatch.h"
#include "SynthVoice.h"

class VariableBreakpointSynthAudioProcessor : public juce::AudioProcessor
{
public:
    VariableBreakpointSynthAudioProcessor();
    ~VariableBreakpointSynthAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
   #endif

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }
    SharedPatchState& getPatchState() noexcept { return patchState; }
    SharedVisualState& getVisualState() noexcept { return visualState; }
    SharedTransportState& getTransportState() noexcept { return transportState; }
    std::vector<PatchCable> getPatchCables() const { return patchState.getPatches(); }
    void setPatchCables(std::vector<PatchCable> newPatches);
    juce::StringArray getPatchPresetNames() const;
    void loadPatchPreset(int presetIndex);
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    static std::vector<PatchCable> createDefaultPatchCables();
    static std::vector<PatchCable> createPercussivePatch();
    static std::vector<PatchCable> createChaoticPatch();
    static std::vector<PatchCable> createGlassPatch();
    static std::vector<PatchCable> createSelfCyclePatch();
    static std::vector<PatchCable> createKeyboardBassPatch();
    static std::vector<PatchCable> createKeyboardLeadPatch();
    static std::vector<PatchCable> createKeyboardPadPatch();
    static std::vector<PatchCable> createClockworkPulsePatch();
    static std::vector<PatchCable> createMetallicDronePatch();
    static std::vector<PatchCable> createBrokenRadioPatch();
    static std::vector<PatchCable> createBloomSequencePatch();
    static std::vector<PatchCable> createHyperKeysPatch();
    static std::vector<PatchCable> createRadigueDronePatch();
    static std::vector<PatchCable> createNodeConstellationPatch();
    static std::vector<PatchCable> createShadowMatrixPatch();
    static std::vector<PatchCable> createExpressiveMeshPatch();
    void applyPresetParameters(int presetIndex);

    juce::Synthesiser synth;
    juce::AudioProcessorValueTreeState apvts;
    SharedPatchState patchState;
    SharedVisualState visualState;
    SharedTransportState transportState;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VariableBreakpointSynthAudioProcessor)
};
