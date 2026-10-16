#pragma once

#include "PluginProcessor.h"
#include "Gui.h"

// Stegrutnätet: sex rader, var och en med egen längd, takt och riktning.
//  TON:        klick = av/på. Dra upp/ner = byt ton. Högerklick = tillbaka till grundtonen.
//  ACCENT:     klick = av/på, dra i sidled för att måla.
//  SLIDE:      klick = av/på, dra i sidled för att måla.
//  FILTER-LÅS: dra upp/ner = öppna/stäng filtret just på det steget. Högerklick = nolla.
//  CHANS:      dra upp/ner = hur ofta steget spelar. Högerklick = alltid.
//  RATCHET:    klick = 1, 2, 3, 4 slag på steget.
// Till vänster: ◀ längd ▶, takt (klicka för att byta) och riktning (→ ← ↔ ?).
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
            const auto col = rowColour (r);

            // etikett: namn + längd på första raden, takt + riktning på andra
            auto lab = row.withWidth (labelW - 6);
            auto l1 = lab.removeFromTop (juce::jmin (13, lab.getHeight() / 2));
            g.setColour (text);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText (rowName (r), l1, juce::Justification::centredLeft);
            drawMiniDie (g, diceRect (r).toFloat(), col, (r * 2 + proc.diceCount.load()) % 6 + 1, diceRect (r).contains (hover));
            auto l2 = lab.withHeight (juce::jmin (13, lab.getHeight()));
            auto lenBox = l2.removeFromLeft (44);
            g.setColour (muted);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 ("◀"), lenBox.removeFromLeft (10), juce::Justification::centred);
            g.setColour (col);
            g.drawText (juce::String (len), lenBox.removeFromLeft (22), juce::Justification::centred);
            g.setColour (muted);
            g.drawText (juce::String::fromUTF8 ("▶"), lenBox.removeFromLeft (10), juce::Justification::centred);
            g.setColour (pat.rate[(size_t) r] == 1 ? muted : cold);
            g.drawText (kolv::rateName (pat.rate[(size_t) r]), l2.removeFromLeft (36), juce::Justification::centred);
            g.setColour (pat.dir[(size_t) r] == 0 ? muted : sodium);
            g.drawText (juce::String::fromUTF8 (kolv::dirName (pat.dir[(size_t) r])), l2.removeFromLeft (18), juce::Justification::centred);

            const int playing = running ? proc.sequencer.rowStep[(size_t) r].load() : -1;

            for (int i = 0; i < kolv::kMaxSteps; ++i)
            {
                auto c = cell (r, i).toFloat().reduced (1.0f, 1.0f);
                const bool active = i < len;
                const auto k = (size_t) i;

                g.setColour (active ? (i % 4 == 0 ? line2 : line) : ground.brighter (0.02f));
                g.fillRoundedRectangle (c, 2.0f);
                if (! active)
                {
                    g.setColour (line);
                    g.drawRoundedRectangle (c, 2.0f, 0.8f);
                    continue;
                }

                switch (r)
                {
                    case kolv::RowNote:
                    {
                        if (! pat.on[k]) break;
                        const float norm = (float) (pat.semi[k] + 12) / 36.0f; // -12..+24
                        auto bar = c.reduced (2.0f, 2.0f);
                        const float y = bar.getBottom() - norm * (bar.getHeight() - 6.0f) - 6.0f;
                        g.setColour (col.withAlpha (0.18f));
                        g.fillRect (bar.withTop (y));
                        g.setColour (col);
                        g.fillRoundedRectangle (bar.getX(), y, bar.getWidth(), 6.0f, 1.5f);
                        if (pat.semi[k] != 0 && c.getHeight() > 30.0f)
                        {
                            g.setColour (text);
                            g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
                            g.drawText ((pat.semi[k] > 0 ? "+" : "") + juce::String (pat.semi[k]),
                                        c.withTop (c.getBottom() - 11.0f), juce::Justification::centred);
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
                    case kolv::RowChance:
                    {
                        const float v = pat.chance[k];
                        auto bar = c.reduced (3.0f, 2.0f);
                        g.setColour (v >= 0.999f ? col.withAlpha (0.35f) : col);
                        g.fillRect (bar.withTop (bar.getBottom() - v * bar.getHeight()));
                        break;
                    }
                    case kolv::RowRatchet:
                    {
                        const int rt = pat.ratchet[k];
                        if (rt <= 1) break;
                        auto bar = c.reduced (3.0f, 3.0f);
                        const float w = bar.getWidth() / (float) rt;
                        g.setColour (col);
                        for (int j = 0; j < rt; ++j)
                            g.fillRect (bar.getX() + w * (float) j + 0.5f, bar.getY(), juce::jmax (1.0f, w - 1.5f), bar.getHeight());
                        break;
                    }
                    default: break;
                }

                if (i == playing)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.85f));
                    g.drawRoundedRectangle (c, 2.0f, 1.5f);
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
                handleLabelClick (r, pos);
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
                proc.editPattern ([r, k] (kolv::SeqPattern& p)
                {
                    if (r == kolv::RowNote) p.semi[k] = 0;
                    else if (r == kolv::RowLock) p.lock[k] = 0.0f;
                    else if (r == kolv::RowChance) p.chance[k] = 1.0f;
                    else if (r == kolv::RowRatchet) p.ratchet[k] = 1;
                });
                dragRow = -1;
            }
            else if (r == kolv::RowAccent || r == kolv::RowSlide)
            {
                paintValue = r == kolv::RowAccent ? ! pat.accent[k] : ! pat.slide[k];
                setFlag (r, step);
            }
            else if (r == kolv::RowNote)
                startSemi = pat.semi[k];
            else if (r == kolv::RowLock || r == kolv::RowChance)
                setBar (r, step, pos.y);
            else if (r == kolv::RowRatchet)
            {
                proc.editPattern ([k] (kolv::SeqPattern& p) { p.ratchet[k] = p.ratchet[k] % 4 + 1; });
                dragRow = -1;
            }
            repaint();
            return;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragRow < 0) return;
        const auto pos = e.getPosition();
        const int step = stepAt (pos.x);
        const bool inside = step >= 0 && step < proc.getPattern().len[(size_t) dragRow];
        if (dragRow == kolv::RowNote)
        {
            if (std::abs (pos.y - downY) < 4 && ! dragged) return;
            dragged = true;
            const int semi = juce::jlimit (-12, 24, startSemi + (downY - pos.y) / 4);
            const auto k = (size_t) dragStep;
            proc.editPattern ([k, semi] (kolv::SeqPattern& p) { p.semi[k] = semi; p.on[k] = true; });
        }
        else if (dragRow == kolv::RowLock || dragRow == kolv::RowChance)
        {
            if (inside) setBar (dragRow, step, pos.y);
        }
        else if (inside)
            setFlag (dragRow, step);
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
    static constexpr int labelW = 104;
    static constexpr int gap = 4;

    static juce::String rowName (int r)
    {
        static const char* names[] = { "TON", "ACCENT", "SLIDE", "FILTER-LÅS", "CHANS", "RATCHET" };
        return juce::String::fromUTF8 (names[r]);
    }

    static juce::Colour rowColour (int r)
    {
        using namespace KolvColours;
        static const juce::Colour c[] = { sodium, cold, concrete, coldDk, sodiumDk, cold.withSaturation (0.4f) };
        return c[r];
    }

    // liten tärning efter radens namn: slumpar bara den raden
    juce::Rectangle<int> diceRect (int r) const
    {
        auto row = rowArea (r);
        return { row.getX() + labelW - 6 - 14, row.getY(), 13, 13 };
    }

    static void drawMiniDie (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, int face, bool over)
    {
        g.setColour (c.withAlpha (over ? 0.35f : 0.15f));
        g.fillRoundedRectangle (r, 2.5f);
        g.setColour (over ? c.brighter (0.3f) : c);
        g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.0f);
        const float d = 2.2f;
        auto pip = [&] (float fx, float fy) { g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ r.getX() + r.getWidth() * fx, r.getY() + r.getHeight() * fy })); };
        if (face % 2 == 1) pip (0.5f, 0.5f);
        if (face >= 2) { pip (0.28f, 0.28f); pip (0.72f, 0.72f); }
        if (face >= 4) { pip (0.72f, 0.28f); pip (0.28f, 0.72f); }
        if (face == 6) { pip (0.28f, 0.5f); pip (0.72f, 0.5f); }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto old = hover;
        hover = e.getPosition();
        bool onDie = false;
        for (int r = 0; r < kolv::kRows; ++r)
            if (diceRect (r).contains (hover) || diceRect (r).contains (old)) { onDie = true; break; }
        setMouseCursor (onDie && [&] { for (int r = 0; r < kolv::kRows; ++r) if (diceRect (r).contains (hover)) return true; return false; }()
                            ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (onDie) repaint (0, 0, labelW, getHeight());
    }

    void mouseExit (const juce::MouseEvent&) override { hover = { -100, -100 }; repaint (0, 0, labelW, getHeight()); }

    juce::Point<int> hover { -100, -100 };

    void handleLabelClick (int r, juce::Point<int> pos)
    {
        if (diceRect (r).contains (pos)) { proc.dice (KolvProcessor::DiceRow, r); return; }
        auto row = rowArea (r);
        auto lab = row.withWidth (labelW - 6);
        lab.removeFromTop (juce::jmin (13, lab.getHeight() / 2));
        const int dx = pos.x - lab.getX();
        const bool rightClick = juce::ModifierKeys::currentModifiers.isPopupMenu();
        if (dx < 12)
            proc.editPattern ([r] (kolv::SeqPattern& p) { auto& l = p.len[(size_t) r]; l = juce::jmax (1, l - 1); });
        else if (dx >= 32 && dx < 44)
            proc.editPattern ([r] (kolv::SeqPattern& p) { auto& l = p.len[(size_t) r]; l = juce::jmin (kolv::kMaxSteps, l + 1); });
        else if (dx >= 44 && dx < 80)
            proc.editPattern ([r, rightClick] (kolv::SeqPattern& p)
            {
                auto& x = p.rate[(size_t) r];
                x = rightClick ? 1 : (x + 1) % kolv::kNumRates;
            });
        else if (dx >= 80)
            proc.editPattern ([r, rightClick] (kolv::SeqPattern& p)
            {
                auto& x = p.dir[(size_t) r];
                x = rightClick ? 0 : (x + 1) % kolv::kNumDirs;
            });
    }

    juce::Rectangle<int> rowArea (int r) const
    {
        static const float weights[] = { 0.28f, 0.12f, 0.12f, 0.18f, 0.16f, 0.14f };
        auto b = getLocalBounds();
        const float total = (float) b.getHeight() - (float) (kolv::kRows - 1) * gap;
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

    void setBar (int r, int step, int y)
    {
        auto c = cell (r, step);
        const auto k = (size_t) step;
        if (r == kolv::RowLock)
        {
            const float v = juce::jlimit (-1.0f, 1.0f, ((float) c.getCentreY() - (float) y) / ((float) c.getHeight() * 0.5f - 2.0f));
            proc.editPattern ([k, v] (kolv::SeqPattern& p) { p.lock[k] = std::abs (v) < 0.06f ? 0.0f : v; });
        }
        else
        {
            const float v = juce::jlimit (0.0f, 1.0f, ((float) c.getBottom() - 2.0f - (float) y) / ((float) c.getHeight() - 4.0f));
            proc.editPattern ([k, v] (kolv::SeqPattern& p) { p.chance[k] = v > 0.97f ? 1.0f : v; });
        }
    }

    KolvProcessor& proc;
    int dragRow = -1, dragStep = 0, downY = 0, startSemi = 0;
    bool dragged = false, paintValue = true;
};
