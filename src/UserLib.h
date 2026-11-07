#pragma once
// KOLV — DITT BIBLIOTEK
// Läser in en hel mapp med samplingar, analyserar varje ljud och sorterar det till ett spår:
// KICK, HAT, CLICK (clap/snare/rim), PERC, BAS eller STAB. Filnamnet väger tyngst (kick, hat, clap ...),
// annars avgör ljudet självt: längd, svans, klangens tyngdpunkt, basandel, brus och om det har en ton.
// Samma mätvärden används för LIKNANDE LJUD: närmaste granne i klang, inom samma spår.
// Indexet sparas i användarens mapp så att analysen bara görs en gång.

#include <juce_audio_formats/juce_audio_formats.h>
#include <complex>
#include "SampleLib.h"
#include <atomic>
#include <map>
#include <memory>
#include <vector>

namespace kolv
{

struct SoundInfo
{
    juce::String id;          // "fil:/sökväg" eller ett inbyggt namn
    int lane = -1;            // 0..5, -1 = passar inget spår (loopar, långa mattor)
    float f[6] {};            // log längd, log svans, log tyngdpunkt, basandel, brus, tonighet
    int pitchClass = -1;
};

class UserLibrary : private juce::Thread
{
public:
    static UserLibrary& get() { static UserLibrary u; return u; }

    // ---------- inläsning ----------
    void scan (const juce::File& folder)
    {
        if (isThreadRunning()) return;
        pending = folder;
        progress.store (0.0f);
        startThread (juce::Thread::Priority::low);
    }
    bool scanning() const noexcept { return isThreadRunning(); }
    float scanProgress() const noexcept { return progress.load(); }
    juce::File folder() const { const juce::ScopedLock sl (lock); return root; }

    int count() const { const juce::ScopedLock sl (lock); return (int) sounds.size(); }
    int countIn (int lane) const
    {
        const juce::ScopedLock sl (lock);
        int n = 0;
        for (auto& s : sounds) n += s.lane == lane;
        return n;
    }

    juce::StringArray idsIn (int lane) const
    {
        const juce::ScopedLock sl (lock);
        juce::StringArray out;
        for (auto& s : sounds) if (s.lane == lane) out.add (s.id);
        return out;
    }

    // ett ljud ur biblioteket för spåret, samma variant ger samma ljud
    juce::String pick (int lane, unsigned variant) const
    {
        const juce::ScopedLock sl (lock);
        std::vector<int> idx;
        for (int i = 0; i < (int) sounds.size(); ++i) if (sounds[(size_t) i].lane == lane) idx.push_back (i);
        if (idx.empty()) return {};
        return sounds[(size_t) idx[(size_t) (variant % (unsigned) idx.size())]].id;
    }

    // ---------- LIKNANDE ----------
    // Ljudet närmast 'current' i klang, på samma spår. Väljer slumpvis bland de 6 närmaste
    // som inte nyss använts, så upprepade tryck vandrar runt i närheten.
    juce::String similar (int lane, const juce::String& current, juce::Random& r)
    {
        ensureBuiltins();
        SoundInfo me;
        if (! infoFor (current, me)) return {};
        const juce::ScopedLock sl (lock);
        std::vector<std::pair<float, const SoundInfo*>> d;
        auto consider = [&] (const SoundInfo& s)
        {
            if (s.lane != lane || s.id == current) return;
            if (std::find (recent.begin(), recent.end(), s.id) != recent.end()) return;
            float sum = 0;
            static const float w[6] = { 0.8f, 1.0f, 1.6f, 1.4f, 1.0f, 0.8f };
            for (int k = 0; k < 6; ++k) { const float x = s.f[k] - me.f[k]; sum += w[k] * x * x; }
            if (sum < 1.0e-6f) return;   // samma ljud (t.ex. en kopia av ett inbyggt)
            d.push_back ({ sum, &s });
        };
        for (auto& s : sounds) consider (s);
        for (auto& s : builtins) consider (s);
        if (d.empty()) { recent.clear(); return {}; }
        std::sort (d.begin(), d.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        const int n = juce::jmin (6, (int) d.size());
        const auto id = d[(size_t) r.nextInt (n)].second->id;
        recent.push_back (id);
        if (recent.size() > 12) recent.erase (recent.begin());
        return id;
    }

    // ---------- ljuddata ----------
    // Laddar en fil ur biblioteket (bara från message-tråden). Lever tills processen avslutas.
    const SampleData* load (const juce::String& id)
    {
        if (! id.startsWith ("fil:")) return nullptr;
        const juce::ScopedLock sl (lock);
        if (auto it = cache.find (id); it != cache.end()) return it->second.get();
        juce::File f (id.substring (4));
        if (! f.existsAsFile()) return nullptr;
        std::unique_ptr<juce::AudioFormatReader> rd (formats.createReaderFor (f));
        if (rd == nullptr || rd->lengthInSamples < 16) return nullptr;
        const int len = (int) juce::jmin<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 12.0));
        juce::AudioBuffer<float> buf ((int) juce::jlimit (1u, 2u, rd->numChannels), len);
        rd->read (&buf, 0, len, 0, true, buf.getNumChannels() > 1);
        auto s = std::make_unique<SampleData>();
        s->sampleRate = rd->sampleRate;
        s->L.assign (buf.getReadPointer (0), buf.getReadPointer (0) + len);
        if (buf.getNumChannels() > 1) s->R.assign (buf.getReadPointer (1), buf.getReadPointer (1) + len);
        // normalisera till -1 dBFS så att egna ljud ligger i nivå med kitets
        float pk = 1.0e-6f;
        for (float x : s->L) pk = juce::jmax (pk, std::abs (x));
        for (float x : s->R) pk = juce::jmax (pk, std::abs (x));
        const float g = 0.89f / pk;
        for (float& x : s->L) x *= g;
        for (float& x : s->R) x *= g;
        s->L.push_back (0.0f);
        if (! s->R.empty()) s->R.push_back (0.0f);
        for (auto& si : sounds) if (si.id == id) { s->pitchClass = si.pitchClass; break; }
        auto* raw = s.get();
        cache[id] = std::move (s);
        return raw;
    }

    static juce::String displayName (const juce::String& id)
    {
        return juce::File (id.substring (4)).getFileNameWithoutExtension();
    }

    static const char* laneWord (int lane)
    {
        static const char* n[6] = { "KICK", "HAT", "CLICK", "PERC", "BAS", "STAB" };
        return lane >= 0 && lane < 6 ? n[lane] : "-";
    }

    // ---------- analys (används även av testet) ----------
    static bool analyse (const juce::AudioBuffer<float>& in, double sr, const juce::String& name, SoundInfo& out)
    {
        const int total = in.getNumSamples();
        if (total < 32 || sr < 4000.0) return false;
        std::vector<float> x ((size_t) total);
        for (int i = 0; i < total; ++i)
        {
            float v = 0;
            for (int c = 0; c < in.getNumChannels(); ++c) v += in.getSample (c, i);
            x[(size_t) i] = v / (float) in.getNumChannels();
        }
        float pk = 1.0e-9f; int pkAt = 0;
        for (int i = 0; i < total; ++i) if (std::abs (x[(size_t) i]) > pk) { pk = std::abs (x[(size_t) i]); pkAt = i; }
        if (pk < 1.0e-4f) return false;
        // längd: till sista sampel över -60 dB, svans: från toppen till -20 dB (RMS i 5 ms-fönster)
        int last = total - 1;
        while (last > 0 && std::abs (x[(size_t) last]) < pk * 0.001f) --last;
        const int win = juce::jmax (8, (int) (sr * 0.005));
        int decayAt = last;
        for (int i = pkAt; i + win < last; i += win)
        {
            double e = 0; for (int k = 0; k < win; ++k) e += x[(size_t) (i + k)] * x[(size_t) (i + k)];
            if (std::sqrt (e / win) < pk * 0.1) { decayAt = i; break; }
        }
        const float dur = (float) ((last + 1) / sr), decay = (float) ((decayAt - pkAt) / sr);

        // spektrum: 8192 punkter från toppen
        constexpr int order = 13, N = 1 << order;
        std::vector<float> fftBuf ((size_t) N * 2, 0.0f);
        const int start = juce::jmax (0, pkAt - 64);
        for (int i = 0; i < N && start + i < total; ++i)
            fftBuf[(size_t) i] = x[(size_t) (start + i)] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N));
        magnitudes (fftBuf.data(), order);
        double sum = 0, wsum = 0, low = 0, logSum = 0; int bins = 0;
        for (int b = 1; b < N / 2; ++b)
        {
            const double m = fftBuf[(size_t) b] + 1.0e-9, hz = b * sr / N;
            sum += m; wsum += m * hz;
            if (hz < 150.0) low += m;
            if (hz > 60.0 && hz < 16000.0) { logSum += std::log (m); ++bins; }
        }
        const double cen = wsum / sum;
        double mean = 0; for (int b = 1; b < N / 2; ++b) { const double hz = b * sr / N; if (hz > 60.0 && hz < 16000.0) mean += fftBuf[(size_t) b] + 1.0e-9; }
        mean /= juce::jmax (1, bins);
        const double flat = std::exp (logSum / juce::jmax (1, bins)) / mean;   // 0 = ton, 1 = brus

        // tonighet: normaliserad autokorrelation, 40–1000 Hz
        const int A = juce::jmin (4096, total - start);
        float best = 0; int bestLag = 0;
        if (A > 512)
        {
            double e0 = 0; for (int i = 0; i < A; ++i) e0 += (double) x[(size_t) (start + i)] * x[(size_t) (start + i)];
            for (int lag = (int) (sr / 1000.0); lag < juce::jmin (A / 2, (int) (sr / 40.0)); ++lag)
            {
                double c = 0;
                for (int i = 0; i + lag < A; ++i) c += (double) x[(size_t) (start + i)] * x[(size_t) (start + i + lag)];
                const float v = (float) (c / (e0 + 1.0e-12));
                if (v > best) { best = v; bestLag = lag; }
            }
        }
        // svep: tonhöjden faller (kick) om nollgenomgångarna blir glesare efter toppen
        auto zcr = [&] (double a, double b)
        {
            const int i0 = pkAt + (int) (a * sr), i1 = juce::jmin (total - 1, pkAt + (int) (b * sr));
            int z = 0; for (int i = i0 + 1; i <= i1; ++i) z += (x[(size_t) i - 1] < 0) != (x[(size_t) i] < 0);
            return i1 > i0 ? (double) z / (i1 - i0) : 0.0;
        };
        const double zEarly = zcr (0.0, 0.04), zLate = zcr (0.12, 0.32);
        lastSweep = zLate > 0 ? (float) (zEarly / zLate) : 1.0f;
        const float f0 = bestLag > 0 ? (float) (sr / bestLag) : 0.0f;
        out.pitchClass = (best > 0.6f && f0 > 0) ? (int) std::lround (12.0 * std::log2 (f0 / 440.0) + 69.0) % 12 : -1;
        if (out.pitchClass < 0 && best > 0.6f) out.pitchClass += 12;

        out.f[0] = std::log (dur + 0.01f);
        out.f[1] = std::log (decay + 0.005f);
        out.f[2] = (float) std::log (cen / 1000.0 + 0.05);
        out.f[3] = (float) (low / sum) * 3.0f;
        out.f[4] = (float) flat * 2.0f;
        out.f[5] = best * 2.0f;

        // ---- spår: namnet först, sedan ljudet
        const auto n = name.toLowerCase();
        auto has = [&n] (std::initializer_list<const char*> w) { for (auto* s : w) if (n.contains (s)) return true; return false; };
        auto word = [&n] (std::initializer_list<const char*> w)
        {
            const auto t = juce::StringArray::fromTokens (n, " _-.()[]0123456789", "");
            for (auto* s : w) if (t.contains (s)) return true;
            return false;
        };
        int lane = -1;
        if (has ({ "kick", "kik", "bassdrum", "bass drum" }) || word ({ "bd", "kck" })) lane = 0;
        else if (has ({ "hihat", "hi-hat", "hi hat", "hat", "ride", "cymbal", "shaker", "crash" }) || word ({ "hh", "oh", "ch", "cym" })) lane = 1;
        else if (has ({ "clap", "snare", "rim", "snap" }) || word ({ "sd", "cp", "sn" })) lane = 2;
        else if (has ({ "perc", "tom", "conga", "bongo", "cowbell", "block", "clave", "shot", "hit" })) lane = 3;
        else if (has ({ "bass", "sub", "808" })) lane = 4;
        else if (has ({ "chord", "stab", "synth", "key", "organ", "pad", "lead" })) lane = 5;
        if (has ({ "loop", "_lp", "bpm", "full", "song", "vocal", "acapella" }) || dur > 8.0f) lane = (lane == 5 && dur <= 8.0f) ? 5 : -1;

        if (lane < 0 && dur <= 8.0f)
        {
            const double lowR = low / sum;
            if (lowR > 0.6 && cen < 400.0 && dur < 2.5f && (lastSweep > 1.3f || best < 0.8f)) lane = 0;
            else if (cen > 7800.0 && lowR < 0.05) lane = 1;
            else if (flat > 0.28 && cen > 2500.0 && dur < 2.0f) lane = 2;
            else if (lowR > 0.1 || (best > 0.6f && cen < 250.0 && dur > 0.3f)) lane = 4;
            else if (best < 0.62f && dur >= 0.35f) lane = 5;
            else lane = 3;
        }
        out.lane = lane;
        return true;
    }

private:
    // radix-2 FFT, skriver |X[k]| i data[0..N/2)
    static void magnitudes (float* data, int order)
    {
        const int n = 1 << order;
        std::vector<std::complex<double>> a ((size_t) n);
        for (int i = 0; i < n; ++i) a[(size_t) i] = data[i];
        for (int i = 1, j = 0; i < n; ++i)
        {
            int bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[(size_t) i], a[(size_t) j]);
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            const double ang = -2.0 * juce::MathConstants<double>::pi / len;
            const std::complex<double> wl (std::cos (ang), std::sin (ang));
            for (int i = 0; i < n; i += len)
            {
                std::complex<double> w (1.0);
                for (int k = 0; k < len / 2; ++k)
                {
                    auto u = a[(size_t) (i + k)], v = a[(size_t) (i + k + len / 2)] * w;
                    a[(size_t) (i + k)] = u + v; a[(size_t) (i + k + len / 2)] = u - v;
                    w *= wl;
                }
            }
        }
        for (int i = 0; i < n / 2; ++i) data[i] = (float) std::abs (a[(size_t) i]);
    }

    UserLibrary() : juce::Thread ("KOLV bibliotek")
    {
        formats.registerBasicFormats();
        loadIndex();
    }
    ~UserLibrary() override { stopThread (4000); }

    static juce::File indexFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Phunkshunz").getChildFile ("KOLV").getChildFile ("bibliotek.xml");
    }

    void run() override
    {
        juce::Array<juce::File> files;
        for (const auto& e : juce::RangedDirectoryIterator (pending, true, "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3", juce::File::findFiles))
        {
            files.add (e.getFile());
            if (files.size() >= 6000 || threadShouldExit()) break;
        }
        std::vector<SoundInfo> found;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        for (int i = 0; i < files.size() && ! threadShouldExit(); ++i)
        {
            progress.store ((float) i / (float) juce::jmax (1, files.size()));
            std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (files[i]));
            if (rd == nullptr || rd->sampleRate < 4000.0) continue;
            const int len = (int) juce::jmin<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 9.0));
            if (len < 32) continue;
            juce::AudioBuffer<float> buf ((int) juce::jlimit (1u, 2u, rd->numChannels), len);
            rd->read (&buf, 0, len, 0, true, buf.getNumChannels() > 1);
            SoundInfo s;
            if (! analyse (buf, rd->sampleRate, files[i].getFileNameWithoutExtension(), s)) continue;
            if (rd->lengthInSamples > (juce::int64) (rd->sampleRate * 8.0) && s.lane != 5) s.lane = -1;
            if (s.lane < 0) continue;
            s.id = "fil:" + files[i].getFullPathName();
            found.push_back (std::move (s));
        }
        {
            const juce::ScopedLock sl (lock);
            sounds = std::move (found);
            root = pending;
            recent.clear();
        }
        saveIndex();
        progress.store (1.0f);
    }

    void saveIndex()
    {
        juce::XmlElement x ("KOLVBIBLIOTEK");
        const juce::ScopedLock sl (lock);
        x.setAttribute ("mapp", root.getFullPathName());
        for (auto& s : sounds)
        {
            auto* e = x.createNewChildElement ("l");
            e->setAttribute ("id", s.id);
            e->setAttribute ("s", s.lane);
            e->setAttribute ("p", s.pitchClass);
            juce::String f;
            for (int k = 0; k < 6; ++k) f << juce::String (s.f[k], 4) << (k < 5 ? " " : "");
            e->setAttribute ("f", f);
        }
        indexFile().getParentDirectory().createDirectory();
        x.writeTo (indexFile());
    }

    void loadIndex()
    {
        auto x = juce::XmlDocument::parse (indexFile());
        if (x == nullptr || ! x->hasTagName ("KOLVBIBLIOTEK")) return;
        root = juce::File (x->getStringAttribute ("mapp"));
        for (auto* e : x->getChildIterator())
        {
            SoundInfo s;
            s.id = e->getStringAttribute ("id");
            s.lane = e->getIntAttribute ("s", -1);
            s.pitchClass = e->getIntAttribute ("p", -1);
            auto t = juce::StringArray::fromTokens (e->getStringAttribute ("f"), " ", "");
            for (int k = 0; k < 6 && k < t.size(); ++k) s.f[k] = t[k].getFloatValue();
            if (s.lane >= 0) sounds.push_back (s);
        }
    }

    // de inbyggda ljuden analyseras första gången LIKNANDE används
    void ensureBuiltins()
    {
        if (builtinsDone) return;
        builtinsDone = true;
        auto& lib = SampleLibrary::get();
        for (const auto& name : lib.names())
        {
            const SampleData* d = lib.load (name);
            if (d == nullptr || d->length() < 32) continue;
            juce::AudioBuffer<float> buf (d->R.empty() ? 1 : 2, d->length());
            buf.copyFrom (0, 0, d->L.data(), d->length());
            if (! d->R.empty()) buf.copyFrom (1, 0, d->R.data(), d->length());
            SoundInfo s;
            if (! analyse (buf, d->sampleRate, name, s)) continue;
            // den inbyggda kategorin vet vi säkert
            const auto c = SampleLibrary::categoryOf (name);
            s.lane = c == "K" ? 0 : c == "H" ? 1 : c == "C" ? 2 : (c == "P" || c == "F") ? 3 : c == "B" ? 4 : c == "S" ? 5 : -1;
            if (s.lane < 0) continue;
            s.id = name;
            builtins.push_back (s);
        }
    }

    bool infoFor (const juce::String& id, SoundInfo& out)
    {
        const juce::ScopedLock sl (lock);
        for (auto& s : sounds) if (s.id == id) { out = s; return true; }
        for (auto& s : builtins) if (s.id == id) { out = s; return true; }
        return false;
    }

    juce::AudioFormatManager formats;
    mutable juce::CriticalSection lock;
    std::vector<SoundInfo> sounds, builtins;
    std::map<juce::String, std::unique_ptr<SampleData>> cache;
    std::vector<juce::String> recent;
    juce::File root, pending;
    std::atomic<float> progress { 1.0f };
public:
    static inline thread_local float lastSweep = 1.0f;   // senaste analysens svep (för testet)
private:
    bool builtinsDone = false;
};

} // namespace kolv
