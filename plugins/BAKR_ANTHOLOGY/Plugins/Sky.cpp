// BAKR SKY COMPRESSOR — compresseur professionnel (d'après la maquette « BAKR Sky Compressor »)
// INPUT, RATIO, ATTACK, RELEASE, VU, GAIN / THRESHOLD, KNEE, MAKE-UP, SIDE CHAIN (HPF + écoute), MIX, OUTPUT, POWER.
#include "../Common/BakrUI.h"
#include <BinaryData.h>
using namespace bakr;

class SkyEditor;

class Sky : public BaseProcessor
{
public:
    Sky() : BaseProcessor ("BAKR SKY COMPRESSOR", layout(), presets()) {}

    static Layout layout()
    {
        Layout l;
        addFloat (l, "input", "Input", -24, 24, 0, "dB");
        addFloat (l, "ratio", "Ratio", 1, 8, 2, ":1", 2, 1);
        addFloat (l, "attack", "Attack", 0.1f, 10, 1, "ms", 1, 1);
        addFloat (l, "release", "Release", 50, 500, 100, "ms", 100, 0);
        addFloat (l, "gain", "Gain", -12, 12, 0, "dB");
        addFloat (l, "thresh", "Threshold", -40, 0, -18, "dB");
        addFloat (l, "knee", "Knee", 0, 12, 4, "dB");
        addFloat (l, "makeup", "Make-up Gain", 0, 24, 0, "dB");
        addFloat (l, "schpf", "SC HPF", 20, 500, 20, "Hz", 100, 0);
        addBool (l, "sclisten", "SC Listen", false);
        addFloat (l, "mix", "Mix", 0, 100, 100, "%", 0, 0);
        addFloat (l, "output", "Output", -24, 24, 0, "dB");
        addBool (l, "power", "Power", true);
        return l;
    }

    static std::vector<PresetDef> presets()
    {
        return {
            { "Init", {} },
            { "Voix lead - Controle doux",       { { "ratio", 3 }, { "attack", 2 }, { "release", 120 }, { "thresh", -20 }, { "knee", 6 }, { "makeup", 4 }, { "schpf", 100 } } },
            { "Voix lead - Afrobeats devant",    { { "ratio", 4 }, { "attack", 1 }, { "release", 80 }, { "thresh", -24 }, { "knee", 4 }, { "makeup", 6 }, { "schpf", 120 }, { "gain", 1.5f } } },
            { "Voix - Coupe-decale energie",     { { "ratio", 5 }, { "attack", 0.5f }, { "release", 70 }, { "thresh", -26 }, { "knee", 2 }, { "makeup", 7 }, { "schpf", 150 }, { "gain", 2 } } },
            { "Voix - Mandingue naturelle",      { { "ratio", 2.5f }, { "attack", 3 }, { "release", 150 }, { "thresh", -18 }, { "knee", 8 }, { "makeup", 3 }, { "schpf", 90 } } },
            { "Choeurs / backing - Serres",      { { "ratio", 6 }, { "attack", 1 }, { "release", 90 }, { "thresh", -28 }, { "knee", 4 }, { "makeup", 8 }, { "schpf", 200 } } },
            { "Rap - Voix collee",               { { "ratio", 6 }, { "attack", 0.3f }, { "release", 60 }, { "thresh", -26 }, { "knee", 2 }, { "makeup", 8 }, { "schpf", 120 }, { "gain", 2 } } },
            { "Kick - Punch",                    { { "ratio", 4 }, { "attack", 8 }, { "release", 80 }, { "thresh", -16 }, { "knee", 2 }, { "makeup", 4 } } },
            { "Caisse claire - Claque",          { { "ratio", 5 }, { "attack", 5 }, { "release", 60 }, { "thresh", -20 }, { "knee", 2 }, { "makeup", 5 } } },
            { "Basse - Reguliere",               { { "ratio", 4 }, { "attack", 3 }, { "release", 150 }, { "thresh", -20 }, { "knee", 6 }, { "makeup", 5 } } },
            { "Bus batterie - Parallele NY",     { { "ratio", 8 }, { "attack", 0.5f }, { "release", 100 }, { "thresh", -32 }, { "knee", 0 }, { "makeup", 12 }, { "mix", 40 }, { "gain", 3 } } },
            { "Bus instru - Colle",              { { "ratio", 2 }, { "attack", 10 }, { "release", 200 }, { "thresh", -14 }, { "knee", 10 }, { "makeup", 2 }, { "schpf", 80 } } },
            { "Master - Glue doux (1-2 dB)",     { { "ratio", 1.5f }, { "attack", 10 }, { "release", 300 }, { "thresh", -10 }, { "knee", 12 }, { "makeup", 1.5f }, { "schpf", 90 } } },
            { "Master - Afro fort",              { { "ratio", 2 }, { "attack", 8 }, { "release", 150 }, { "thresh", -14 }, { "knee", 8 }, { "makeup", 3 }, { "schpf", 120 }, { "gain", 1.5f } } },
            { "Guitare / piano - Egal",          { { "ratio", 3 }, { "attack", 4 }, { "release", 180 }, { "thresh", -20 }, { "knee", 8 }, { "makeup", 4 } } },
        };
    }

    void prepareCore (double, int, int) override
    {
        for (auto& f : sc) { f[0].reset(); f[1].reset(); }
        env = 0; rmsS = 0; lastHpf = -1;
    }

    void processCore (juce::dsp::AudioBlock<float>& b, double fs) override
    {
        const int nCh = juce::jmin (2, (int) b.getNumChannels()), n = (int) b.getNumSamples();
        const float inG = gain (p ("input")), thr = p ("thresh"), ratio = p ("ratio"), knee = p ("knee");
        const float makeup = gain (p ("makeup")), gK = gain (p ("gain")), outG = gain (p ("output"));
        const float mix = p ("mix") * 0.01f;
        const bool listen = p ("sclisten") > 0.5f;
        const float hpf = p ("schpf");
        if (std::abs (hpf - lastHpf) > 0.01f)
        {
            lastHpf = hpf;
            for (auto& f : sc)
                if (hpf > 21.0f) { f[0].highPass (fs, hpf, 0.54); f[1].highPass (fs, hpf, 1.31); }
                else { f[0].identity(); f[1].identity(); }
        }
        const float cA = coefMs (p ("attack"), fs), cR = coefMs (p ("release"), fs), cRms = coefMs (5.0f, fs);
        float* x[2] = { b.getChannelPointer (0), nCh > 1 ? b.getChannelPointer (1) : nullptr };

        float grMax = 0;
        for (int i = 0; i < n; ++i)
        {
            float in[2] = { x[0][i] * inG, x[1] ? x[1][i] * inG : 0.0f };
            // détection stéréo liée, avec filtre coupe-bas du side-chain (le grave ne fait plus pomper)
            float s[2] = { 0, 0 }, det = 0;
            for (int c = 0; c < nCh; ++c) { s[c] = sc[(size_t) c][1].process (sc[(size_t) c][0].process (in[c])); det = juce::jmax (det, std::abs (s[c])); }
            rmsS = cRms * rmsS + (1.0f - cRms) * det * det;
            const float lv = dB (juce::jmax (std::sqrt (rmsS) * 1.414f, det * 0.85f) + 1e-9f);
            const float target = juce::jmin (40.0f, kneeGr (lv - thr, ratio, juce::jmax (0.01f, knee)));
            env = target > env ? cA * env + (1.0f - cA) * target : cR * env + (1.0f - cR) * target;
            grMax = juce::jmax (grMax, env);
            const float g = gain (-env) * makeup;

            for (int c = 0; c < nCh; ++c)
            {
                float y;
                if (listen) y = s[c];
                else
                {
                    y = in[c] * g;
                    // étage de gain de sortie : légère saturation analogique quand on pousse GAIN
                    y = softClip (y * gK, 0.15f + 0.25f * juce::jlimit (0.0f, 1.0f, (p ("gain") + 12.0f) / 24.0f));
                    y = in[c] + (y - in[c]) * mix;
                }
                x[c][i] = y * outG;
            }
        }
        reportGr (0, grMax);
        reportGr (1, grMax);
        // niveau de sortie pour le VU (RMS ~300 ms, balistique VU)
        double e = 0;
        for (int c = 0; c < nCh; ++c) for (int i = 0; i < n; ++i) e += (double) x[c][i] * x[c][i];
        const float blockDb = (float) (10.0 * std::log10 (e / juce::jmax (1, n * nCh) + 1e-12));
        const float k = (float) std::exp (-(double) n / (0.3 * fs));
        vuAcc = k * vuAcc + (1.0f - k) * juce::jmax (-60.0f, blockDb);
        outVu.store (vuAcc + 3.0f);
    }

    juce::AudioProcessorEditor* createEditor() override;
    float vuDb() const { return outVu.load(); }
    std::atomic<float> outVu { -60.0f };

private:
    std::array<std::array<Biquad, 2>, 2> sc;
    float env = 0, rmsS = 0, lastHpf = -1, vuAcc = -60.0f;
};

//==============================================================================
// Interface : l'image « BAKR Sky Compressor » telle quelle. Les boutons bleus tournent vraiment,
// l'aiguille du VU bouge, A/B, Save, Load, presets, SC Listen et Power sont cliquables.
class SkyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int IW = 1774, IH = 887;

    explicit SkyEditor (Sky& p) : AudioProcessorEditor (&p), proc (p)
    {
        bg = juce::ImageCache::getFromMemory (BinaryData::sky_bg_png, BinaryData::sky_bg_pngSize);
        struct K { const char* id; float x, y, r; };
        const K ks[] = {
            { "input", 162, 328, 54 }, { "ratio", 449, 327, 54 }, { "attack", 704, 328, 54 }, { "release", 923, 329, 54 }, { "gain", 1661, 325, 54 },
            { "thresh", 172, 629, 59 }, { "knee", 414, 629, 59 }, { "makeup", 639, 630, 59 }, { "schpf", 850, 640, 41 },
            { "mix", 1172, 634, 59 }, { "output", 1426, 633, 59 } };
        for (auto& k : ks)
        {
            auto kn = std::make_unique<Knob>();
            kn->id = k.id; kn->c = { k.x, k.y }; kn->r = k.r;
            kn->cap = cutCap (k.x, k.y, k.r);
            auto& sl = kn->slider;
            sl.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            sl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            sl.setLookAndFeel (&invisible);
            sl.setMouseDragSensitivity (220);
            sl.setPopupDisplayEnabled (true, true, this);
            if (auto* prm = proc.apvts.getParameter (k.id))
                sl.setDoubleClickReturnValue (true, proc.apvts.getParameterRange (k.id).convertFrom0to1 (prm->getDefaultValue()));
            addAndMakeVisible (sl);
            kn->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, k.id, sl);
            knobs.push_back (std::move (kn));
        }
        setResizable (true, true);
        setResizeLimits (IW / 3, IH / 3, IW, IH);
        if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) IW / IH);
        setSize (1064, 532);
        startTimerHz (30);
    }
    ~SkyEditor() override { for (auto& k : knobs) k->slider.setLookAndFeel (nullptr); }

    float sc() const { return (float) getWidth() / (float) IW; }

    void resized() override
    {
        const float s = sc();
        for (auto& k : knobs)
            k->slider.setBounds (juce::Rectangle<float> (k->r * 2.4f * s, k->r * 2.4f * s).withCentre (k->c * s).toNearestInt());
    }

    void paint (juce::Graphics& g) override
    {
        const float s = sc();
        g.addTransform (juce::AffineTransform::scale (s));
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageAt (bg, 0, 0);

        // boutons : le chapeau bleu tourne avec la valeur (pointeur en haut = milieu de la course)
        for (auto& k : knobs)
        {
            float v = 0.5f;
            if (auto* prm = proc.apvts.getParameter (k->id)) v = prm->getValue();
            const float ang = (v - 0.5f) * juce::MathConstants<float>::pi * 1.5f;
            g.drawImageTransformed (k->cap, juce::AffineTransform::rotation (ang, k->r, k->r).translated (k->c.x - k->r, k->c.y - k->r));
        }

        // VU : aiguille (pivot sous la vitre)
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (juce::Rectangle<int> (1068, 172, 452, 238));
            const float a = vuAngle (vuDisp);
            const juce::Point<float> piv (1278.0f, 681.0f);
            const juce::Point<float> tip (piv.x + std::sin (a) * 440.0f, piv.y - std::cos (a) * 440.0f);
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.drawLine ({ piv.translated (5, 4), tip.translated (5, 4) }, 3.5f);
            g.setColour (juce::Colour (0xff141414));
            g.drawLine ({ piv, tip }, 3.0f);
            // ombre du bas du cadran (cache le pied de l'aiguille, comme un vrai VU)
            juce::ColourGradient sh (juce::Colours::black.withAlpha (0.0f), 0, 376, juce::Colours::black.withAlpha (0.55f), 0, 410, false);
            g.setGradientFill (sh);
            g.fillRect (1068, 376, 452, 34);
        }

        // presets
        g.setColour (juce::Colour (0xff0e0f11));
        g.fillRoundedRectangle (juce::Rectangle<float> (912, 36, 322, 54), 6);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (25.0f, juce::Font::bold | juce::Font::italic));
        const auto names = proc.getPresetNames();
        const int pi = proc.getCurrentProgram();
        g.drawFittedText (pi == 0 ? juce::String ("Professional Audio Dynamics") : names[pi], juce::Rectangle<int> (918, 36, 310, 54), juce::Justification::centred, 1, 0.6f);

        // A / B
        if (slot == 1)
        {
            g.setColour (juce::Colour (0xff15181d)); g.fillRoundedRectangle (juce::Rectangle<float> (1286, 36, 52, 58), 6);
            g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (30.0f, juce::Font::bold)); g.drawText ("A", juce::Rectangle<int> (1286, 36, 52, 58), juce::Justification::centred);
            glow (g, { 1347, 34, 54, 62 });
            g.setColour (juce::Colour (0xff2f7df0).withAlpha (0.75f)); g.fillRoundedRectangle (juce::Rectangle<float> (1350, 37, 48, 56), 6);
            g.setColour (juce::Colours::white); g.drawText ("B", juce::Rectangle<int> (1350, 37, 48, 56), juce::Justification::centred);
        }

        // SC LISTEN
        if (proc.p ("sclisten") > 0.5f)
        {
            glow (g, { 940, 588, 84, 84 }, true);
            g.setColour (juce::Colour (0xff4fb0ff).withAlpha (0.35f)); g.fillEllipse (948, 596, 68, 68);
        }

        // POWER
        if (proc.p ("power") < 0.5f)
        {
            g.setColour (juce::Colour (0xff3a0a08)); g.fillEllipse (1640, 488, 40, 40);
            g.setColour (juce::Colour (0xff0b1830)); g.fillRoundedRectangle (juce::Rectangle<float> (1620, 692, 82, 42), 4);
            g.setColour (juce::Colour (0xff8aa0c0)); g.setFont (juce::FontOptions (26.0f, juce::Font::bold)); g.drawText ("OFF", juce::Rectangle<int> (1620, 692, 82, 42), juce::Justification::centred);
            g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (juce::Rectangle<float> (1694, 30, 66, 72), 8);
        }

        // valeur pendant qu'on tourne un bouton
        for (auto& k : knobs)
            if (k->slider.isMouseOverOrDragging())
            {
                auto txt = proc.apvts.getParameter (k->id)->getCurrentValueAsText();
                auto r = juce::Rectangle<float> (150, 34).withCentre ({ k->c.x, k->c.y + k->r + 42 });
                g.setColour (juce::Colour (0xe0101216)); g.fillRoundedRectangle (r, 8);
                g.setColour (juce::Colour (0xff6fc3ff)); g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
                g.drawText (txt, r.toNearestInt(), juce::Justification::centred);
            }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pt = e.position / sc();
        auto in = [&pt] (float x, float y, float w, float h) { return juce::Rectangle<float> (x, y, w, h).contains (pt); };
        if (in (1283, 33, 58, 62)) selectSlot (0);
        else if (in (1344, 33, 58, 62)) selectSlot (1);
        else if (in (1418, 33, 82, 62)) savePreset();
        else if (in (1510, 33, 82, 62)) loadPreset();
        else if (in (1604, 30, 72, 70) || in (905, 30, 335, 66)) presetMenu();
        else if (in (858, 30, 44, 66)) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + n - 1) % n); }
        else if (in (1690, 26, 74, 78) || in (1590, 470, 145, 275)) toggle ("power");
        else if (in (938, 586, 90, 90)) toggle ("sclisten");
    }

private:
    struct Knob
    {
        juce::String id; juce::Point<float> c; float r = 50;
        juce::Image cap;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Invisible : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {}
    };

    juce::Image cutCap (float cx, float cy, float r)
    {
        const int d = (int) std::ceil (r * 2);
        juce::Image img (juce::Image::ARGB, d, d, true);
        juce::Graphics g (img);
        juce::Path circle; circle.addEllipse (0.5f, 0.5f, (float) d - 1.0f, (float) d - 1.0f);
        g.reduceClipRegion (circle);
        g.drawImageAt (bg, -(int) std::round (cx - r), -(int) std::round (cy - r));
        return img;
    }

    // échelle VU de l'image : position des graduations -> angle depuis le pivot
    static float vuAngle (float db)
    {
        static const float dbs[] = { -20, -10, -7, -5, -3, -1, 0, 1, 3 };
        static const float xs[]  = { 1120, 1168, 1210, 1252, 1298, 1340, 1375, 1418, 1472 };
        float x = xs[0];
        if (db <= dbs[0]) x = xs[0] - juce::jmin (1.5f, dbs[0] - db) * 2.0f;
        else if (db >= dbs[8]) x = xs[8] + (db - dbs[8]) * 12.0f;
        else for (int i = 1; i < 9; ++i) if (db <= dbs[i]) { x = xs[i - 1] + (xs[i] - xs[i - 1]) * (db - dbs[i - 1]) / (dbs[i] - dbs[i - 1]); break; }
        return std::asin (juce::jlimit (-0.99f, 0.99f, (x - 1278.0f) / 427.0f));
    }

    void glow (juce::Graphics& g, juce::Rectangle<float> r, bool round = false)
    {
        for (int i = 6; i > 0; --i)
        {
            g.setColour (juce::Colour (0xff3d8bff).withAlpha (0.06f));
            if (round) g.fillEllipse (r.expanded ((float) i * 2)); else g.fillRoundedRectangle (r.expanded ((float) i * 2), 10);
        }
    }

    void toggle (const char* id)
    {
        if (auto* prm = proc.apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f); prm->endChangeGesture(); }
        repaint();
    }

    void selectSlot (int s)
    {
        if (s == slot) return;
        slots[slot] = proc.apvts.copyState();
        slot = s;
        if (slots[slot].isValid()) proc.apvts.replaceState (slots[slot].createCopy());
        else slots[slot] = proc.apvts.copyState();
        repaint();
    }

    void presetMenu()
    {
        juce::PopupMenu m;
        const auto names = proc.getPresetNames();
        for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, i == proc.getCurrentProgram());
        m.addSeparator();
        m.addItem (1000, slot == 0 ? "Copier A > B" : "Copier B > A");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r)
        {
            if (r >= 1 && r < 1000) proc.setCurrentProgram (r - 1);
            else if (r == 1000) slots[1 - slot] = proc.apvts.copyState();
            repaint();
        });
    }

    static juce::File presetDir()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("BAKR Presets").getChildFile ("BAKR SKY COMPRESSOR");
        d.createDirectory();
        return d;
    }
    void savePreset()
    {
        chooser = std::make_unique<juce::FileChooser> ("Enregistrer le reglage", presetDir().getChildFile ("Mon reglage.bakr"), "*.bakr");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File()) return;
                if (! f.hasFileExtension ("bakr")) f = f.withFileExtension ("bakr");
                if (auto xml = proc.apvts.copyState().createXml()) xml->writeTo (f);
            });
    }
    void loadPreset()
    {
        chooser = std::make_unique<juce::FileChooser> ("Charger un reglage", presetDir(), "*.bakr");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (! f.existsAsFile()) return;
                if (auto xml = juce::XmlDocument::parse (f))
                {
                    auto st = juce::ValueTree::fromXml (*xml);
                    if (st.isValid() && st.hasType (proc.apvts.state.getType())) proc.apvts.replaceState (st);
                }
                repaint();
            });
    }

    void timerCallback() override
    {
        const float target = proc.p ("power") > 0.5f ? proc.vuDb() : -40.0f;
        vuDisp += (target - vuDisp) * 0.35f;
        repaint();
    }

    Sky& proc;
    juce::Image bg;
    Invisible invisible;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::ValueTree slots[2];
    int slot = 0;
    float vuDisp = -40.0f;
    std::unique_ptr<juce::FileChooser> chooser;
};

juce::AudioProcessorEditor* Sky::createEditor() { return new SkyEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Sky(); }
