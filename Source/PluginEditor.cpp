#include "PluginEditor.h"
#include <cmath>

using namespace TombValveUI;

namespace
{

void drawSectionPanel(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    const auto f = area.toFloat();
    g.setColour(Palette::panelDark);
    g.fillRoundedRectangle(f, 4.0f);

    g.setColour(Palette::silkLine);
    g.drawRoundedRectangle(f.reduced(0.5f), 4.0f, 1.0f);

    // Subtle copper top hairline
    g.setColour(Palette::copperRim.withAlpha(0.45f));
    g.fillRect(f.getX() + 10.0f, f.getY() + 1.0f, f.getWidth() - 20.0f, 1.2f);

    g.setColour(Palette::copperBright.withAlpha(0.9f));
    g.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    g.drawText(title, area.getX() + 12, area.getY() + 8, area.getWidth() - 24, 16,
               juce::Justification::centredLeft, false);

    g.setColour(Palette::silkLine.withAlpha(0.7f));
    g.drawHorizontalLine(area.getY() + 27, static_cast<float>(area.getX() + 10),
                         static_cast<float>(area.getRight() - 10));
}

} // namespace

//==============================================================================
// RotaryControl
//==============================================================================
TombValveAudioProcessorEditor::RotaryControl::RotaryControl(const juce::String& titleText,
                                                            bool isHero,
                                                            std::function<juce::String(double)> formatter)
    : title(titleText), hero(isHero), formatValue(std::move(formatter))
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setMouseDragSensitivity(140);
    slider.getProperties().set("heroKnob", hero);
    slider.onDragStart = [this]() { dragging = true; repaint(); };
    slider.onDragEnd   = [this]() { dragging = false; repaint(); };
    slider.onValueChange = [this]() { repaint(); };
    slider.addMouseListener(this, false);
    addAndMakeVisible(slider);
}

void TombValveAudioProcessorEditor::RotaryControl::resized()
{
    auto area = getLocalBounds();
    const int labelHeight = 26;
    const int knobAreaH = std::max(40, area.getHeight() - labelHeight);
    const int side = std::min(area.getWidth(), knobAreaH);
    slider.setBounds(area.withHeight(knobAreaH).withSizeKeepingCentre(side, side));
}

void TombValveAudioProcessorEditor::RotaryControl::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds();
    const auto labelArea = area.withTop(area.getBottom() - 24);
    const bool showVal = hovering || dragging;

    if (showVal)
    {
        const auto pill = labelArea.reduced(10, 2).toFloat();
        g.setColour(Palette::panelInset);
        g.fillRoundedRectangle(pill, 3.0f);
        g.setColour(Palette::copperRim.withAlpha(0.85f));
        g.drawRoundedRectangle(pill, 3.0f, 1.0f);

        g.setColour(Palette::copperBright);
        g.setFont(juce::Font(juce::FontOptions(11.0f).withStyle("Bold")));
        g.drawText(formatValue(slider.getValue()), labelArea, juce::Justification::centred, false);
    }
    else
    {
        g.setColour(hero ? Palette::silkscreen : Palette::silkscreen.withAlpha(0.88f));
        g.setFont(juce::Font(juce::FontOptions(hero ? 11.5f : 10.5f).withStyle("Bold")));
        g.drawText(title, labelArea, juce::Justification::centred, false);
    }
}

//==============================================================================
// ValveHeroDisplay
//==============================================================================
void TombValveAudioProcessorEditor::ValveHeroDisplay::setLevels(float inPeak, float outPeak,
                                                                float activity, float biasMod,
                                                                int modeIdx, bool bypassed) noexcept
{
    const float targetIn  = juce::jlimit(0.0f, 1.0f, inPeak);
    const float targetOut = juce::jlimit(0.0f, 1.0f, outPeak);
    const float targetGlow = bypassed ? 0.08f : juce::jlimit(0.14f, 1.0f, 0.22f + activity * 0.55f + biasMod * 0.35f);
    const float targetMeter = bypassed ? 0.0f : juce::jlimit(0.0f, 1.0f, activity * 0.65f + biasMod * 0.50f);

    inLevel     = (targetIn  > inLevel)  ? targetIn  : inLevel  * 0.84f + targetIn  * 0.16f;
    outLevel    = (targetOut > outLevel) ? targetOut : outLevel * 0.84f + targetOut * 0.16f;
    tubeGlow    = tubeGlow    * 0.78f + targetGlow  * 0.22f;
    meterNeedle = meterNeedle * 0.72f + targetMeter * 0.28f;
    currentMode = modeIdx;
    isBypassed  = bypassed;
    animPhase  += 0.09f;
    if (animPhase > 62.8318f)
        animPhase -= 62.8318f;
}

void TombValveAudioProcessorEditor::ValveHeroDisplay::drawVacuumTube(juce::Graphics& g,
                                                                     juce::Rectangle<float> area,
                                                                     float glow,
                                                                     float flickerPhase) const
{
    const float flicker = 1.0f + 0.025f * std::sin(animPhase + flickerPhase);
    const float gLevel = juce::jlimit(0.05f, 1.0f, glow * flicker);

    // Subtle chassis socket base
    const auto bulb = area.withSizeKeepingCentre(52.0f, area.getHeight() - 8.0f);
    const auto base = juce::Rectangle<float>(bulb.getX() + 6.0f, bulb.getBottom() - 12.0f, bulb.getWidth() - 12.0f, 10.0f);

    // Warm outer ambient filament halo
    const juce::Colour glowColour = Palette::ledAmber.interpolatedWith(Palette::ledCrimson, gLevel * 0.55f);
    juce::ColourGradient halo(glowColour.withAlpha(0.32f * gLevel), bulb.getCentreX(), bulb.getCentreY() + 2.0f,
                              juce::Colours::transparentBlack, bulb.getCentreX(), bulb.getY() - 10.0f, true);
    g.setGradientFill(halo);
    g.fillEllipse(bulb.expanded(18.0f, 8.0f));

    // Glass tube outline
    g.setColour(Palette::panelDark.withAlpha(0.85f));
    g.fillRoundedRectangle(bulb.withTrimmedBottom(8.0f), 18.0f);

    // Internal copper anode plates
    const auto plateL = juce::Rectangle<float>(bulb.getCentreX() - 12.0f, bulb.getY() + 18.0f, 8.0f, bulb.getHeight() - 36.0f);
    const auto plateR = juce::Rectangle<float>(bulb.getCentreX() + 4.0f,  bulb.getY() + 18.0f, 8.0f, bulb.getHeight() - 36.0f);
    g.setColour(Palette::copperRim.withAlpha(0.35f + 0.25f * gLevel));
    g.fillRoundedRectangle(plateL, 1.5f);
    g.fillRoundedRectangle(plateR, 1.5f);

    // Glowing heater filament core
    const float coreW = 4.0f + 5.0f * gLevel;
    const auto filament = juce::Rectangle<float>(bulb.getCentreX() - coreW * 0.5f,
                                                 bulb.getY() + 24.0f, coreW, bulb.getHeight() - 48.0f);
    g.setColour(Palette::ledCrimson.withAlpha(0.45f * gLevel));
    g.fillRoundedRectangle(filament.expanded(4.0f, 3.0f), 4.0f);
    g.setColour(Palette::ledAmber.withAlpha(0.75f + 0.25f * gLevel));
    g.fillRoundedRectangle(filament, 2.0f);
    g.setColour(juce::Colours::white.withAlpha(0.65f * gLevel));
    g.fillRoundedRectangle(filament.reduced(coreW * 0.28f, 4.0f), 1.5f);

    // Glass specular highlight & rim
    g.setColour(juce::Colours::white.withAlpha(0.11f));
    g.drawLine(bulb.getX() + 9.0f, bulb.getY() + 14.0f, bulb.getX() + 9.0f, bulb.getBottom() - 20.0f, 1.5f);
    g.setColour(Palette::copperRim.withAlpha(0.55f));
    g.drawRoundedRectangle(bulb.withTrimmedBottom(8.0f), 18.0f, 1.1f);

    // Metal tube base
    g.setColour(Palette::knobCap);
    g.fillRoundedRectangle(base, 2.0f);
    g.setColour(Palette::copperRim.withAlpha(0.7f));
    g.drawRoundedRectangle(base, 2.0f, 1.0f);
}

void TombValveAudioProcessorEditor::ValveHeroDisplay::drawLedBar(juce::Graphics& g,
                                                                 juce::Rectangle<float> area,
                                                                 float level,
                                                                 const juce::String& label) const
{
    g.setColour(Palette::silkMuted);
    g.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
    g.drawText(label, area.removeFromBottom(14.0f), juce::Justification::centred, false);

    const auto bar = area.withSizeKeepingCentre(12.0f, area.getHeight() - 6.0f);
    g.setColour(Palette::panelInset);
    g.fillRoundedRectangle(bar, 2.0f);
    g.setColour(Palette::silkLine);
    g.drawRoundedRectangle(bar, 2.0f, 0.8f);

    const int numSegs = 12;
    const float segGap = 2.0f;
    const float segH = (bar.getHeight() - 4.0f - segGap * static_cast<float>(numSegs - 1)) / static_cast<float>(numSegs);
    const float litNorm = juce::jlimit(0.0f, 1.0f, std::sqrt(level));

    for (int i = 0; i < numSegs; ++i)
    {
        const float frac = static_cast<float>(i + 1) / static_cast<float>(numSegs);
        const float sy = bar.getBottom() - 2.0f - static_cast<float>(i + 1) * segH - static_cast<float>(i) * segGap;
        const auto segRect = juce::Rectangle<float>(bar.getX() + 2.0f, sy, bar.getWidth() - 4.0f, segH);

        if (litNorm >= frac - 0.04f)
        {
            const juce::Colour col = (i >= 10) ? Palette::ledCrimson
                                   : (i >= 7)  ? Palette::ledAmber
                                               : Palette::copperBright;
            g.setColour(col);
        }
        else
        {
            g.setColour(Palette::silkLine.withAlpha(0.28f));
        }
        g.fillRoundedRectangle(segRect, 1.0f);
    }
}

void TombValveAudioProcessorEditor::ValveHeroDisplay::drawBiasMeter(juce::Graphics& g,
                                                                    juce::Rectangle<float> area) const
{
    // Copper-rimmed analog meter bezel
    g.setColour(Palette::panelInset);
    g.fillRoundedRectangle(area, 5.0f);

    // Warm backlit dial glow
    juce::ColourGradient dialGlow(Palette::ledAmber.withAlpha(0.07f + 0.14f * tubeGlow),
                                  area.getCentreX(), area.getBottom(),
                                  Palette::panelInset, area.getCentreX(), area.getY(), true);
    g.setGradientFill(dialGlow);
    g.fillRoundedRectangle(area.reduced(2.0f), 4.0f);

    g.setColour(Palette::copperRim.withAlpha(0.85f));
    g.drawRoundedRectangle(area, 5.0f, 1.4f);

    // Meter title + active mode badge
    const char* modeText = (currentMode == 0) ? "TRIODE  //  EVEN HARMONICS"
                         : (currentMode == 1) ? "PENTODE 1  //  MIDRANGE FOCUS"
                                              : "PENTODE 2  //  STARVED BIAS";
    g.setColour(isBypassed ? Palette::silkMuted : Palette::copperBright);
    g.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
    g.drawText(isBypassed ? "BYPASSED" : modeText,
               area.withHeight(18.0f).translated(0.0f, 4.0f),
               juce::Justification::centred, false);

    // Arc scale
    const float cx = area.getCentreX();
    const float cy = area.getBottom() + 18.0f;
    const float arcR = area.getHeight() * 0.78f;
    const float startAngle = -0.82f;
    const float endAngle   =  0.82f;

    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour(Palette::silkLine);
    g.strokePath(bgArc, juce::PathStrokeType(2.0f));

    // Hot zone arc (70%..100%)
    juce::Path hotArc;
    hotArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, startAngle + (endAngle - startAngle) * 0.68f, endAngle, true);
    g.setColour(Palette::ledCrimson.withAlpha(0.85f));
    g.strokePath(hotArc, juce::PathStrokeType(2.4f));

    // Active glow arc up to current needle position
    if (meterNeedle > 0.01f)
    {
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, startAngle,
                             startAngle + (endAngle - startAngle) * meterNeedle, true);
        g.setColour(Palette::ledAmber.withAlpha(0.85f));
        g.strokePath(valArc, juce::PathStrokeType(3.0f));
    }

    // Scale ticks (0, 2, 4, 6, 8, 10)
    g.setFont(juce::Font(juce::FontOptions(9.0f)));
    for (int i = 0; i <= 10; ++i)
    {
        const float t = static_cast<float>(i) / 10.0f;
        const float a = startAngle + t * (endAngle - startAngle) - juce::MathConstants<float>::halfPi;
        const bool major = (i % 2 == 0);
        const float rIn = arcR - (major ? 7.0f : 4.0f);
        const float rOut = arcR + 1.0f;
        g.setColour(i >= 7 ? Palette::ledCrimson : Palette::silkscreen.withAlpha(0.75f));
        g.drawLine(cx + std::cos(a) * rIn, cy + std::sin(a) * rIn,
                   cx + std::cos(a) * rOut, cy + std::sin(a) * rOut, major ? 1.2f : 0.8f);
    }

    // Needle
    const float needleAngle = startAngle + meterNeedle * (endAngle - startAngle) - juce::MathConstants<float>::halfPi;
    const float tipX = cx + std::cos(needleAngle) * (arcR + 3.0f);
    const float tipY = cy + std::sin(needleAngle) * (arcR + 3.0f);
    const float baseX = cx + std::cos(needleAngle) * (arcR - 36.0f);
    const float baseY = cy + std::sin(needleAngle) * (arcR - 36.0f);
    g.setColour(Palette::silkscreen);
    g.drawLine(baseX, baseY, tipX, tipY, 1.8f);

    g.setColour(Palette::silkMuted);
    g.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
    g.drawText("BIAS / SATURATION", area.withTop(area.getBottom() - 16.0f),
               juce::Justification::centred, false);
}

void TombValveAudioProcessorEditor::ValveHeroDisplay::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(Palette::panelInset);
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(Palette::silkLine);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 4.0f, 1.0f);

    auto inner = bounds.reduced(12.0f, 8.0f);
    const auto leftTubeArea  = inner.removeFromLeft(110.0f);
    const auto rightTubeArea = inner.removeFromRight(110.0f);
    const auto inBarArea     = inner.removeFromLeft(44.0f);
    const auto outBarArea    = inner.removeFromRight(44.0f);
    const auto meterArea     = inner.reduced(14.0f, 2.0f);

    drawVacuumTube(g, leftTubeArea, tubeGlow, 0.0f);
    drawVacuumTube(g, rightTubeArea, tubeGlow, 2.1f);
    drawLedBar(g, inBarArea, inLevel, "IN");
    drawLedBar(g, outBarArea, outLevel, "OUT");
    drawBiasMeter(g, meterArea);
}

//==============================================================================
// TombValveAudioProcessorEditor
//==============================================================================
TombValveAudioProcessorEditor::TombValveAudioProcessorEditor(TombValveAudioProcessor& proc)
    : AudioProcessorEditor(&proc),
      audioProcessor(proc),
      driveKnob("DRIVE", true, [](double v) { return juce::String(static_cast<int>(std::lrint(v))) + "%"; }),
      biasKnob("BIAS", true, [](double v) { return juce::String(static_cast<int>(std::lrint(v))) + "%"; }),
      outputKnob("OUTPUT", false, [](double v) {
          return (v >= 0.0 ? "+" : "") + juce::String(v, 1) + " dB";
      }),
      mixKnob("MIX", false, [](double v) { return juce::String(static_cast<int>(std::lrint(v))) + "%"; })
{
    setLookAndFeel(&lookAndFeel);
    setSize(860, 440);

    // Preset selector
    for (size_t i = 0; i < TombValve::kFactoryPresets.size(); ++i)
        presetBox.addItem(TombValve::kFactoryPresets[i].name, static_cast<int>(i) + 1);
    presetBox.setSelectedId(audioProcessor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]()
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
            audioProcessor.loadPreset(idx);
    };
    addAndMakeVisible(presetBox);

    // Oversampling 3-way selector (2X / 4X / 8X)
    const std::array<const char*, 3> osLabels = { "2X", "4X", "8X" };
    for (size_t i = 0; i < osButtons.size(); ++i)
    {
        osButtons[i].setButtonText(osLabels[i]);
        osButtons[i].setClickingTogglesState(false);
        osButtons[i].onClick = [this, idx = static_cast<int>(i)]() { setChoiceParameter("oversampling", idx); };
        addAndMakeVisible(osButtons[i]);
    }

    // Active / Bypass toggle
    bypassButton.setButtonText("ACTIVE");
    bypassButton.getProperties().set("invertLed", true);
    addAndMakeVisible(bypassButton);

    // Hero display
    addAndMakeVisible(heroDisplay);

    // Pre Low-Cut 4-way selector
    const std::array<const char*, 4> lcLabels = { "OFF", "60 Hz", "100 Hz", "160 Hz" };
    for (size_t i = 0; i < lowCutButtons.size(); ++i)
    {
        lowCutButtons[i].setButtonText(lcLabels[i]);
        lowCutButtons[i].setClickingTogglesState(false);
        lowCutButtons[i].onClick = [this, idx = static_cast<int>(i)]() { setChoiceParameter("preLowCut", idx); };
        addAndMakeVisible(lowCutButtons[i]);
    }

    addAndMakeVisible(overdriveButton);

    // Tube Mode 3-way selector
    const std::array<const char*, 3> modeLabels = { "TRIODE", "P1", "P2" };
    for (size_t i = 0; i < tubeModeButtons.size(); ++i)
    {
        tubeModeButtons[i].setButtonText(modeLabels[i]);
        tubeModeButtons[i].setClickingTogglesState(false);
        tubeModeButtons[i].onClick = [this, idx = static_cast<int>(i)]() { setChoiceParameter("tubeMode", idx); };
        addAndMakeVisible(tubeModeButtons[i]);
    }

    addAndMakeVisible(driveKnob);
    addAndMakeVisible(biasKnob);

    // Presence 3-way selector
    const std::array<const char*, 3> presLabels = { "OFF", "MID", "HIGH" };
    for (size_t i = 0; i < presenceButtons.size(); ++i)
    {
        presenceButtons[i].setButtonText(presLabels[i]);
        presenceButtons[i].setClickingTogglesState(false);
        presenceButtons[i].onClick = [this, idx = static_cast<int>(i)]() { setChoiceParameter("presence", idx); };
        addAndMakeVisible(presenceButtons[i]);
    }

    addAndMakeVisible(outputKnob);
    addAndMakeVisible(mixKnob);

    // Attachments
    auto& apvts = audioProcessor.getAPVTS();
    driveAttach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "drive", driveKnob.getSlider());
    biasAttach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "bias", biasKnob.getSlider());
    outputAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "output", outputKnob.getSlider());
    mixAttach       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "mix", mixKnob.getSlider());
    overdriveAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, "overdrive", overdriveButton);
    bypassAttach    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, "bypass", bypassButton);

    syncSegmentedSelectorsFromParams();
    updateBypassButtonLabel();
    startTimerHz(30);
}

TombValveAudioProcessorEditor::~TombValveAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void TombValveAudioProcessorEditor::setChoiceParameter(const char* paramId, int choiceIndex)
{
    if (auto* param = audioProcessor.getAPVTS().getParameter(paramId))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(choiceIndex)));
        param->endChangeGesture();
    }
    syncSegmentedSelectorsFromParams();
}

void TombValveAudioProcessorEditor::syncSegmentedSelectorsFromParams()
{
    auto& apvts = audioProcessor.getAPVTS();

    const int osIdx   = static_cast<int>(std::lrint(apvts.getRawParameterValue("oversampling")->load()));
    const int lcIdx   = static_cast<int>(std::lrint(apvts.getRawParameterValue("preLowCut")->load()));
    const int modeIdx = static_cast<int>(std::lrint(apvts.getRawParameterValue("tubeMode")->load()));
    const int presIdx = static_cast<int>(std::lrint(apvts.getRawParameterValue("presence")->load()));

    for (size_t i = 0; i < osButtons.size(); ++i)
        osButtons[i].setToggleState(static_cast<int>(i) == osIdx, juce::dontSendNotification);
    for (size_t i = 0; i < lowCutButtons.size(); ++i)
        lowCutButtons[i].setToggleState(static_cast<int>(i) == lcIdx, juce::dontSendNotification);
    for (size_t i = 0; i < tubeModeButtons.size(); ++i)
        tubeModeButtons[i].setToggleState(static_cast<int>(i) == modeIdx, juce::dontSendNotification);
    for (size_t i = 0; i < presenceButtons.size(); ++i)
        presenceButtons[i].setToggleState(static_cast<int>(i) == presIdx, juce::dontSendNotification);
}

void TombValveAudioProcessorEditor::updateBypassButtonLabel()
{
    const bool bypassed = bypassButton.getToggleState();
    bypassButton.setButtonText(bypassed ? "BYPASSED" : "ACTIVE");
}

void TombValveAudioProcessorEditor::timerCallback()
{
    syncSegmentedSelectorsFromParams();
    updateBypassButtonLabel();

    const auto& tel = audioProcessor.getTelemetry();
    auto& apvts = audioProcessor.getAPVTS();
    const int modeIdx = static_cast<int>(std::lrint(apvts.getRawParameterValue("tubeMode")->load()));
    const bool bypassed = apvts.getRawParameterValue("bypass")->load() >= 0.5f;

    heroDisplay.setLevels(tel.inputPeak.load(std::memory_order_relaxed),
                          tel.outputPeak.load(std::memory_order_relaxed),
                          tel.tubeActivity.load(std::memory_order_relaxed),
                          tel.biasShift.load(std::memory_order_relaxed),
                          modeIdx,
                          bypassed);
    heroDisplay.repaint();
}

void TombValveAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(Palette::bgObsidian);

    // Subtle chassis outer copper-tinted border
    g.setColour(Palette::silkLine.withAlpha(0.75f));
    g.drawRect(getLocalBounds().reduced(1), 1);

    // Header bar background
    auto headerArea = getLocalBounds().removeFromTop(54);
    g.setColour(Palette::panelDark);
    g.fillRect(headerArea);
    g.setColour(Palette::silkLine);
    g.drawHorizontalLine(headerArea.getBottom() - 1, 0.0f, static_cast<float>(getWidth()));

    // Brand title & subtitle
    g.setColour(Palette::silkscreen);
    g.setFont(juce::Font(juce::FontOptions(19.0f).withStyle("Bold")));
    g.drawText("TOMB. VALVE", 18, 7, 220, 22, juce::Justification::centredLeft, false);

    g.setColour(Palette::copperBright.withAlpha(0.85f));
    g.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
    g.drawText("EMPERESS CORP // THERMIONIC TUBE SATURATOR", 18, 30, 310, 14, juce::Justification::centredLeft, false);

    // Header mini labels
    g.setColour(Palette::silkMuted);
    g.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
    g.drawText("OS", 598, 19, 22, 16, juce::Justification::centredRight, false);

    // Three hardware panel frames
    const int panelY = 186;
    const int panelH = 238;
    drawSectionPanel(g, { 16,  panelY, 214, panelH }, "PRE / INPUT");
    drawSectionPanel(g, { 242, panelY, 348, panelH }, "VALVE STAGE");
    drawSectionPanel(g, { 602, panelY, 242, panelH }, "TONE / OUTPUT");

    // Sub-labels inside panels
    g.setColour(Palette::silkMuted);
    g.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
    g.drawText("LOW-CUT",  28, panelY + 36, 190, 14, juce::Justification::centredLeft, false);
    g.drawText("MODE",    256, panelY + 36, 120, 14, juce::Justification::centredLeft, false);
    g.drawText("PRESENCE", 616, panelY + 36, 120, 14, juce::Justification::centredLeft, false);
}

void TombValveAudioProcessorEditor::resized()
{
    // Header controls
    presetBox.setBounds(374, 13, 218, 28);

    const int osX = 626;
    const int osW = 36;
    for (int i = 0; i < 3; ++i)
        osButtons[static_cast<size_t>(i)].setBounds(osX + i * (osW + 3), 13, osW, 28);

    bypassButton.setBounds(752, 13, 92, 28);

    // Center hero display
    heroDisplay.setBounds(16, 66, 828, 108);

    const int panelY = 186;

    // 1. PRE / INPUT panel (x=16, w=214)
    const int lcX = 28;
    const int lcY = panelY + 54;
    const int lcW = 91;
    const int lcH = 30;
    lowCutButtons[0].setBounds(lcX,          lcY,          lcW, lcH);
    lowCutButtons[1].setBounds(lcX + lcW + 8, lcY,         lcW, lcH);
    lowCutButtons[2].setBounds(lcX,          lcY + lcH + 8, lcW, lcH);
    lowCutButtons[3].setBounds(lcX + lcW + 8, lcY + lcH + 8, lcW, lcH);

    overdriveButton.setBounds(28, panelY + 158, 190, 42);

    // 2. VALVE STAGE panel (x=242, w=348)
    const int modeX = 256;
    const int modeY = panelY + 54;
    const int modeW = 102;
    for (int i = 0; i < 3; ++i)
        tubeModeButtons[static_cast<size_t>(i)].setBounds(modeX + i * (modeW + 7), modeY, modeW, 28);

    driveKnob.setBounds(264, panelY + 96, 144, 128);
    biasKnob.setBounds(424,  panelY + 96, 144, 128);

    // 3. TONE / OUTPUT panel (x=602, w=242)
    const int presX = 616;
    const int presY = panelY + 54;
    const int presW = 68;
    for (int i = 0; i < 3; ++i)
        presenceButtons[static_cast<size_t>(i)].setBounds(presX + i * (presW + 5), presY, presW, 28);

    outputKnob.setBounds(614, panelY + 104, 108, 118);
    mixKnob.setBounds(726,    panelY + 104, 108, 118);
}
