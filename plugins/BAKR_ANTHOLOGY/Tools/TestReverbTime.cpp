#include <JuceHeader.h>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    p->setPlayConfigDetails (2, 2, 48000, 512); p->prepareToPlay (48000, 512);
    juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer mb; p->processBlock (b, mb);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File f ("/home/claude/shots/ReverbTime.png"); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
