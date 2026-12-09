// BAKR REVERB TIME PRO — temps de reverb (pré-délai + decay) en rythme, de l'ambiance au grand hall,
// + delays, release de compresseur, vitesses de LFO, + un moteur de reverb synchronisé au tempo
// (8 lignes FDN, diffusion, ducking, coupe-bas / coupe-haut, largeur). Lit le BPM de FL Studio.
// Moteur coupé par défaut : le son passe alors sans aucune modification.
#include <JuceHeader.h>
#include "../../Common/BakrUI.h"

#define T(x) juce::String::fromUTF8 (x)

namespace
{
    // une pièce = durée totale (en noires) + pré-délai (en noires) ; decay = total - pré-délai ; size = taille du moteur
    struct Space { const char* name; const char* hint; double totalBeats; double preBeats; const char* totalTxt; const char* preTxt; float size, diffusion, damp; };
    const Space kSpaces[] = {
        { "Ambiance serrée", "voix rap, percus, donner de l'air sans reverb",  0.5, 4.0 / 512.0, "1/8",         "1/512", 0.25f, 0.55f, 0.35f },
        { "Petite pièce",    "voix lead, caisse claire, guitare",              1.0, 4.0 / 256.0, "1/4",         "1/256", 0.45f, 0.62f, 0.40f },
        { "Chambre",         "voix chaude, chœurs, piano",                     1.5, 4.0 / 256.0, "1/4 pointée", "1/256", 0.65f, 0.68f, 0.45f },
        { "Grande pièce",    "batterie, instruments, voix qui respire",        2.0, 4.0 / 128.0, "1/2",         "1/128", 0.90f, 0.70f, 0.45f },
        { "Plate",           "voix lead pop / Afro, caisse claire brillante",  3.0, 4.0 / 128.0, "1/2 pointée", "1/128", 0.70f, 0.80f, 0.20f },
        { "Hall",            "ballades, refrains, cordes, pads",               4.0, 4.0 / 64.0,  "1 mesure",    "1/64",  1.40f, 0.75f, 0.50f },
        { "Grand hall",      "effets, intros, voix très lentes, gospel",       8.0, 4.0 / 32.0,  "2 mesures",   "1/32",  2.10f, 0.78f, 0.55f },
    };
    constexpr int kNumSpaces = 7;

    const char* kNotes[] = { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" };
    const double kNoteBeats[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 };

    juce::String ms (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " s" : (v < 100 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms"; }
    juce::String hz (double v) { return juce::String (v, v < 10 ? 2 : 1) + " Hz"; }
}

//==============================================================================
// moteur de reverb : pré-délai + 4 allpass de diffusion + FDN 8 lignes (Householder) amortie et modulée
class SyncVerb
{
public:
    void prepare (double sr)
    {
        fs = sr;
        pre.assign ((size_t) (fs * 2.2) + 8, 0.0f); preW = 0;
        for (int i = 0; i < 4; ++i) { ap[(size_t) i].buf.assign ((size_t) (fs * 0.02) + 8, 0.0f); ap[(size_t) i].w = 0; }
        for (auto& l : lines) { l.buf.assign ((size_t) (fs * 0.35) + 64, 0.0f); l.w = 0; l.lp = 0; }
        phase = 0;
        set (0.01, 1.0, 1.0f, 0.7f, 0.4f);
    }

    void set (double preSec, double rt60, float size, float diffusion, float damp)
    {
        preSamples = juce::jlimit (1, (int) pre.size() - 2, (int) (preSec * fs));
        static const double baseMs[8] = { 29.7, 37.1, 41.1, 43.7, 47.3, 53.9, 59.3, 67.1 };
        for (int i = 0; i < 8; ++i)
        {
            auto& l = lines[(size_t) i];
            l.len = juce::jlimit (16, (int) l.buf.size() - 40, (int) (baseMs[i] * 0.001 * fs * size));
            l.g = (float) std::pow (10.0, -3.0 * l.len / (juce::jmax (0.05, rt60) * fs));
        }
        static const double apMs[4] = { 4.77, 3.59, 12.73, 9.31 };
        for (int i = 0; i < 4; ++i) ap[(size_t) i].len = juce::jlimit (4, (int) ap[(size_t) i].buf.size() - 2, (int) (apMs[i] * 0.001 * fs * (0.6 + 0.4 * size)));
        apG = 0.45f + 0.3f * diffusion;
        dampK = 0.15f + 0.8f * (1.0f - damp);
    }

    inline void process (float inL, float inR, float& outL, float& outR)
    {
        pre[(size_t) preW] = 0.5f * (inL + inR);
        int rd = preW - preSamples; if (rd < 0) rd += (int) pre.size();
        float x = pre[(size_t) rd];
        if (++preW >= (int) pre.size()) preW = 0;
        const float side = 0.5f * (inL - inR);

        for (auto& a : ap)
        {
            int r = a.w - a.len; if (r < 0) r += (int) a.buf.size();
            const float d = a.buf[(size_t) r];
            const float v = x + d * apG;
            a.buf[(size_t) a.w] = v;
            x = d - v * apG;
            if (++a.w >= (int) a.buf.size()) a.w = 0;
        }

        phase += 0.6 / fs; if (phase > 1.0) phase -= 1.0;
        float o[8];
        float sum = 0;
        for (int i = 0; i < 8; ++i)
        {
            auto& l = lines[(size_t) i];
            const float mod = (float) (std::sin (2.0 * juce::MathConstants<double>::pi * (phase + i * 0.125)) * 6.0);
            float pos = (float) l.w - (float) l.len - mod;
            while (pos < 0) pos += (float) l.buf.size();
            const int i0 = (int) pos % (int) l.buf.size(); const float fr = pos - std::floor (pos);
            const int i1 = (i0 + 1) % (int) l.buf.size();
            o[i] = l.buf[(size_t) i0] + (l.buf[(size_t) i1] - l.buf[(size_t) i0]) * fr;
            sum += o[i];
        }
        const float hh = sum * 0.25f;   // Householder : 2/N
        for (int i = 0; i < 8; ++i)
        {
            auto& l = lines[(size_t) i];
            const float v = (o[i] - hh) * l.g;
            l.lp += dampK * (v - l.lp);
            l.buf[(size_t) l.w] = l.lp + x * 0.35f + (i & 1 ? side : -side) * 0.15f;
            if (++l.w >= (int) l.buf.size()) l.w = 0;
        }
        outL = 0.5f * (o[0] - o[2] + o[4] - o[6] + 0.5f * (o[1] + o[5]));
        outR = 0.5f * (o[1] - o[3] + o[5] - o[7] + 0.5f * (o[2] + o[6]));
    }

private:
    struct AP { std::vector<float> buf; int w = 0, len = 100; };
    struct Line { std::vector<float> buf; int w = 0, len = 1000; float g = 0.8f, lp = 0; };
    double fs = 48000, phase = 0;
    std::vector<float> pre; int preW = 0, preSamples = 1;
    std::array<AP, 4> ap; float apG = 0.6f;
    std::array<Line, 8> lines; float dampK = 0.6f;
};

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
        addBool (l, "engine", "Moteur reverb", false);
        juce::StringArray sp; for (auto& s : kSpaces) sp.add (T(s.name));
        addChoice (l, "space", "Piece", sp, 4);
        addFloat (l, "mix", "Mix", 0, 100, 25, "%", 0, 0);
        addFloat (l, "length", "Longueur", 50, 200, 100, "%", 0, 0);
        addFloat (l, "lowcut", "Coupe-bas", 20, 1000, 250, "Hz", 200, 0);
        addFloat (l, "highcut", "Coupe-haut", 2000, 20000, 9000, "Hz", 8000, 0);
        addFloat (l, "duck", "Ducking", 0, 100, 0, "%", 0, 0);
        addFloat (l, "width", "Largeur", 0, 150, 100, "%", 0, 0);
        return l;
    }
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    const juce::String getName() const override { return "BAKR REVERB TIME"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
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

    void prepareToPlay (double sr, int) override
    {
        fs = sr;
        verb.prepare (sr);
        lastKey.fill (-1.0f);
        for (auto& f : wetHp) f.reset();
        for (auto& f : wetLp) f.reset();
        duckEnv = 0;
        engineMix.reset (sr, 0.05); engineMix.setCurrentAndTargetValue (0.0f);
    }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm()) hostBpm.store (*b);

        const bool on = p ("engine") > 0.5f;
        engineMix.setTargetValue (on ? p ("mix") * 0.01f : 0.0f);
        if (! on && ! engineMix.isSmoothing() && engineMix.getCurrentValue() < 1e-5f) return;   // calculateur seul : son intact

        const int n = buffer.getNumSamples(), nCh = buffer.getNumChannels();
        if (n <= 0 || nCh <= 0) return;

        const int si = juce::jlimit (0, kNumSpaces - 1, (int) p ("space"));
        const auto& sp = kSpaces[si];
        const double beatSec = 60.0 / currentBpm();
        const int feel = (int) p ("feel");
        const double mul = feel == 1 ? 1.5 : feel == 2 ? 2.0 / 3.0 : 1.0;
        const double preSec = sp.preBeats * beatSec * mul;
        const double decaySec = juce::jmax (0.05, (sp.totalBeats * beatSec * mul - preSec) * p ("length") * 0.01);
        const float lc = p ("lowcut"), hc = p ("highcut");
        const std::array<float, 6> key { (float) si, (float) preSec, (float) decaySec, lc, hc, (float) fs };
        if (key != lastKey)
        {
            lastKey = key;
            // l'amortissement des aigus raccourcit la queue : on compense pour que le decay mesuré tombe sur la note
            const double rtEff = decaySec * (1.0 + 0.32 * juce::jmin (1.0, decaySec / 1.2) + 0.06 * juce::jmax (0.0, decaySec - 2.0));
            verb.set (preSec, rtEff, sp.size, sp.diffusion, sp.damp);
            for (auto& f : wetHp) f.highPass (fs, lc, 0.7);
            for (auto& f : wetLp) f.lowPass (fs, juce::jmin ((double) hc, fs * 0.45), 0.7);
        }
        const float duck = p ("duck") * 0.01f, width = p ("width") * 0.01f;
        const float dA = (float) std::exp (-1.0 / (0.005 * fs)), dR = (float) std::exp (-1.0 / (beatSec * 0.5 * mul * fs));

        float* L = buffer.getWritePointer (0);
        float* R = nCh > 1 ? buffer.getWritePointer (1) : nullptr;
        float wetPk = 0;
        for (int i = 0; i < n; ++i)
        {
            const float xl = L[i], xr = R ? R[i] : xl;
            float wl, wr;
            verb.process (xl, xr, wl, wr);
            wl = wetLp[0].process (wetHp[0].process (wl)); wr = wetLp[1].process (wetHp[1].process (wr));
            const float m = 0.5f * (wl + wr), s = 0.5f * (wl - wr) * width;
            wl = m + s; wr = m - s;
            const float lv = std::max (std::abs (xl), std::abs (xr));
            duckEnv = lv > duckEnv ? dA * duckEnv + (1 - dA) * lv : dR * duckEnv + (1 - dR) * lv;
            const float dg = 1.0f - duck * juce::jlimit (0.0f, 0.9f, duckEnv * 4.0f);
            const float mx = engineMix.getNextValue();
            L[i] = xl * (1.0f - mx * 0.5f) + wl * dg * mx * 1.4f;
            if (R) R[i] = xr * (1.0f - mx * 0.5f) + wr * dg * mx * 1.4f;
            wetPk = std::max (wetPk, std::abs (wl * dg));
        }
        wetLevel.store (std::max (wetPk, wetLevel.load()));
        duckLevel.store (duck * juce::jlimit (0.0f, 0.9f, duckEnv * 4.0f));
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
    std::atomic<float> wetLevel { 0.0f }, duckLevel { 0.0f };

private:
    double fs = 48000;
    SyncVerb verb;
    std::array<float, 6> lastKey {};
    std::array<bakr::Biquad, 2> wetHp, wetLp;
    float duckEnv = 0;
    juce::LinearSmoothedValue<float> engineMix;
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
    static constexpr int W = 1060, H = 960;

    explicit ReverbTimeContent (ReverbTime& p) : proc (p)
    {
        setLookAndFeel (&lnf);
        auto knob = [this] (juce::Slider& s, const char* id, const char* look)
        {
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRotaryParameters (-0.75f * juce::MathConstants<float>::pi, 0.75f * juce::MathConstants<float>::pi, true);
            s.getProperties().set ("look", look); s.getProperties().set ("tick", ru::txt.toString());
            s.setPopupDisplayEnabled (true, true, this);
            addAndMakeVisible (s);
            atts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s));
            if (auto* prm = proc.apvts.getParameter (id)) s.setDoubleClickReturnValue (true, proc.apvts.getParameterRange (id).convertFrom0to1 (prm->getDefaultValue()));
        };
        knob (bpm, "bpm", "chrome");
        knob (kMix, "mix", "chrome"); knob (kLen, "length", "black"); knob (kLow, "lowcut", "black");
        knob (kHigh, "highcut", "black"); knob (kDuck, "duck", "red"); knob (kWidth, "width", "grey");

        auto pill = [this] (juce::TextButton& b)
        {
            b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b2f35));
            b.setColour (juce::TextButton::buttonOnColourId, ru::accent);
            b.setColour (juce::TextButton::textColourOffId, ru::txt);
            b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
            addAndMakeVisible (b);
        };
        pill (hostBtn); hostBtn.setClickingTogglesState (true);
        batts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "useHost", hostBtn));
        pill (engineBtn); engineBtn.setClickingTogglesState (true);
        engineBtn.setColour (juce::TextButton::buttonOnColourId, ru::green);
        batts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "engine", engineBtn));
        pill (tapBtn);
        tapBtn.onClick = [this] { tap(); };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = feelBtns.add (new juce::TextButton (i == 0 ? "NORMAL" : i == 1 ? T("POINTÉ") : "TRIOLET"));
            pill (*b);
            b->onClick = [this, i] { setParam ("feel", (float) i); };
        }

        bpm.setBounds (60, 76, 70, 70);
        hostBtn.setBounds (300, 84, 170, 28);
        tapBtn.setBounds (300, 118, 170, 28);
        for (int i = 0; i < 3; ++i) feelBtns[i]->setBounds (520 + i * 104, 100, 98, 30);
        engineBtn.setBounds (36, 792, 180, 34);
        int x = 300;
        for (auto* s : { &kMix, &kLen, &kLow, &kHigh, &kDuck, &kWidth }) { s->setBounds (x - 26, 786, 52, 52); x += 125; }
        startTimerHz (15);
    }
    ~ReverbTimeContent() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        using namespace ru;
        g.fillAll (bg);
        text (g, "BAKR", { 24, 14, 90, 30 }, 24, txt, true);
        text (g, "REVERB TIME PRO", { 106, 18, 220, 24 }, 17, accent, true);
        text (g, T("temps de reverb, delay, release et LFO en rythme + reverb synchronisée"), { 330, 18, 440, 24 }, 12.5f, dim);
        if (copied.isNotEmpty()) text (g, T("Copié : ") + copied, { 780, 18, 260, 24 }, 12, green, true, juce::Justification::centredRight);

        const double b = proc.currentBpm();
        g.setColour (panel); g.fillRoundedRectangle (juce::Rectangle<float> (20, 60, W - 40, 100), 10);
        text (g, juce::String (b, 1), { 150, 76, 140, 44 }, 40, txt, true);
        text (g, "BPM", { 150, 118, 140, 20 }, 13, dim, true);
        text (g, proc.p ("useHost") > 0.5f ? (proc.hostKnown() ? T("tempo lu dans FL Studio") : T("lance la lecture pour lire le tempo"))
                                           : T("tempo manuel (bouton ou TAP)"), { 150, 136, 150, 18 }, 10.5f, accent);
        text (g, "RYTHME", { 520, 78, 200, 16 }, 10.5f, dim, true);
        text (g, T("Clique sur un temps pour le copier (Ctrl+V dans ta reverb). Clique sur un nom pour le moteur."), { 520, 134, 520, 18 }, 10.5f, dim);

        const double beatMs = 60000.0 / b;
        const int feel = (int) proc.p ("feel");
        const double mul = feel == 1 ? 1.5 : feel == 2 ? 2.0 / 3.0 : 1.0;
        const int sel = (int) proc.p ("space");
        const bool eng = proc.p ("engine") > 0.5f;
        auto head = juce::Rectangle<float> (20, 176, W - 40, 26);
        text (g, "REVERB", head.withX (36).withWidth (170), 11, dim, true);
        text (g, T("PRÉ-DÉLAI"), head.withX (380).withWidth (110), 11, dim, true);
        text (g, "DECAY", head.withX (500).withWidth (110), 11, dim, true);
        text (g, "TOTAL", head.withX (620).withWidth (110), 11, dim, true);
        text (g, T("LONGUEUR (dans la mesure)"), head.withX (740).withWidth (280), 11, dim, true);
        cells.clear(); rows.clear();
        const double maxMs = kSpaces[kNumSpaces - 1].totalBeats * beatMs * 1.5;
        for (int i = 0; i < kNumSpaces; ++i)
        {
            const auto& sp = kSpaces[i];
            const double pre = sp.preBeats * beatMs * mul, total = sp.totalBeats * beatMs * mul, decay = total - pre;
            auto r = juce::Rectangle<float> (20, 206.0f + i * 44.0f, W - 40, 40);
            g.setColour (i % 2 ? row : row.brighter (0.04f)); g.fillRoundedRectangle (r, 6);
            if (i == sel)
            {
                g.setColour ((eng ? green : accent).withAlpha (0.9f)); g.drawRoundedRectangle (r.reduced (0.5f), 6, 1.6f);
                g.fillRoundedRectangle (r.withWidth (5), 2);
            }
            text (g, T(sp.name), { 36, r.getY() + 2, 330, 20 }, 15, txt, true);
            text (g, T(sp.hint), { 36, r.getY() + 21, 330, 16 }, 10.5f, dim);
            rows.push_back ({ juce::Rectangle<float> (20, r.getY(), 350, r.getHeight()), i });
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
            auto bar = juce::Rectangle<float> (740, r.getY() + 13, 280, 14);
            g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (bar, 4);
            const float wp = (float) (pre / maxMs) * bar.getWidth(), wd = (float) (decay / maxMs) * bar.getWidth();
            g.setColour (orange); g.fillRect (bar.getX(), bar.getY(), juce::jmax (1.5f, wp), bar.getHeight());
            juce::ColourGradient gr (accent, bar.getX() + wp, 0, accent.withAlpha (0.1f), bar.getX() + wp + wd, 0, false);
            g.setGradientFill (gr); g.fillRect (bar.getX() + wp, bar.getY(), wd, bar.getHeight());
            for (int beat = 1; beat * beatMs < maxMs; ++beat)
            {
                const float x = bar.getX() + (float) (beat * beatMs / maxMs) * bar.getWidth();
                g.setColour (beat % 4 == 0 ? juce::Colours::white.withAlpha (0.5f) : juce::Colours::white.withAlpha (0.12f));
                g.drawVerticalLine ((int) x, bar.getY() - (beat % 4 == 0 ? 3 : 0), bar.getBottom() + (beat % 4 == 0 ? 3 : 0));
            }
        }

        // delay + release + LFO
        const float dy = 520;
        g.setColour (panel); g.fillRoundedRectangle (juce::Rectangle<float> (20, dy, W - 40, 232), 10);
        text (g, T("DELAY • RELEASE • LFO"), { 36, dy + 8, 300, 18 }, 12, accent, true);
        const char* rowNames[] = { "NORMAL", "POINTÉ", "TRIOLET", "RELEASE COMP", "LFO (Hz)" };
        for (int k = 0; k < 5; ++k) text (g, T(rowNames[k]), { 30, dy + 52 + k * 34.0f, 108, 22 }, 10.5f, dim, true);
        for (int n = 0; n < 6; ++n)
        {
            const float x = 140.0f + n * 148.0f;
            text (g, kNotes[n], { x, dy + 28, 136, 18 }, 13, txt, true, juce::Justification::centred);
            const double base = kNoteBeats[n] * beatMs;
            const double vals[3] = { base, base * 1.5, base * 2.0 / 3.0 };
            for (int k = 0; k < 3; ++k)
            {
                auto cr = juce::Rectangle<float> (x, dy + 50 + k * 34.0f, 136, 26);
                g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (cr, 5);
                text (g, ms (vals[k]), cr, 13, k == feel ? accent : txt, k == feel, juce::Justification::centred);
                cells.push_back ({ cr, juce::String (vals[k], 1) });
            }
            // release de compresseur : un peu moins que la note pour que le compresseur respire avec le beat
            const double rel = base * mul * 0.85;
            auto rr = juce::Rectangle<float> (x, dy + 152, 136, 26);
            g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (rr, 5);
            text (g, ms (rel), rr, 13, orange, false, juce::Justification::centred);
            cells.push_back ({ rr, juce::String (rel, 1) });
            const double fq = 1000.0 / (base * mul);
            auto lr = juce::Rectangle<float> (x, dy + 186, 136, 26);
            g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (lr, 5);
            text (g, hz (fq), lr, 13, green, false, juce::Justification::centred);
            cells.push_back ({ lr, juce::String (fq, 2) });
        }

        // moteur
        const float ey = 764;
        g.setColour (panel); g.fillRoundedRectangle (juce::Rectangle<float> (20, ey, W - 40, 180), 10);
        text (g, T("MOTEUR REVERB SYNCHRONISÉ"), { 36, ey + 6, 300, 18 }, 12, green, true);
        text (g, eng ? T("ACTIF : ") + T(kSpaces[sel].name) : T("coupé : le son passe sans changement"), { 36, ey + 66, 230, 16 }, 10.5f, eng ? green : dim, true);
        text (g, T("Pré-délai et decay suivent le tempo tout seuls."), { 36, ey + 84, 230, 30 }, 10, dim, false, juce::Justification::topLeft);
        const char* kl[] = { "MIX", "LONGUEUR", "COUPE-BAS", "COUPE-HAUT", "DUCKING", "LARGEUR" };
        const char* ki[] = { "mix", "length", "lowcut", "highcut", "duck", "width" };
        for (int k = 0; k < 6; ++k)
        {
            const float x = 300.0f + k * 125.0f;
            text (g, kl[k], { x - 55, ey + 78, 110, 14 }, 10.5f, txt, true, juce::Justification::centred);
            text (g, proc.apvts.getParameter (ki[k])->getCurrentValueAsText(), { x - 55, ey + 92, 110, 14 }, 10.5f, dim, false, juce::Justification::centred);
        }
        auto meter = [&] (const juce::String& l, float v, float y, juce::Colour c)
        {
            text (g, l, { 250, y, 120, 14 }, 10, dim, true);
            auto bb = juce::Rectangle<float> (370, y + 2, 650, 9);
            g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (bb, 4);
            g.setColour (c); g.fillRoundedRectangle (bb.withWidth (bb.getWidth() * juce::jlimit (0.0f, 1.0f, v)), 4);
        };
        meter ("REVERB", juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (wetSm, -60.0f) + 60.0f) / 60.0f), ey + 118, green);
        meter ("DUCKING", duckSm, ey + 138, orange);
        text (g, T("Astuce : mets-le sur une piste Send (MIX 100 %) et envoie plusieurs voix dessus."), { 36, ey + 158, 600, 14 }, 10, dim);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (auto& r : rows)
            if (r.r.contains (e.position)) { setParam ("space", (float) r.index); return; }
        for (auto& c : cells)
            if (c.r.contains (e.position))
            {
                juce::SystemClipboard::copyTextToClipboard (c.value);
                copied = c.value;
                repaint();
                return;
            }
    }

private:
    struct Cell { juce::Rectangle<float> r; juce::String value; };
    struct RowHit { juce::Rectangle<float> r; int index; };

    void setParam (const char* id, float v)
    {
        if (auto* prm = proc.apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
    }

    void tap()
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (! taps.empty() && now - taps.back() > 2000.0) taps.clear();
        taps.push_back (now);
        if (taps.size() > 8) taps.erase (taps.begin());
        if (taps.size() >= 2)
        {
            const double avg = (taps.back() - taps.front()) / (double) (taps.size() - 1);
            setParam ("useHost", 0.0f);
            setParam ("bpm", (float) juce::jlimit (40.0, 240.0, 60000.0 / avg));
        }
    }

    void timerCallback() override
    {
        const int feel = (int) proc.p ("feel");
        for (int i = 0; i < 3; ++i) feelBtns[i]->setToggleState (i == feel, juce::dontSendNotification);
        wetSm = juce::jmax (proc.wetLevel.exchange (0.0f), wetSm * 0.85f);
        duckSm = duckSm * 0.7f + proc.duckLevel.load() * 0.3f;
        repaint();
    }

    ReverbTime& proc;
    bakr::LookAndFeel lnf;
    juce::Slider bpm, kMix, kLen, kLow, kHigh, kDuck, kWidth;
    juce::TextButton hostBtn { "BPM DE FL STUDIO" }, tapBtn { "TAP (tape le tempo)" }, engineBtn { "MOTEUR ON / OFF" };
    juce::OwnedArray<juce::TextButton> feelBtns;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> atts;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> batts;
    std::vector<Cell> cells;
    std::vector<RowHit> rows;
    std::vector<double> taps;
    juce::String copied;
    float wetSm = 0, duckSm = 0;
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
