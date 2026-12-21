#pragma once

#include <JuceHeader.h>
#include "TombValveDSP.h"
#include "Presets.h"

class TombValveAudioProcessor : public juce::AudioProcessor
{
public:
    TombValveAudioProcessor();
    ~TombValveAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return static_cast<int>(TombValve::kFactoryPresets.size()); }
    int getCurrentProgram() override { return currentPresetIndex; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    const TombValve::Telemetry& getTelemetry() const noexcept { return dsp.getTelemetry(); }
    void loadPreset(int index);

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    TombValve::Params readParamsFromAPVTS() const noexcept;

    juce::AudioProcessorValueTreeState apvts;
    TombValve::TombValveDSP dsp;

    std::atomic<float>* tubeModeParam = nullptr;
    std::atomic<float>* preLowCutParam = nullptr;
    std::atomic<float>* overdriveParam = nullptr;
    std::atomic<float>* oversamplingParam = nullptr;
    std::atomic<float>* driveParam = nullptr;
    std::atomic<float>* biasParam = nullptr;
    std::atomic<float>* presenceParam = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* bypassParam = nullptr;

    int currentPresetIndex = 0;
    int lastReportedLatency = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TombValveAudioProcessor)
};
