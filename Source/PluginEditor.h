#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class FunctionGeneratorPanel : public juce::Component
{
public:
    FunctionGeneratorPanel(juce::AudioProcessorValueTreeState& stateToUse, SharedVisualState& visualStateToUse, int generatorIndex);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void configureSlider(juce::Slider& slider, const juce::String& labelText);

    juce::AudioProcessorValueTreeState& state;
    SharedVisualState& visualState;
    const int index;

    juce::Label title;
    juce::ToggleButton cycleButton { "Cycle" };
    juce::Slider riseSlider, fallSlider, breakSlider, riseCurveSlider, fallCurveSlider, depthSlider;
    juce::Label riseLabel, fallLabel, breakLabel, riseCurveLabel, fallCurveLabel, depthLabel;

    std::unique_ptr<SliderAttachment> riseAttachment, fallAttachment, breakAttachment, riseCurveAttachment, fallCurveAttachment, depthAttachment;
    std::unique_ptr<ButtonAttachment> cycleAttachment;
};

class PatchBayComponent : public juce::Component
{
public:
    struct Port
    {
        juce::String name;
        juce::Point<float> position;
        juce::Rectangle<float> labelBounds;
        juce::Justification labelJustification { juce::Justification::centredLeft };
        juce::Colour colour;
        bool isSource = true;
        bool isSecondary = false;
        int index = 0;
    };

    struct Section
    {
        juce::String name;
        juce::Rectangle<float> bounds;
        bool isSource = true;
    };

    std::function<void(const std::vector<PatchCable>&)> onChange;
    std::function<void(int)> onSelectionChanged;

    PatchBayComponent();

    void setCables(std::vector<PatchCable> newCables);
    void setVisualState(SharedVisualState* newVisualState) noexcept;
    void setSwapLanes(bool shouldSwap) noexcept;
    const std::vector<PatchCable>& getCables() const noexcept { return cables; }
    int getSelectedCableIndex() const noexcept { return selectedCableIndex; }
    float getSelectedCableAmount() const noexcept;
    juce::String getSelectedCableSourceName() const;
    juce::String getSelectedCableDestinationName() const;
    void setSelectedCableAmount(float newAmount);
    void removeSelectedCable();

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;

private:
    std::optional<Port> hitTestPort(juce::Point<float> position, bool sources) const;
    int hitTestCable(juce::Point<float> position) const;
    void rebuildPorts();
    void notifyChange();
    void notifySelection();

    std::vector<PatchCable> cables;
    std::vector<Port> sourcePorts;
    std::vector<Port> destinationPorts;
    std::vector<Section> sourceSections;
    std::vector<Section> destinationSections;
    std::optional<Port> dragSource;
    std::optional<Port> hoveredPort;
    juce::Point<float> dragPosition;
    int selectedCableIndex = -1;
    SharedVisualState* visualState = nullptr;
    bool swapLanes = false;
};

class VariableBreakpointSynthAudioProcessorEditor : public juce::AudioProcessorEditor,
                                                    private juce::Timer
{
public:
    explicit VariableBreakpointSynthAudioProcessorEditor(VariableBreakpointSynthAudioProcessor&);
    ~VariableBreakpointSynthAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    enum class ViewMode
    {
        patch,
        sequencer
    };

    enum class SynthSection
    {
        voice,
        aux,
        shape,
        motion,
        functionGenerators
    };

    void configureMainSlider(juce::Slider& slider, const juce::String& name);
    void syncPatchAmountFromSelection();
    void syncPatchSelectionLabels();
    void setViewMode(ViewMode newMode);
    void setSynthSection(SynthSection newSection);
    void styleViewButton(juce::TextButton& button);
    void timerCallback() override;

    VariableBreakpointSynthAudioProcessor& audioProcessor;
    ViewMode currentViewMode = ViewMode::patch;
    SynthSection currentSynthSection = SynthSection::voice;
    int activeGeneratorPanel = 0;

    juce::Label header;
    juce::TextButton synthViewButton { "Synth" };
    juce::TextButton patchViewButton { "Patch" };
    juce::TextButton voiceSectionButton { "Voice" };
    juce::TextButton auxSectionButton { "Aux" };
    juce::TextButton shapeSectionButton { "Shape" };
    juce::TextButton motionSectionButton { "Motion" };
    juce::TextButton fgSectionButton { "Generators" };
    juce::TextButton fg1Button { "FG1" };
    juce::TextButton fg2Button { "FG2" };
    juce::TextButton fg3Button { "FG3" };
    juce::TextButton fg4Button { "FG4" };
    juce::ToggleButton tempoSyncButton { "Tempo Sync" };
    juce::ToggleButton ntoSyncButton { "NTO Sync" };
    juce::Slider gainSlider, mixSlider, detuneSlider, ntoFineSlider, ntoShapeSlider, ntoSlopeSlider, ntoFmSlider, noiseMixSlider, auxTuneSlider, auxFineSlider, auxShapeSlider, auxFmSlider, clockSwingSlider, filterSlider, resonanceSlider, driveSlider, pingSlider, shaperDriveSlider, shaperBiasSlider, shaperMixSlider, aggroDriveSlider, aggroBiasSlider, aggroMixSlider, ring1Slider, ring2Slider, smooth1Slider, smooth2Slider, stepped1Slider, stepped2Slider, seqRateSlider, seqSpreadSlider, delayTimeSlider, delayFeedbackSlider, delayMixSlider;
    juce::Slider seqLengthSlider;
    juce::ComboBox shaperModeBox, aggroModeBox, auxOscModeBox, clockRateBox;
    juce::ComboBox seqModeBox;
    std::array<juce::Slider, 8> seqRowASliders;
    std::array<juce::Slider, 8> seqRowBSliders;
    std::array<juce::ToggleButton, 8> seqGateButtons;
    juce::Slider patchAmountSlider;
    juce::Label patchAmountLabel;
    juce::Label selectedSourceLabel;
    juce::Label selectedDestinationLabel;
    juce::Label presetLabel;
    juce::ComboBox presetBox;
    juce::TextButton removeCableButton { "Remove Cable" };
    juce::TextButton swapLanesButton { "Swap Lanes" };

    std::unique_ptr<SliderAttachment> gainAttachment, mixAttachment, detuneAttachment, ntoFineAttachment, ntoShapeAttachment, ntoSlopeAttachment, ntoFmAttachment, noiseMixAttachment, auxTuneAttachment, auxFineAttachment, auxShapeAttachment, auxFmAttachment, clockSwingAttachment, filterAttachment, resonanceAttachment, driveAttachment, pingAttachment, shaperDriveAttachment, shaperBiasAttachment, shaperMixAttachment, aggroDriveAttachment, aggroBiasAttachment, aggroMixAttachment, ring1Attachment, ring2Attachment, smooth1Attachment, smooth2Attachment, stepped1Attachment, stepped2Attachment, seqRateAttachment, seqSpreadAttachment, seqLengthAttachment, delayTimeAttachment, delayFeedbackAttachment, delayMixAttachment;
    std::array<std::unique_ptr<SliderAttachment>, 8> seqRowAAttachments;
    std::array<std::unique_ptr<SliderAttachment>, 8> seqRowBAttachments;
    std::array<std::unique_ptr<ButtonAttachment>, 8> seqGateAttachments;
    std::unique_ptr<ComboBoxAttachment> shaperModeAttachment, aggroModeAttachment, auxOscModeAttachment, clockRateAttachment, seqModeAttachment;
    std::unique_ptr<ButtonAttachment> tempoSyncAttachment, ntoSyncAttachment;
    std::array<std::unique_ptr<FunctionGeneratorPanel>, 4> panels;
    PatchBayComponent patchBay;
    juce::Rectangle<int> topHeaderBounds;
    juce::Rectangle<int> voiceCardBounds;
    juce::Rectangle<int> synthMacroBounds;
    juce::Rectangle<int> synthSectionTabsBounds;
    juce::Rectangle<int> synthDetailBounds;
    juce::Rectangle<int> fgCardBounds;
    juce::Rectangle<int> patchToolCardBounds;
    juce::Rectangle<int> patchCardBounds;
    juce::Rectangle<int> sequencerMainBounds;
    juce::Rectangle<int> sequencerHeaderBounds;
    juce::Rectangle<int> sequencerRowABounds;
    juce::Rectangle<int> sequencerGateBounds;
    juce::Rectangle<int> sequencerRowBBounds;
};
