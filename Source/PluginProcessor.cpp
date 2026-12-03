#include "PluginProcessor.h"
#include "PluginEditor.h"

BAKRSkyAudioProcessor::BAKRSkyAudioProcessor()
 : AudioProcessor(BusesProperties()
      .withInput("Input", juce::AudioChannelSet::stereo(), true)
      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
   parameters(*this, nullptr, "PARAMETERS", createParameterLayout())
{}

BAKRSkyAudioProcessor::Params::ParameterLayout BAKRSkyAudioProcessor::createParameterLayout()
{
    Params::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>("threshold", "Threshold",
        juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f), -18.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("ratio", "Ratio",
        juce::NormalisableRange<float>(1.0f, 20.0f, 0.1f), 3.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("attack", "Attack (ms)",
        juce::NormalisableRange<float>(0.1f, 100.0f, 0.1f, 0.5f), 10.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("release", "Release (ms)",
        juce::NormalisableRange<float>(10.0f, 1000.0f, 1.0f, 0.5f), 120.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("makeup", "Make-up (dB)",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("mix", "Mix (%)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    return layout;
}

void BAKRSkyAudioProcessor::prepareToPlay(double sr, int block)
{
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) block,
        (juce::uint32) getTotalNumOutputChannels() };
    compressor.reset();
    compressor.prepare(spec);
    outputGain.reset();
    outputGain.prepare(spec);
    outputGain.setRampDurationSeconds(0.02);
    dryWet.prepare(spec);
    dryWet.reset();
}

void BAKRSkyAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());

    compressor.setThreshold(*parameters.getRawParameterValue("threshold"));
    compressor.setRatio(*parameters.getRawParameterValue("ratio"));
    compressor.setAttack(*parameters.getRawParameterValue("attack"));
    compressor.setRelease(*parameters.getRawParameterValue("release"));

    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);

    // Mix : mélange signal sec / signal compressé (compression parallèle)
    dryWet.setWetMixProportion(*parameters.getRawParameterValue("mix") / 100.0f);
    dryWet.pushDrySamples(block);

    compressor.process(context);

    outputGain.setGainDecibels(*parameters.getRawParameterValue("makeup"));
    outputGain.process(context);

    dryWet.mixWetSamples(block);
}

juce::AudioProcessorEditor* BAKRSkyAudioProcessor::createEditor()
{
    return new BAKRSkyAudioProcessorEditor(*this);
}

void BAKRSkyAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, dest);
}

void BAKRSkyAudioProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BAKRSkyAudioProcessor();
}
