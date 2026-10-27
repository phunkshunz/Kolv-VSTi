#pragma once
// KOLV — RACKET
// Sex platser, en per spår. Ladda valfri VST3/AU (BETONG, ARMERING, VALV, ...) på en plats så spelar
// KOLV den i stället för den inbyggda motorn. Varje plats har fyra makrokopplingar: tryck LÄR M1,
// vrid en ratt i pluggen, klart — dirigenten vrider sedan den ratten över tid (energi + vandring).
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
    }

    ~HostRack()
    {
        for (int i = 0; i < kolv::kLanes; ++i) unload (i);
    }

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        block = maxBlock;
        for (auto& s : slots)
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

    juce::String loadDescription (int lane, const juce::PluginDescription& desc, const juce::MemoryBlock& state)
    {
        if (lane < 0 || lane >= kolv::kLanes) return "?";
        juce::String err;
        auto inst = formats.createPluginInstance (desc, sr, block, err);
        if (! inst) return err.isNotEmpty() ? err : juce::String::fromUTF8 ("Kunde inte starta pluginet.");

        inst->enableAllBuses();
        inst->setPlayHead (playHead);
        inst->prepareToPlay (sr, block);
        if (state.getSize() > 0) inst->setStateInformation (state.getData(), (int) state.getSize());

        closeEditor (lane);
        auto& s = slots[(size_t) lane];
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
        s.attachListeners();
        if (old) old->releaseResources();
        return {};
    }

    void unload (int lane)
    {
        if (lane < 0 || lane >= kolv::kLanes) return;
        closeEditor (lane);
        auto& s = slots[(size_t) lane];
        s.detachListeners();
        std::unique_ptr<juce::AudioPluginInstance> old;
        {
            const juce::SpinLock::ScopedLockType sl (s.lock);
            old = std::move (s.plugin);
            for (auto& l : s.links) l = {};
        }
        if (old) old->releaseResources();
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

    void openEditor (int lane)
    {
        auto& s = slots[(size_t) lane];
        if (! s.plugin) return;
        if (s.window) { s.window->toFront (true); return; }
        s.window = std::make_unique<PluginWindow> (*s.plugin, s.desc.name, [this, lane] { closeEditor (lane); });
    }

    void closeEditor (int lane)
    {
        auto& s = slots[(size_t) lane];
        if (s.window) s.window.reset();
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
        for (int i = 0; i < kolv::kLanes; ++i)
        {
            const auto& s = slots[(size_t) i];
            if (! s.plugin) continue;
            juce::ValueTree st ("SLOT");
            st.setProperty ("lane", i, nullptr);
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
        for (int i = 0; i < kolv::kLanes; ++i) unload (i);
        for (const auto& st : t)
        {
            const int lane = st.getProperty ("lane", -1);
            if (lane < 0 || lane >= kolv::kLanes) continue;
            auto xml = juce::parseXML (st.getProperty ("desc").toString());
            if (! xml) continue;
            juce::PluginDescription d;
            if (! d.loadFromXml (*xml)) continue;
            juce::MemoryBlock mb;
            mb.fromBase64Encoding (st.getProperty ("state").toString());
            if (loadDescription (lane, d, mb).isNotEmpty()) continue;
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

    juce::AudioPluginFormatManager formats;
    std::array<Slot, kolv::kLanes> slots;
    juce::AudioPlayHead* playHead = nullptr;
    double sr = 44100.0;
    int block = 512;
};
