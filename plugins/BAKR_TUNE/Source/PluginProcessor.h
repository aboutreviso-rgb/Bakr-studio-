#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include "TuneDSP.h"

// Une mesure de hauteur envoyée à l'interface (en notes MIDI, -1 = pas de voix)
struct PitchFrame { float in = -1.0f, out = -1.0f; int target = -1; };

class BakrTuneProcessor : public juce::AudioProcessor
{
public:
    BakrTuneProcessor();
    ~BakrTuneProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BAKR TUNE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "BAKR TUNE"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Gammes
    static const juce::StringArray& scaleNames();
    static int scaleMask (int scaleIndex, int key);   // masque 12 bits des notes de la gamme
    int scaleNotesMask() const;                       // gamme seule
    int allowedMask() const;                          // gamme moins les notes retirées
    void setParam (const juce::String& id, float value);

    // Préréglages
    static const juce::StringArray& presetNames();
    void applyPreset (int index);

    // Données pour l'interface (file sans verrou, 1 écrivain / 1 lecteur)
    static constexpr int kFifo = 4096;
    juce::AbstractFifo fifo { kFifo };
    std::array<PitchFrame, kFifo> frames;
    std::atomic<int> heldMask { 0 };
    std::atomic<float> inputLevel { 0.0f }, inputPeak { 0.0f }, outputLevel { 0.0f };

private:
    btune::PitchDetector detector;
    btune::Corrector corrector;
    btune::Psola shifter;

    double sr = 44100.0;
    int hop = 128, hopCount = 0;
    std::array<int, 128> noteCount {};
    juce::SmoothedValue<float> mixSm, gainSm;

    std::atomic<float>* pKey; std::atomic<float>* pScale; std::atomic<float>* pSpeed; std::atomic<float>* pHuman;
    std::atomic<float>* pFlex; std::atomic<float>* pFormant; std::atomic<float>* pTranspose; std::atomic<float>* pVoice;
    std::atomic<float>* pMidi; std::atomic<float>* pMix; std::atomic<float>* pOut; std::atomic<float>* pA4;
    std::atomic<float>* pCorr; std::atomic<float>* pMode; std::atomic<float>* pDetune;
    std::array<std::atomic<float>*, 12> pOff {};
    float inPeak = 0, outPeak = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BakrTuneProcessor)
};
