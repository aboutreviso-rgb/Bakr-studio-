#pragma once
#include "PluginProcessor.h"

class BAKRSkyAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit BAKRSkyAudioProcessorEditor(BAKRSkyAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    BAKRSkyAudioProcessor& processor;
    juce::Slider threshold, ratio, attack, release, makeup, mix;
    juce::Label title;
    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Attachment> aThreshold, aRatio, aAttack, aRelease, aMakeup, aMix;
    void setupSlider(juce::Slider&, const juce::String&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BAKRSkyAudioProcessorEditor)
};
