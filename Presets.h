#pragma once
#include "Patterns.h"

// =====================================================================
//  Factory presets. Values are "real" parameter values:
//  choice = index, toggle = 0/1, percent knobs = 0..1, LFO depth = -1..1
// =====================================================================
namespace ccs
{
    struct Preset
    {
        juce::String name;
        std::vector<std::pair<juce::String, float>> values;
        patterns::Pts pattern = patterns::flat();
    };

    // Index helpers (keep presets readable)
    namespace R  { enum { r128, r64, r32, r16, r8, r4, r2, bar1, bar2, bar4 }; }
    namespace FX { enum { off, gate, sidechain, fade, lopass, hipass, phone, exciter, bright }; }
    namespace LR { enum { l32, l16, l8, l4, l2, bar1, bar2, bar4, bar8 }; }
    namespace LS { enum { sine, tri, sawUp, sawDown, square, sh, smoothRnd }; }
    namespace SH { enum { hard, soft, swell, decay }; }
    namespace PL { enum { half, bar1, bar2, bar4 }; }

    inline std::vector<Preset> makeFactoryPresets()
    {
        using namespace patterns;
        namespace I = id;
        std::vector<Preset> p;

        auto slot = [] (int s, int type, float knob, float mix)
        {
            return std::vector<std::pair<juce::String, float>> {
                { I::slotType (s), (float) type }, { I::slotA (s), knob }, { I::slotMix (s), mix } };
        };
        auto lfo = [] (int l, int rate, int shape, float depth, int dest)
        {
            return std::vector<std::pair<juce::String, float>> {
                { I::lfoRate (l), (float) rate }, { I::lfoShape (l), (float) shape },
                { I::lfoDepth (l), depth }, { I::lfoDest (l), (float) dest } };
        };
        auto pat = [] (int len, int dest, float depth = 1.0f)
        {
            return std::vector<std::pair<juce::String, float>> {
                { I::patOn, 1.0f }, { I::patLen, (float) len }, { I::patDest, (float) dest }, { I::patDepth, depth } };
        };
        auto add = [&] (juce::String name, std::initializer_list<std::vector<std::pair<juce::String, float>>> groups,
                        Pts pattern = flat())
        {
            Preset pr { name, {}, pattern };
            for (auto& g : groups) pr.values.insert (pr.values.end(), g.begin(), g.end());
            p.push_back (std::move (pr));
        };
        auto v = [] (std::initializer_list<std::pair<juce::String, float>> l)
        { return std::vector<std::pair<juce::String, float>> (l); };

        add ("Init", {});

        add ("Classic 1/16 Repeat", { v ({ { I::rate, R::r16 }, { I::refresh, R::bar1 } }) });

        add ("1/32 Roll", { v ({ { I::rate, R::r32 }, { I::refresh, R::r2 }, { I::smooth, 0.05f } }) });

        add ("Machine Gun 1/128", { v ({ { I::rate, R::r128 }, { I::refresh, R::r8 }, { I::smooth, 0.0f } }) });

        add ("Snare Roll Riser 4 Bars",
             { v ({ { I::rate, R::r4 }, { I::refresh, R::bar4 }, { I::smooth, 0.05f } }),
               lfo (0, LR::bar4, LS::sawUp, -0.5f, dRate),
               slot (1, FX::hipass, 0.05f, 1.0f),
               lfo (1, LR::bar4, LS::sawUp, 0.45f, dSlot2A) });

        add ("Build Up Mix 4 Bars",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::r4 } }), pat (PL::bar4, dMix) },
             rampUp (0.35f));

        add ("Rhythm 3-3-2",
             { v ({ { I::rate, R::r32 }, { I::refresh, R::r8 } }), pat (PL::bar1, dMix) },
             gate (8, [] (int i) { return i == 0 || i == 3 || i == 6; }));

        add ("Rhythm Offbeat Chops",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::r8 }, { I::shape, SH::soft }, { I::smooth, 0.3f } }),
               pat (PL::bar1, dMix) },
             gate (8, [] (int i) { return i % 2 == 1; }));

        add ("Trance Gate Clean",
             { v ({ { I::rate, R::r2 }, { I::refresh, R::r2 } }), pat (PL::bar1, dVolume) },
             gate (16, [] (int i) { return i != 3 && i != 6 && i != 11 && i != 14; }, 0.8f));

        add ("Drawn Rate Stairs",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::bar1 } }), pat (PL::bar1, dRate) },
             stairs ({ 3.0f / 9.0f, 3.0f / 9.0f, 2.0f / 9.0f, 1.0f / 9.0f }));

        add ("Glitch Random",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::r4 }, { I::random, 1 }, { I::chaos, 0.7f } }) });

        add ("Chaos Engine",
             { v ({ { I::rate, R::r32 }, { I::refresh, R::r8 }, { I::random, 1 }, { I::chaos, 1.0f } }),
               lfo (0, LR::l8, LS::sh, 0.6f, dSmooth),
               slot (0, FX::lopass, 0.7f, 1.0f),
               lfo (1, LR::l4, LS::sh, 0.35f, dSlot1A) });

        add ("Random Pattern Glitch",
             { v ({ { I::rate, R::r32 }, { I::refresh, R::r4 }, { I::random, 1 }, { I::chaos, 0.4f } }),
               pat (PL::bar1, dMix) },
             randomGate (16, 7, 0.45f));

        add ("Reverse Swell",
             { v ({ { I::rate, R::r4 }, { I::refresh, R::bar1 }, { I::reverse, 1 }, { I::shape, SH::swell }, { I::smooth, 0.7f } }) });

        add ("Soft Vocal Chops",
             { v ({ { I::rate, R::r8 }, { I::refresh, R::r2 }, { I::shape, SH::soft }, { I::smooth, 0.6f } }),
               slot (0, FX::lopass, 0.78f, 0.6f) });

        add ("Pluck Chops",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::r4 }, { I::shape, SH::decay }, { I::smooth, 0.3f } }) });

        add ("Phone Booth",
             { v ({ { I::rate, R::r8 }, { I::refresh, R::bar1 } }), slot (0, FX::phone, 0.5f, 1.0f) });

        add ("Lo-Fi Telephone Roll",
             { v ({ { I::rate, R::r32 }, { I::refresh, R::r2 } }),
               slot (0, FX::phone, 0.35f, 1.0f), slot (2, FX::fade, 0.35f, 1.0f),
               lfo (0, LR::bar1, LS::tri, 0.12f, dRate) });

        add ("Sidechain Pump",
             { v ({ { I::rate, R::r4 }, { I::refresh, R::bar1 } }), slot (1, FX::sidechain, 0.8f, 1.0f) });

        add ("Freeze Pad",
             { v ({ { I::rate, R::r2 }, { I::refresh, R::bar1 }, { I::freeze, 1 }, { I::shape, SH::soft }, { I::smooth, 1.0f } }),
               slot (0, FX::lopass, 0.65f, 1.0f) });

        add ("Filter Sweep Stutter",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::bar1 } }),
               slot (0, FX::lopass, 0.62f, 1.0f),
               lfo (0, LR::bar2, LS::sine, 0.35f, dSlot1A) });

        add ("Bright Exciter Roll",
             { v ({ { I::rate, R::r32 }, { I::refresh, R::r4 } }),
               slot (0, FX::exciter, 0.6f, 0.8f), slot (1, FX::bright, 0.72f, 1.0f) });

        add ("Wobble Rate",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::bar1 } }), lfo (0, LR::bar1, LS::tri, 0.25f, dRate) });

        add ("Triplet Bounce",
             { v ({ { I::rate, R::r8 }, { I::modeStraight, 0 }, { I::modeTriplet, 1 }, { I::refresh, R::r2 } }) });

        add ("Dotted Echo Fade",
             { v ({ { I::rate, R::r8 }, { I::modeStraight, 0 }, { I::modeDotted, 1 }, { I::refresh, R::bar1 } }), slot (2, FX::fade, 0.5f, 1.0f) });

        add ("Long Loop 1 Bar",
             { v ({ { I::rate, R::bar1 }, { I::refresh, R::bar4 }, { I::smooth, 0.05f } }) });

        add ("Gate Chop",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::r2 } }), slot (0, FX::gate, 0.55f, 1.0f) });

        add ("Stereo Pan Stutter",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::r2 } }), lfo (0, LR::l8, LS::square, 0.8f, dPan) });

        add ("Smooth Ramp Down",
             { v ({ { I::rate, R::r16 }, { I::refresh, R::bar1 }, { I::shape, SH::soft }, { I::smooth, 0.4f } }),
               pat (PL::bar1, dSmooth) },
             rampDown (-0.3f));

        add ("Pump Pattern",
             { v ({ { I::rate, R::r8 }, { I::refresh, R::bar1 } }), pat (PL::bar1, dVolume) },
             pump (4));

        return p;
    }
}
