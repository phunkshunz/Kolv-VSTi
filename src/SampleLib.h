#pragma once
// KOLV — BETONGS LJUDBIBLIOTEK, INBYGGT
// 235 ljud (FLAC) ligger i pluginet som BinaryData. De avkodas första gången de används och
// ligger sedan kvar i minnet så länge pluginet är laddat. Delas av alla KOLV-instanser.

#include <juce_audio_formats/juce_audio_formats.h>
#include "core/SampleEngine.h"
#include <map>
#include <memory>

namespace kolv
{

struct SampleCategory { const char* prefix; const char* name; };
inline constexpr SampleCategory kSampleCategories[] = {
    { "K", "Kickar" }, { "H", "Hats och cymbaler" }, { "C", "Clap och snare" }, { "P", "Perc" },
    { "B", "Bas" }, { "S", "Stabs och ackord" }, { "L", "Leads" }, { "T", "Texturer" },
    { "V", "Röster" }, { "X", "FX" }, { "F", "Smedja" },
};

class SampleLibrary
{
public:
    static SampleLibrary& get();

    const juce::StringArray& names() const noexcept { return all; }
    juce::StringArray namesIn (const juce::String& prefix) const;
    static juce::String categoryOf (const juce::String& name);
    static juce::String displayName (const juce::String& name);  // "K01_909_Punch" -> "909 Punch"
    static int pitchClassOf (const juce::String& name);          // "_F" -> 5, "_Ab" -> 8, annars -1

    // Avkodar vid första anropet. Bara från message-tråden. nullptr om namnet inte finns.
    const SampleData* load (const juce::String& name);

private:
    SampleLibrary();
    juce::AudioFormatManager formats;
    juce::StringArray all;
    std::map<juce::String, juce::String> resourceFor;
    std::map<juce::String, std::unique_ptr<SampleData>> cache;
    juce::CriticalSection lock;
};

} // namespace kolv
