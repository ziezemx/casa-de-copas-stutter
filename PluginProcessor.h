#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "DSP.h"
#include "Patterns.h"
#include "Presets.h"

class StutterProcessor : public juce::AudioProcessor
{
public:
    StutterProcessor();
    ~StutterProcessor() override = default;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) factory.size(); }
    int getCurrentProgram() override { return juce::jmax (0, currentFactory); }
    void setCurrentProgram (int index) override { loadFactoryPreset (index); }
    const juce::String getProgramName (int index) override
    { return juce::isPositiveAndBelow (index, (int) factory.size()) ? factory[(size_t) index].name : juce::String(); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Pattern ---------------------------------------------------------
    std::vector<ccs::PatternPoint> getPattern() const;
    void setPattern (const std::vector<ccs::PatternPoint>&);   // message thread

    // ---- Presets -----------------------------------------------------------
    const std::vector<ccs::Preset>& getFactoryPresets() const { return factory; }
    void loadFactoryPreset (int index);
    bool saveUserPreset (const juce::File&);
    bool loadUserPreset (const juce::File&);
    static juce::File getUserPresetFolder();
    juce::String currentPresetName { "Init" };
    int currentFactory = 0;
    std::atomic<int> stateVersion { 0 };     // bumps when preset/state is loaded (UI polls it)

    // ---- State shared with the UI (lock-free) -----------------------------
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meterIn { 0 }, meterOut { 0 };
    std::atomic<float> patternPhase { -1 };            // -1 = off
    std::atomic<float> lfoOut[2] {};
    std::atomic<float> modNorm[ccs::numDests] {};       // modulated value per destination (0..1)
    std::atomic<bool>  modActive[ccs::numDests] {};
    std::atomic<float> hostBpm { 120 };
    std::atomic<bool>  hostPlaying { false };
    std::atomic<int>   activeRateIndex { 3 };
    std::atomic<int>   activeRateMask { 1 };
    std::atomic<int>   activeRefreshIndex { 7 }, activeRefreshMask { 1 };
    std::atomic<float> activeRefreshHz { 0.5f };
    std::atomic<float> activeRateHz { 8.0f };
    std::atomic<float> activeLfoHz[2] {};
    std::atomic<float> stutterPhase { 0 };
    std::atomic<int>   uiGrid { 16 };                 // pattern editor grid (saved with the session)

private:
    juce::ValueTree makeStateTree();
    void applyStateTree (const juce::ValueTree&);
    void resetParamsToDefault();

    // cached parameter pointers
    struct P
    {
        std::atomic<float> *rate, *modeS, *modeT, *modeD, *refresh, *freeze, *reverse, *random, *chaos, *smooth, *shape,
                           *inGain, *mix, *outGain, *patOn, *patLen, *patDest, *patDepth, *rateHz, *rateFree,
                           *refS, *refT, *refD, *refFree, *refreshHz;
        std::atomic<float> *slotType[3], *slotA[3], *slotMix[3];
        std::atomic<float> *lfoRate[2], *lfoShape[2], *lfoDepth[2], *lfoDest[2], *lfoFree[2], *lfoHz[2],
                           *lfoDest2[2], *lfoDepth2[2];
    } p {};

    ccs::StutterEngine engine;
    ccs::FxSlot slots[3];
    ccs::PatternTable patternTable;

    mutable juce::CriticalSection patternLock;
    std::vector<ccs::PatternPoint> patternPoints = ccs::patterns::flat();

    std::vector<ccs::Preset> factory;

    double sr = 44100.0;
    double internalPpq = 0.0, expectedPpq = 0.0;
    bool wasPlaying = false;

    // per-sample smoothed controls
    float mixS = 1, volS = 1, panS = 0.5f, skipS = 1, inGainS = 1;

    // modulation state carried between control chunks
    float prevVal[ccs::numDests] {};       // last chunk's modulated values (feeds LFO rate/depth -> no feedback loops)
    bool  prevValid = false;
    double lfoCyc[2] { 0.0, 0.0 };         // LFO cycle position (free-running only while its rate is modulated)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterProcessor)
};
