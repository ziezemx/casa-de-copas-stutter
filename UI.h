#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

// =====================================================================
//  Look & feel + small widgets
// =====================================================================
namespace ccs::ui
{
    namespace col
    {
        const juce::Colour bg      { 0xff0b0c10 };
        const juce::Colour bg2     { 0xff12141b };
        const juce::Colour panel   { 0xff171a22 };
        const juce::Colour panel2  { 0xff1d212b };
        const juce::Colour border  { 0xff2a2f3b };
        const juce::Colour gold    { 0xffe0b04f };
        const juce::Colour goldDim { 0xff7d6332 };
        const juce::Colour text    { 0xffede6d6 };
        const juce::Colour dim     { 0xff8b8578 };
        const juce::Colour mod     { 0xff5fd4c4 };
        const juce::Colour red     { 0xffe0574f };
    }

    inline juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            setColour (juce::ComboBox::backgroundColourId, col::panel2);
            setColour (juce::ComboBox::outlineColourId, col::border);
            setColour (juce::ComboBox::textColourId, col::text);
            setColour (juce::ComboBox::arrowColourId, col::gold);
            setColour (juce::PopupMenu::backgroundColourId, col::panel);
            setColour (juce::PopupMenu::textColourId, col::text);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, col::goldDim);
            setColour (juce::PopupMenu::highlightedTextColourId, col::text);
            setColour (juce::PopupMenu::headerTextColourId, col::gold);
            setColour (juce::TooltipWindow::backgroundColourId, col::panel2);
            setColour (juce::TooltipWindow::textColourId, col::text);
            setColour (juce::TooltipWindow::outlineColourId, col::goldDim);
            setColour (juce::TextButton::textColourOffId, col::dim);
            setColour (juce::TextButton::textColourOnId, col::bg);
            setColour (juce::AlertWindow::backgroundColourId, col::panel);
            setColour (juce::AlertWindow::textColourId, col::text);
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float startA, float endA, juce::Slider& s) override
        {
            auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
            const float size = juce::jmin (b.getWidth(), b.getHeight());
            auto c = b.withSizeKeepingCentre (size, size);
            const float r = size * 0.5f;
            const float thick = juce::jmax (3.0f, r * 0.11f);
            const auto centre = c.getCentre();
            const bool big = s.getProperties()["big"];

            // track
            juce::Path track;
            track.addCentredArc (centre.x, centre.y, r - thick, r - thick, 0, startA, endA, true);
            g.setColour (col::border);
            g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // value arc
            const float a = startA + pos * (endA - startA);
            const float from = s.getProperties()["bipolar"] ? (startA + endA) * 0.5f : startA;
            juce::Path arc;
            arc.addCentredArc (centre.x, centre.y, r - thick, r - thick, 0, juce::jmin (from, a), juce::jmax (from, a), true);
            g.setColour (s.isEnabled() ? col::gold : col::goldDim);
            g.strokePath (arc, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // body
            const float br = r - thick * 2.2f;
            juce::ColourGradient grad (col::panel2.brighter (0.15f), centre.x, centre.y - br,
                                       col::bg, centre.x, centre.y + br, false);
            g.setGradientFill (grad);
            g.fillEllipse (centre.x - br, centre.y - br, br * 2, br * 2);
            g.setColour (col::border.brighter (0.2f));
            g.drawEllipse (centre.x - br, centre.y - br, br * 2, br * 2, 1.0f);

            // pointer
            if (! big)
            {
                juce::Path ptr;
                const float pl = br * 0.75f;
                ptr.addRoundedRectangle (-1.5f, -br + 3.0f, 3.0f, pl * 0.55f, 1.5f);
                g.setColour (col::text);
                g.fillPath (ptr, juce::AffineTransform::rotation (a).translated (centre));
            }
            else
            {
                const auto dot = centre + juce::Point<float> (std::sin (a), -std::cos (a)) * (br - 9.0f);
                g.setColour (col::gold);
                g.fillEllipse (dot.x - 4.0f, dot.y - 4.0f, 8.0f, 8.0f);
            }

            // modulation marker
            if (s.getProperties().contains ("modPos"))
            {
                const float mp = (float) s.getProperties()["modPos"];
                if (mp >= 0.0f)
                {
                    const float ma = startA + mp * (endA - startA);
                    juce::Path m;
                    const float mr = r - thick * 0.2f + 1.0f;
                    m.addCentredArc (centre.x, centre.y, mr, mr, 0, juce::jmin (a, ma), juce::jmax (a, ma), true);
                    g.setColour (col::mod.withAlpha (0.9f));
                    g.strokePath (m, juce::PathStrokeType (2.0f));
                    const auto mpnt = centre + juce::Point<float> (std::sin (ma), -std::cos (ma)) * mr;
                    g.fillEllipse (mpnt.x - 3.0f, mpnt.y - 3.0f, 6.0f, 6.0f);
                }
            }
        }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float, float,
                               juce::Slider::SliderStyle style, juce::Slider& s) override
        {
            auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
            if (style == juce::Slider::LinearBar)   // compact value box (LFO Hz)
            {
                g.setColour (col::bg);
                g.fillRoundedRectangle (b, 5.0f);
                g.setColour (col::gold.withAlpha (0.28f));
                g.fillRoundedRectangle (b.withRight (juce::jmax (b.getX() + 2.0f, sliderPos)), 5.0f);
                g.setColour (col::border);
                g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
                return;
            }
            auto track = b.withSizeKeepingCentre (b.getWidth(), 6.0f);
            g.setColour (col::border);
            g.fillRoundedRectangle (track, 3.0f);
            g.setColour (col::gold);
            g.fillRoundedRectangle (track.withRight (sliderPos), 3.0f);
            g.setColour (col::text);
            g.fillEllipse (sliderPos - 7.0f, b.getCentreY() - 7.0f, 14.0f, 14.0f);

            if (s.getProperties().contains ("modPos"))
            {
                const float mp = (float) s.getProperties()["modPos"];
                if (mp >= 0.0f)
                {
                    const float mx = track.getX() + mp * track.getWidth();
                    g.setColour (col::mod);
                    g.fillRoundedRectangle (mx - 1.5f, b.getCentreY() - 9.0f, 3.0f, 18.0f, 1.5f);
                }
            }
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (1.0f);
            const bool on = b.getToggleState();
            const float rad = r.getHeight() * 0.5f;
            g.setColour (on ? col::gold : (over ? col::panel2.brighter (0.08f) : col::panel2));
            if (down) g.setColour (col::goldDim);
            g.fillRoundedRectangle (r, rad);
            g.setColour (on ? col::gold : col::border);
            g.drawRoundedRectangle (r, rad, 1.0f);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (13.0f, h * 0.5f), true); }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
            g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (box.hasKeyboardFocus (false) ? col::goldDim : col::border);
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
            juce::Path arrow;
            const float ax = (float) w - 13.0f, ay = (float) h * 0.5f;
            arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
            g.setColour (col::gold);
            g.fillPath (arrow);
        }

        juce::Font getComboBoxFont (juce::ComboBox& b) override { return font (juce::jmin (13.0f, b.getHeight() * 0.55f)); }

        void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
        {
            label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
            label.setFont (getComboBoxFont (box));
        }

        juce::Font getPopupMenuFont() override { return font (14.0f); }
    };

    // -----------------------------------------------------------------
    //  Knob = name + rotary slider + value text, attached to a parameter
    // -----------------------------------------------------------------
    class Knob : public juce::Component
    {
    public:
        Knob (StutterProcessor& proc, const juce::String& paramID, const juce::String& title, int modDest = -1, bool isBig = false)
            : processor (proc), param (proc.apvts.getParameter (paramID)), name (title), dest (modDest), big (isBig)
        {
            slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
            slider.getProperties().set ("big", big);
            slider.setMouseDragSensitivity (big ? 220 : 180);
            slider.setVelocityBasedMode (false);
            slider.onValueChange = [this] { repaint(); };
            addAndMakeVisible (slider);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramID, slider);
            slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        }

        void setName (const juce::String& n) { name = n; repaint(); }
        void setTooltip (const juce::String& t) { slider.setTooltip (t); }
        void setOverrideText (const juce::String& t) { if (t != overrideText) { overrideText = t; repaint(); } }

        void updateMod()
        {
            float mp = -1.0f;
            if (dest > 0 && processor.modActive[dest].load())
                mp = processor.modNorm[dest].load();
            if (std::abs (mp - lastMod) > 1.0e-4f)
            {
                lastMod = mp;
                slider.getProperties().set ("modPos", mp);
                slider.repaint();
                repaint();
            }
        }

        void resized() override
        {
            auto r = getLocalBounds();
            if (big) { r.removeFromTop (20); r.removeFromBottom (4); }
            else { r.removeFromTop (14); r.removeFromBottom (14); }
            slider.setBounds (r);
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds();
            g.setColour (col::dim);
            g.setFont (font (big ? 15.0f : 11.0f, true));
            g.drawText (name.toUpperCase(), r.removeFromTop (big ? 20 : 14), juce::Justification::centred);

            const juce::String valueText = overrideText.isNotEmpty() ? overrideText : param->getCurrentValueAsText();
            if (! big)
            {
                g.setColour (col::text);
                g.setFont (font (11.0f));
                g.drawText (valueText, r.removeFromBottom (14), juce::Justification::centred);
            }
        }

        // big knobs show their value inside the dial, drawn on top of the slider
        void paintOverChildren (juce::Graphics& g) override
        {
            if (! big) return;
            const juce::String valueText = overrideText.isNotEmpty() ? overrideText : param->getCurrentValueAsText();
            auto c = slider.getBounds().toFloat();
            g.setColour (col::text);
            g.setFont (font (c.getHeight() * 0.16f, true));
            g.drawText (valueText, c.withSizeKeepingCentre (c.getWidth(), c.getHeight() * 0.3f), juce::Justification::centred);
        }

        void setBipolar() { slider.getProperties().set ("bipolar", true); }

        juce::Slider slider;

    private:
        StutterProcessor& processor;
        juce::RangedAudioParameter* param;
        juce::String name, overrideText;
        int dest;
        bool big;
        float lastMod = -2.0f;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    // -----------------------------------------------------------------
    //  Horizontal fader with label (IN / MIX / OUT)
    // -----------------------------------------------------------------
    class Fader : public juce::Component
    {
    public:
        Fader (StutterProcessor& proc, const juce::String& paramID, const juce::String& title, int modDest = -1)
            : processor (proc), param (proc.apvts.getParameter (paramID)), name (title), dest (modDest)
        {
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.onValueChange = [this] { repaint(); };
            addAndMakeVisible (slider);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramID, slider);
            slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        }

        void updateMod()
        {
            float mp = -1.0f;
            if (dest > 0 && processor.modActive[dest].load()) mp = processor.modNorm[dest].load();
            if (std::abs (mp - lastMod) > 1.0e-4f) { lastMod = mp; slider.getProperties().set ("modPos", mp); slider.repaint(); }
        }

        void resized() override
        {
            auto r = getLocalBounds();
            r.removeFromLeft (44); r.removeFromRight (62);
            slider.setBounds (r);
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds();
            g.setFont (font (12.0f, true));
            g.setColour (col::dim);
            g.drawText (name, r.removeFromLeft (44), juce::Justification::centredLeft);
            g.setColour (col::text);
            g.drawText (param->getCurrentValueAsText(), r.removeFromRight (62), juce::Justification::centredRight);
        }

        juce::Slider slider;

    private:
        StutterProcessor& processor;
        juce::RangedAudioParameter* param;
        juce::String name;
        int dest;
        float lastMod = -2.0f;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    // -----------------------------------------------------------------
    //  Segmented selector for a choice parameter (Feel, Shape)
    // -----------------------------------------------------------------
    class Segmented : public juce::Component
    {
    public:
        Segmented (StutterProcessor& proc, const juce::String& paramID, juce::StringArray labels)
            : names (std::move (labels)),
              attachment (*proc.apvts.getParameter (paramID), [this] (float v) { index = (int) v; repaint(); }, nullptr)
        {
            attachment.sendInitialUpdate();
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (col::panel2);
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (col::border);
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
            const float w = r.getWidth() / (float) names.size();
            for (int i = 0; i < names.size(); ++i)
            {
                auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight());
                if (i == index)
                {
                    g.setColour (col::gold);
                    g.fillRoundedRectangle (cell.reduced (2.0f), (r.getHeight() - 4.0f) * 0.5f);
                }
                g.setColour (i == index ? col::bg : col::dim);
                g.setFont (font (juce::jmin (names.size() > 3 ? 12.0f : 11.0f, r.getHeight() * 0.5f), true));
                g.drawFittedText (names[i], cell.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.8f);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int i = juce::jlimit (0, names.size() - 1, (int) ((float) e.x / (float) getWidth() * (float) names.size()));
            attachment.setValueAsCompleteGesture ((float) i);
        }

    private:
        juce::StringArray names;
        int index = 0;
        juce::ParameterAttachment attachment;
    };

    // -----------------------------------------------------------------
    //  Toggle pill button for a bool parameter
    // -----------------------------------------------------------------
    class Toggle : public juce::TextButton
    {
    public:
        Toggle (StutterProcessor& proc, const juce::String& paramID, const juce::String& label)
            : juce::TextButton (label)
        {
            setClickingTogglesState (true);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, paramID, *this);
        }
    private:
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    // -----------------------------------------------------------------
    //  Combo attached to a choice parameter
    // -----------------------------------------------------------------
    class Choice : public juce::ComboBox
    {
    public:
        Choice (StutterProcessor& proc, const juce::String& paramID)
        {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramID)))
                addItemList (c->choices, 1);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, paramID, *this);
        }
    private:
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    // -----------------------------------------------------------------
    //  Level meter
    // -----------------------------------------------------------------
    class Meter : public juce::Component
    {
    public:
        void push (float peak)
        {
            const float db = juce::Decibels::gainToDecibels (peak, -60.0f);
            const float v = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
            level = v > level ? v : level * 0.88f;
            clip = peak > 1.0f ? 30 : juce::jmax (0, clip - 1);
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (col::bg);
            g.fillRoundedRectangle (r, 3.0f);
            auto fill = r.reduced (2.0f);
            fill = fill.removeFromBottom (fill.getHeight() * level);
            juce::ColourGradient gr (col::gold, 0, r.getBottom(), col::text, 0, r.getY(), false);
            gr.addColour (0.85, col::gold.brighter (0.3f));
            g.setGradientFill (gr);
            g.fillRoundedRectangle (fill, 2.0f);
            if (clip > 0) { g.setColour (col::red); g.fillRoundedRectangle (r.removeFromTop (4.0f), 2.0f); }
        }
    private:
        float level = 0.0f;
        int clip = 0;
    };

    // -----------------------------------------------------------------
    //  Scrolling LFO trace
    // -----------------------------------------------------------------
    class LfoTrace : public juce::Component
    {
    public:
        void push (float v) { hist[(size_t) pos] = v; pos = (pos + 1) % (int) hist.size(); repaint(); }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (col::bg);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (col::border);
            g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + 4, r.getRight() - 4);
            juce::Path p;
            const int n = (int) hist.size();
            for (int i = 0; i < n; ++i)
            {
                const float v = hist[(size_t) ((pos + i) % n)];
                const float x = r.getX() + 3.0f + (r.getWidth() - 6.0f) * (float) i / (float) (n - 1);
                const float y = r.getCentreY() - v * (r.getHeight() * 0.5f - 4.0f);
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (active ? col::mod : col::dim);
            g.strokePath (p, juce::PathStrokeType (1.6f));
        }
        bool active = false;
    private:
        std::array<float, 90> hist {};
        int pos = 0;
    };
}
