#pragma once
// KOLV — RACKET
// Sex platser, en per spår. Ladda valfri VST3/AU (BETONG, ARMERING, VALV, ...) på en plats så spelar
// KOLV den i stället för den inbyggda motorn. Varje plats har fyra makrokopplingar: tryck LÄR M1,
// vrid en ratt i pluggen, klart — dirigenten vrider sedan den ratten över tid (energi + vandring).
//
// Varje spår har också en EFFEKTPLATS (FUKT, KULVERT, FRÄS ...) som ljudet går igenom innan mixen.
// Rattarna i båda pluggarna kan slumpas (med ÅNGRA), och de pluggar man använt blir favoriter.
//
// Trådar:
//  * Laddning, borttagning, fönster och LÄR sker på message-tråden.
//  * process() körs i audio-tråden. Platsen skyddas av ett SpinLock som audio-tråden bara PROVAR
//    att ta: är platsen upptagen (byte pågår) hoppas den över ett block i stället för att vänta.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "core/Sequencer.h"
#include <array>
#include <atomic>

class HostRack
{
public:
    struct MacroLink
    {
        int param = -1;
        float lo = 0.0f, hi = 1.0f;
        float last = -1.0f;
    };

    HostRack()
    {
        formats.addDefaultFormats();
        for (auto& s : slots) s.owner = this;
        for (auto& s : fxSlots) s.owner = this;
    }

    ~HostRack()
    {
        for (int i = 0; i < kolv::kLanes; ++i) { unload (i); unloadFx (i); }
    }

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        block = maxBlock;
        for (auto* arr : { &slots, &fxSlots })
        for (auto& s : *arr)
        {
            const juce::SpinLock::ScopedLockType sl (s.lock);
            if (s.plugin)
            {
                s.plugin->releaseResources();
                s.plugin->prepareToPlay (sr, block);
                s.buffer.setSize (juce::jmax (2, s.plugin->getTotalNumInputChannels(), s.plugin->getTotalNumOutputChannels()), block, false, true, true);
            }
            s.numOffs = 0;
        }
    }

    void setPlayHead (juce::AudioPlayHead* ph) noexcept { playHead = ph; }

    // -------- message-tråden --------
    juce::String loadFile (int lane, const juce::File& file)
    {
        juce::OwnedArray<juce::PluginDescription> types;
        for (auto* f : formats.getFormats())
            if (f->fileMightContainThisPluginType (file.getFullPathName()))
                f->findAllTypesForFile (types, file.getFullPathName());
        if (types.isEmpty()) return juce::String::fromUTF8 ("Hittade inget plugin i filen.");
        // föredra instrument
        const juce::PluginDescription* pick = types[0];
        for (auto* t : types) if (t->isInstrument) { pick = t; break; }
        return loadDescription (lane, *pick, {});
    }

    juce::String loadFxFile (int lane, const juce::File& file)
    {
        juce::OwnedArray<juce::PluginDescription> types;
        for (auto* f : formats.getFormats())
            if (f->fileMightContainThisPluginType (file.getFullPathName()))
                f->findAllTypesForFile (types, file.getFullPathName());
        if (types.isEmpty()) return juce::String::fromUTF8 ("Hittade inget plugin i filen.");
        const juce::PluginDescription* pick = types[0];
        for (auto* t : types) if (! t->isInstrument) { pick = t; break; }
        return loadDescription (lane, *pick, {}, true);
    }

    juce::String loadDescription (int lane, const juce::PluginDescription& desc, const juce::MemoryBlock& state, bool fx = false)
    {
        if (lane < 0 || lane >= kolv::kLanes) return "?";
        juce::String err;
        auto inst = formats.createPluginInstance (desc, sr, block, err);
        if (! inst) return err.isNotEmpty() ? err : juce::String::fromUTF8 ("Kunde inte starta pluginet.");

        inst->enableAllBuses();
        inst->setPlayHead (playHead);
        inst->prepareToPlay (sr, block);
        if (state.getSize() > 0) inst->setStateInformation (state.getData(), (int) state.getSize());

        closeEditor (lane, fx);
        auto& s = slot (lane, fx);
        s.undoState.reset();
        std::unique_ptr<juce::AudioPluginInstance> old;
        {
            const juce::SpinLock::ScopedLockType sl (s.lock);
            old = std::move (s.plugin);
            s.plugin = std::move (inst);
            s.desc = desc;
            s.buffer.setSize (juce::jmax (2, s.plugin->getTotalNumInputChannels(), s.plugin->getTotalNumOutputChannels()), block, false, true, true);
            for (auto& l : s.links) l = {};
            s.numOffs = 0;
        }
        s.learning = -1;
        if (! fx) s.attachListeners();
        if (old) old->releaseResources();
        Favorites::add (desc, fx);
        ++changeCounter;
        return {};
    }

    void unloadFx (int lane) { unloadSlot (lane, true); }
    bool isFxLoaded (int lane) const noexcept { return fxSlots[(size_t) lane].plugin != nullptr; }
    juce::String fxName (int lane) const { return isFxLoaded (lane) ? fxSlots[(size_t) lane].desc.name : juce::String(); }

    // Kopplar M1–M4 automatiskt till rattar med lovande namn (filter, resonans, decay, mix ...),
    // så att dirigenten och banorna rör pluggen direkt. Rör inte makron som redan är kopplade.
    int autoLink (int lane)
    {
        auto& s = slots[(size_t) lane];
        if (! s.plugin) return 0;
        static const char* wants[4][8] = {
            { "cutoff", "filter", "freq", "bright", "ljus", "tone", "ton", nullptr },
            { "reso", "drive", "rost", "dist", "grit", "q", nullptr, nullptr },
            { "decay", "release", "length", "längd", "env", "tail", nullptr, nullptr },
            { "mix", "send", "amount", "depth", "djup", "fx", "wet", nullptr } };
        auto params = s.plugin->getParameters();
        int linkedCount = 0;
        juce::Array<int> used;
        for (int m = 0; m < 4; ++m) if (s.links[(size_t) m].param >= 0) used.add (s.links[(size_t) m].param);
        for (int m = 0; m < 4; ++m)
        {
            if (s.links[(size_t) m].param >= 0) continue;
            for (int w = 0; w < 8 && wants[m][w] != nullptr && s.links[(size_t) m].param < 0; ++w)
                for (int i = 0; i < params.size(); ++i)
                {
                    auto* p = params[i];
                    if (used.contains (i) || ! p->isAutomatable() || p->isDiscrete() || p->isMetaParameter()) continue;
                    const auto nm = p->getName (64).toLowerCase();
                    if (! nm.contains (juce::String::fromUTF8 (wants[m][w]))) continue;
                    if (isRisky (nm)) continue;
                    const float v = p->getValue();
                    s.links[(size_t) m] = { i, juce::jmax (0.0f, v - 0.35f), juce::jmin (1.0f, v + 0.35f), -1.0f };
                    used.add (i);
                    ++linkedCount;
                    break;
                }
        }
        if (linkedCount > 0) ++changeCounter;
        return linkedCount;
    }

    // Slumpa pluggens rattar. amount 0.25 = knuffa lite runt nuvarande läge, 1 = vilt.
    // Volym, mix, bypass och liknande lämnas i fred så att det inte blir tyst. Går att ångra en gång.
    int randomize (int lane, bool fx, float amount)
    {
        auto& s = slot (lane, fx);
        if (! s.plugin) return 0;
        auto snap = std::make_unique<juce::MemoryBlock>();
        s.plugin->getStateInformation (*snap);
        s.undoState = std::move (snap);
        auto& rnd = juce::Random::getSystemRandom();
        int changed = 0;
        for (auto* p : s.plugin->getParameters())
        {
            if (! p->isAutomatable() || p->isMetaParameter()) continue;
            const auto nm = p->getName (64).toLowerCase();
            if (isRisky (nm)) continue;
            const float v = p->getValue();
            float nv;
            if (p->isDiscrete() || p->isBoolean())
            {
                if (rnd.nextFloat() > amount * 0.5f) continue; // val och knappar ändras mer sällan
                const int steps = juce::jmax (2, p->getNumSteps());
                nv = (float) rnd.nextInt (steps) / (float) (steps - 1);
            }
            else nv = juce::jlimit (0.0f, 1.0f, v + (rnd.nextFloat() * 2.0f - 1.0f) * amount);
            p->beginChangeGesture();
            p->setValueNotifyingHost (nv);
            p->endChangeGesture();
            ++changed;
        }
        for (auto& l : s.links) l.last = -1.0f;
        return changed;
    }

    bool canUndoRandom (int lane, bool fx) const noexcept { return slotC (lane, fx).undoState != nullptr; }
    void undoRandom (int lane, bool fx)
    {
        auto& s = slot (lane, fx);
        if (! s.plugin || ! s.undoState) return;
        s.plugin->setStateInformation (s.undoState->getData(), (int) s.undoState->getSize());
        s.undoState.reset();
    }

    // ---- favoriter och MASKINHALLEN ----
    struct Favorites
    {
        static juce::File file()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("Phunkshunz").getChildFile ("KOLV").getChildFile ("favoriter.xml");
        }
        static void add (const juce::PluginDescription& d, bool fx)
        {
            auto list = load (fx);
            for (int i = list.size(); --i >= 0;)
                if (list[i]->fileOrIdentifier == d.fileOrIdentifier && list[i]->name == d.name) list.remove (i);
            list.insert (0, new juce::PluginDescription (d));
            while (list.size() > 12) list.removeLast();
            save (list, fx);
        }
        static juce::OwnedArray<juce::PluginDescription> load (bool fx)
        {
            juce::OwnedArray<juce::PluginDescription> out;
            auto xml = juce::parseXML (file());
            if (! xml) return out;
            if (auto* grp = xml->getChildByName (fx ? "FX" : "INSTRUMENT"))
                for (auto* e : grp->getChildIterator())
                {
                    auto d = std::make_unique<juce::PluginDescription>();
                    if (d->loadFromXml (*e)) out.add (d.release());
                }
            return out;
        }
    private:
        static void save (const juce::OwnedArray<juce::PluginDescription>& list, bool fx)
        {
            auto xml = juce::parseXML (file());
            if (! xml) xml = std::make_unique<juce::XmlElement> ("KOLVFAVORITER");
            const char* tag = fx ? "FX" : "INSTRUMENT";
            if (auto* old = xml->getChildByName (tag)) xml->removeChildElement (old, true);
            auto* grp = xml->createNewChildElement (tag);
            for (auto* d : list) if (auto e = d->createXml()) grp->addChildElement (e.release());
            file().getParentDirectory().createDirectory();
            xml->writeTo (file());
        }
    };

    // Syskonen i MASKINHALLEN som finns installerade (VST3 i standardmappen)
    static juce::Array<juce::File> findSiblings (bool fx)
    {
        static const char* inst[] = { "BETONG", "ARMERING", "TURBIN", "GRUND", "FASFEL", "SMIDET", "SPAN", "ALLANROP", "SMUTS" };
        static const char* eff[] = { "FUKT", "KULVERT", "FRAS", "VENTIL" };
        juce::Array<juce::File> dirs;
       #if JUCE_MAC
        dirs.add (juce::File ("~/Library/Audio/Plug-Ins/VST3"));
        dirs.add (juce::File ("/Library/Audio/Plug-Ins/VST3"));
       #elif JUCE_WINDOWS
        dirs.add (juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Common Files").getChildFile ("VST3"));
        dirs.add (juce::File ("C:\\Program Files\\Common Files\\VST3"));
       #else
        dirs.add (juce::File ("~/.vst3"));
       #endif
        juce::Array<juce::File> out;
        auto add = [&] (const char* n)
        {
            for (auto& d : dirs)
            {
                auto f = d.getChildFile (juce::String (n) + ".vst3");
                if (f.exists()) { out.add (f); return; }
            }
        };
        if (fx) for (auto* n : eff) add (n);
        else for (auto* n : inst) add (n);
        return out;
    }

    void unload (int lane) { unloadSlot (lane, false); }

    void unloadSlot (int lane, bool fx)
    {
        if (lane < 0 || lane >= kolv::kLanes) return;
        closeEditor (lane, fx);
        auto& s = slot (lane, fx);
        s.detachListeners();
        s.undoState.reset();
        std::unique_ptr<juce::AudioPluginInstance> old;
        {
            const juce::SpinLock::ScopedLockType sl (s.lock);
            old = std::move (s.plugin);
            for (auto& l : s.links) l = {};
        }
        if (old) old->releaseResources();
        ++changeCounter;
    }

    bool isLoaded (int lane) const noexcept { return slots[(size_t) lane].plugin != nullptr; }
    juce::String nameOf (int lane) const { return isLoaded (lane) ? slots[(size_t) lane].desc.name : juce::String(); }

    // LÄR: nästa ratt som vrids i pluggen kopplas till makro m
    void learn (int lane, int macro) noexcept { slots[(size_t) lane].learning = macro; }
    int learning (int lane) const noexcept { return slots[(size_t) lane].learning.load(); }
    bool linked (int lane, int macro) const noexcept { return slots[(size_t) lane].links[(size_t) macro].param >= 0; }
    void unlink (int lane, int macro) noexcept { slots[(size_t) lane].links[(size_t) macro] = {}; }
    juce::String linkName (int lane, int macro) const
    {
        const auto& s = slots[(size_t) lane];
        const int p = s.links[(size_t) macro].param;
        if (! s.plugin || p < 0) return {};
        auto params = s.plugin->getParameters();
        return p < params.size() ? params[p]->getName (24) : juce::String();
    }

    void openEditor (int lane, bool fx = false)
    {
        auto& s = slot (lane, fx);
        if (! s.plugin) return;
        if (s.window) { s.window->toFront (true); return; }
        s.window = std::make_unique<PluginWindow> (*s.plugin, s.desc.name, [this, lane, fx] { closeEditor (lane, fx); });
    }

    void closeEditor (int lane, bool fx = false)
    {
        auto& s = slot (lane, fx);
        if (s.window) s.window.reset();
    }

    // Effektplatsen: spårets ljud går igenom pluggen, på plats
    void processFx (int lane, float* L, float* R, int n) noexcept
    {
        auto& s = fxSlots[(size_t) lane];
        const juce::SpinLock::ScopedTryLockType tl (s.lock);
        if (! tl.isLocked() || ! s.plugin) return;
        n = juce::jmin (n, block);
        const int ch = s.buffer.getNumChannels();
        juce::AudioBuffer<float> view (s.buffer.getArrayOfWritePointers(), ch, n);
        view.clear();
        view.copyFrom (0, 0, L, n);
        if (ch > 1) view.copyFrom (1, 0, R, n);
        s.midi.clear();
        s.plugin->processBlock (view, s.midi);
        const float* l = view.getReadPointer (0);
        const float* r = view.getReadPointer (ch > 1 ? 1 : 0);
        for (int i = 0; i < n; ++i)
        {
            L[i] = std::isfinite (l[i]) ? l[i] : 0.0f;
            R[i] = std::isfinite (r[i]) ? r[i] : 0.0f;
        }
    }

    // -------- audio-tråden --------
    // Spelar spårets händelser genom pluggen och adderar ljudet. Returnerar false om platsen är tom.
    bool process (int lane, const kolv::Event* ev, int numEv, const float* macros, float* addL, float* addR, int n) noexcept
    {
        auto& s = slots[(size_t) lane];
        const juce::SpinLock::ScopedTryLockType tl (s.lock);
        if (! tl.isLocked() || ! s.plugin) return false;
        n = juce::jmin (n, block);

        // makron -> kopplade rattar (inte medan användaren LÄR, då vrider hen själv)
        if (s.learning.load() < 0)
        {
            auto& params = s.plugin->getParameters();
            for (int m = 0; m < 4; ++m)
            {
                auto& l = s.links[(size_t) m];
                if (l.param < 0 || l.param >= params.size()) continue;
                const float v = l.lo + (l.hi - l.lo) * juce::jlimit (0.0f, 1.0f, macros[m]);
                if (std::abs (v - l.last) > 0.002f) { params[l.param]->setValue (v); l.last = v; }
            }
        }

        s.midi.clear();
        // not-av från tidigare block
        int w = 0;
        for (int i = 0; i < s.numOffs; ++i)
        {
            auto o = s.offs[(size_t) i];
            if (o.left < n) s.midi.addEvent (juce::MidiMessage::noteOff (1, o.note), juce::jmax (0, o.left));
            else { o.left -= n; s.offs[(size_t) w++] = o; }
        }
        s.numOffs = w;

        for (int i = 0; i < numEv; ++i)
        {
            const auto& e = ev[i];
            if (e.lane != lane) continue;
            const auto vel = (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (e.vel * 127.0f));
            auto on = [&] (int note)
            {
                note = juce::jlimit (0, 127, note);
                s.midi.addEvent (juce::MidiMessage::noteOn (1, note, vel), e.offset);
                const int end = e.offset + juce::jmax (1, e.gate);
                if (end < n) s.midi.addEvent (juce::MidiMessage::noteOff (1, note), end);
                else if (s.numOffs < (int) s.offs.size()) s.offs[(size_t) s.numOffs++] = { end - n, note };
            };
            if (lane == kolv::Stab) { on (e.note); on (e.note + 3); on (e.note + 7); on (e.note + 10); }
            else on (e.note);
        }

        const int ch = s.buffer.getNumChannels();
        juce::AudioBuffer<float> view (s.buffer.getArrayOfWritePointers(), ch, n);
        view.clear();
        s.plugin->processBlock (view, s.midi);

        const float* l = view.getReadPointer (0);
        const float* r = view.getReadPointer (ch > 1 ? 1 : 0);
        for (int i = 0; i < n; ++i)
        {
            const float a = std::isfinite (l[i]) ? l[i] : 0.0f;
            const float b = std::isfinite (r[i]) ? r[i] : 0.0f;
            addL[i] += a; addR[i] += b;
        }
        return true;
    }

    // -------- spara/ladda med låten --------
    juce::ValueTree save() const
    {
        juce::ValueTree t ("RACK");
        for (int fx = 0; fx < 2; ++fx)
        for (int i = 0; i < kolv::kLanes; ++i)
        {
            const auto& s = slotC (i, fx != 0);
            if (! s.plugin) continue;
            juce::ValueTree st ("SLOT");
            st.setProperty ("lane", i, nullptr);
            st.setProperty ("fx", fx, nullptr);
            if (auto xml = s.desc.createXml()) st.setProperty ("desc", xml->toString(), nullptr);
            juce::MemoryBlock mb;
            s.plugin->getStateInformation (mb);
            st.setProperty ("state", mb.toBase64Encoding(), nullptr);
            for (int m = 0; m < 4; ++m)
            {
                const auto& l = s.links[(size_t) m];
                st.setProperty ("m" + juce::String (m), juce::String (l.param) + " " + juce::String (l.lo) + " " + juce::String (l.hi), nullptr);
            }
            t.appendChild (st, nullptr);
        }
        return t;
    }

    // Anropas på message-tråden
    void restore (const juce::ValueTree& t)
    {
        for (int i = 0; i < kolv::kLanes; ++i) { unload (i); unloadFx (i); }
        for (const auto& st : t)
        {
            const int lane = st.getProperty ("lane", -1);
            const bool fx = (int) st.getProperty ("fx", 0) != 0;
            if (lane < 0 || lane >= kolv::kLanes) continue;
            auto xml = juce::parseXML (st.getProperty ("desc").toString());
            if (! xml) continue;
            juce::PluginDescription d;
            if (! d.loadFromXml (*xml)) continue;
            juce::MemoryBlock mb;
            mb.fromBase64Encoding (st.getProperty ("state").toString());
            if (loadDescription (lane, d, mb, fx).isNotEmpty()) continue;
            if (fx) continue;
            auto& s = slots[(size_t) lane];
            for (int m = 0; m < 4; ++m)
            {
                auto parts = juce::StringArray::fromTokens (st.getProperty ("m" + juce::String (m)).toString(), " ", "");
                if (parts.size() == 3) s.links[(size_t) m] = { parts[0].getIntValue(), (float) parts[1].getDoubleValue(), (float) parts[2].getDoubleValue(), -1.0f };
            }
        }
    }

    std::atomic<int> changeCounter { 0 }; // GUI ritar om när en ratt lärts in

private:
    class PluginWindow : public juce::DocumentWindow
    {
    public:
        PluginWindow (juce::AudioPluginInstance& p, const juce::String& title, std::function<void()> onClose)
            : DocumentWindow (title, juce::Colour (0xff121314), DocumentWindow::closeButton), close (std::move (onClose))
        {
            setUsingNativeTitleBar (true);
            if (auto* ed = p.createEditorIfNeeded()) setContentOwned (ed, true);
            else setContentOwned (new juce::GenericAudioProcessorEditor (p), true);
            setResizable (false, false);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { if (close) juce::MessageManager::callAsync (close); }
    private:
        std::function<void()> close;
    };

    struct PendingOff { int left; int note; };

    struct Slot : public juce::AudioProcessorParameter::Listener
    {
        HostRack* owner = nullptr;
        std::unique_ptr<juce::AudioPluginInstance> plugin;
        juce::PluginDescription desc;
        std::array<MacroLink, 4> links {};
        juce::SpinLock lock;
        juce::AudioBuffer<float> buffer;
        juce::MidiBuffer midi;
        std::array<PendingOff, 128> offs {};
        int numOffs = 0;
        std::atomic<int> learning { -1 };
        std::unique_ptr<PluginWindow> window;
        std::unique_ptr<juce::MemoryBlock> undoState;
        juce::Array<juce::AudioProcessorParameter*> listened;

        void attachListeners()
        {
            detachListeners();
            if (! plugin) return;
            for (auto* p : plugin->getParameters()) { p->addListener (this); listened.add (p); }
        }
        void detachListeners()
        {
            for (auto* p : listened) p->removeListener (this);
            listened.clear();
        }
        ~Slot() override { detachListeners(); }

        void parameterValueChanged (int index, float value) override
        {
            const int m = learning.load();
            if (m < 0 || m > 3) return;
            links[(size_t) m] = { index, juce::jmax (0.0f, value - 0.35f), juce::jmin (1.0f, value + 0.35f), value };
            learning = -1;
            if (owner) ++owner->changeCounter;
        }
        void parameterGestureChanged (int, bool) override {}
    };

    static bool isRisky (const juce::String& nm)
    {
        for (auto* w : { "volume", "volym", "gain", "level", "nivå", "master", "output", "out ", "bypass", "mix", "dry", "wet", "tempo", "bpm", "midi", "channel", "kanal", "spela", "play", "seed", "preset", "program" })
            if (nm.contains (juce::String::fromUTF8 (w))) return true;
        return nm == "ut" || nm == "out";
    }

    Slot& slot (int lane, bool fx) noexcept { return fx ? fxSlots[(size_t) lane] : slots[(size_t) lane]; }
    const Slot& slotC (int lane, bool fx) const noexcept { return fx ? fxSlots[(size_t) lane] : slots[(size_t) lane]; }

    juce::AudioPluginFormatManager formats;
    std::array<Slot, kolv::kLanes> slots, fxSlots;
    juce::AudioPlayHead* playHead = nullptr;
    double sr = 44100.0;
    int block = 512;
};
