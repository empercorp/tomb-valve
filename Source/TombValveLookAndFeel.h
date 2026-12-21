#pragma once

#include <JuceHeader.h>
#include <cmath>

namespace TombValveUI
{

struct Palette
{
    static inline const juce::Colour bgObsidian     { 0xff111214 };
    static inline const juce::Colour panelDark      { 0xff16181b };
    static inline const juce::Colour panelInset     { 0xff0d0e10 };
    static inline const juce::Colour silkscreen     { 0xffe4e0d5 };
    static inline const juce::Colour silkMuted      { 0xff8d897f };
    static inline const juce::Colour silkLine       { 0xff3b3a36 };
    static inline const juce::Colour ledCrimson     { 0xffff5a36 };
    static inline const juce::Colour ledAmber       { 0xffffb347 };
    static inline const juce::Colour copperRim      { 0xffb87c4b };
    static inline const juce::Colour copperBright   { 0xffe2a46d };
    static inline const juce::Colour knobBody       { 0xff1e2024 };
    static inline const juce::Colour knobCap        { 0xff2b2e33 };
};

class TombValveLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TombValveLookAndFeel()
    {
        setColour(juce::ComboBox::backgroundColourId, Palette::panelInset);
        setColour(juce::ComboBox::outlineColourId, Palette::silkLine);
        setColour(juce::ComboBox::textColourId, Palette::silkscreen);
        setColour(juce::ComboBox::arrowColourId, Palette::silkMuted);

        setColour(juce::PopupMenu::backgroundColourId, Palette::panelDark);
        setColour(juce::PopupMenu::textColourId, Palette::silkscreen);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::copperRim.withAlpha(0.32f));
        setColour(juce::PopupMenu::highlightedTextColourId, Palette::silkscreen);

        setColour(juce::Label::textColourId, Palette::silkscreen);
        setColour(juce::Slider::textBoxTextColourId, Palette::silkscreen);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const bool isHero = static_cast<bool>(slider.getProperties().getWithDefault("heroKnob", false));

        // Silkscreen outer dial ticks (11 ticks)
        const int numTicks = 11;
        for (int i = 0; i < numTicks; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(numTicks - 1);
            const float a = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle) - juce::MathConstants<float>::halfPi;
            const float rOuter = radius + 2.0f;
            const float rInner = radius - ((i == 0 || i == 5 || i == 10) ? 4.0f : 2.2f);
            const bool active = (t <= sliderPosProportional + 0.01f);
            g.setColour(active ? (isHero ? Palette::copperBright : Palette::silkscreen.withAlpha(0.88f))
                               : Palette::silkLine);
            g.drawLine(cx + std::cos(a) * rInner, cy + std::sin(a) * rInner,
                       cx + std::cos(a) * rOuter, cy + std::sin(a) * rOuter,
                       (i == 0 || i == 5 || i == 10) ? 1.3f : 1.0f);
        }

        const float knobR = radius * 0.78f;

        // Subtle drop shadow
        g.setColour(juce::Colours::black.withAlpha(0.58f));
        g.fillEllipse(cx - knobR + 1.5f, cy - knobR + 2.8f, knobR * 2.0f, knobR * 2.0f);

        // Bakelite skirt body
        juce::ColourGradient skirtGrad(Palette::knobCap, cx - knobR * 0.4f, cy - knobR * 0.5f,
                                       Palette::panelInset, cx + knobR * 0.6f, cy + knobR * 0.7f, false);
        g.setGradientFill(skirtGrad);
        g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

        // Knurled outer rim (copper accent on hero knobs)
        g.setColour(isHero ? Palette::copperRim.withAlpha(0.85f) : Palette::silkLine.brighter(0.15f));
        g.drawEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f, isHero ? 1.4f : 1.0f);

        // Inner metallic cap
        const float capR = knobR * 0.73f;
        juce::ColourGradient capGrad(Palette::knobCap.brighter(0.08f), cx - capR * 0.3f, cy - capR * 0.4f,
                                     Palette::knobBody.darker(0.25f), cx + capR * 0.4f, cy + capR * 0.5f, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 0.8f);

        // Crisp silkscreen / copper-bright indicator line
        const float ptrAngle = angle - juce::MathConstants<float>::halfPi;
        const float pInner = capR * 0.20f;
        const float pOuter = knobR * 0.90f;
        g.setColour(slider.isEnabled() ? (isHero ? Palette::copperBright : Palette::silkscreen) : Palette::silkMuted);
        g.drawLine(cx + std::cos(ptrAngle) * pInner, cy + std::sin(ptrAngle) * pInner,
                   cx + std::cos(ptrAngle) * pOuter, cy + std::sin(ptrAngle) * pOuter,
                   isHero ? 2.4f : 2.0f);
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted, bool /*shouldDrawButtonAsDown*/) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool invertLed = static_cast<bool>(button.getProperties().getWithDefault("invertLed", false));
        const bool on = invertLed ? !button.getToggleState() : button.getToggleState();

        g.setColour(on ? Palette::panelDark.brighter(0.08f) : Palette::panelInset);
        g.fillRoundedRectangle(bounds, 2.5f);

        g.setColour(on ? Palette::copperBright.withAlpha(0.85f)
                       : (shouldDrawButtonAsHighlighted ? Palette::silkMuted : Palette::silkLine));
        g.drawRoundedRectangle(bounds, 2.5f, 1.0f);

        // LED dot on left
        const float ledR = 3.2f;
        const float ledX = bounds.getX() + 9.0f;
        const float ledY = bounds.getCentreY();
        if (on)
        {
            g.setColour(Palette::ledCrimson.withAlpha(0.38f));
            g.fillEllipse(ledX - ledR * 2.0f, ledY - ledR * 2.0f, ledR * 4.0f, ledR * 4.0f);
            g.setColour(Palette::ledAmber);
        }
        else
        {
            g.setColour(Palette::silkLine.darker(0.35f));
        }
        g.fillEllipse(ledX - ledR, ledY - ledR, ledR * 2.0f, ledR * 2.0f);

        g.setColour(on ? Palette::silkscreen : Palette::silkMuted);
        g.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
        g.drawText(button.getButtonText(),
                   bounds.withTrimmedLeft(16.0f).withTrimmedRight(4.0f),
                   juce::Justification::centred, false);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& /*backgroundColour*/,
                              bool shouldDrawButtonAsHighlighted,
                              bool /*shouldDrawButtonAsDown*/) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(0.8f);
        const bool on = button.getToggleState();

        if (on)
        {
            juce::ColourGradient grad(Palette::copperRim.withAlpha(0.34f), bounds.getX(), bounds.getY(),
                                      Palette::panelDark.brighter(0.06f), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, 2.5f);
            g.setColour(Palette::copperBright);
            g.drawRoundedRectangle(bounds, 2.5f, 1.15f);
        }
        else
        {
            g.setColour(shouldDrawButtonAsHighlighted ? Palette::panelDark : Palette::panelInset);
            g.fillRoundedRectangle(bounds, 2.5f);
            g.setColour(shouldDrawButtonAsHighlighted ? Palette::silkMuted : Palette::silkLine);
            g.drawRoundedRectangle(bounds, 2.5f, 1.0f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool /*shouldDrawButtonAsHighlighted*/,
                        bool /*shouldDrawButtonAsDown*/) override
    {
        const bool on = button.getToggleState();
        g.setColour(on ? Palette::silkscreen : Palette::silkMuted);
        g.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
        g.drawText(button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, false);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                      int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                      juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
        g.setColour(Palette::panelInset);
        g.fillRoundedRectangle(bounds, 2.5f);

        g.setColour(box.hasKeyboardFocus(true) ? Palette::copperBright : Palette::silkLine);
        g.drawRoundedRectangle(bounds, 2.5f, 1.0f);

        const float ax = static_cast<float>(width) - 12.0f;
        const float ay = static_cast<float>(height) * 0.5f - 1.5f;
        juce::Path arrow;
        arrow.addTriangle(ax, ay, ax + 6.0f, ay, ax + 3.0f, ay + 4.0f);
        g.setColour(Palette::copperRim);
        g.fillPath(arrow);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        return juce::Font(juce::FontOptions(11.5f));
    }

    juce::Font getPopupMenuFont() override
    {
        return juce::Font(juce::FontOptions(12.0f));
    }
};

} // namespace TombValveUI
