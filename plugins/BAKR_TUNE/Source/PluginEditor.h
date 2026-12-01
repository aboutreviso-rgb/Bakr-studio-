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
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (14.0f)); }
    juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (14.0f)); }
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

// Courbe de hauteur : entrée (gris) et sortie corrigée (couleur) sur une grille de notes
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

// Grande note + écart en cents
class NoteDisplay : public juce::Component
{
public:
    void set (const PitchFrame& f, float level) { frame = f; lvl = level; repaint(); }
    void paint (juce::Graphics&) override;
private:
    PitchFrame frame;
    float lvl = 0, shownCents = 0;
};

// Clavier d'une octave : notes de la gamme, notes retirées, note cible, notes MIDI
class Keyboard : public juce::Component
{
public:
    explicit Keyboard (BakrTuneProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void update (int target, int held);
private:
    juce::Rectangle<float> keyRect (int pc) const;
    int hitTest (juce::Point<float>) const;
    BakrTuneProcessor& proc;
    int targetPc = -1, heldMask = 0, lastSig = -1;
};
} // namespace btune

class BakrTuneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BakrTuneEditor (BakrTuneProcessor&);
    ~BakrTuneEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void pullFrames();   // lit les mesures envoyées par l'audio (aussi utilisé par l'outil de capture)

private:
    void timerCallback() override { pullFrames(); }
    void addKnob (const juce::String& id, const juce::String& title);

    BakrTuneProcessor& proc;
    btune::LnF lnf;
    btune::PitchGraph graph;
    btune::NoteDisplay note;
    btune::Keyboard keys;

    juce::ComboBox presetBox, keyBox, scaleBox, voiceBox;
    juce::TextButton midiBtn, resetNotesBtn;
    juce::Label keyLbl, scaleLbl, voiceLbl, presetLbl, kbLbl;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt, voiceAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> midiAtt;

    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::Label> knobLabels;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtts;

    PitchFrame lastFrame;
    int silentTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BakrTuneEditor)
};
