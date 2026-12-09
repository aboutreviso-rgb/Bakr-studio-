// BAKR REVERB TIME — calcule les temps de reverb (pré-délai + decay) en rythme avec le tempo,
// de la plus petite ambiance au grand hall, + les temps de delay. Lit le BPM de FL Studio.
// Le son passe sans être modifié (outil de calcul).
#include <JuceHeader.h>
#include "../../Common/BakrUI.h"

#define T(x) juce::String::fromUTF8 (x)

namespace
{
    // une pièce = durée totale (en noires) + pré-délai (en noires) ; decay = total - pré-délai
    struct Space { const char* name; const char* hint; double totalBeats; double preBeats; const char* totalTxt; const char* preTxt; };
    const Space kSpaces[] = {
        { "Ambiance serrée",   "voix rap, percus, donner de l'air sans reverb",   0.5,  4.0 / 512.0, "1/8",           "1/512" },
        { "Petite pièce",      "voix lead, caisse claire, guitare",               1.0,  4.0 / 256.0, "1/4",           "1/256" },
        { "Chambre",           "voix chaude, chœurs, piano",                      1.5,  4.0 / 256.0, "1/4 pointée",   "1/256" },
        { "Grande pièce",      "batterie, instruments, voix qui respire",         2.0,  4.0 / 128.0, "1/2",           "1/128" },
        { "Plate",             "voix lead pop / Afro, caisse claire brillante",   3.0,  4.0 / 128.0, "1/2 pointée",   "1/128" },
        { "Hall",              "ballades, refrains, cordes, pads",                4.0,  4.0 / 64.0,  "1 mesure",      "1/64" },
        { "Grand hall",        "effets, intros, voix très lentes, gospel",        8.0,  4.0 / 32.0,  "2 mesures",     "1/32" },
    };
    constexpr int kNumSpaces = 7;

    const char* kNotes[] = { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" };
    const double kNoteBeats[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 };

    juce::String ms (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " s" : (v < 100 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms"; }
}

//==============================================================================
class ReverbTime : public juce::AudioProcessor
{
public:
    ReverbTime()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          apvts (*this, nullptr, "BAKR_REVERBTIME", layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        using namespace bakr;
        Layout l;
        addFloat (l, "bpm", "BPM manuel", 40, 240, 100, "BPM", 0, 1);
        addBool (l, "useHost", "BPM de FL Studio", true);
        addChoice (l, "feel", "Rythme", { "Normal", T("Pointé"), "Triolet" }, 0);
        return l;
    }
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    const juce::String getName() const override { return "BAKR REVERB TIME"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto o = l.getMainOutputChannelSet();
        return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == o;
    }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override
    {
        // le son passe tel quel ; on lit seulement le tempo du projet
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm()) hostBpm.store (*b);
    }

    double currentBpm() const
    {
        const double h = hostBpm.load();
        return (p ("useHost") > 0.5f && h > 1.0) ? h : (double) p ("bpm");
    }
    bool hostKnown() const { return hostBpm.load() > 1.0; }

    void getStateInformation (juce::MemoryBlock& d) override { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
    void setStateInformation (const void* data, int size) override { if (auto x = getXmlFromBinary (data, size)) apvts.replaceState (juce::ValueTree::fromXml (*x)); }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<double> hostBpm { 0.0 };
};

//==============================================================================
namespace ru
{
    const juce::Colour bg (0xff16181c), panel (0xff1f2227), row (0xff23272d), txt (0xffeceef1), dim (0xff8d949e),
                       accent (0xff6fd0ff), orange (0xffffb347), green (0xff5fe08a), line (0x1effffff);
    inline void text (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float size, juce::Colour c, bool bold = false, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
        g.setColour (c); g.drawFittedText (s, r.toNearestInt(), j, 2, 0.9f);
    }
}

class ReverbTimeContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1060, H = 700;

    explicit ReverbTimeContent (ReverbTime& p) : proc (p)
    {
        setLookAndFeel (&lnf);
        bpm.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        bpm.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        bpm.setRotaryParameters (-0.75f * juce::MathConstants<float>::pi, 0.75f * juce::MathConstants<float>::pi, true);
        bpm.getProperties().set ("look", "chrome"); bpm.getProperties().set ("tick", ru::txt.toString());
        addAndMakeVisible (bpm);
        bpmAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "bpm", bpm);

        auto pill = [this] (juce::TextButton& b)
        {
            b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b2f35));
            b.setColour (juce::TextButton::buttonOnColourId, ru::accent);
            b.setColour (juce::TextButton::textColourOffId, ru::txt);
            b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
            addAndMakeVisible (b);
        };
        pill (hostBtn); hostBtn.setClickingTogglesState (true);
        hostAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "useHost", hostBtn);
        pill (tapBtn);
        tapBtn.onClick = [this] { tap(); };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = feelBtns.add (new juce::TextButton (i == 0 ? "NORMAL" : i == 1 ? T("POINTÉ") : "TRIOLET"));
            pill (*b);
            b->onClick = [this, i] { if (auto* prm = proc.apvts.getParameter ("feel")) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i)); prm->endChangeGesture(); } };
        }

        bpm.setBounds (60, 76, 70, 70);
        hostBtn.setBounds (300, 84, 170, 28);
        tapBtn.setBounds (300, 118, 170, 28);
        for (int i = 0; i < 3; ++i) feelBtns[i]->setBounds (520 + i * 104, 100, 98, 30);
        startTimerHz (10);
    }
    ~ReverbTimeContent() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        using namespace ru;
        g.fillAll (bg);
        text (g, "BAKR", { 24, 14, 90, 30 }, 24, txt, true);
        text (g, "REVERB TIME", { 106, 18, 200, 24 }, 17, accent, true);
        text (g, T("temps de reverb et de delay en rythme avec ton morceau"), { 300, 18, 460, 24 }, 13, dim);
        if (copied.isNotEmpty()) text (g, T("Copié : ") + copied, { 760, 18, 280, 24 }, 12, green, true, juce::Justification::centredRight);

        // tempo
        const double b = proc.currentBpm();
        g.setColour (panel); g.fillRoundedRectangle (juce::Rectangle<float> (20, 60, W - 40, 100), 10);
        text (g, juce::String (b, 1), { 150, 76, 140, 44 }, 40, txt, true);
        text (g, "BPM", { 150, 118, 140, 20 }, 13, dim, true);
        text (g, proc.p ("useHost") > 0.5f ? (proc.hostKnown() ? T("tempo lu dans FL Studio") : T("lance la lecture pour lire le tempo"))
                                           : T("tempo manuel (bouton ou TAP)"), { 150, 136, 150, 18 }, 10.5f, accent);
        text (g, "RYTHME", { 520, 78, 200, 16 }, 10.5f, dim, true);
        text (g, T("Clique sur un temps pour le copier, puis colle-le dans ta reverb (Ctrl+V)."), { 520, 134, 500, 18 }, 10.5f, dim);

        // tableau des reverbs
        const double beatMs = 60000.0 / b;
        const int feel = (int) proc.p ("feel");
        const double mul = feel == 1 ? 1.5 : feel == 2 ? 2.0 / 3.0 : 1.0;
        auto head = juce::Rectangle<float> (20, 176, W - 40, 26);
        text (g, "REVERB", head.withX (36).withWidth (170), 11, dim, true);
        text (g, T("PRÉ-DÉLAI"), head.withX (380).withWidth (110), 11, dim, true);
        text (g, "DECAY", head.withX (500).withWidth (110), 11, dim, true);
        text (g, "TOTAL", head.withX (620).withWidth (110), 11, dim, true);
        text (g, T("LONGUEUR (dans la mesure)"), head.withX (740).withWidth (280), 11, dim, true);
        cells.clear();
        const double maxMs = kSpaces[kNumSpaces - 1].totalBeats * beatMs * 1.5;
        for (int i = 0; i < kNumSpaces; ++i)
        {
            const auto& sp = kSpaces[i];
            const double pre = sp.preBeats * beatMs * mul, total = sp.totalBeats * beatMs * mul, decay = total - pre;
            auto r = juce::Rectangle<float> (20, 206.0f + i * 44.0f, W - 40, 40);
            g.setColour (i % 2 ? row : row.brighter (0.04f)); g.fillRoundedRectangle (r, 6);
            text (g, T(sp.name), { 36, r.getY() + 2, 330, 20 }, 15, txt, true);
            text (g, T(sp.hint), { 36, r.getY() + 21, 330, 16 }, 10.5f, dim);
            auto cell = [&] (float x, double v, const juce::String& sub, juce::Colour c)
            {
                auto cr = juce::Rectangle<float> (x, r.getY() + 3, 110, 34);
                g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (cr, 5);
                text (g, ms (v), cr.withHeight (20).translated (0, 1), 14, c, true, juce::Justification::centred);
                text (g, sub, cr.withTrimmedTop (19), 9.5f, dim, false, juce::Justification::centred);
                cells.push_back ({ cr, juce::String (v, 1) });
            };
            cell (380, pre, T(sp.preTxt), orange);
            cell (500, decay, juce::String (decay / 1000.0, 2) + " s", accent);
            cell (620, total, T(sp.totalTxt), txt);
            // barre : pré-délai + decay
            auto bar = juce::Rectangle<float> (740, r.getY() + 13, 280, 14);
            g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (bar, 4);
            const float wp = (float) (pre / maxMs) * bar.getWidth(), wd = (float) (decay / maxMs) * bar.getWidth();
            g.setColour (orange); g.fillRect (bar.getX(), bar.getY(), wp, bar.getHeight());
            juce::ColourGradient gr (accent, bar.getX() + wp, 0, accent.withAlpha (0.1f), bar.getX() + wp + wd, 0, false);
            g.setGradientFill (gr); g.fillRect (bar.getX() + wp, bar.getY(), wd, bar.getHeight());
            for (int beat = 1; beat * beatMs < maxMs; ++beat)
            {
                const float x = bar.getX() + (float) (beat * beatMs / maxMs) * bar.getWidth();
                g.setColour (beat % 4 == 0 ? juce::Colours::white.withAlpha (0.5f) : juce::Colours::white.withAlpha (0.12f));
                g.drawVerticalLine ((int) x, bar.getY() - (beat % 4 == 0 ? 3 : 0), bar.getBottom() + (beat % 4 == 0 ? 3 : 0));
            }
        }

        // tableau des delays
        const float dy = 528;
        g.setColour (panel); g.fillRoundedRectangle (juce::Rectangle<float> (20, dy, W - 40, 158), 10);
        text (g, "DELAY", { 36, dy + 8, 200, 18 }, 12, accent, true);
        text (g, "NORMAL", { 36, dy + 52, 90, 20 }, 11, dim, true);
        text (g, T("POINTÉ"), { 36, dy + 84, 90, 20 }, 11, dim, true);
        text (g, "TRIOLET", { 36, dy + 116, 90, 20 }, 11, dim, true);
        for (int n = 0; n < 6; ++n)
        {
            const float x = 140.0f + n * 148.0f;
            text (g, kNotes[n], { x, dy + 28, 136, 18 }, 13, txt, true, juce::Justification::centred);
            const double base = kNoteBeats[n] * beatMs;
            const double vals[3] = { base, base * 1.5, base * 2.0 / 3.0 };
            for (int k = 0; k < 3; ++k)
            {
                auto cr = juce::Rectangle<float> (x, dy + 50 + k * 32.0f, 136, 26);
                g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (cr, 5);
                text (g, ms (vals[k]), cr, 13, k == feel ? accent : txt, k == feel, juce::Justification::centred);
                cells.push_back ({ cr, juce::String (vals[k], 1) });
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (auto& c : cells)
            if (c.r.contains (e.position))
            {
                juce::SystemClipboard::copyTextToClipboard (c.value);
                copied = c.value + " ms";
                repaint();
                return;
            }
    }

private:
    struct Cell { juce::Rectangle<float> r; juce::String value; };

    void tap()
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (! taps.empty() && now - taps.back() > 2000.0) taps.clear();
        taps.push_back (now);
        if (taps.size() > 8) taps.erase (taps.begin());
        if (taps.size() >= 2)
        {
            const double avg = (taps.back() - taps.front()) / (double) (taps.size() - 1);
            const double v = juce::jlimit (40.0, 240.0, 60000.0 / avg);
            if (auto* prm = proc.apvts.getParameter ("useHost")) prm->setValueNotifyingHost (0.0f);
            if (auto* prm = proc.apvts.getParameter ("bpm")) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v)); prm->endChangeGesture(); }
        }
    }

    void timerCallback() override
    {
        const int feel = (int) proc.p ("feel");
        for (int i = 0; i < 3; ++i) feelBtns[i]->setToggleState (i == feel, juce::dontSendNotification);
        repaint();
    }

    ReverbTime& proc;
    bakr::LookAndFeel lnf;
    juce::Slider bpm;
    juce::TextButton hostBtn { "BPM DE FL STUDIO" }, tapBtn { "TAP (tape le tempo)" };
    juce::OwnedArray<juce::TextButton> feelBtns;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bpmAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> hostAtt;
    std::vector<Cell> cells;
    std::vector<double> taps;
    juce::String copied;
};

class ReverbTimeEditor : public juce::AudioProcessorEditor
{
public:
    explicit ReverbTimeEditor (ReverbTime& p) : AudioProcessorEditor (&p), content (p)
    {
        addAndMakeVisible (content);
        content.setBounds (0, 0, ReverbTimeContent::W, ReverbTimeContent::H);
        setResizable (true, true);
        setResizeLimits (ReverbTimeContent::W / 2, ReverbTimeContent::H / 2, ReverbTimeContent::W * 2, ReverbTimeContent::H * 2);
        if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) ReverbTimeContent::W / ReverbTimeContent::H);
        setSize (ReverbTimeContent::W, ReverbTimeContent::H);
    }
    void resized() override { content.setTransform (juce::AffineTransform::scale ((float) getWidth() / ReverbTimeContent::W)); }
private:
    ReverbTimeContent content;
};

juce::AudioProcessorEditor* ReverbTime::createEditor() { return new ReverbTimeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ReverbTime(); }
