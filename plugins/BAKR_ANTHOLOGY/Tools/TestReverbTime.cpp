#include <JuceHeader.h>
#include <cstdio>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int bs = 512;
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    p->setPlayConfigDetails (2, 2, fs, bs); p->prepareToPlay (fs, bs);
    auto setP = [&] (const char* id, float v) { for (auto* prm : p->getParameters()) if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm); rp && rp->getParameterID() == id) rp->setValueNotifyingHost (rp->convertTo0to1 (v)); };
    juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer mb; juce::Random rnd (2);
    // calculateur seul : son intact ?
    for (int i = 0; i < bs; ++i) { b.setSample (0, i, 0.3f); b.setSample (1, i, -0.2f); }
    p->processBlock (b, mb);
    std::printf ("bypass ok: %d\n", (int) (b.getSample (0, 100) == 0.3f && b.getSample (1, 100) == -0.2f));
    setP ("engine", 1); setP ("mix", 100); setP ("duck", 50);
    for (int sp = 0; sp < 7; ++sp)
    {
        setP ("space", (float) sp);
        // impulsion puis mesure de la queue : RT60 estimé
        std::vector<float> out;
        for (int k = 0; k < 600; ++k)
        {
            b.clear(); if (k == 0) { b.setSample (0, 0, 1.0f); b.setSample (1, 0, 1.0f); }
            p->processBlock (b, mb);
            for (int i = 0; i < bs; ++i) { const float v = b.getSample (0, i); if (! std::isfinite (v)) { std::puts ("NaN"); return 1; } out.push_back (v); }
        }
        // énergie décroissante (Schroeder)
        std::vector<double> e (out.size()); double acc = 0;
        for (int i = (int) out.size() - 1; i >= 0; --i) { acc += out[(size_t) i] * out[(size_t) i]; e[(size_t) i] = acc; }
        int t5 = -1, t25 = -1;
        for (size_t i = 0; i < e.size(); ++i) { const double db = 10 * std::log10 (e[i] / e[0] + 1e-30); if (t5 < 0 && db < -5) t5 = (int) i; if (t25 < 0 && db < -25) { t25 = (int) i; break; } }
        std::printf ("space %d : RT60 mesure ~ %.2f s\n", sp, t25 > 0 ? (t25 - t5) * 3.0 / fs : -1.0);
    }
    setP ("space", 4);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    for (int k = 0; k < 20; ++k) { for (int i = 0; i < bs; ++i) { const float v = 0.2f * (rnd.nextFloat() * 2 - 1) * (k % 6 < 3); b.setSample (0, i, v); b.setSample (1, i, v); } p->processBlock (b, mb); }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File f ("/home/claude/shots/ReverbTime.png"); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
