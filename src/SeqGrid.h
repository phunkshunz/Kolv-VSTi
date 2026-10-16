#pragma once

#include "PluginProcessor.h"
#include "Gui.h"

// Stegrutnätet: fyra rader med egen längd.
//  TON:        klick = av/på. Dra upp/ner = byt ton. Högerklick = tillbaka till grundtonen.
//  ACCENT:     klick = av/på, dra i sidled för att måla.
//  SLIDE:      klick = av/på, dra i sidled för att måla.
//  FILTER-LÅS: dra upp/ner = öppna/stäng filtret just på det steget. Högerklick = nolla.
// Klick på ◀ ▶ ändrar radens längd. Klick på ett grått steg förlänger raden dit.
class SeqGrid : public juce::Component
{
public:
    explicit SeqGrid (KolvProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        using namespace KolvColours;
        const auto pat = proc.getPattern();
        const bool running = proc.isRunning();

        for (int r = 0; r < kolv::kRows; ++r)
        {
            auto row = rowArea (r);
            const int len = pat.len[(size_t) r];

            // etikett + längd
            auto lab = row.withWidth (labelW).reduced (0, 2);
            g.setColour (text);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (rowName (r), lab.removeFromTop (juce::jmin (16, lab.getHeight() / 2 + 4)), juce::Justification::centredLeft);
            auto ctrl = lab.removeFromTop (18);
            g.setColour (muted);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 ("◀"), ctrl.removeFromLeft (16), juce::Justification::centred);
            g.setColour (rowColour (r));
            g.drawText (juce::String (len), ctrl.removeFromLeft (26), juce::Justification::centred);
            g.setColour (muted);
            g.drawText (juce::String::fromUTF8 ("▶"), ctrl.removeFromLeft (16), juce::Justification::centred);

            const int playing = running ? proc.sequencer.rowStep[(size_t) r].load() : -1;

            for (int i = 0; i < kolv::kMaxSteps; ++i)
            {
                auto c = cell (r, i).toFloat().reduced (1.5f, 1.0f);
                const bool active = i < len;
                const auto k = (size_t) i;
                const auto col = rowColour (r);

                g.setColour (active ? (i % 4 == 0 ? line2 : line) : ground.brighter (0.02f));
                g.fillRoundedRectangle (c, 2.5f);
                if (! active)
                {
                    g.setColour (line);
                    g.drawRoundedRectangle (c, 2.5f, 0.8f);
                    continue;
                }

                switch (r)
                {
                    case kolv::RowNote:
                    {
                        if (! pat.on[k]) break;
                        const float norm = (float) (pat.semi[k] + 12) / 36.0f; // -12..+24
                        auto bar = c.reduced (2.0f, 3.0f);
                        const float y = bar.getBottom() - norm * (bar.getHeight() - 8.0f) - 8.0f;
                        g.setColour (col.withAlpha (0.18f));
                        g.fillRect (bar.withTop (y));
                        g.setColour (col);
                        g.fillRoundedRectangle (bar.getX(), y, bar.getWidth(), 8.0f, 2.0f);
                        if (pat.semi[k] != 0)
                        {
                            g.setColour (text);
                            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
                            g.drawText ((pat.semi[k] > 0 ? "+" : "") + juce::String (pat.semi[k]),
                                        c.withTop (c.getBottom() - 12.0f), juce::Justification::centred);
                        }
                        break;
                    }
                    case kolv::RowAccent:
                    case kolv::RowSlide:
                    {
                        const bool v = r == kolv::RowAccent ? pat.accent[k] : pat.slide[k];
                        if (v) { g.setColour (col); g.fillRoundedRectangle (c.reduced (2.0f), 2.0f); }
                        break;
                    }
                    case kolv::RowLock:
                    {
                        const float v = pat.lock[k];
                        const float mid = c.getCentreY();
                        g.setColour (line2.brighter (0.1f));
                        g.drawHorizontalLine ((int) mid, c.getX() + 2.0f, c.getRight() - 2.0f);
                        if (std::abs (v) > 0.01f)
                        {
                            const float h = v * (c.getHeight() * 0.5f - 2.0f);
                            g.setColour (col);
                            g.fillRect (juce::Rectangle<float> (c.getX() + 3.0f, juce::jmin (mid, mid - h), c.getWidth() - 6.0f, std::abs (h)));
                        }
                        break;
                    }
                    default: break;
                }

                if (i == playing)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.85f));
                    g.drawRoundedRectangle (c, 2.5f, 1.5f);
                }
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragRow = -1; dragged = false;
        const auto pos = e.getPosition();
        for (int r = 0; r < kolv::kRows; ++r)
        {
            auto row = rowArea (r);
            if (! row.contains (pos)) continue;

            if (pos.x < row.getX() + labelW)
            {
                // ◀ ▶ längdknappar
                auto lab = row.withWidth (labelW).reduced (0, 2);
                lab.removeFromTop (juce::jmin (16, lab.getHeight() / 2 + 4));
                auto ctrl = lab.removeFromTop (18);
                const int dx = pos.x - ctrl.getX();
                const int delta = dx < 18 ? -1 : (dx > 40 && dx < 62 ? 1 : 0);
                if (delta != 0)
                    proc.editPattern ([r, delta] (kolv::SeqPattern& p) { auto& l = p.len[(size_t) r]; l = juce::jlimit (1, kolv::kMaxSteps, l + delta); });
                repaint();
                return;
            }

            const int step = stepAt (pos.x);
            if (step < 0) return;
            const auto pat = proc.getPattern();

            if (step >= pat.len[(size_t) r])
            {
                proc.editPattern ([r, step] (kolv::SeqPattern& p) { p.len[(size_t) r] = step + 1; });
                repaint();
                return;
            }

            dragRow = r; dragStep = step; downY = pos.y;
            const auto k = (size_t) step;
            if (e.mods.isPopupMenu())
            {
                proc.editPattern ([r, k] (kolv::SeqPattern& p) { if (r == kolv::RowNote) p.semi[k] = 0; else if (r == kolv::RowLock) p.lock[k] = 0.0f; });
                dragRow = -1;
            }
            else if (r == kolv::RowAccent || r == kolv::RowSlide)
            {
                paintValue = r == kolv::RowAccent ? ! pat.accent[k] : ! pat.slide[k];
                setFlag (r, step);
            }
            else if (r == kolv::RowNote)
                startSemi = pat.semi[k];
            else if (r == kolv::RowLock)
                setLock (step, pos.y);
            repaint();
            return;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragRow < 0) return;
        const auto pos = e.getPosition();
        if (dragRow == kolv::RowNote)
        {
            if (std::abs (pos.y - downY) < 4 && ! dragged) return;
            dragged = true;
            const int semi = juce::jlimit (-12, 24, startSemi + (downY - pos.y) / 4);
            const auto k = (size_t) dragStep;
            proc.editPattern ([k, semi] (kolv::SeqPattern& p) { p.semi[k] = semi; p.on[k] = true; });
        }
        else if (dragRow == kolv::RowLock)
        {
            const int step = stepAt (pos.x);
            if (step >= 0 && step < proc.getPattern().len[kolv::RowLock]) setLock (step, pos.y);
        }
        else
        {
            const int step = stepAt (pos.x);
            if (step >= 0 && step < proc.getPattern().len[(size_t) dragRow]) setFlag (dragRow, step);
        }
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragRow == kolv::RowNote && ! dragged && ! e.mods.isPopupMenu())
        {
            const auto k = (size_t) dragStep;
            proc.editPattern ([k] (kolv::SeqPattern& p) { p.on[k] = ! p.on[k]; });
            repaint();
        }
        dragRow = -1;
    }

private:
    static constexpr int labelW = 76;

    static juce::String rowName (int r)
    {
        static const char* names[] = { "TON", "ACCENT", "SLIDE", "FILTER-LÅS" };
        return juce::String::fromUTF8 (names[r]);
    }

    static juce::Colour rowColour (int r)
    {
        using namespace KolvColours;
        static const juce::Colour c[] = { sodium, cold, concrete, coldDk };
        return c[r];
    }

    juce::Rectangle<int> rowArea (int r) const
    {
        static const float weights[] = { 0.42f, 0.16f, 0.16f, 0.26f };
        auto b = getLocalBounds();
        const float total = (float) b.getHeight() - 3.0f * gap;
        int y = b.getY();
        for (int i = 0; i < r; ++i) y += (int) (total * weights[i]) + gap;
        return { b.getX(), y, b.getWidth(), (int) (total * weights[r]) };
    }

    int stepWidth() const { return (getWidth() - labelW) / kolv::kMaxSteps; }

    juce::Rectangle<int> cell (int r, int i) const
    {
        auto row = rowArea (r);
        return { row.getX() + labelW + i * stepWidth(), row.getY(), stepWidth(), row.getHeight() };
    }

    int stepAt (int x) const
    {
        const int i = (x - labelW) / juce::jmax (1, stepWidth());
        return x >= labelW && i < kolv::kMaxSteps ? i : -1;
    }

    void setFlag (int r, int step)
    {
        const auto k = (size_t) step;
        const bool v = paintValue;
        proc.editPattern ([r, k, v] (kolv::SeqPattern& p) { (r == kolv::RowAccent ? p.accent[k] : p.slide[k]) = v; });
    }

    void setLock (int step, int y)
    {
        auto c = cell (kolv::RowLock, step);
        const float v = juce::jlimit (-1.0f, 1.0f, ((float) c.getCentreY() - (float) y) / ((float) c.getHeight() * 0.5f - 2.0f));
        const auto k = (size_t) step;
        proc.editPattern ([k, v] (kolv::SeqPattern& p) { p.lock[k] = std::abs (v) < 0.06f ? 0.0f : v; });
    }

    static constexpr int gap = 6;
    KolvProcessor& proc;
    int dragRow = -1, dragStep = 0, downY = 0, startSemi = 0;
    bool dragged = false, paintValue = true;
};
