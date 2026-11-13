// Ritar KOLV-panelen till PNG: KolvSnapshot ut.png [flik 0-3] [skala]
#include "PluginEditor.h"
#include <cstdio>
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "panel.png";
    const int tab = argc > 2 ? std::atoi (argv[2]) : 3;
    const float scale = argc > 3 ? (float) std::atof (argv[3]) : 1.0f;
    sprak::laddaOm(); sprak::sattEngelska (false);   // svenska fliknamn, så att klicket hittar rätt
    KolvProcessor p;
    p.prepareToPlay (48000.0, 512);
    p.applyGung (1);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    for (int i = 0; i < 6; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
    std::function<void (juce::Component*)> find = [&] (juce::Component* c)
    {
        static const char* names[4] = { "DIRIGENT", "BANOR", "STÖK", "GROOVE" };
        if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == juce::String::fromUTF8 (names[tab])) { b->triggerClick(); return; }
        for (auto* ch : c->getChildren()) find (ch);
    };
    find (ed.get());
    for (int i = 0; i < 4; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (out)); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
    std::printf ("wrote %s (%dx%d)\n", out.toRawUTF8(), img.getWidth(), img.getHeight());
}
