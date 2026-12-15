#pragma once
#include "PatternEditor.h"

namespace ccs::ui
{
    // All controls live here at a fixed design size; the editor scales it.
    class MainPanel : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int W = 1040, H = 752;
        explicit MainPanel (StutterProcessor&);
        ~MainPanel() override;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void timerCallback() override;
        void refreshPresetBox();
        void updateSlotLabels();
        void updateFreeVisibility();
        void stepPreset (int delta);
        void savePreset();

        StutterProcessor& proc;

        // header
        juce::ComboBox presetBox;
        juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" };
        juce::Array<juce::File> userPresets;
        std::unique_ptr<juce::FileChooser> chooser;

        // core
        Knob rate, rateHz, refresh, refreshHz, smooth, chaos;
        Toggle modeS, modeT, modeD, modeF;   // which values live on the rate wheel; FREE = Hz
        Toggle refS, refT, refD, refF;       // same for the refresh wheel
        Segmented shape;
        struct WheelIds { juce::String s, t, d, free, pos, hz; };
        WheelIds rateIds, refIds;
        void modeToggled (const WheelIds& w, int bit);   // bit 8 = FREE
        int  wheelMask (const WheelIds& w) const;
        bool wheelFree (const WheelIds& w) const;
        Toggle freeze, reverse, random;
        Meter inMeter, outMeter;

        // pattern
        PatternEditor pattern;
        Toggle patOn;
        Choice patLen, patDest;
        Knob patDepth;
        juce::ComboBox gridBox;
        juce::TextButton drawBtn { "DRAW" }, shapesBtn { "SHAPES" };

        // fx slots
        std::unique_ptr<Choice> slotType[3];
        std::unique_ptr<Knob> slotA[3], slotMix[3];

        // lfos
        std::unique_ptr<Choice> lfoRate[2], lfoShape[2], lfoDest[2], lfoDest2[2];
        std::unique_ptr<Knob> lfoDepth[2], lfoDepth2[2];
        std::unique_ptr<Toggle> lfoFree[2];
        juce::Slider lfoHz[2];
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lfoHzAtt[2];
        LfoTrace lfoTrace[2];

        // footer
        Fader inFader, mixFader, outFader;

        juce::TooltipWindow tooltips { this, 600 };

        // layout rectangles (for painting panels)
        juce::Rectangle<int> coreR, patR, slotR[3], lfoR[2], footR;
        int lastStateVersion = -1;
    };
}

class StutterEditor : public juce::AudioProcessorEditor
{
public:
    explicit StutterEditor (StutterProcessor&);
    ~StutterEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (ccs::ui::col::bg); }

private:
    ccs::ui::LookAndFeel lnf;
    ccs::ui::MainPanel main;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterEditor)
};
