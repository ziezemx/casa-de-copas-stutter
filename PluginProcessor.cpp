#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace ccs;

StutterProcessor::StutterProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CCStutter", createLayout())
{
    auto get = [this] (const juce::String& pid)
    {
        auto* v = apvts.getRawParameterValue (pid);
        jassert (v != nullptr);
        return v;
    };

    p.rate = get (id::rate);       p.refresh = get (id::refresh);
    p.modeS = get (id::modeStraight); p.modeT = get (id::modeTriplet); p.modeD = get (id::modeDotted);
    p.freeze = get (id::freeze);   p.reverse = get (id::reverse); p.random = get (id::random);
    p.chaos = get (id::chaos);     p.smooth = get (id::smooth);   p.shape = get (id::shape);
    p.inGain = get (id::inGain);   p.mix = get (id::mix);         p.outGain = get (id::outGain);
    p.patOn = get (id::patOn);     p.patLen = get (id::patLen);   p.patDest = get (id::patDest);
    p.patDepth = get (id::patDepth);
    p.rateHz = get (id::rateHz); p.rateFree = get (id::rateFree);
    p.refS = get (id::refStraight); p.refT = get (id::refTriplet); p.refD = get (id::refDotted);
    p.refFree = get (id::refFree); p.refreshHz = get (id::refreshHz);
    for (int s = 0; s < 3; ++s)
    {
        p.slotType[s] = get (id::slotType (s));
        p.slotA[s]    = get (id::slotA (s));
        p.slotMix[s]  = get (id::slotMix (s));
    }
    for (int l = 0; l < 2; ++l)
    {
        p.lfoRate[l]  = get (id::lfoRate (l));
        p.lfoShape[l] = get (id::lfoShape (l));
        p.lfoDepth[l] = get (id::lfoDepth (l));
        p.lfoDest[l]  = get (id::lfoDest (l));
        p.lfoFree[l]  = get (id::lfoFree (l));
        p.lfoHz[l]    = get (id::lfoHz (l));
        p.lfoDest2[l] = get (id::lfoDest2 (l));
        p.lfoDepth2[l]= get (id::lfoDepth2 (l));
    }

    factory = makeFactoryPresets();
    patternTable.render (patternPoints);
    patternTable.sync();
}

bool StutterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void StutterProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    engine.prepare (sampleRate);
    for (auto& s : slots) s.prepare (sampleRate);
    internalPpq = expectedPpq = 0.0;
    wasPlaying = false;
    mixS = p.mix->load(); volS = 1; panS = 0.5f; skipS = 1;
    prevValid = false; lfoCyc[0] = lfoCyc[1] = 0.0;
    inGainS = juce::Decibels::decibelsToGain (p.inGain->load());
}

void StutterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);
    if (n <= 0 || numOut <= 0 || numIn <= 0) return;

    // ---- transport ---------------------------------------------------------
    double bpm = 120.0, hostPpq = 0.0;
    bool playing = false, hasPpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) { hostPpq = *q; hasPpq = true; }
        }
    bpm = juce::jlimit (20.0, 999.0, bpm);

    const bool synced = playing && hasPpq;
    double blockPpq;
    if (synced)
    {
        blockPpq = hostPpq;
        if (! wasPlaying || std::abs (blockPpq - expectedPpq) > 5.0e-3) // play start, cycle loop, locate
            engine.resync();
    }
    else
    {
        blockPpq = internalPpq;   // free-running clock while stopped (live input still stutters)
        if (wasPlaying) engine.resync();
    }
    wasPlaying = synced;

    const double samplesPerBeat = sr * 60.0 / bpm;
    const double beatsPerSample = 1.0 / samplesPerBeat;
    hostBpm = (float) bpm;
    hostPlaying = synced;

    patternTable.sync();

    // ---- block-rate parameters ---------------------------------------------
    const int   rateMask  = (p.modeS->load() > 0.5f ? modeBitStraight : 0)
                          | (p.modeT->load() > 0.5f ? modeBitTriplet : 0)
                          | (p.modeD->load() > 0.5f ? modeBitDotted : 0);
    const RateList& wheel = rateList (rateMask);
    const int   wheelStep = juce::jmax (1, ((rateMask & 1) ? 1 : 0) + ((rateMask & 2) ? 1 : 0) + ((rateMask & 4) ? 1 : 0));
    const int   refMask = (p.refS->load() > 0.5f ? modeBitStraight : 0)
                        | (p.refT->load() > 0.5f ? modeBitTriplet : 0)
                        | (p.refD->load() > 0.5f ? modeBitDotted : 0);
    const bool  refFree = refMask == 0 || p.refFree->load() > 0.5f;
    const RateList& refWheel = rateList (refMask);
    const bool  freeze      = p.freeze->load() > 0.5f;
    const bool  reverse     = p.reverse->load() > 0.5f;
    const bool  random      = p.random->load() > 0.5f;
    const float chaos       = p.chaos->load();
    const int   shape       = (int) p.shape->load();
    const float inGainT     = juce::Decibels::decibelsToGain (p.inGain->load());
    const float outGain     = juce::Decibels::decibelsToGain (p.outGain->load());

    const bool  patOn     = p.patOn->load() > 0.5f;
    const int   patDest   = (int) p.patDest->load();
    const float patDepth  = p.patDepth->load();
    const double patBeats = patLenBeats[juce::jlimit (0, 3, (int) p.patLen->load())];

    int   slotType[3]; float slotA[3], slotMix[3];
    for (int s = 0; s < 3; ++s)
    {
        slotType[s] = (int) p.slotType[s]->load();
        slotA[s]    = p.slotA[s]->load();
        slotMix[s]  = p.slotMix[s]->load();
    }
    int lfoDest[2][2], lfoShape[2]; float lfoDepth[2][2]; bool lfoFree[2];
    for (int l = 0; l < 2; ++l)
    {
        lfoDest[l][0]  = (int) p.lfoDest[l]->load();
        lfoDest[l][1]  = (int) p.lfoDest2[l]->load();
        lfoDepth[l][0] = p.lfoDepth[l]->load();
        lfoDepth[l][1] = p.lfoDepth2[l]->load();
        lfoShape[l]    = (int) p.lfoShape[l]->load();
        lfoFree[l]     = p.lfoFree[l]->load() > 0.5f;
    }
    const bool  rateFree = rateMask == 0 || p.rateFree->load() > 0.5f;   // FREE button (or no note mode) -> Hz

    // which destinations are targeted at all (pattern or any LFO slot)
    auto targeted = [&] (int d)
    {
        if (patOn && patDest == d) return true;
        for (int l = 0; l < 2; ++l)
            for (int k = 0; k < 2; ++k)
                if (lfoDest[l][k] == d && std::abs (lfoDepth[l][k]) > 1.0e-4f) return true;
        return false;
    };
    bool lfoRateModded[2]  { targeted (dLfo1Rate),  targeted (dLfo2Rate) };
    bool lfoDepthModded[2] { targeted (dLfo1Depth), targeted (dLfo2Depth) };

    float base[numDests];
    base[dOff] = 0.0f;
    base[dRate] = rateFree ? hzToNorm (p.rateHz->load()) : p.rate->load();
    base[dSmooth] = p.smooth->load();
    base[dMix] = p.mix->load();
    for (int s = 0; s < 3; ++s) { base[dSlot1A + s] = slotA[s]; base[dSlot1Mix + s] = slotMix[s]; }
    base[dVolume] = 1.0f;
    base[dPan] = 0.5f;
    base[dRefresh] = refFree ? hzToNorm (p.refreshHz->load()) : p.refresh->load();
    base[dChaos] = chaos;
    base[dPatDepth] = patDepth;
    for (int l = 0; l < 2; ++l)
    {
        base[dLfo1Rate + 2 * l] = lfoFree[l] ? hzToNorm (p.lfoHz[l]->load())
                                             : (float) juce::jlimit (0, 8, (int) p.lfoRate[l]->load()) / 8.0f;
        base[dLfo1Depth + 2 * l] = 0.5f;    // 0.5 = depth x1, 0 = x0, 1 = x2
    }
    if (! prevValid) { std::copy (base, base + numDests, prevVal); prevValid = true; }

    // LFO cycle length in beats from a (possibly modulated) normalised rate
    auto lfoBeatsFor = [&] (int l, float norm) -> double
    {
        if (lfoFree[l]) return (bpm / 60.0) / (double) normToHz (norm);
        return lfoRateBeats[juce::jlimit (0, 8, juce::roundToInt (norm * 8.0f))];
    };

    float* L = buffer.getWritePointer (0);
    float* R = numOut > 1 && numIn > 1 ? buffer.getWritePointer (1) : nullptr;

    float peakIn = 0.0f, peakOut = 0.0f;
    constexpr int chunk = 32;

    for (int start = 0; start < n; start += chunk)
    {
        const int len = juce::jmin (chunk, n - start);
        const double ppq0 = blockPpq + (double) start * beatsPerSample;

        // ---- modulation ---------------------------------------------------------
        // 1) LFO raw values. LFO rate/depth use last chunk's modulated values,
        //    so LFOs can modulate each other without feedback loops.
        float val[numDests];
        bool active[numDests] {};
        std::copy (base, base + numDests, val);

        float lv[2], depthScale[2];
        for (int l = 0; l < 2; ++l)
        {
            const float rateNorm = lfoRateModded[l] ? prevVal[dLfo1Rate + 2 * l] : base[dLfo1Rate + 2 * l];
            const double beats = juce::jmax (1.0e-4, lfoBeatsFor (l, rateNorm));
            if (lfoRateModded[l])
                lfoCyc[l] += (double) len * beatsPerSample / beats;  // glide, no phase jumps
            else
                lfoCyc[l] = ppq0 / beats;                            // locked to the song position
            lv[l] = lfoValue (lfoShape[l], lfoCyc[l], 1.0, 101u + 77u * (uint32_t) l);
            lfoOut[l] = lv[l];
            activeLfoHz[l] = (float) ((bpm / 60.0) / beats);
            depthScale[l] = lfoDepthModded[l] ? 2.0f * prevVal[dLfo1Depth + 2 * l] : 1.0f;
        }

        auto lfoSum = [&] (int d)
        {
            float sum = 0.0f;
            for (int l = 0; l < 2; ++l)
                for (int k = 0; k < 2; ++k)
                    if (lfoDest[l][k] == d) sum += lfoDepth[l][k] * depthScale[l] * lv[l];
            return sum;
        };

        // 2) drawn pattern (its depth can be moved by the LFOs)
        if (patOn)
        {
            const double ph = floorMod (ppq0, patBeats) / patBeats;
            patternPhase = (float) ph;
            if (patDest != dOff && patDest != dPatDepth)
            {
                const float depthNow = juce::jlimit (0.0f, 1.0f, patDepth + lfoSum (dPatDepth));
                const float pv = patternTable.lookup (ph);
                val[patDest] = base[patDest] + depthNow * (pv - base[patDest]);
                active[patDest] = true;
            }
        }
        else patternPhase = -1.0f;

        // 3) LFOs on top
        for (int l = 0; l < 2; ++l)
            for (int k = 0; k < 2; ++k)
            {
                const int d = lfoDest[l][k];
                const float dep = lfoDepth[l][k] * depthScale[l];
                if (d != dOff && std::abs (dep) > 1.0e-4f)
                {
                    val[d] += dep * lv[l];
                    active[d] = true;
                }
            }
        for (int d = 0; d < numDests; ++d)
            val[d] = juce::jlimit (0.0f, 1.0f, val[d]);
        std::copy (val, val + numDests, prevVal);

        // ---- apply ------------------------------------------------------------
        const int ri = rateFree ? 0 : wheel.indexFor (val[dRate]);
        const float rateHzNow = normToHz (val[dRate]);
        StutterEngine::Settings st;
        st.rateIndex = ri;
        st.list = rateFree ? nullptr : &wheel;
        st.listStep = wheelStep;
        st.freeRate = rateFree;
        st.sliceBeats = rateFree ? (bpm / 60.0) / (double) rateHzNow
                                 : wheel.beats[ri];
        const int refIdx = refFree ? 0 : refWheel.indexFor (val[dRefresh]);
        const float refHzNow = normToHz (val[dRefresh]);
        st.refreshBeats = refFree ? (bpm / 60.0) / (double) refHzNow : refWheel.beats[refIdx];
        activeRefreshIndex = refIdx; activeRefreshMask = refMask;
        activeRefreshHz = (float) ((bpm / 60.0) / st.refreshBeats);
        st.freeze = freeze; st.reverse = reverse; st.random = random; st.chaos = val[dChaos];
        st.smooth = val[dSmooth]; st.shape = shape;
        engine.setSettings (st);

        for (int s = 0; s < 3; ++s)
            slots[s].setControl (slotType[s], val[dSlot1A + s], val[dSlot1Mix + s]);

        const float inv = 1.0f / (float) len;
        const float mixInc = (val[dMix] - mixS) * inv;
        const float volInc = (val[dVolume] - volS) * inv;
        const float panInc = (val[dPan] - panS) * inv;
        const float inInc  = (inGainT - inGainS) * inv;

        for (int i = 0; i < len; ++i)
        {
            const int idx = start + i;
            const double ppq = ppq0 + (double) i * beatsPerSample;
            inGainS += inInc;
            const float inL = L[idx] * inGainS;
            const float inR = (R != nullptr ? R[idx] : L[idx]) * inGainS;
            peakIn = juce::jmax (peakIn, std::abs (inL), std::abs (inR));

            auto o = engine.process (inL, inR, ppq, samplesPerBeat);
            float wl = o.l, wr = o.r;
            const double beatPhase = ppq - std::floor (ppq);
            for (auto& s : slots) s.process (wl, wr, o.repeat, beatPhase);

            skipS += ((o.skip ? 0.0f : 1.0f) - skipS) * 0.01f;
            mixS += mixInc; volS += volInc; panS += panInc;
            const float m = mixS * skipS;

            float ol = inL + m * (wl - inL);
            float orr = inR + m * (wr - inR);

            const float g = volS * outGain;
            ol *= g * juce::jmin (1.0f, 2.0f * (1.0f - panS));
            orr *= g * juce::jmin (1.0f, 2.0f * panS);

            if (! std::isfinite (ol)) ol = 0.0f;   // never let a NaN reach Logic's bus
            if (! std::isfinite (orr)) orr = 0.0f;

            L[idx] = ol;
            if (R != nullptr) R[idx] = orr;
            peakOut = juce::jmax (peakOut, std::abs (ol), std::abs (orr));

            if (i == len - 1) stutterPhase = o.phase;
        }

        if (start + len >= n)
        {
            activeRateIndex = ri;
            activeRateMask = rateMask;
            activeRateHz = rateFree ? rateHzNow : (float) ((bpm / 60.0) / wheel.beats[ri]);
            for (int d = 0; d < numDests; ++d) { modNorm[d] = val[d]; modActive[d] = active[d]; }
        }
    }

    expectedPpq = blockPpq + (double) n * beatsPerSample;
    internalPpq = expectedPpq;

    // UI reads these with exchange(0), so keep the loudest peak since the last read
    meterIn  = juce::jmax (peakIn,  meterIn.load());
    meterOut = juce::jmax (peakOut, meterOut.load());
}

// =====================================================================
//  Pattern
// =====================================================================
std::vector<PatternPoint> StutterProcessor::getPattern() const
{
    const juce::ScopedLock sl (patternLock);
    return patternPoints;
}

void StutterProcessor::setPattern (const std::vector<PatternPoint>& pts)
{
    const juce::ScopedLock sl (patternLock);
    patternPoints = pts;
    if (patternPoints.size() < 2) patternPoints = patterns::flat();
    patternTable.render (patternPoints);
}

// =====================================================================
//  State & presets
// =====================================================================
juce::ValueTree StutterProcessor::makeStateTree()
{
    auto state = apvts.copyState();
    state.setProperty ("pattern", patterns::toString (getPattern()), nullptr);
    state.setProperty ("presetName", currentPresetName, nullptr);
    state.setProperty ("factoryIndex", currentFactory, nullptr);
    state.setProperty ("grid", uiGrid.load(), nullptr);
    return state;
}

void StutterProcessor::applyStateTree (const juce::ValueTree& tree)
{
    if (! tree.hasType (apvts.state.getType())) return;
    apvts.replaceState (tree);
    setPattern (patterns::fromString (tree.getProperty ("pattern", patterns::toString (patterns::flat())).toString()));
    currentPresetName = tree.getProperty ("presetName", "Init").toString();
    currentFactory = (int) tree.getProperty ("factoryIndex", -1);
    uiGrid = juce::jlimit (1, 64, (int) tree.getProperty ("grid", 16));
    ++stateVersion;
}

void StutterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = makeStateTree().createXml())
        copyXmlToBinary (*xml, destData);
}

void StutterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        applyStateTree (juce::ValueTree::fromXml (*xml));
}

void StutterProcessor::resetParamsToDefault()
{
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            rp->setValueNotifyingHost (rp->getDefaultValue());
}

void StutterProcessor::loadFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) factory.size())) return;
    const auto& pr = factory[(size_t) index];
    resetParamsToDefault();
    for (auto& [pid, value] : pr.values)
        if (auto* rp = apvts.getParameter (pid))
        {
            float v = value;
            if (pid == id::rate || pid == id::refresh)
                v = rateList (modeBitStraight).posFor ((int) value);   // presets give a straight index
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
        }
    setPattern (pr.pattern);
    currentPresetName = pr.name;
    currentFactory = index;
    ++stateVersion;
}

juce::File StutterProcessor::getUserPresetFolder()
{
   #if JUCE_MAC
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)   // ~/Library
                 .getChildFile ("Audio/Presets/Casa de Copas/Stutter");
   #else
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("Casa de Copas/Stutter Presets");
   #endif
    dir.createDirectory();
    return dir;
}

bool StutterProcessor::saveUserPreset (const juce::File& file)
{
    currentPresetName = file.getFileNameWithoutExtension();
    currentFactory = -1;
    auto tree = makeStateTree();
    if (auto xml = tree.createXml())
        return xml->writeTo (file);
    return false;
}

bool StutterProcessor::loadUserPreset (const juce::File& file)
{
    if (auto xml = juce::XmlDocument::parse (file))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.hasType (apvts.state.getType())) return false;
        applyStateTree (tree);
        currentPresetName = file.getFileNameWithoutExtension();
        currentFactory = -1;
        ++stateVersion;
        return true;
    }
    return false;
}

juce::AudioProcessorEditor* StutterProcessor::createEditor()
{
    return new StutterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StutterProcessor();
}
