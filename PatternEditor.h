#pragma once
#include "UI.h"

// =====================================================================
//  ShaperBox-style pattern editor
//   click empty space ......... add a point (snaps to grid)
//   drag a point .............. move it (hold Alt/Option = no snap)
//   double-click a point ...... delete it
//   drag the small diamond .... bend the line (curve)
//   double-click a diamond .... straighten the line
//   DRAW mode or Shift+drag ... paint steps on the grid
//   right-click ............... shapes menu
// =====================================================================
namespace ccs::ui
{
    class PatternEditor : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit PatternEditor (StutterProcessor& p) : proc (p) { reload(); }

        void reload() { pts = proc.getPattern(); repaint(); }

        void setGrid (int steps) { grid = juce::jlimit (1, 64, steps); repaint(); }
        int getGrid() const { return grid; }
        bool drawMode = false;
        float playhead = -1.0f;

        void setPoints (const patterns::Pts& p) { pts = p; commit(); }

        void showShapesMenu()
        {
            juce::PopupMenu m;
            m.addSectionHeader ("Shapes");
            m.addItem (1, "Flat (all on)");
            m.addItem (2, "Gate 1/8");
            m.addItem (3, "Gate 1/16");
            m.addItem (4, "Trance gate 1/16");
            m.addItem (5, "Rhythm 3-3-2");
            m.addItem (6, "Offbeats");
            m.addItem (7, "Ramp up");
            m.addItem (8, "Ramp down");
            m.addItem (9, "Pump x4");
            m.addItem (10, "Random gate");
            m.addSeparator();
            m.addItem (20, "Invert");
            m.addItem (21, "Clear (all off)");
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r)
            {
                using namespace patterns;
                switch (r)
                {
                    case 1: setPoints (flat()); break;
                    case 2: setPoints (gate (8, [] (int) { return true; }, 0.5f)); break;
                    case 3: setPoints (gate (16, [] (int) { return true; }, 0.5f)); break;
                    case 4: setPoints (gate (16, [] (int i) { return i != 3 && i != 6 && i != 11 && i != 14; }, 0.8f)); break;
                    case 5: setPoints (gate (8, [] (int i) { return i == 0 || i == 3 || i == 6; })); break;
                    case 6: setPoints (gate (8, [] (int i) { return i % 2 == 1; })); break;
                    case 7: setPoints (rampUp (0.3f)); break;
                    case 8: setPoints (rampDown (-0.3f)); break;
                    case 9: setPoints (pump (4)); break;
                    case 10: setPoints (randomGate (16, (uint32_t) juce::Random::getSystemRandom().nextInt (100000), 0.5f)); break;
                    case 20: { for (auto& pt : pts) pt.y = 1.0f - pt.y; commit(); break; }
                    case 21: setPoints (flat (0.0f)); break;
                    default: break;
                }
            });
        }

        void paint (juce::Graphics& g) override
        {
            auto r = area();
            g.setColour (col::bg);
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

            // grid
            for (int i = 0; i <= grid; ++i)
            {
                const float x = r.getX() + r.getWidth() * (float) i / (float) grid;
                const bool beat = grid >= 4 && (i % juce::jmax (1, grid / 4)) == 0;
                g.setColour (beat ? col::border.brighter (0.25f) : col::border.withAlpha (0.55f));
                g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
            }
            for (int i = 0; i <= 4; ++i)
            {
                g.setColour (col::border.withAlpha (i == 0 || i == 4 ? 0.8f : 0.35f));
                g.drawHorizontalLine (juce::roundToInt (r.getY() + r.getHeight() * (float) i / 4.0f), r.getX(), r.getRight());
            }

            // curve
            juce::Path line;
            const int steps = juce::jmax (64, (int) r.getWidth());
            for (int i = 0; i <= steps; ++i)
            {
                const float xn = (float) i / (float) steps;
                const auto pnt = toScreen (xn, PatternTable::evaluate (pts, xn));
                if (i == 0) line.startNewSubPath (pnt); else line.lineTo (pnt);
            }
            // vertical edges rendered exactly
            juce::Path exact;
            exact.startNewSubPath (toScreen (pts.front().x, pts.front().y));
            for (size_t i = 1; i < pts.size(); ++i)
            {
                const auto& a = pts[i - 1];
                const auto& b = pts[i];
                if (std::abs (a.curve) < 1.0e-3f || b.x - a.x < 1.0e-6f)
                    exact.lineTo (toScreen (b.x, b.y));
                else
                    for (int k = 1; k <= 24; ++k)
                    {
                        const float t = (float) k / 24.0f;
                        exact.lineTo (toScreen (a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * PatternTable::curveShape (t, a.curve)));
                    }
            }
            juce::Path fill (exact);
            fill.lineTo (r.getRight(), r.getBottom());
            fill.lineTo (r.getX(), r.getBottom());
            fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (col::gold.withAlpha (0.28f), 0, r.getY(),
                                                     col::gold.withAlpha (0.03f), 0, r.getBottom(), false));
            g.fillPath (fill);
            g.setColour (col::gold);
            g.strokePath (exact, juce::PathStrokeType (2.0f));

            // curve handles
            for (size_t i = 1; i < pts.size(); ++i)
            {
                auto h = handlePos ((int) i - 1);
                if (! h.has_value()) continue;
                juce::Path d;
                d.addRectangle (-3.5f, -3.5f, 7.0f, 7.0f);
                g.setColour (hoverHandle == (int) i - 1 ? col::text : col::goldDim);
                g.fillPath (d, juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f).translated (*h));
            }

            // points
            for (size_t i = 0; i < pts.size(); ++i)
            {
                auto s = toScreen (pts[i].x, pts[i].y);
                const bool hot = (int) i == hoverPoint || (int) i == dragPoint;
                g.setColour (col::bg);
                g.fillEllipse (s.x - 5.5f, s.y - 5.5f, 11.0f, 11.0f);
                g.setColour (hot ? col::text : col::gold);
                g.drawEllipse (s.x - 4.5f, s.y - 4.5f, 9.0f, 9.0f, 2.0f);
            }

            // playhead
            if (playhead >= 0.0f)
            {
                const float x = r.getX() + r.getWidth() * playhead;
                g.setColour (col::mod.withAlpha (0.85f));
                g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
                const float y = toScreen (playhead, PatternTable::evaluate (pts, playhead)).y;
                g.fillEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f);
            }

            if (drawMode)
            {
                g.setColour (col::mod.withAlpha (0.9f));
                g.setFont (font (11.0f, true));
                g.drawText ("DRAW", getLocalBounds().reduced (8, 4), juce::Justification::topRight);
            }
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const int hp = hitPoint (e.position), hh = hp < 0 ? hitHandle (e.position) : -1;
            if (hp != hoverPoint || hh != hoverHandle) { hoverPoint = hp; hoverHandle = hh; repaint(); }
            setMouseCursor (hp >= 0 || hh >= 0 ? juce::MouseCursor::PointingHandCursor
                                               : (drawMode ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor));
        }

        void mouseExit (const juce::MouseEvent&) override { hoverPoint = hoverHandle = -1; repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { showShapesMenu(); return; }

            painting = drawMode || e.mods.isShiftDown();
            if (painting) { paintAt (e.position); return; }

            dragPoint = hitPoint (e.position);
            if (dragPoint < 0)
            {
                dragHandle = hitHandle (e.position);
                if (dragHandle >= 0) { curveStart = pts[(size_t) dragHandle].curve; return; }

                // add a new point
                auto n = fromScreen (e.position, ! e.mods.isAltDown());
                size_t ins = 1;
                while (ins < pts.size() && pts[ins].x <= n.x) ++ins;
                ins = juce::jlimit<size_t> (1, pts.size() - 1, ins);
                pts.insert (pts.begin() + (long) ins, { n.x, n.y, 0.0f });
                dragPoint = (int) ins;
                commit();
            }
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (painting) { paintAt (e.position); return; }

            if (dragHandle >= 0)
            {
                const auto& a = pts[(size_t) dragHandle];
                const auto& b = pts[(size_t) dragHandle + 1];
                const float dy = (float) e.getDistanceFromDragStartY() / area().getHeight();
                const float sign = b.y >= a.y ? 1.0f : -1.0f;
                pts[(size_t) dragHandle].curve = juce::jlimit (-1.0f, 1.0f, curveStart + dy * 2.5f * sign);
                commit();
                return;
            }

            if (dragPoint >= 0)
            {
                auto n = fromScreen (e.position, ! e.mods.isAltDown());
                const size_t i = (size_t) dragPoint;
                if (i == 0) n.x = 0.0f;
                else if (i == pts.size() - 1) n.x = 1.0f;
                else n.x = juce::jlimit (pts[i - 1].x, pts[i + 1].x, n.x);
                pts[i].x = n.x; pts[i].y = n.y;
                commit();
            }
        }

        void mouseUp (const juce::MouseEvent&) override { dragPoint = dragHandle = -1; painting = false; repaint(); }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int hp = hitPoint (e.position);
            if (hp > 0 && hp < (int) pts.size() - 1)
            {
                pts.erase (pts.begin() + hp);
                hoverPoint = -1;
                commit();
                return;
            }
            const int hh = hitHandle (e.position);
            if (hh >= 0) { pts[(size_t) hh].curve = 0.0f; commit(); }
        }

    private:
        juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (8.0f, 8.0f); }

        juce::Point<float> toScreen (float x, float y) const
        {
            auto r = area();
            return { r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight() };
        }

        juce::Point<float> fromScreen (juce::Point<float> p, bool snap) const
        {
            auto r = area();
            float x = juce::jlimit (0.0f, 1.0f, (p.x - r.getX()) / r.getWidth());
            float y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - p.y) / r.getHeight());
            if (snap)
            {
                x = std::round (x * (float) grid) / (float) grid;
                y = std::round (y * 16.0f) / 16.0f;
            }
            return { x, y };
        }

        std::optional<juce::Point<float>> handlePos (int seg) const
        {
            const auto& a = pts[(size_t) seg];
            const auto& b = pts[(size_t) seg + 1];
            if (b.x - a.x < 0.02f || std::abs (b.y - a.y) < 0.02f) return std::nullopt;
            const float t = 0.5f;
            return toScreen (a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * PatternTable::curveShape (t, a.curve));
        }

        int hitPoint (juce::Point<float> p) const
        {
            int best = -1; float bestD = 9.0f;
            for (size_t i = 0; i < pts.size(); ++i)
            {
                const float d = toScreen (pts[i].x, pts[i].y).getDistanceFrom (p);
                if (d < bestD) { bestD = d; best = (int) i; }
            }
            return best;
        }

        int hitHandle (juce::Point<float> p) const
        {
            for (size_t i = 0; i + 1 < pts.size(); ++i)
                if (auto h = handlePos ((int) i); h.has_value() && h->getDistanceFrom (p) < 8.0f)
                    return (int) i;
            return -1;
        }

        // Paint a flat step across the grid cell under the mouse
        void paintAt (juce::Point<float> pos)
        {
            auto r = area();
            const float xn = juce::jlimit (0.0f, 0.9999f, (pos.x - r.getX()) / r.getWidth());
            const float y = juce::jlimit (0.0f, 1.0f, std::round ((r.getBottom() - pos.y) / r.getHeight() * 16.0f) / 16.0f);
            const int cell = (int) (xn * (float) grid);
            const float x0 = (float) cell / (float) grid, x1 = (float) (cell + 1) / (float) grid;

            const float leftVal  = x0 > 0.0f ? PatternTable::evaluate (pts, x0 - 1.0e-5f) : y;
            const float rightVal = x1 < 1.0f ? PatternTable::evaluate (pts, x1 + 1.0e-5f) : y;

            patterns::Pts out;
            for (auto& p : pts) if (p.x < x0 - 1.0e-6f) out.push_back (p);
            if (x0 > 0.0f) out.push_back ({ x0, leftVal, 0.0f });
            out.push_back ({ x0, y, 0.0f });
            out.push_back ({ x1, y, 0.0f });
            if (x1 < 1.0f) out.push_back ({ x1, rightVal, 0.0f });
            for (auto& p : pts) if (p.x > x1 + 1.0e-6f) out.push_back (p);

            // tidy: drop exact duplicates and redundant middle points on flat runs
            patterns::Pts clean;
            for (auto& p : out)
            {
                if (! clean.empty() && std::abs (clean.back().x - p.x) < 1.0e-6f && std::abs (clean.back().y - p.y) < 1.0e-6f)
                    continue;
                clean.push_back (p);
            }
            patterns::Pts clean2;
            for (size_t i = 0; i < clean.size(); ++i)
            {
                if (i > 0 && i + 1 < clean.size()
                    && std::abs (clean[i - 1].y - clean[i].y) < 1.0e-6f && std::abs (clean[i + 1].y - clean[i].y) < 1.0e-6f
                    && std::abs (clean[i - 1].curve) < 1.0e-3f)
                    continue;
                clean2.push_back (clean[i]);
            }
            clean2.front().x = 0.0f; clean2.back().x = 1.0f;
            pts = clean2;
            commit();
        }

        void commit()
        {
            proc.setPattern (pts);
            // drawing something means you want to hear it: switch the pattern on
            if (auto* on = proc.apvts.getParameter (id::patOn); on != nullptr && on->getValue() < 0.5f)
                on->setValueNotifyingHost (1.0f);
            repaint();
        }

        StutterProcessor& proc;
        patterns::Pts pts;
        int grid = 16;
        int hoverPoint = -1, hoverHandle = -1, dragPoint = -1, dragHandle = -1;
        float curveStart = 0.0f;
        bool painting = false;
    };
}
