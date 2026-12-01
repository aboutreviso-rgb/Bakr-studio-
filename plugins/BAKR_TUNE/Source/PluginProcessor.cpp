#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

// Plages de voix : fréquences mini / maxi détectées
constexpr float kVoiceLo[4] = { 140.0f, 80.0f, 65.0f, 65.0f };
constexpr float kVoiceHi[4] = { 1100.0f, 800.0f, 450.0f, 1100.0f };
constexpr double kShifterMinHz = 64.0;
constexpr float kFormantRange = 3.0f;   // demi-tons

const int kScaleIntervals[][13] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, -1 },   // Chromatique
    { 0, 2, 4, 5, 7, 9, 11, -1 },                  // Majeure
    { 0, 2, 3, 5, 7, 8, 10, -1 },                  // Mineure
    { 0, 2, 3, 5, 7, 8, 11, -1 },                  // Mineure harmonique
    { 0, 2, 4, 7, 9, -1 },                         // Pentatonique majeure
    { 0, 3, 5, 7, 10, -1 },                        // Pentatonique mineure
    { 0, 3, 5, 6, 7, 10, -1 },                     // Blues
    { 0, 2, 3, 5, 7, 9, 10, -1 },                  // Dorienne
    { 0, 1, 3, 5, 7, 8, 10, -1 },                  // Phrygienne
    { 0, 2, 4, 5, 7, 9, 10, -1 },                  // Mixolydienne
    { 0, 1, 4, 5, 7, 8, 10, -1 },                  // Orientale (Hijaz)
};
}

//==============================================================================
const juce::StringArray& BakrTuneProcessor::scaleNames()
{
    static const juce::StringArray n { "Chromatic", "Major", "Minor", "Harmonic Minor", "Major Pentatonic", "Minor Pentatonic",
                                       "Blues", "Dorian", "Phrygian", "Mixolydian", "Hijaz (Oriental)" };
    return n;
}

int BakrTuneProcessor::scaleMask (int scaleIndex, int key)
{
    scaleIndex = juce::jlimit (0, (int) std::size (kScaleIntervals) - 1, scaleIndex);
    int m = 0;
    for (int i = 0; i < 13 && kScaleIntervals[scaleIndex][i] >= 0; ++i)
        m |= 1 << ((kScaleIntervals[scaleIndex][i] + key) % 12);
    return m;
}

int BakrTuneProcessor::scaleNotesMask() const
{
    return scaleMask ((int) pScale->load(), (int) pKey->load());
}

int BakrTuneProcessor::allowedMask() const
{
    int m = scaleNotesMask();
    for (int i = 0; i < 12; ++i) if (pOff[(size_t) i]->load() > 0.5f) m &= ~(1 << i);
    return m;
}

void BakrTuneProcessor::setParam (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

const juce::StringArray& BakrTuneProcessor::presetNames()
{
    static const juce::StringArray n { "Natural (R&B, ballad)", "Afro / Amapiano", "Melodic Rap", "Trap / Drill (hard)",
                                       "Robot (hard tune)", "Deep Voice", "High Voice", "Soft (light correction)" };
    return n;
}

void BakrTuneProcessor::applyPreset (int index)
{
    struct P { float speed, human, flex, formant, transpose, mix; };
    static const P presets[] = {
        { 110.0f, 60.0f, 40.0f,  0.0f,   0.0f, 100.0f },
        {  35.0f, 30.0f, 16.0f,  0.0f,   0.0f, 100.0f },
        {  18.0f, 15.0f,  8.0f,  0.0f,   0.0f, 100.0f },
        {   6.0f,  0.0f,  0.0f,  0.0f,   0.0f, 100.0f },
        {   0.0f,  0.0f,  0.0f,  0.0f,   0.0f, 100.0f },
        {  25.0f, 10.0f,  0.0f, -2.5f,  -5.0f, 100.0f },
        {  25.0f, 10.0f,  0.0f,  2.0f,   5.0f, 100.0f },
        { 200.0f, 80.0f, 60.0f,  0.0f,   0.0f, 100.0f },
    };
    if (index < 0 || index >= (int) std::size (presets)) return;
    const auto& p = presets[index];
    setParam ("speed", p.speed); setParam ("humanize", p.human); setParam ("flex", p.flex);
    setParam ("formant", p.formant); setParam ("transpose", p.transpose); setParam ("mix", p.mix);
    setParam ("correction", 1.0f); setParam ("detune", 0.0f);
    if (pMode->load() > 1.5f) setParam ("mode", 0.0f);
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout BakrTuneProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> v;
    const StringArray keys { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, U ("Tonalit\xc3\xa9"), keys, 0));
    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, U ("Gamme"), scaleNames(), 2));

    auto msText = [] (float x, int) { return x < 0.5f ? U ("0 ms (Robot)") : String (roundToInt (x)) + " ms"; };
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "speed", 1 }, U ("Vitesse"),
        NormalisableRange<float> (0.0f, 400.0f, 0.1f, 0.4f), 20.0f, AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "humanize", 1 }, U ("Humaniser"),
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("%")
            .withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x)) + " %"; })));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "flex", 1 }, U ("Flex-Tune"),
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("%")
            .withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x)) + " %"; })));
    v.push_back (std::make_unique<AudioParameterBool> (ParameterID { "correction", 1 }, U ("Correction"), true));
    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, U ("Mode"), StringArray { "Auto", "Graph", "Classic" }, 0));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "detune", 1 }, U ("Detune"),
        NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("ct")
            .withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x)) + " ct"; })));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "formant", 1 }, U ("Formant"),
        NormalisableRange<float> (-kFormantRange, kFormantRange, 0.01f), 0.0f, AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x / kFormantRange * 100.0f)) + " %"; })));
    v.push_back (std::make_unique<AudioParameterInt> (ParameterID { "transpose", 1 }, U ("Transposer"), -12, 12, 0,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int x, int) { return x == 0 ? U ("0 st") : (x > 0 ? "+" : "") + String (x) + U (" st"); })));
    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "voice", 1 }, U ("Voix"),
        StringArray { "Soprano", "Alto / Tenor", "Low Male", "Instrument" }, 1));
    v.push_back (std::make_unique<AudioParameterBool> (ParameterID { "midi", 1 }, U ("Cible MIDI"), false));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, U ("Mix"),
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, AudioParameterFloatAttributes().withLabel ("%")
            .withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x)) + " %"; })));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, U ("Sortie"),
        NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float x, int) { return (x > 0.05f ? "+" : "") + String (x, 1) + " dB"; })));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "a4", 1 }, U ("Diapason La"),
        NormalisableRange<float> (430.0f, 450.0f, 0.1f), 440.0f, AudioParameterFloatAttributes().withLabel ("Hz")
            .withStringFromValueFunction ([] (float x, int) { return String (x, 1) + " Hz"; })));
    for (int i = 0; i < 12; ++i)
        v.push_back (std::make_unique<AudioParameterBool> (ParameterID { "off" + String (i), 1 }, U ("Retirer ") + keys[i], false));

    return { v.begin(), v.end() };
}

BakrTuneProcessor::BakrTuneProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BAKR_TUNE", createLayout())
{
    pKey = apvts.getRawParameterValue ("key");           pScale = apvts.getRawParameterValue ("scale");
    pSpeed = apvts.getRawParameterValue ("speed");       pHuman = apvts.getRawParameterValue ("humanize");
    pFlex = apvts.getRawParameterValue ("flex");         pFormant = apvts.getRawParameterValue ("formant");
    pTranspose = apvts.getRawParameterValue ("transpose"); pVoice = apvts.getRawParameterValue ("voice");
    pMidi = apvts.getRawParameterValue ("midi");         pMix = apvts.getRawParameterValue ("mix");
    pOut = apvts.getRawParameterValue ("output");        pA4 = apvts.getRawParameterValue ("a4");
    pCorr = apvts.getRawParameterValue ("correction");   pMode = apvts.getRawParameterValue ("mode");
    pDetune = apvts.getRawParameterValue ("detune");
    for (int i = 0; i < 12; ++i) pOff[(size_t) i] = apvts.getRawParameterValue ("off" + juce::String (i));
}

bool BakrTuneProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void BakrTuneProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    detector.prepare (sr);
    shifter.prepare (sr, kShifterMinHz, std::pow (2.0, -kFormantRange / 12.0));
    corrector.reset();
    hop = juce::jmax (32, (int) std::round (sr * 0.0029));   // ~2,9 ms entre deux analyses
    hopCount = 0;
    noteCount.fill (0); heldMask = 0;
    mixSm.reset (sr, 0.05); mixSm.setCurrentAndTargetValue (pMix->load() * 0.01f);
    gainSm.reset (sr, 0.05); gainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    setLatencySamples (shifter.getLatency());
}

void BakrTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
    const int ns = buffer.getNumSamples();
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, ns);
    if (numCh == 0) return;

    // Notes MIDI tenues (mode Cible MIDI)
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) ++noteCount[(size_t) msg.getNoteNumber()];
        else if (msg.isNoteOff()) noteCount[(size_t) msg.getNoteNumber()] = juce::jmax (0, noteCount[(size_t) msg.getNoteNumber()] - 1);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) noteCount.fill (0);
    }
    int held = 0;
    for (int k = 0; k < 128; ++k) if (noteCount[(size_t) k] > 0) held |= 1 << (k % 12);
    heldMask = held;

    const int voice = juce::jlimit (0, 3, (int) pVoice->load());
    detector.setRange (kVoiceLo[voice], kVoiceHi[voice]);
    shifter.setFormant (std::pow (2.0, pFormant->load() / 12.0));
    const int allowed = (pMidi->load() > 0.5f && held != 0) ? held : allowedMask();
    const bool classic = pMode->load() > 1.5f, correct = pCorr->load() > 0.5f;
    const double speed = pSpeed->load();
    const double human = classic ? 0.0 : pHuman->load() * 0.01, flex = classic ? 0.0 : pFlex->load() * 0.5;
    const double transpose = pTranspose->load() + pDetune->load() * 0.01, a4 = pA4->load();
    corrector.hysteresis = classic ? 0.04 : 0.18;
    mixSm.setTargetValue (pMix->load() * 0.01f);
    gainSm.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));

    float* ch[2] = { buffer.getWritePointer (0), buffer.getWritePointer (numCh > 1 ? 1 : 0) };
    float x[2], y[2], d[2];
    for (int i = 0; i < ns; ++i)
    {
        x[0] = ch[0][i]; x[1] = numCh > 1 ? ch[1][i] : x[0];
        detector.push (numCh > 1 ? 0.5f * (x[0] + x[1]) : x[0]);

        if (++hopCount >= hop)
        {
            hopCount = 0;
            const float f0 = detector.detect (0.0025f);
            const bool voiced = f0 > 0.0f;
            const double midiIn = voiced ? 69.0 + 12.0 * std::log2 (f0 / a4) : 0.0;
            const double sh = correct ? corrector.update (voiced, midiIn, allowed, hop / sr, speed, human, flex) : 0.0;
            if (! correct) corrector.reset();
            const double total = voiced ? sh + transpose : 0.0;
            shifter.setPitch (voiced ? sr / f0 : 0.0, std::pow (2.0, total / 12.0), voiced);

            if (fifo.getFreeSpace() > 0)
            {
                int s1, n1, s2, n2;
                fifo.prepareToWrite (1, s1, n1, s2, n2);
                if (n1 > 0) frames[(size_t) s1] = { voiced ? (float) midiIn : -1.0f, voiced ? (float) (midiIn + total) : -1.0f, voiced ? corrector.target : -1 };
                fifo.finishedWrite (n1 + n2);
            }
            inputLevel = detector.getLevel();
        }

        shifter.process (x, y, d, numCh);
        const float mx = mixSm.getNextValue(), g = gainSm.getNextValue();
        ch[0][i] = (d[0] + (y[0] - d[0]) * mx) * g;
        if (numCh > 1) ch[1][i] = (d[1] + (y[1] - d[1]) * mx) * g;
        outPeak = juce::jmax (outPeak * 0.9997f, std::abs (ch[0][i]));
        inPeak = juce::jmax (inPeak * 0.9997f, std::abs (x[0]));
    }
    outputLevel = outPeak; inputPeak = inPeak;
}

//==============================================================================
void BakrTuneProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void BakrTuneProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* BakrTuneProcessor::createEditor() { return new BakrTuneEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BakrTuneProcessor(); }
