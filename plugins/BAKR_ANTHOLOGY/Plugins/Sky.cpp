// BAKR SKY COMPRESSOR — compresseur professionnel (d'après la maquette « BAKR Sky Compressor »)
// INPUT, RATIO, ATTACK, RELEASE, VU, GAIN / THRESHOLD, KNEE, MAKE-UP, SIDE CHAIN (HPF + écoute), MIX, OUTPUT, POWER.
#include "../Common/BakrUI.h"
using namespace bakr;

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
        addFloat (l, "release", "Release", 50, 500, 100, "ms", 120, 0);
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
    }

    juce::AudioProcessorEditor* createEditor() override
    {
        UiSpec u;
        u.w = 1242; u.h = 620;
        const auto ink = juce::Colour (0xff121314), dim = juce::Colour (0xff3a3d42), blue = juce::Colour (0xff1f5fbf), white = juce::Colour (0xfff2f3f5);
        u.theme = { juce::Colour (0xffe1e4e8), juce::Colour (0xffa9afb6), ink, dim, blue };
        u.theme.brushed = true;
        u.theme.texture = 0;
        u.theme.rackEars = false;
        const auto blackBox = juce::Colour (0xff0d0e10), steel = juce::Colour (0x24000000), sline = juce::Colour (0x66000000);

        u.boxes = {
            // en-tête
            { 10, 8, 1222, 72, juce::Colour (0x18000000), sline, 6 },
            { 60, 14, 350, 60, blackBox, juce::Colour (0xff60646a), 6 },
            { 600, 18, 272, 50, blackBox, juce::Colour (0xff60646a), 6 },
            // rangées
            { 10, 90, 1222, 228, steel, sline, 6 },
            { 10, 322, 1222, 204, steel, sline, 6 },
            // VU
            { 731, 98, 352, 206, blackBox, juce::Colour (0xff2c2e33), 12 },
            // side-chain
            { 539, 334, 192, 188, juce::Colour (0x14104090), blue, 10 },
            // power
            { 1102, 328, 120, 194, juce::Colour (0x22000000), blue, 8 },
            // pied
            { 10, 532, 1222, 80, steel, sline, 6 },
            { 408, 538, 466, 70, juce::Colour (0x30ffffff), sline, 6 },
        };
        // grilles d'aération du pied
        for (int k = 0; k < 3; ++k)
        {
            u.boxes.push_back ({ 80, 548.0f + k * 17.0f, 230, 9, blackBox, blackBox, 4 });
            u.boxes.push_back ({ 940, 548.0f + k * 17.0f, 230, 9, blackBox, blackBox, 4 });
        }

        u.texts = {
            { "BAKR", 74, 16, 220, 56, 46, white, true, true, juce::Justification::centredLeft },
            { "SKY", 430, 10, 160, 46, 44, blue, true, false },
            { "COMPRESSOR", 430, 52, 160, 22, 17, ink, true, false },
            { "Professional Audio Dynamics", 606, 22, 260, 42, 17, white, true, true },
            { "BAKR", 430, 540, 230, 50, 44, ink, true, true, juce::Justification::centredRight },
            { "Sky", 664, 538, 160, 52, 44, blue, false, true, juce::Justification::centredLeft },
            { "COMPRESSOR", 480, 586, 320, 20, 16, ink, true, false },
            { "SIDE CHAIN", 549, 340, 172, 22, 16, ink },
            { "ON", 1132, 494, 60, 20, 14, blue },
        };

        const auto big = 104.0f;
        u.controls = {
            { Ctl::Knob, "input",   "INPUT",   122, 228, big, "blue", {}, "-24", "+24" },
            { Ctl::Knob, "ratio",   "RATIO",   315, 228, big, "blue", {}, "1:1", "8:1" },
            { Ctl::Knob, "attack",  "ATTACK",  493, 228, big, "blue", {}, "0.1ms", "10ms" },
            { Ctl::Knob, "release", "RELEASE", 647, 228, big, "blue", {}, "50ms", "500ms" },
            { Ctl::Knob, "gain",    "GAIN",   1155, 228, big, "blue", {}, "-12", "+12" },
            { Ctl::Knob, "thresh",  "THRESHOLD",   119, 437, big, "blue", {}, "-40", "0" },
            { Ctl::Knob, "knee",    "KNEE",        287, 437, big, "blue", {}, "HARD", "SOFT" },
            { Ctl::Knob, "makeup",  "MAKE-UP GAIN", 444, 437, big, "blue", {}, "0", "+24" },
            { Ctl::Knob, "schpf",   "HPF",         595, 456, 62, "blue", {}, "OFF", "500Hz" },
            { Ctl::Button, "sclisten", "SC LISTEN", 686, 456, 62, "", {}, {}, {}, juce::Colour (0xff6fc3ff) },
            { Ctl::Knob, "mix",     "MIX",         819, 437, big, "blue", {}, "0%", "100%" },
            { Ctl::Knob, "output",  "OUTPUT",      997, 437, big, "blue", {}, "-24", "+24" },
            { Ctl::Lamp, "power",   "",          1162, 372, 24, "", {}, {}, {}, juce::Colour (0xffff3b2f) },
            { Ctl::Lever, "power",  "POWER",      1162, 462, 56, "", {}, {}, {}, juce::Colour (0xffff3b2f) },
        };
        u.meters = {
            { 745, 108, 324, 186, Src::OutMax, "", "amber" },
        };
        return new Editor (*this, u);
    }

private:
    std::array<std::array<Biquad, 2>, 2> sc;
    float env = 0, rmsS = 0, lastHpf = -1;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Sky(); }
