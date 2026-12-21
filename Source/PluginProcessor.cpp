#include "PluginProcessor.h"
#include "PluginEditor.h"

TombValveAudioProcessor::TombValveAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "TOMB_VALVE_STATE", createParameterLayout())
{
    tubeModeParam     = apvts.getRawParameterValue("tubeMode");
    preLowCutParam    = apvts.getRawParameterValue("preLowCut");
    overdriveParam    = apvts.getRawParameterValue("overdrive");
    oversamplingParam = apvts.getRawParameterValue("oversampling");
    driveParam        = apvts.getRawParameterValue("drive");
    biasParam         = apvts.getRawParameterValue("bias");
    presenceParam     = apvts.getRawParameterValue("presence");
    outputParam       = apvts.getRawParameterValue("output");
    mixParam          = apvts.getRawParameterValue("mix");
    bypassParam       = apvts.getRawParameterValue("bypass");
}

juce::AudioProcessorValueTreeState::ParameterLayout TombValveAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "tubeMode", 1 }, "Tube Mode",
        juce::StringArray { "Triode", "P1", "P2" }, 0));

    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "preLowCut", 1 }, "Pre Low-Cut",
        juce::StringArray { "OFF", "60 Hz", "100 Hz", "160 Hz" }, 0));

    layout.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "overdrive", 1 }, "Overdrive", false));

    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "oversampling", 1 }, "Oversampling",
        juce::StringArray { "2X", "4X", "8X" }, 1));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "drive", 1 }, "Drive",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 20.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "bias", 1 }, "Bias",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 25.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "presence", 1 }, "Presence",
        juce::StringArray { "OFF", "MID", "HIGH" }, 0));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "output", 1 }, "Output",
        juce::NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "mix", 1 }, "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "bypass", 1 }, "Bypass", false));

    return { layout.begin(), layout.end() };
}

TombValve::Params TombValveAudioProcessor::readParamsFromAPVTS() const noexcept
{
    TombValve::Params p;
    p.tubeMode     = static_cast<TombValve::TubeMode>(juce::jlimit(0, 2, static_cast<int>(std::lrint(tubeModeParam->load()))));
    p.preLowCut    = static_cast<TombValve::PreLowCut>(juce::jlimit(0, 3, static_cast<int>(std::lrint(preLowCutParam->load()))));
    p.overdrive    = (overdriveParam->load() >= 0.5f);
    p.oversampling = static_cast<TombValve::OversamplingFactor>(juce::jlimit(0, 2, static_cast<int>(std::lrint(oversamplingParam->load()))));
    p.drive        = juce::jlimit(0.0f, 1.0f, driveParam->load() * 0.01f);
    p.bias         = juce::jlimit(0.0f, 1.0f, biasParam->load() * 0.01f);
    p.presence     = static_cast<TombValve::PresenceMode>(juce::jlimit(0, 2, static_cast<int>(std::lrint(presenceParam->load()))));
    p.outputDb     = juce::jlimit(-24.0f, 12.0f, outputParam->load());
    p.mix          = juce::jlimit(0.0f, 1.0f, mixParam->load() * 0.01f);
    p.bypass       = (bypassParam->load() >= 0.5f);
    return p;
}

void TombValveAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    dsp.setParams(readParamsFromAPVTS());
    dsp.prepare(sampleRate, samplesPerBlock);
    lastReportedLatency = dsp.getLatencySamples();
    setLatencySamples(lastReportedLatency);
}

void TombValveAudioProcessor::releaseResources()
{
    dsp.reset();
}

bool TombValveAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn  = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    return mainIn == mainOut;
}

void TombValveAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());

    dsp.setParams(readParamsFromAPVTS());

    const int latency = dsp.getLatencySamples();
    if (latency != lastReportedLatency)
    {
        lastReportedLatency = latency;
        setLatencySamples(latency);
    }

    const int numChannels = std::min(buffer.getNumChannels(), TombValve::TombValveDSP::kMaxChannels);
    if (numChannels > 0 && buffer.getNumSamples() > 0)
        dsp.processBlock(buffer.getArrayOfWritePointers(), numChannels, buffer.getNumSamples());
}

void TombValveAudioProcessor::setCurrentProgram(int index)
{
    loadPreset(index);
}

const juce::String TombValveAudioProcessor::getProgramName(int index)
{
    if (index >= 0 && index < static_cast<int>(TombValve::kFactoryPresets.size()))
        return TombValve::kFactoryPresets[static_cast<size_t>(index)].name;
    return {};
}

void TombValveAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void TombValveAudioProcessor::loadPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(TombValve::kFactoryPresets.size()))
        return;

    currentPresetIndex = index;
    const auto& preset = TombValve::kFactoryPresets[static_cast<size_t>(index)];

    auto setParam = [&](const char* paramId, float plainValue)
    {
        if (auto* param = apvts.getParameter(paramId))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->convertTo0to1(plainValue));
            param->endChangeGesture();
        }
    };

    setParam("tubeMode",     static_cast<float>(preset.tubeMode));
    setParam("preLowCut",    static_cast<float>(preset.preLowCut));
    setParam("overdrive",    preset.overdrive ? 1.0f : 0.0f);
    setParam("oversampling", static_cast<float>(preset.oversampling));
    setParam("drive",        preset.drivePct);
    setParam("bias",         preset.biasPct);
    setParam("presence",     static_cast<float>(preset.presence));
    setParam("output",       preset.outputDb);
    setParam("mix",          preset.mixPct);
    setParam("bypass",       0.0f);
}

void TombValveAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void TombValveAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessorEditor* TombValveAudioProcessor::createEditor()
{
    return new TombValveAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TombValveAudioProcessor();
}
