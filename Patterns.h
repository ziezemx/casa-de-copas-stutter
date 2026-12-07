#pragma once
#include "DSP.h"
#include <functional>

// Ready-made shapes for the pattern editor (also used by factory presets).
namespace ccs::patterns
{
    using Pts = std::vector<PatternPoint>;

    inline Pts flat (float y = 1.0f) { return { { 0.0f, y, 0.0f }, { 1.0f, y, 0.0f } }; }

    // Builds hard-edged steps from [start, end, value] segments
    struct Seg { float x0, x1, y; };
    inline Pts fromSegments (const std::vector<Seg>& segs)
    {
        Pts p;
        for (auto& s : segs)
        {
            if (! p.empty() && std::abs (p.back().x - s.x0) < 1e-6f && std::abs (p.back().y - s.y) < 1e-6f)
                p.pop_back();                         // same level continues: drop the joint
            if (p.empty() || std::abs (p.back().y - s.y) > 1e-6f)
                p.push_back ({ s.x0, s.y, 0.0f });
            p.push_back ({ s.x1, s.y, 0.0f });
        }
        if (p.size() < 2) return flat();
        p.front().x = 0.0f; p.back().x = 1.0f;
        return p;
    }

    // On/off gate: `steps` cells, `mask` decides which cells are on, `duty` = portion of the cell that is on.
    inline Pts gate (int steps, std::function<bool (int)> mask, float duty = 1.0f, float lo = 0.0f)
    {
        std::vector<Seg> segs;
        const float w = 1.0f / (float) steps;
        for (int i = 0; i < steps; ++i)
        {
            const float x0 = (float) i * w;
            if (mask (i))
            {
                segs.push_back ({ x0, x0 + w * duty, 1.0f });
                if (duty < 1.0f) segs.push_back ({ x0 + w * duty, x0 + w, lo });
            }
            else segs.push_back ({ x0, x0 + w, lo });
        }
        return fromSegments (segs);
    }

    inline Pts rampUp (float curve = 0.0f)   { return { { 0.0f, 0.0f, curve }, { 1.0f, 1.0f, 0.0f } }; }
    inline Pts rampDown (float curve = 0.0f) { return { { 0.0f, 1.0f, curve }, { 1.0f, 0.0f, 0.0f } }; }

    // Repeating sidechain-style dips, `beats` per pattern
    inline Pts pump (int beats)
    {
        Pts p;
        const float w = 1.0f / (float) beats;
        for (int i = 0; i < beats; ++i)
        {
            const float x0 = (float) i * w;
            p.push_back ({ x0, 0.0f, -0.6f });
            p.push_back ({ x0 + w * 0.6f, 1.0f, 0.0f });
            p.push_back ({ x0 + w, 1.0f, 0.0f });
        }
        Pts out;
        for (auto& pt : p)
            if (out.empty() || std::abs (out.back().x - pt.x) > 1e-6f || std::abs (out.back().y - pt.y) > 1e-6f)
                out.push_back (pt);
        out.back().x = 1.0f;
        return out;
    }

    // Probability-ish rhythm made from a seed (deterministic)
    inline Pts randomGate (int steps, uint32_t seed, float density = 0.5f)
    {
        return gate (steps, [=] (int i) { return hash01 (i, seed) < density; });
    }

    // Steps with different heights (for rate / filter destinations)
    inline Pts stairs (std::initializer_list<float> levels)
    {
        std::vector<Seg> segs;
        const int n = (int) levels.size();
        int i = 0;
        for (float y : levels)
        {
            segs.push_back ({ (float) i / (float) n, (float) (i + 1) / (float) n, y });
            ++i;
        }
        return fromSegments (segs);
    }

    // ---- serialisation -----------------------------------------------------
    inline juce::String toString (const Pts& pts)
    {
        juce::StringArray s;
        for (auto& p : pts)
            s.add (juce::String (p.x, 5) + "," + juce::String (p.y, 5) + "," + juce::String (p.curve, 4));
        return s.joinIntoString (";");
    }

    inline Pts fromString (const juce::String& str)
    {
        Pts pts;
        for (auto& item : juce::StringArray::fromTokens (str, ";", ""))
        {
            auto v = juce::StringArray::fromTokens (item, ",", "");
            if (v.size() >= 2)
                pts.push_back ({ juce::jlimit (0.0f, 1.0f, v[0].getFloatValue()),
                                 juce::jlimit (0.0f, 1.0f, v[1].getFloatValue()),
                                 v.size() > 2 ? juce::jlimit (-1.0f, 1.0f, v[2].getFloatValue()) : 0.0f });
        }
        std::stable_sort (pts.begin(), pts.end(), [] (auto& a, auto& b) { return a.x < b.x; });
        if (pts.size() < 2) return flat();
        pts.front().x = 0.0f; pts.back().x = 1.0f;
        return pts;
    }
}
