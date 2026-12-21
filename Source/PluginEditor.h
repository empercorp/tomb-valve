#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "TombValveLookAndFeel.h"
#include <array>
#include <functional>

class TombValveAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit TombValveAudioProcessorEditor(TombValveAudioProcessor& proc);
    ~TombValveAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    // Rotary knob with clean hover/drag value readout
    class RotaryControl : public juce::Component
    {
    public:
        RotaryControl(const juce::String& titleText,
                      bool isHero,
                      std::function<juce::String(double)> formatter);

        juce::Slider& getSlider() noexcept { return slider; }
        void resized() override;
        void paint(juce::Graphics& g) override;

    private:
        void mouseEnter(const juce::MouseEvent&) override { hovering = true; repaint(); }
        void mouseExit(const juce::MouseEvent&) override { hovering = false; repaint(); }

        juce::Slider slider;
        juce::String title;
        bool hero = false;
        bool hovering = false;
        bool dragging = false;
        std::function<juce::String(double)> formatValue;
    };

    // Dual vacuum tubes + copper-rimmed Bias/Saturation VU meter + IN/OUT LED bars
    class ValveHeroDisplay : public juce::Component
    {
    public:
        void setLevels(float inPeak, float outPeak, float activity, float biasMod, int modeIdx, bool bypassed) noexcept;
        void paint(juce::Graphics& g) override;

    private:
        void drawVacuumTube(juce::Graphics& g, juce::Rectangle<float> area, float glow, float flickerPhase) const;
        void drawLedBar(juce::Graphics& g, juce::Rectangle<float> area, float level, const juce::String& label) const;
        void drawBiasMeter(juce::Graphics& g, juce::Rectangle<float> area) const;

        float inLevel = 0.0f;
        float outLevel = 0.0f;
        float tubeGlow = 0.15f;
        float meterNeedle = 0.0f;
        int currentMode = 0;
        bool isBypassed = false;
        float animPhase = 0.0f;
    };

    void syncSegmentedSelectorsFromParams();
    void setChoiceParameter(const char* paramId, int choiceIndex);
    void updateBypassButtonLabel();

    TombValveAudioProcessor& audioProcessor;
    TombValveUI::TombValveLookAndFeel lookAndFeel;

    // Header controls
    juce::ComboBox presetBox;
    std::array<juce::TextButton, 3> osButtons;
    juce::ToggleButton bypassButton;

    // Center hero visualization
    ValveHeroDisplay heroDisplay;

    // Pre / Input controls
    std::array<juce::TextButton, 4> lowCutButtons;
    juce::ToggleButton overdriveButton { "OVERDRIVE  +10 dB" };

    // Valve Stage controls
    std::array<juce::TextButton, 3> tubeModeButtons;
    RotaryControl driveKnob;
    RotaryControl biasKnob;

    // Tone / Output controls
    std::array<juce::TextButton, 3> presenceButtons;
    RotaryControl outputKnob;
    RotaryControl mixKnob;

    // APVTS attachments
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> driveAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> biasAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> overdriveAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TombValveAudioProcessorEditor)
};
