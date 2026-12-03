#pragma once
#include <JuceHeader.h>

class BAKRSkyAudioProcessor : public juce::AudioProcessor
{
public:
    BAKRSkyAudioProcessor();
    ~BAKRSkyAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "BAKR SKY Compressor"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    using Params = juce::AudioProcessorValueTreeState;
    Params parameters;
    static Params::ParameterLayout createParameterLayout();

private:
    juce::dsp::Compressor<float> compressor;
    juce::dsp::Gain<float> outputGain;
    juce::dsp::DryWetMixer<float> dryWet;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BAKRSkyAudioProcessor)
};
