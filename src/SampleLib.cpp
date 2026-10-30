#include "SampleLib.h"
#include "BinaryData.h"

namespace kolv
{

SampleLibrary& SampleLibrary::get()
{
    static SampleLibrary lib; // lever tills processen avslutas: samplen frigörs aldrig under uppspelning
    return lib;
}

SampleLibrary::SampleLibrary()
{
    formats.registerBasicFormats();
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const char* res = BinaryData::namedResourceList[i];
        const juce::String file (BinaryData::getNamedResourceOriginalFilename (res));
        if (! file.endsWithIgnoreCase (".flac")) continue;
        const auto name = file.upToLastOccurrenceOf (".", false, false);
        if (name.startsWith ("Lp")) continue; // looparna passar inte en stegsekvenser
        all.add (name);
        resourceFor[name] = res;
    }
    all.sortNatural();
}

juce::String SampleLibrary::categoryOf (const juce::String& name)
{
    if (name.startsWith ("Lp")) return "Lp";
    return name.substring (0, 1);
}

juce::String SampleLibrary::displayName (const juce::String& name)
{
    return name.fromFirstOccurrenceOf ("_", false, false).replaceCharacter ('_', ' ');
}

int SampleLibrary::pitchClassOf (const juce::String& name)
{
    // Stämda ljud har tonen som ett eget ord i namnet: B21_Techno_Bas_F, S01_Dub_Fm7_Dry, F02_Stad_Ab
    static const std::pair<const char*, int> keys[] = {
        { "C", 0 }, { "Db", 1 }, { "D", 2 }, { "Eb", 3 }, { "E", 4 }, { "F", 5 }, { "Gb", 6 },
        { "G", 7 }, { "Ab", 8 }, { "A", 9 }, { "Bb", 10 }, { "B", 11 } };
    auto words = juce::StringArray::fromTokens (name, "_", "");
    for (int w = words.size() - 1; w >= 1; --w)
    {
        const auto& t = words[w];
        for (const auto& [k, pc] : keys)
        {
            const juce::String key (k);
            if (! t.startsWith (key)) continue;
            const auto rest = t.substring (key.length());
            // tillåtna efterled: inget, m, m7, m9, 7 (ackord)
            if (rest.isEmpty() || rest == "m" || rest == "m7" || rest == "m9" || rest == "7")
                return pc;
        }
    }
    return -1;
}

juce::StringArray SampleLibrary::namesIn (const juce::String& prefix) const
{
    juce::StringArray out;
    for (const auto& n : all)
        if (categoryOf (n) == prefix) out.add (n);
    return out;
}

const SampleData* SampleLibrary::load (const juce::String& name)
{
    const juce::ScopedLock sl (lock);
    if (auto it = cache.find (name); it != cache.end()) return it->second.get();

    auto rit = resourceFor.find (name);
    if (rit == resourceFor.end()) return nullptr;

    int size = 0;
    const char* data = BinaryData::getNamedResource (rit->second.toRawUTF8(), size);
    if (data == nullptr || size <= 0) return nullptr;

    std::unique_ptr<juce::AudioFormatReader> reader (
        formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false)));
    if (reader == nullptr) return nullptr;

    const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 12.0));
    if (len < 2) return nullptr;
    juce::AudioBuffer<float> buf ((int) juce::jmin (2u, reader->numChannels), len);
    reader->read (&buf, 0, len, 0, true, buf.getNumChannels() > 1);

    auto s = std::make_unique<SampleData>();
    s->sampleRate = reader->sampleRate;
    s->pitchClass = pitchClassOf (name);
    s->L.assign (buf.getReadPointer (0), buf.getReadPointer (0) + len);
    if (buf.getNumChannels() > 1) s->R.assign (buf.getReadPointer (1), buf.getReadPointer (1) + len);
    s->L.push_back (0.0f); // ett nollsampel i slutet, för interpoleringen
    if (! s->R.empty()) s->R.push_back (0.0f);

    auto* raw = s.get();
    cache[name] = std::move (s);
    return raw;
}

} // namespace kolv
