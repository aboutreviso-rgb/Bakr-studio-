#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace btune
{
class LnF : public juce::LookAndFeel_V4
{
public:
    LnF();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

// Grand potentiomètre dans son panneau : titre, graduations, 0 / max, valeur dans une pastille
class KnobPanel : public juce::Component
{
public:
    KnobPanel (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& title,
               juce::Colour accent, const juce::String& lo, const juce::String& hi, bool small = false);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    juce::Slider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
    juce::String title, lo, hi;
    juce::Colour accent;
    bool small;
};

// Cadran central : note, gamme, aiguille des cents, état « In Tune »
class TuneGauge : public juce::Component
{
public:
    void set (const PitchFrame& f, const juce::String& scale) { frame = f; scaleName = scale; repaint(); }
    void paint (juce::Graphics&) override;
private:
    PitchFrame frame;
    juce::String scaleName;
    float shownCents = 0;
};

// Courbe de hauteur
class PitchGraph : public juce::Component
{
public:
    void push (const PitchFrame& f) { hist[(size_t) pos] = f; pos = (pos + 1) % kLen; }
    void setMask (int m) { mask = m; }
    void paint (juce::Graphics&) override;
private:
    static constexpr int kLen = 1100;
    std::array<PitchFrame, kLen> hist {};
    int pos = 0, mask = 0;
    float centre = 60.0f;
};

// Interrupteur ON / OFF
class Switch : public juce::Button
{
public:
    Switch() : juce::Button ("switch") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool, bool) override;
};

// Clavier de piano sur 5 octaves : note corrigée, notes autorisées, notes MIDI
class Piano : public juce::Component
{
public:
    explicit Piano (BakrTuneProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void update (int targetMidi, int held);
private:
    static constexpr int kLo = 36, kHi = 96;   // Do2 à Do7
    juce::Rectangle<float> keyRect (int midi) const;
    int hit (juce::Point<float>) const;
    BakrTuneProcessor& proc;
    int target = -1, heldMask = 0, lastSig = -1;
};

// Vumètre vertical à LED
class LedMeter : public juce::Component
{
public:
    void set (float peak) { const float db = juce::Decibels::gainToDecibels (peak, -60.0f); level = juce::jmax (db, level - 1.5f); repaint(); }
    void paint (juce::Graphics&) override;
private:
    float level = -60.0f;
};
} // namespace btune

class BakrTuneEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit BakrTuneEditor (BakrTuneProcessor&);
    ~BakrTuneEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void pullFrames();   // lit les mesures envoyées par l'audio (aussi utilisé par l'outil de capture)

private:
    void timerCallback() override { pullFrames(); }
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate_(); }
    void triggerAsyncUpdate_() { juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<BakrTuneEditor> (this)] { if (sp) sp->updateMode(); }); }
    void updateMode();
    void showSettings();
    void paintHeader (juce::Graphics&);

    BakrTuneProcessor& proc;
    btune::LnF lnf;
    btune::KnobPanel speed, flex, human, mix, formant, detune, transpose;
    btune::TuneGauge gauge;
    btune::PitchGraph graph;
    btune::Switch corrSwitch;
    btune::Piano piano;
    btune::LedMeter meterIn, meterOut;

    juce::ComboBox keyBox, scaleBox;
    juce::TextButton modeBtn[3], gearBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> corrAtt;

    PitchFrame lastFrame;
    float barPhase = 0;
    bool graphMode = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BakrTuneEditor)
};
