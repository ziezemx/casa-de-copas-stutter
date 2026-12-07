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

    inline const juce::StringArray feelNames { "Straight", "Triplet", "Dotted" };
    inline constexpr double feelFactor[] { 1.0, 2.0 / 3.0, 1.5 };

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
    enum Dest { dOff = 0, dRate, dSmooth, dMix, dSlot1A, dSlot2A, dSlot3A,
                dSlot1Mix, dSlot2Mix, dSlot3Mix, dVolume, dPan, numDests };
    inline const juce::StringArray destNames { "Off", "Stutter Rate", "Smooth", "Mix (Stutter)",
                                               "FX 1 Knob", "FX 2 Knob", "FX 3 Knob",
                                               "FX 1 Mix", "FX 2 Mix", "FX 3 Mix",
                                               "Volume", "Pan" };

    // ---- IDs --------------------------------------------------------------
    namespace id
    {
        inline const juce::String rate    = "rate",    feel   = "feel",   refresh = "refresh",
                                  freeze  = "freeze",  reverse = "reverse",
                                  random  = "random",  chaos  = "chaos",
                                  smooth  = "smooth",  shape  = "shape",
                                  inGain  = "inGain",  mix    = "mix",    outGain = "outGain",
                                  patOn   = "patOn",   patLen = "patLen", patDest = "patDest",
                                  patDepth = "patDepth";

        inline juce::String slotType (int s) { return "fx" + juce::String (s + 1) + "Type"; }
        inline juce::String slotA    (int s) { return "fx" + juce::String (s + 1) + "A"; }
        inline juce::String slotMix  (int s) { return "fx" + juce::String (s + 1) + "Mix"; }

        inline juce::String lfoRate  (int l) { return "lfo" + juce::String (l + 1) + "Rate"; }
        inline juce::String lfoShape (int l) { return "lfo" + juce::String (l + 1) + "Shape"; }
        inline juce::String lfoDepth (int l) { return "lfo" + juce::String (l + 1) + "Depth"; }
        inline juce::String lfoDest  (int l) { return "lfo" + juce::String (l + 1) + "Dest"; }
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

        auto toggle = [&] (const String& pid, const String& name, bool def)
        { l.add (std::make_unique<AudioParameterBool> (ParameterID { pid, v }, name, def)); };

        // Stutter core
        choice (id::rate,    "Stutter Rate", rateNames, 3);   // 1/16
        choice (id::feel,    "Feel",         feelNames, 0);
        choice (id::refresh, "Refresh",      rateNames, 7);   // 1 bar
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
        choice (id::patDest,  "Pattern Dest",   destNames, dMix);
        pct    (id::patDepth, "Pattern Depth",  1.0f);

        // Global
        db  (id::inGain,  "Input");
        pct (id::mix,     "Mix", 1.0f);
        db  (id::outGain, "Output");

        return l;
    }
}
