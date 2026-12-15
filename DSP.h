#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>
#include <array>
#include <atomic>
#include "Params.h"

namespace ccs
{
    // Deterministic hash -> [0,1). Same song position always gives the same
    // "random" result, so bounces in Logic match what you heard.
    inline float hash01 (int64_t n, uint32_t seed)
    {
        uint64_t x = (uint64_t) n * 0x9E3779B97F4A7C15ull ^ ((uint64_t) seed * 0xBF58476D1CE4E5B9ull);
        x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull;
        x ^= x >> 27; x *= 0x94D049BB133111EBull;
        x ^= x >> 31;
        return (float) ((x >> 40) & 0xFFFFFF) / 16777216.0f;
    }

    inline double floorMod (double a, double b) { return a - b * std::floor (a / b); }

    // =================================================================
    //  Stutter engine: records input into a ring buffer, re-captures
    //  on every Refresh grid line and loops the captured slice at the
    //  Stutter rate, fully locked to the host's beat position.
    // =================================================================
    class StutterEngine
    {
    public:
        struct Settings
        {
            double sliceBeats   = 0.25;
            double refreshBeats = 4.0;
            bool   freeze       = false;
            bool   reverse      = false;
            bool   random       = false;
            float  chaos        = 0.5f;
            int    rateIndex    = 3;          // index in the active rate wheel
            const RateList* list = nullptr;   // active wheel (nullptr = free Hz)
            int    listStep     = 1;          // wheel entries per octave (1..3)
            float  smooth       = 0.1f;
            int    shape        = 0;
            bool   freeRate     = false;   // slice set in Hz instead of a note value
        };

        struct SampleOut { float l, r; int repeat; float phase; bool skip; };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int needed = (int) std::ceil (sr * 20.0) + 8; // 20 s: 4 bars down to 48 BPM
            if ((int) ring[0].size() != needed)
            {
                ring[0].assign ((size_t) needed, 0.0f);
                ring[1].assign ((size_t) needed, 0.0f);
            }
            size = needed;
            reset();
        }

        void reset()
        {
            std::fill (ring[0].begin(), ring[0].end(), 0.0f);
            std::fill (ring[1].begin(), ring[1].end(), 0.0f);
            writePos = 0;
            cur = Voice();
            curGain = 1.0f;
            for (auto& f : fading) f.gain = 0.0f;
            lastRefreshIndex = std::numeric_limits<int64_t>::min();
            hasCapture = false;
            cycleSlice = 0.25; cycleReverse = false; cycleSkip = false;
            cycleGain = 1.0f; cyclePan = 0.0f; lastRepeat = 0; rollCounter = 0;
        }

        // Force a fresh capture at the next sample (transport jump, loop, play start)
        void resync() { lastRefreshIndex = std::numeric_limits<int64_t>::min(); }

        void setSettings (const Settings& s) { st = s; }

        SampleOut process (float inL, float inR, double ppq, double samplesPerBeat)
        {
            // --- refresh grid / capture --------------------------------
            const int64_t refreshIndex = (int64_t) std::floor ((ppq + 1.0e-9) / st.refreshBeats);
            if (refreshIndex != lastRefreshIndex)
            {
                lastRefreshIndex = refreshIndex;
                if (! st.freeze || ! hasCapture)
                {
                    rollCycle (refreshIndex);
                    Voice v { writePos, ppq, wantedSlice(), wantedReverse(), cycleGain, cyclePan };
                    startVoice (v, hasCapture);
                    hasCapture = true;
                    lastRepeat = 0;
                }
            }

            // Random: on every new repeat, chaos decides whether to re-roll
            // (new length, reverse, mute, jump back to older audio, accent, pan)
            if (st.random && hasCapture)
            {
                const double el = juce::jmax (0.0, ppq - cur.capPpq);
                const int rep = (int) std::floor (el / juce::jmax (1.0e-4, cur.slice));
                if (rep != lastRepeat)
                {
                    lastRepeat = rep;
                    ++rollCounter;
                    if (hash01 (rollCounter, 71) < 0.85f * st.chaos * st.chaos + 0.1f * st.chaos)
                    {
                        rollRandom (rollCounter);
                        const bool jump = ! st.freeze && hash01 (rollCounter, 83) < 0.55f * st.chaos;
                        Voice v = cur;
                        v.slice = wantedSlice(); v.rev = wantedReverse();
                        v.gain = cycleGain; v.pan = cyclePan;
                        if (jump)
                        {
                            // grab audio from up to one refresh-length back, on a 1/16 grid
                            const double maxBackBeats = juce::jmin (st.refreshBeats, (double) (writePos - 1) / samplesPerBeat);
                            const int steps = juce::jmax (1, (int) std::floor (maxBackBeats / 0.25));
                            const double backBeats = 0.25 * (double) (1 + (int) std::floor (hash01 (rollCounter, 89) * (float) steps));
                            const int64_t back = (int64_t) (backBeats * samplesPerBeat);
                            if (back < (int64_t) size - 8 && back <= writePos)
                            {
                                v.cap = writePos - back;
                                v.capPpq = ppq;
                                lastRepeat = 0;
                            }
                        }
                        else
                        {
                            // same captured audio, new length/direction, counted from this repeat
                            v.capPpq = ppq;
                            lastRepeat = 0;
                        }
                        startVoice (v, true);
                    }
                }
            }

            // rate / reverse changed (knob, LFO, random) -> crossfade to the new loop length
            // (free Hz rates glide continuously: only re-trigger on a >2% change so sweeps stay smooth)
            const double sliceTol = st.freeRate ? 0.02 * cur.slice : 1.0e-9;
            if (std::abs (wantedSlice() - cur.slice) > sliceTol || wantedReverse() != cur.rev)
            {
                Voice v = cur;
                v.slice = wantedSlice();
                v.rev = wantedReverse();
                startVoice (v, true);
            }

            // When frozen keep recording only until the slice is complete,
            // then stop so the captured audio can never be overwritten.
            const int64_t recorded = writePos - cur.cap;
            const bool keepWriting = ! st.freeze || recorded < (int64_t) (cur.slice * samplesPerBeat) + 2;
            if (keepWriting)
            {
                const int w = (int) (writePos % size);
                ring[0][(size_t) w] = inL;
                ring[1][(size_t) w] = inR;
                ++writePos;
            }

            int repeat = 0; float phase = 0.0f;
            float l, r;
            render (cur, ppq, samplesPerBeat, l, r, repeat, phase);
            voiceMix (cur, l, r);
            l *= curGain; r *= curGain;
            curGain = juce::jmin (1.0f, curGain + fadeStep);

            // voices that are fading out (each keeps its own gain, so overlapping
            // changes - e.g. rate change right before a refresh - never jump)
            for (auto& f : fading)
            {
                if (f.gain <= 0.0f) continue;
                float pl, pr; int pRep; float pPh;
                render (f.v, ppq, samplesPerBeat, pl, pr, pRep, pPh);
                voiceMix (f.v, pl, pr);
                l += pl * f.gain; r += pr * f.gain;
                f.gain = juce::jmax (0.0f, f.gain - fadeStep);
            }

            return { l, r, repeat, phase, st.random && cycleSkip };
        }

        double currentSliceBeats() const { return cur.slice; }

    private:
        struct Voice { int64_t cap = 0; double capPpq = 0.0; double slice = 0.25; bool rev = false;
                       float gain = 1.0f, pan = 0.0f; };

        static void voiceMix (const Voice& v, float& l, float& r)
        {
            l *= v.gain * (v.pan > 0.0f ? 1.0f - v.pan : 1.0f);
            r *= v.gain * (v.pan < 0.0f ? 1.0f + v.pan : 1.0f);
        }

        double wantedSlice() const   { return st.random ? cycleSlice : st.sliceBeats; }
        bool   wantedReverse() const { return st.reverse != (st.random && cycleReverse); }

        void startVoice (const Voice& v, bool crossfade)
        {
            if (crossfade)
            {
                // move the current voice into the fade-out pool (replace the quietest slot)
                auto* slot = &fading[0];
                for (auto& f : fading) if (f.gain < slot->gain) slot = &f;
                slot->v = cur;
                slot->gain = curGain;
                curGain = 0.0f;
            }
            else
            {
                for (auto& f : fading) f.gain = 0.0f;
                curGain = 1.0f;
            }
            cur = v;
        }

        void render (const Voice& v, double ppq, double samplesPerBeat,
                     float& outL, float& outR, int& repeat, float& phaseOut) const
        {
            const double sliceBeats = juce::jmax (1.0e-4, v.slice);
            const double sliceSamplesD = juce::jmax (8.0, sliceBeats * samplesPerBeat);
            const double elapsedBeats = juce::jmax (0.0, ppq - v.capPpq);
            repeat = (int) std::floor (elapsedBeats / sliceBeats);
            const double phase = floorMod (elapsedBeats, sliceBeats) / sliceBeats; // 0..1 inside slice
            double offset = phase * sliceSamplesD;

            const double available = (double) juce::jmin<int64_t> (writePos - v.cap, (int64_t) size - 4);
            if (offset > available - 1.0)
            {
                // tiny overshoot = rounding between ppq and sample count -> clamp.
                // big overshoot = frozen slice longer than what was recorded -> loop what we have.
                if (offset - (available - 1.0) < 64.0 || available <= 2.0)
                    offset = juce::jmax (0.0, available - 1.0);
                else
                    offset = std::fmod (offset, available - 1.0);
            }

            if (v.rev && repeat >= 1)
                offset = juce::jlimit (0.0, juce::jmax (0.0, juce::jmin (sliceSamplesD, available) - 1.0),
                                       sliceSamplesD - 1.0 - offset);

            const double rp = (double) v.cap + offset;
            const int64_t i0 = (int64_t) std::floor (rp);
            const float frac = (float) (rp - (double) i0);
            const int a = (int) (((i0 % size) + size) % size);
            const int b = (a + 1) % size;
            const float env = envelope ((float) phase, (float) sliceSamplesD);
            outL = (ring[0][(size_t) a] + frac * (ring[0][(size_t) b] - ring[0][(size_t) a])) * env;
            outR = (ring[1][(size_t) a] + frac * (ring[1][(size_t) b] - ring[1][(size_t) a])) * env;
            phaseOut = (float) phase;
        }

        void rollCycle (int64_t refreshIndex)
        {
            cycleSlice = st.sliceBeats;
            cycleReverse = false;
            cycleSkip = false;
            cycleGain = 1.0f; cyclePan = 0.0f;
            if (! st.random) return;
            rollRandom (refreshIndex * 7919 + 13);
        }

        // One random decision set. chaos 0 = gentle (nearby lengths now and then),
        // chaos 1 = anything goes: any length on the wheel, reverse, mutes, accents, pan.
        void rollRandom (int64_t key)
        {
            const float c = st.chaos;
            cycleSlice = st.sliceBeats;
            if (hash01 (key, 11) < 0.45f + 0.55f * c)
            {
                if (st.freeRate || st.list == nullptr || st.list->n == 0)
                {
                    const float oct = (hash01 (key, 23) * 2.0f - 1.0f) * (1.0f + 3.0f * c);   // +-1..4 octaves
                    cycleSlice = st.sliceBeats * std::pow (2.0, (double) oct);
                }
                else
                {
                    const int n = st.list->n;
                    const int span = juce::jmax (1, (int) std::round ((1.0f + 4.0f * c) * (float) st.listStep));
                    int idx = st.rateIndex + (int) std::floor (hash01 (key, 29) * (float) (2 * span + 1)) - span;
                    if (c > 0.75f && hash01 (key, 31) < (c - 0.75f) * 2.0f)            // wild: anywhere on the wheel
                        idx = (int) std::floor (hash01 (key, 37) * (float) n);
                    cycleSlice = st.list->beats[juce::jlimit (0, n - 1, idx)];
                }
                // a slice longer than the refresh never gets heard whole: keep it inside
                cycleSlice = juce::jlimit (1.0 / 64.0, juce::jmax (1.0 / 64.0, st.refreshBeats), cycleSlice);
            }
            cycleReverse = hash01 (key, 41) < 0.12f + 0.38f * c;
            cycleSkip    = hash01 (key, 53) < 0.35f * c * c;
            cycleGain    = 1.0f - 0.55f * c * hash01 (key, 59);                       // accents
            cyclePan     = (hash01 (key, 61) * 2.0f - 1.0f) * 0.85f * c;              // stereo jumps
        }

        // Per-repeat amplitude window. "Smooth" removes the attack.
        float envelope (float p, float sliceSamples) const
        {
            const float declick = juce::jmin (0.5f, 48.0f / sliceSamples);  // ~1 ms min fades
            // very long slices (slow free rates): fades never longer than ~0.5 s
            const float maxF = juce::jmax (declick, juce::jmin (1.0f, (float) (0.5 * sr) / sliceSamples));
            auto cap = [maxF] (float f) { return juce::jmin (f, maxF); };
            const float s = st.smooth;
            auto cosRamp = [] (float x) { return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * juce::jlimit (0.0f, 1.0f, x)); };

            switch (st.shape)
            {
                case 1: // Soft: symmetric raised-cosine fades
                {
                    const float f = cap (juce::jmax (declick, 0.5f * (0.15f + 0.85f * s)));
                    return cosRamp (p / f) * cosRamp ((1.0f - p) / f);
                }
                case 2: // Swell: slow attack, quick release (reverse-ish)
                {
                    const float a = cap (juce::jmax (declick, 0.25f + 0.73f * s));
                    const float r = juce::jmax (declick, 0.02f);
                    return cosRamp (p / a) * cosRamp ((1.0f - p) / r);
                }
                case 3: // Decay: plucky, exponential tail
                {
                    const float k = (1.0f + 7.0f * (1.0f - s)) * juce::jmax (1.0f, 0.5f / maxF * 0.25f);
                    const float tail = std::exp (-k * p);
                    return juce::jmin (1.0f, p / declick) * tail * juce::jmin (1.0f, (1.0f - p) / declick);
                }
                default: // Hard: linear fades grow with Smooth
                {
                    const float f = cap (juce::jmax (declick, 0.45f * s));
                    return juce::jmin (1.0f, p / f) * juce::jmin (1.0f, (1.0f - p) / f);
                }
            }
        }

        Settings st;
        double sr = 44100.0;
        std::array<std::vector<float>, 2> ring;
        int size = 1;
        int64_t writePos = 0;
        struct Fading { Voice v; float gain = 0.0f; };
        Voice cur;
        float curGain = 1.0f;
        std::array<Fading, 4> fading {};
        static constexpr float fadeStep = 1.0f / 96.0f;   // ~2 ms crossfade
        int64_t lastRefreshIndex = std::numeric_limits<int64_t>::min();
        bool hasCapture = false;
        double cycleSlice = 0.25;
        bool cycleReverse = false, cycleSkip = false;
        float cycleGain = 1.0f, cyclePan = 0.0f;
        int lastRepeat = 0;
        int64_t rollCounter = 0;
    };

    // =================================================================
    //  Simple TPT state-variable filter (cheap to modulate)
    // =================================================================
    struct SVF
    {
        float g = 0, k = 1.4f, a1 = 0, a2 = 0, a3 = 0;
        float ic1[2] {}, ic2[2] {};
        void set (float cutoff, float q, float sr)
        {
            g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (10.0f, sr * 0.45f, cutoff) / sr);
            k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void reset() { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0; }
        // returns low, band, high
        inline void tick (int ch, float x, float& lp, float& bp, float& hp)
        {
            const float v3 = x - ic2[ch];
            const float v1 = a1 * ic1[ch] + a2 * v3;
            const float v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
            ic1[ch] = 2.0f * v1 - ic1[ch];
            ic2[ch] = 2.0f * v2 - ic2[ch];
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
    };

    struct OnePole
    {
        float a = 0, z[2] {};
        void set (float cutoff, float sr) { a = std::exp (-juce::MathConstants<float>::twoPi * cutoff / sr); }
        void reset() { z[0] = z[1] = 0; }
        inline float lp (int ch, float x) { z[ch] = x + a * (z[ch] - x); return z[ch]; }
    };

    // =================================================================
    //  One effect slot (Gate, Sidechain, Fade, Filters, Phone, Exciter, Bright)
    // =================================================================
    class FxSlot
    {
    public:
        void prepare (double sampleRate)
        {
            sr = (float) sampleRate;
            chunkSmooth = 1.0f - std::exp (-32.0f / (0.006f * sr));  // ~6 ms per 32-sample chunk
            reset();
        }

        void reset()
        {
            svf.reset(); svf2.reset(); tone.reset();
            env[0] = env[1] = 0; gateGain = 1; fxGain = 1;
            mixS = mixT; knobS = knobT;
        }

        // Called once per control chunk
        void setControl (int newType, float knob, float mix)
        {
            if (newType != type) { type = newType; knobT = knob; mixT = mix; reset(); }
            knobT = knob; mixT = mix;
            knobS += (knobT - knobS) * chunkSmooth;   // glide so filter sweeps / LFO jumps never click

            switch (type)
            {
                case fxLoPass: svf.set (cutoffFrom (knobS), 0.9f, sr); break;
                case fxHiPass: svf.set (cutoffFrom (knobS), 0.9f, sr); break;
                case fxPhone:
                    svf.set (500.0f * std::pow (6.0f, knobS), 2.5f, sr);   // peak 500 Hz .. 3 kHz
                    svf2.set (1800.0f, 0.5f, sr);                           // broad mid band
                    break;
                case fxExciter: svf.set (2800.0f, 0.7f, sr); break;
                case fxBright:  tone.set (1500.0f, sr); break;
                default: break;
            }
        }

        static float cutoffFrom (float k) { return 40.0f * std::pow (20000.0f / 40.0f, k); }

        inline void process (float& l, float& r, int repeat, double beatPhase)
        {
            mixS += 0.002f * (mixT - mixS); // gentle smoothing (~10 ms)
            if (type == fxOff || mixS < 1.0e-4f) return;

            float yl = l, yr = r;
            switch (type)
            {
                case fxGate:
                {
                    const float thr = juce::Decibels::decibelsToGain (-60.0f + 42.0f * knobS);   // -60 .. -18 dB, never mutes normal material
                    const float lvl = juce::jmax (std::abs (l), std::abs (r));
                    env[0] = lvl > env[0] ? lvl + (env[0] - lvl) * 0.5f
                                          : lvl + (env[0] - lvl) * 0.9995f;
                    const float target = env[0] > thr ? 1.0f : 0.0f;
                    gateGain += (target - gateGain) * (target > gateGain ? 0.05f : 0.003f);
                    yl *= gateGain; yr *= gateGain;
                    break;
                }
                case fxSidechain:
                {
                    // pump every quarter note: duck at the beat, recover by ~2/3 beat
                    const float p = (float) beatPhase;
                    const float rec = juce::jmin (1.0f, p / 0.66f);
                    const float target = 1.0f - knobS * (1.0f - rec * rec * (3.0f - 2.0f * rec));
                    fxGain += (target - fxGain) * 0.02f;
                    yl *= fxGain; yr *= fxGain;
                    break;
                }
                case fxFade:
                {
                    // each repeat gets quieter, down to a floor so the stutter never disappears
                    const float floorG = 0.12f + 0.88f * (1.0f - knobS) * (1.0f - knobS);
                    const float decay  = std::pow (1.0f - 0.8f * knobS, (float) juce::jmin (repeat, 64));
                    const float target = floorG + (1.0f - floorG) * decay;
                    fxGain += (target - fxGain) * 0.01f;
                    yl *= fxGain; yr *= fxGain;
                    break;
                }
                case fxLoPass:
                {
                    float lp, bp, hp;
                    svf.tick (0, l, lp, bp, hp); yl = lp;
                    svf.tick (1, r, lp, bp, hp); yr = lp;
                    break;
                }
                case fxHiPass:
                {
                    float lp, bp, hp;
                    svf.tick (0, l, lp, bp, hp); yl = hp;
                    svf.tick (1, r, lp, bp, hp); yr = hp;
                    break;
                }
                case fxPhone:
                {
                    float lp, bp, hp, lp2, bp2, hp2;
                    svf.tick (0, l, lp, bp, hp);  svf2.tick (0, l, lp2, bp2, hp2);
                    yl = std::tanh (2.5f * (bp * 1.6f + bp2)) * 0.55f;
                    svf.tick (1, r, lp, bp, hp);  svf2.tick (1, r, lp2, bp2, hp2);
                    yr = std::tanh (2.5f * (bp * 1.6f + bp2)) * 0.55f;
                    break;
                }
                case fxExciter:
                {
                    float lp, bp, hp;
                    const float drive = 1.0f + 14.0f * knobS;
                    const float amt = 0.15f + 0.6f * knobS;
                    const float trim = 1.0f / (1.0f + 0.35f * amt);   // keep level roughly constant
                    svf.tick (0, l, lp, bp, hp); yl = (l + amt * std::tanh (hp * drive) / std::sqrt (drive)) * trim;
                    svf.tick (1, r, lp, bp, hp); yr = (r + amt * std::tanh (hp * drive) / std::sqrt (drive)) * trim;
                    break;
                }
                case fxBright:
                {
                    // tilt EQ around 1.5 kHz: 0 = dark, 0.5 = flat, 1 = bright
                    const float t = (knobS - 0.5f) * 2.0f;
                    const float hiG = juce::Decibels::decibelsToGain (12.0f * t);
                    const float loG = juce::Decibels::decibelsToGain (-6.0f * t);
                    const float lo0 = tone.lp (0, l), lo1 = tone.lp (1, r);
                    yl = lo0 * loG + (l - lo0) * hiG;
                    yr = lo1 * loG + (r - lo1) * hiG;
                    break;
                }
                default: break;
            }

            if (! std::isfinite (yl) || ! std::isfinite (yr))   // filter blew up: reset, pass dry
            {
                svf.reset(); svf2.reset(); tone.reset(); gateGain = 1; fxGain = 1;
                return;
            }
            l += mixS * (yl - l);
            r += mixS * (yr - r);
        }

    private:
        float sr = 44100.0f;
        int type = -1;
        float knobT = 0, knobS = 0, mixT = 0, mixS = 0, chunkSmooth = 0.1f;
        SVF svf, svf2;
        OnePole tone;
        float env[2] {}, gateGain = 1, fxGain = 1;
    };

    // =================================================================
    //  LFO (tempo-synced; random shapes are position-deterministic)
    // =================================================================
    inline float lfoValue (int shape, double ppq, double beats, uint32_t seed)
    {
        const double cyc = ppq / beats;
        const int64_t n = (int64_t) std::floor (cyc);
        const float p = (float) (cyc - (double) n);
        switch (shape)
        {
            case 0: return std::sin (juce::MathConstants<float>::twoPi * p);
            case 1: return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
            case 2: return 2.0f * p - 1.0f;
            case 3: return 1.0f - 2.0f * p;
            case 4: return p < 0.5f ? 1.0f : -1.0f;
            case 5: return hash01 (n, seed) * 2.0f - 1.0f;
            case 6:
            {
                const float a = hash01 (n, seed) * 2.0f - 1.0f;
                const float b = hash01 (n + 1, seed) * 2.0f - 1.0f;
                const float t = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * p);
                return a + (b - a) * t;
            }
            default: return 0.0f;
        }
    }

    // =================================================================
    //  Drawn pattern (ShaperBox-style): points + per-segment curve.
    //  The editor edits points on the message thread; the audio thread
    //  reads a pre-rendered lookup table (double-buffered, lock-free).
    // =================================================================
    struct PatternPoint { float x, y, curve; };

    class PatternTable
    {
    public:
        static constexpr int maxPoints = 512;

        // message thread
        void render (const std::vector<PatternPoint>& pts)
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            pending.assign (pts.begin(), pts.begin() + (long) juce::jmin<size_t> (pts.size(), maxPoints));
            dirty = true;
        }

        // audio thread, once per block: pick up edits without ever blocking
        void sync()
        {
            if (! dirty.load()) return;
            const juce::SpinLock::ScopedTryLockType tl (lock);
            if (! tl.isLocked()) return;
            count = (int) pending.size();
            std::copy (pending.begin(), pending.end(), live.begin());
            dirty = false;
        }

        float lookup (double phase01) const
        {
            if (count < 2) return 1.0f;
            return evaluate (live.data(), count, (float) phase01);
        }

        static float curveShape (float t, float c)
        {
            if (std::abs (c) < 1.0e-3f) return t;
            const float k = std::pow (8.0f, std::abs (c));
            return c > 0 ? std::pow (t, k) : 1.0f - std::pow (1.0f - t, k);
        }

        static float evaluate (const PatternPoint* pts, int n, float x)
        {
            if (n <= 0) return 1.0f;
            if (x <= pts[0].x) return pts[0].y;
            for (int i = 1; i < n; ++i)
            {
                const auto& a = pts[i - 1];
                const auto& b = pts[i];
                if (x < b.x)
                {
                    const float span = b.x - a.x;
                    if (span <= 1.0e-6f) return b.y;
                    return a.y + (b.y - a.y) * curveShape ((x - a.x) / span, a.curve);
                }
            }
            return pts[n - 1].y;
        }

        static float evaluate (const std::vector<PatternPoint>& pts, float x)
        {
            return evaluate (pts.data(), (int) pts.size(), x);
        }

    private:
        juce::SpinLock lock;
        std::vector<PatternPoint> pending;
        std::array<PatternPoint, maxPoints> live {};
        int count = 0;
        std::atomic<bool> dirty { false };
    };
}
