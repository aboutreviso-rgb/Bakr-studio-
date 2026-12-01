// Outil de test de BAKR TUNE : justesse mesurée, démos audio WAV, capture de l'interface
// Utilisation : Test_Tune <dossier_de_sortie>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <chrono>
#include <cstdio>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
constexpr double fs = 44100.0;
constexpr int bs = 512;

// Voix de synthèse : impulsions glottiques filtrées par 3 formants (voyelle « a »), hauteur f(t)
std::vector<float> makeVoice (std::function<double (double)> f0, double seconds, unsigned seed = 1)
{
    const int n = (int) (seconds * fs);
    std::vector<float> v ((size_t) n);
    btune::Biquad f1, f2, f3;
    auto bp = [] (btune::Biquad& b, double fc, double q)
    {
        const double w = 2.0 * btune::kPi * fc / fs, al = std::sin (w) / (2 * q), a0 = 1 + al;
        b.b0 = al / a0; b.b1 = 0; b.b2 = -al / a0; b.a1 = -2 * std::cos (w) / a0; b.a2 = (1 - al) / a0;
    };
    bp (f1, 750, 6); bp (f2, 1200, 8); bp (f3, 2600, 10);
    juce::Random rnd ((juce::int64) seed);
    double ph = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        ph += f0 (t) / fs;
        if (ph >= 1) ph -= 1;
        const double g = ph < 0.6 ? 0.5 * (1 - std::cos (btune::kPi * ph / 0.6)) : std::cos (btune::kPi * (ph - 0.6) / 0.8);
        const float src = (float) (g - 0.4) + 0.01f * (rnd.nextFloat() * 2 - 1);
        const float y = f1.process (src) * 1.0f + f2.process (src) * 0.6f + f3.process (src) * 0.25f;
        const double env = std::min (1.0, t / 0.03) * std::min (1.0, (seconds - t) / 0.05);
        v[(size_t) i] = (float) (0.5 * y * env);
    }
    return v;
}

std::vector<float> run (BakrTuneProcessor& p, const std::vector<float>& in)
{
    p.prepareToPlay (fs, bs);
    juce::AudioBuffer<float> b (2, bs);
    juce::MidiBuffer mb;
    std::vector<float> out (in.size());
    for (size_t pos = 0; pos < in.size(); pos += bs)
    {
        const int n = (int) std::min<size_t> (bs, in.size() - pos);
        b.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i) { b.setSample (0, i, in[pos + (size_t) i]); b.setSample (1, i, in[pos + (size_t) i]); }
        p.processBlock (b, mb);
        for (int i = 0; i < n; ++i)
        {
            const float l = b.getSample (0, i);
            if (! std::isfinite (l)) { std::puts ("ERREUR : NaN en sortie"); std::exit (1); }
            out[pos + (size_t) i] = l;
        }
    }
    // compense la latence pour aligner sur l'entrée
    const int lat = p.getLatencySamples();
    std::vector<float> al (out.size(), 0.0f);
    for (size_t i = 0; i + (size_t) lat < out.size(); ++i) al[i] = out[i + (size_t) lat];
    return al;
}

// Hauteur médiane (Hz) mesurée entre t0 et t1
double measure (const std::vector<float>& x, double t0, double t1)
{
    btune::PitchDetector d; d.prepare (fs); d.setRange (60, 1200);
    std::vector<double> v;
    for (size_t i = 0; i < x.size(); ++i)
    {
        d.push (x[i]);
        const double t = i / fs;
        if (i % 128 == 0 && t > t0 && t < t1) { const float f = d.detect (0.001f); if (f > 0) v.push_back (f); }
    }
    if (v.empty()) return 0;
    std::sort (v.begin(), v.end());
    return v[v.size() / 2];
}

double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }
double hzOf (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }

void writeWav (const juce::File& f, const std::vector<float>& x)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 16, {}, 0));
    if (! w) return;
    juce::AudioBuffer<float> b (1, (int) x.size());
    for (size_t i = 0; i < x.size(); ++i) b.setSample (0, (int) i, x[i]);
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

double rms (const std::vector<float>& x, double t0, double t1)
{
    double e = 0; int n = 0;
    for (size_t i = (size_t) (t0 * fs); i < std::min (x.size(), (size_t) (t1 * fs)); ++i) { e += (double) x[i] * x[i]; ++n; }
    return std::sqrt (e / std::max (1, n));
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();
    int fails = 0;
    auto check = [&] (const char* name, bool ok, const juce::String& detail)
    {
        std::printf ("%-48s %s  %s\n", name, ok ? "OK  " : "ECHEC", detail.toRawUTF8());
        if (! ok) ++fails;
    };

    std::unique_ptr<BakrTuneProcessor> p (static_cast<BakrTuneProcessor*> (createPluginFilter()));
    p->setPlayConfigDetails (2, 2, fs, bs);
    p->prepareToPlay (fs, bs);
    std::printf ("Latence : %d echantillons (%.1f ms)\n", p->getLatencySamples(), p->getLatencySamples() * 1000.0 / fs);

    // 1) Note fausse tenue, gamme La mineur, correction rapide -> doit tomber sur La3 (220 Hz)
    for (double f0 : { 228.0, 212.0, 330.0 * std::pow (2.0, 40 / 1200.0), 110.0 * std::pow (2.0, -35 / 1200.0), 523.25 * std::pow (2.0, 30 / 1200.0) })
    {
        p->setParam ("key", 9); p->setParam ("scale", 2); p->setParam ("speed", 10); p->setParam ("transpose", 0);
        p->setParam ("formant", 0); p->setParam ("flex", 0); p->setParam ("humanize", 0); p->setParam ("mix", 100);
        p->setParam ("voice", f0 > 400 ? 0.0f : (f0 < 130 ? 2.0f : 1.0f));
        const auto in = makeVoice ([f0] (double) { return f0; }, 2.0);
        const auto out = run (*p, in);
        const double m = 69 + 12 * std::log2 (f0 / 440.0);
        int tgt = (int) std::lround (m);
        const int mask = BakrTuneProcessor::scaleMask (2, 9);
        for (int k = 0; k < 7 && ! ((mask >> (((tgt % 12) + 12) % 12)) & 1); ++k) tgt += (m > tgt ? 1 : -1);
        const double fo = measure (out, 0.6, 1.8);
        char nm[96]; std::snprintf (nm, sizeof nm, "Justesse %.1f Hz -> %.2f Hz", f0, hzOf (tgt));
        check (nm, std::abs (cents (fo, hzOf (tgt))) < 4.0,
               juce::String::formatted ("entree %+.0f c, sortie %.2f Hz (%+.1f c), niveau %.1f dB", cents (f0, hzOf (tgt)), fo, cents (fo, hzOf (tgt)),
                                        juce::Decibels::gainToDecibels (rms (out, 0.6, 1.8) / rms (in, 0.6, 1.8))));
    }

    // 2) Transposition +12 et -12 (gamme chromatique)
    for (int tr : { 12, -12, 7 })
    {
        p->setParam ("scale", 0); p->setParam ("speed", 0); p->setParam ("transpose", (float) tr); p->setParam ("voice", 3);
        const auto out = run (*p, makeVoice ([] (double) { return 220.0; }, 2.0));
        const double fo = measure (out, 0.6, 1.8), want = 220.0 * std::pow (2.0, tr / 12.0);
        char nm[64]; std::snprintf (nm, sizeof nm, "Transposition %+d demi-tons", tr);
        check (nm, std::abs (cents (fo, want)) < 6.0, juce::String::formatted ("sortie %.2f Hz, attendu %.2f Hz", fo, want));
    }

    // 3) Formant : la hauteur ne doit pas bouger
    for (float fm : { -3.0f, 3.0f })
    {
        p->setParam ("transpose", 0); p->setParam ("formant", fm);
        const auto out = run (*p, makeVoice ([] (double) { return 220.0; }, 2.0));
        const double fo = measure (out, 0.6, 1.8);
        char nm[64]; std::snprintf (nm, sizeof nm, "Formant %+.0f : hauteur conservee", fm);
        check (nm, std::abs (cents (fo, 220.0)) < 6.0, juce::String::formatted ("sortie %.2f Hz", fo));
    }
    p->setParam ("formant", 0);

    // 4) Retrait de notes : en La mineur sans Do, 262 Hz (Do4) doit partir sur Si3 ou Ré4
    {
        p->setParam ("scale", 2); p->setParam ("speed", 5); p->setParam ("voice", 1); p->setParam ("off0", 1);
        const auto out = run (*p, makeVoice ([] (double) { return 266.0; }, 2.0));
        const double fo = measure (out, 0.6, 1.8);
        check ("Note retiree (Do) evitee", std::abs (cents (fo, hzOf (59))) < 6 || std::abs (cents (fo, hzOf (62))) < 6,
               juce::String::formatted ("sortie %.2f Hz (Si3 = %.2f, Re4 = %.2f)", fo, hzOf (59), hzOf (62)));
        p->setParam ("off0", 0);
    }

    // 5) Mix 0 % = son d'origine (retardé de la latence)
    {
        p->setParam ("mix", 0);
        const auto in = makeVoice ([] (double) { return 228.0; }, 1.0);
        const auto out = run (*p, in);
        double err = 0; for (size_t i = 4410; i < 40000; ++i) err = std::max (err, (double) std::abs (out[i] - in[i]));
        check ("Mix 0 % : signal intact", err < 1.0e-4, juce::String::formatted ("ecart max %.2g", err));
        p->setParam ("mix", 100);
    }

    // 6) Silence et bruit : pas d'explosion
    {
        std::vector<float> nz ((size_t) fs * 2);
        juce::Random r (7); for (auto& s : nz) s = 0.3f * (r.nextFloat() * 2 - 1);
        const auto out = run (*p, nz);
        check ("Bruit blanc : niveau stable", std::abs (juce::Decibels::gainToDecibels (rms (out, 0.3, 1.8) / rms (nz, 0.3, 1.8))) < 3.0,
               juce::String::formatted ("%.1f dB", juce::Decibels::gainToDecibels (rms (out, 0.3, 1.8) / rms (nz, 0.3, 1.8))));
    }

    // 7) Démos : glissando 196 -> 294 Hz avec vibrato, en Robot et en Naturel (La mineur)
    auto glide = [] (double t) { return 196.0 * std::pow (1.5, std::min (1.0, t / 3.5)) * std::pow (2.0, 0.35 / 12 * std::sin (2 * btune::kPi * 5.5 * t)); };
    const auto demoIn = makeVoice (glide, 4.0, 3);
    writeWav (outDir.getChildFile ("demo_1_voix_originale.wav"), demoIn);
    p->setParam ("key", 9); p->setParam ("scale", 2); p->setParam ("voice", 1); p->setParam ("transpose", 0);
    p->applyPreset (4);
    writeWav (outDir.getChildFile ("demo_2_robot.wav"), run (*p, demoIn));
    p->applyPreset (0);
    writeWav (outDir.getChildFile ("demo_3_naturel.wav"), run (*p, demoIn));

    // 8) Charge processeur
    {
        p->applyPreset (1);
        const auto in = makeVoice ([] (double t) { return 200 + 40 * std::sin (t); }, 20.0);
        const auto t0 = std::chrono::steady_clock::now();
        run (*p, in);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        check ("Charge CPU (20 s de voix stereo)", sec < 2.0, juce::String::formatted ("%.3f s de calcul = %.1f %% d'un coeur", sec, sec / 20.0 * 100));
    }

    // 9) Capture de l'interface après la démo Robot
    {
        p->applyPreset (4);
        p->fifo.reset();
        run (*p, demoIn);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto* te = dynamic_cast<BakrTuneEditor*> (ed.get());
        for (int k = 0; k < 40; ++k) te->pullFrames();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::FileOutputStream os (outDir.getChildFile ("interface.png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
        os.flush();
        p->setParam ("mode", 1);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        auto img2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::FileOutputStream os2 (outDir.getChildFile ("interface_graph.png"));
        os2.setPosition (0); os2.truncate();
        juce::PNGImageFormat().writeImageToStream (img2, os2);
        p->setParam ("mode", 0);
    }

    std::printf (fails == 0 ? "\nTOUS LES TESTS SONT OK\n" : "\n%d TEST(S) EN ECHEC\n", fails);
    return fails == 0 ? 0 : 1;
}
