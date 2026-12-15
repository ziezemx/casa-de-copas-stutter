#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// =====================================================================
//  Casa de Copas Stutter — parameter definitions
//  Parameter IDs are part of saved sessions: never rename them.
// =====================================================================
namespace ccs
{
    // ---- Musical divisions (length in quarter-note beats) ----------------
    inline const juce::StringArray rateNames { "1/128", "1/64", "1/32", "1/16", "1/8",
                                               "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars" };
    inline constexpr double rateBeats[] { 4.0 / 128, 4.0 / 64, 4.0 / 32, 4.0 / 16, 4.0 / 8,
                                          1.0, 2.0, 4.0, 8.0, 16.0 };
    inline constexpr int numRates = 10;

    // ---- Stutter rate wheel ------------------------------------------------
    // The STRAIGHT / TRIPLET / DOTTED buttons decide which values live on the
    // rate knob (all merged, sorted by length). No button on = free rate in Hz.
    enum RateMode { modeBitStraight = 1, modeBitTriplet = 2, modeBitDotted = 4 };
    struct RateList
    {
        double beats[3 * numRates];
        juce::String names[3 * numRates];
        int n = 0;
        int nearest (double b) const
        {
            int best = 0; double bd = 1e9;
            for (int i = 0; i < n; ++i)
                if (const double d = std::abs (std::log (beats[i] / b)); d < bd) { bd = d; best = i; }
            return best;
        }
        int indexFor (float pos) const { return juce::jlimit (0, juce::jmax (0, n - 1), juce::roundToInt (pos * (float) (n - 1))); }
        float posFor (int idx) const   { return n > 1 ? (float) idx / (float) (n - 1) : 0.0f; }
    };
    inline const RateList& rateList (int mask)
    {
        static const auto all = []
        {
            std::array<RateList, 8> t;
            for (int m = 0; m < 8; ++m)
            {
                struct E { double b; juce::String nm; };
                std::vector<E> e;
                for (int i = 0; i < numRates; ++i)
                {
                    const bool bar = rateBeats[i] >= 4.0;
                    if (m & modeBitStraight) e.push_back ({ rateBeats[i],              rateNames[i] });
                    if (m & modeBitTriplet)  e.push_back ({ rateBeats[i] * 2.0 / 3.0,  rateNames[i] + (bar ? " T" : "T") });
                    if (m & modeBitDotted)   e.push_back ({ rateBeats[i] * 1.5,        rateNames[i] + "." });
                }
                std::sort (e.begin(), e.end(), [] (const E& a, const E& b) { return a.b < b.b; });
                t[(size_t) m].n = (int) e.size();
                for (size_t i = 0; i < e.size(); ++i) { t[(size_t) m].beats[i] = e[i].b; t[(size_t) m].names[i] = e[i].nm; }
            }
            return t;
        }();
        return all[(size_t) juce::jlimit (0, 7, mask)];
    }

    inline const juce::StringArray shapeNames { "Hard", "Soft", "Swell", "Decay" };

    inline const juce::StringArray fxNames { "Off", "Gate", "Sidechain", "Fade", "Lo Pass",
                                             "Hi Pass", "Phone", "Exciter", "Bright" };
    // Label for the main knob ("A") of each effect type
    inline const juce::StringArray fxKnobNames { "-", "Thresh", "Depth", "Fade", "Freq",
                                                 "Freq", "Peak", "Drive", "Tone" };
    enum FxType { fxOff = 0, fxGate, fxSidechain, fxFade, fxLoPass, fxHiPass, fxPhone, fxExciter, fxBright };

    inline const juce::StringArray lfoRateNames { "1/32", "1/16", "1/8", "1/4", "1/2",
                                                  "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
    inline constexpr double lfoRateBeats[] { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };

    inline const juce::StringArray lfoShapeNames { "Sine", "Triangle", "Saw Up", "Saw Down",
                                                   "Square", "S&H", "Smooth Rnd" };

    inline const juce::StringArray patLenNames { "1/2 Bar", "1 Bar", "2 Bars", "4 Bars" };
    inline constexpr double patLenBeats[] { 2.0, 4.0, 8.0, 16.0 };

    // ---- Modulation destinations ----------------------------------------
    // NOTE: only ever append to this list (the index is saved in sessions/presets)
    enum Dest { dOff = 0, dRate, dSmooth, dMix, dSlot1A, dSlot2A, dSlot3A,
                dSlot1Mix, dSlot2Mix, dSlot3Mix, dVolume, dPan,
                dRefresh, dChaos, dPatDepth, dLfo1Rate, dLfo1Depth, dLfo2Rate, dLfo2Depth, numDests };
    inline const juce::StringArray destNames { "Off", "Stutter Rate", "Smooth", "Mix (Stutter)",
                                               "FX 1 Knob", "FX 2 Knob", "FX 3 Knob",
                                               "FX 1 Mix", "FX 2 Mix", "FX 3 Mix",
                                               "Volume", "Pan",
                                               "Refresh", "Chaos", "Pattern Depth",
                                               "LFO 1 Rate", "LFO 1 Depth", "LFO 2 Rate", "LFO 2 Depth" };

    // ---- IDs --------------------------------------------------------------
    namespace id
    {
        inline const juce::String rate    = "ratePos", refresh = "refreshPos",
                                  refStraight = "refStraight", refTriplet = "refTriplet", refDotted = "refDotted",
                                  refFree = "refFree", refreshHz = "refreshHz",
                                  modeStraight = "modeStraight", modeTriplet = "modeTriplet", modeDotted = "modeDotted",
                                  freeze  = "freeze",  reverse = "reverse",
                                  random  = "random",  chaos  = "chaos",
                                  smooth  = "smooth",  shape  = "shape",
                                  inGain  = "inGain",  mix    = "mix",    outGain = "outGain",
                                  patOn   = "patOn",   patLen = "patLen", patDest = "patDest",
                                  patDepth = "patDepth",
                                  rateHz = "rateHz", rateFree = "rateFree";

        inline juce::String slotType (int s) { return "fx" + juce::String (s + 1) + "Type"; }
        inline juce::String slotA    (int s) { return "fx" + juce::String (s + 1) + "A"; }
        inline juce::String slotMix  (int s) { return "fx" + juce::String (s + 1) + "Mix"; }

        inline juce::String lfoRate  (int l) { return "lfo" + juce::String (l + 1) + "Rate"; }
        inline juce::String lfoShape (int l) { return "lfo" + juce::String (l + 1) + "Shape"; }
        inline juce::String lfoDepth (int l) { return "lfo" + juce::String (l + 1) + "Depth"; }
        inline juce::String lfoDest  (int l) { return "lfo" + juce::String (l + 1) + "Dest"; }
        inline juce::String lfoDest2 (int l) { return "lfo" + juce::String (l + 1) + "Dest2"; }
        inline juce::String lfoDepth2(int l) { return "lfo" + juce::String (l + 1) + "Depth2"; }
        inline juce::String lfoFree  (int l) { return "lfo" + juce::String (l + 1) + "Free"; }
        inline juce::String lfoHz    (int l) { return "lfo" + juce::String (l + 1) + "Hz"; }
    }

    // ---- Free rate (Hz), log scale 0.01 .. 80 Hz ----------------------------
    inline constexpr float minHz = 0.01f, maxHz = 80.0f;
    inline float hzToNorm (float hz) { return std::log (juce::jlimit (minHz, maxHz, hz) / minHz) / std::log (maxHz / minHz); }
    inline float normToHz (float n)  { return minHz * std::pow (maxHz / minHz, juce::jlimit (0.0f, 1.0f, n)); }
    inline juce::String hzText (float hz)
    {
        return hz < 1.0f ? juce::String (hz, 2) + " Hz" : (hz < 10.0f ? juce::String (hz, 1) + " Hz" : juce::String (juce::roundToInt (hz)) + " Hz");
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout l;
        int v = 1; // parameter version hint

        auto choice = [&] (const String& pid, const String& name, const StringArray& c, int def)
        { l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid, v }, name, c, def)); };

        auto pct = [&] (const String& pid, const String& name, float def)
        {
            l.add (std::make_unique<AudioParameterFloat> (
                ParameterID { pid, v }, name, NormalisableRange<float> (0.0f, 1.0f), def,
                AudioParameterFloatAttributes().withStringFromValueFunction (
                    [] (float x, int) { return String (roundToInt (x * 100.0f)) + "%"; })));
        };

        auto bip = [&] (const String& pid, const String& name)
        {
            l.add (std::make_unique<AudioParameterFloat> (
                ParameterID { pid, v }, name, NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
                AudioParameterFloatAttributes().withStringFromValueFunction (
                    [] (float x, int) { return (x > 0.0f ? "+" : "") + String (roundToInt (x * 100.0f)) + "%"; })));
        };

        auto db = [&] (const String& pid, const String& name)
        {
            l.add (std::make_unique<AudioParameterFloat> (
                ParameterID { pid, v }, name, NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
                    [] (float x, int) { return String (x, 1) + " dB"; })));
        };

        auto hz = [&] (const String& pid, const String& name, float def)
        {
            NormalisableRange<float> r (minHz, maxHz,
                [] (float, float, float n) { return normToHz (n); },
                [] (float, float, float v) { return hzToNorm (v); });
            l.add (std::make_unique<AudioParameterFloat> (
                ParameterID { pid, v }, name, r, def,
                AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (
                    [] (float x, int) { return hzText (x); })
                    .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); })));
        };

        auto toggle = [&] (const String& pid, const String& name, bool def)
        { l.add (std::make_unique<AudioParameterBool> (ParameterID { pid, v }, name, def)); };

        // Stutter core
        pct    (id::rate,    "Stutter Rate", 3.0f / (float) (numRates - 1));   // 1/16 on the straight wheel
        toggle (id::modeStraight, "Straight", true);
        toggle (id::modeTriplet,  "Triplet",  false);
        toggle (id::modeDotted,   "Dotted",   false);
        toggle (id::rateFree,     "Free (Hz)", false);
        pct    (id::refresh, "Refresh",      7.0f / (float) (numRates - 1));   // 1 bar on the straight wheel
        toggle (id::refStraight, "Refresh Straight", true);
        toggle (id::refTriplet,  "Refresh Triplet",  false);
        toggle (id::refDotted,   "Refresh Dotted",   false);
        toggle (id::refFree,     "Refresh Free (Hz)", false);
        toggle (id::freeze,  "Freeze",  false);
        toggle (id::reverse, "Reverse", false);
        toggle (id::random,  "Random",  false);
        pct    (id::chaos,   "Chaos",   0.5f);
        pct    (id::smooth,  "Smooth",  0.15f);
        choice (id::shape,   "Shape",   shapeNames, 0);

        // FX slots
        const int defType[] { fxGate, fxSidechain, fxFade };
        const float defA[]  { 0.4f, 0.6f, 0.4f };
        for (int s = 0; s < 3; ++s)
        {
            choice (id::slotType (s), "FX " + String (s + 1) + " Type", fxNames, defType[s]);
            pct    (id::slotA (s),    "FX " + String (s + 1) + " Knob", defA[s]);
            pct    (id::slotMix (s),  "FX " + String (s + 1) + " Mix",  0.0f);
        }

        // LFOs
        for (int i = 0; i < 2; ++i)
        {
            choice (id::lfoRate (i),  "LFO " + String (i + 1) + " Rate",  lfoRateNames, i == 0 ? 5 : 3);
            choice (id::lfoShape (i), "LFO " + String (i + 1) + " Shape", lfoShapeNames, 0);
            bip    (id::lfoDepth (i), "LFO " + String (i + 1) + " Depth");
            choice (id::lfoDest (i),  "LFO " + String (i + 1) + " Dest",  destNames, i == 0 ? dRate : dSmooth);
        }

        // Pattern (drawn rhythm)
        toggle (id::patOn,    "Pattern On", false);
        choice (id::patLen,   "Pattern Length", patLenNames, 1);
        choice (id::patDest,  "Pattern Dest",   destNames, dVolume);
        pct    (id::patDepth, "Pattern Depth",  1.0f);

        // Free rates (Hz instead of note values)
        hz     (id::rateHz,   "Stutter Hz", 8.0f);
        hz     (id::refreshHz, "Refresh Hz", 0.5f);
        for (int i = 0; i < 2; ++i)
        {
            toggle (id::lfoFree (i), "LFO " + String (i + 1) + " Free", false);
            choice (id::lfoDest2 (i), "LFO " + String (i + 1) + " Dest 2", destNames, dOff);
            bip    (id::lfoDepth2 (i), "LFO " + String (i + 1) + " Depth 2");
            hz     (id::lfoHz (i),   "LFO " + String (i + 1) + " Hz", 1.0f);
        }

        // Global
        db  (id::inGain,  "Input");
        pct (id::mix,     "Mix", 1.0f);
        db  (id::outGain, "Output");

        return l;
    }
}
