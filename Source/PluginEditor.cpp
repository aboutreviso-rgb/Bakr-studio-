#include "PluginEditor.h"

BAKRSkyAudioProcessorEditor::BAKRSkyAudioProcessorEditor(BAKRSkyAudioProcessor& p)
 : AudioProcessorEditor(&p), processor(p)
{
    setSize(820, 460);
    title.setText("BAKR SKY  |  COMPRESSOR", juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centred);
    title.setFont(juce::Font(juce::FontOptions(28.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(title);

    setupSlider(threshold, "THRESHOLD");
    setupSlider(ratio, "RATIO");
    setupSlider(attack, "ATTACK");
    setupSlider(release, "RELEASE");
    setupSlider(makeup, "MAKE-UP");
    setupSlider(mix, "MIX");

    auto& state = processor.parameters;
    aThreshold = std::make_unique<Attachment>(state, "threshold", threshold);
    aRatio = std::make_unique<Attachment>(state, "ratio", ratio);
    aAttack = std::make_unique<Attachment>(state, "attack", attack);
    aRelease = std::make_unique<Attachment>(state, "release", release);
    aMakeup = std::make_unique<Attachment>(state, "makeup", makeup);
    aMix = std::make_unique<Attachment>(state, "mix", mix);
}

void BAKRSkyAudioProcessorEditor::setupSlider(juce::Slider& s, const juce::String& name)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 22);
    s.setName(name);
    s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff168bff));
    s.setColour(juce::Slider::thumbColourId, juce::Colour(0xff70c8ff));
    s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    addAndMakeVisible(s);
}

void BAKRSkyAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff071322));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff145ba8), 0, 60,
        juce::Colour(0xff06101b), 0, (float)getHeight(), false));
    g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(8), 14.0f);
    g.setColour(juce::Colour(0xff42aaff));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(8), 14.0f, 2.0f);
    g.setColour(juce::Colours::white.withAlpha(0.7f));
    // Noms des boutons au-dessus de chaque potentiomètre
    g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    for (auto* s : { &threshold, &ratio, &attack, &release, &makeup, &mix })
        g.drawText(s->getName(), s->getX(), s->getY() - 20, s->getWidth(), 18,
            juce::Justification::centred);

    g.setColour(juce::Colours::white.withAlpha(0.7f));
    g.setFont(juce::Font(juce::FontOptions(14.0f)));
    g.drawText("BAKR AUDIO TECHNOLOGY  •  VST3", 0, getHeight()-28, getWidth(), 20,
        juce::Justification::centred);
}

void BAKRSkyAudioProcessorEditor::resized()
{
    title.setBounds(20, 15, getWidth()-40, 50);
    const int top = 92, h = 150, w = (getWidth()-40)/3;
    threshold.setBounds(20, top, w, h);
    ratio.setBounds(20+w, top, w, h);
    attack.setBounds(20+2*w, top, w, h);
    release.setBounds(20, top+h+30, w, h);
    makeup.setBounds(20+w, top+h+30, w, h);
    mix.setBounds(20+2*w, top+h+30, w, h);
}
