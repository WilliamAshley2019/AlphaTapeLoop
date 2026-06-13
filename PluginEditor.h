#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
// AlphaTapeLoop Editor
//
// Aesthetic direction: worn brushed-steel rack unit, amber VU needle,
// deep charcoal face plate — evokes the inside of a tape machine bay.
//
// Layout (left → right):
//   [INPUT GAIN]  [DELAY TIME] [LOOP GAIN]  [TAPE LPF]  [SATURATION]
//   [WOW RATE]    [WOW DEPTH]  [FLUTTER RATE] [FLUTTER DEPTH]
//   [DRY / WET]   [OUTPUT GAIN]
//   [LOOP-GAIN STABILITY METER]
//==============================================================================

class AlphaTapeLoopAudioProcessorEditor : public juce::AudioProcessorEditor,
    private juce::Timer
{
public:
    explicit AlphaTapeLoopAudioProcessorEditor(AlphaTapeLoopAudioProcessor& p);
    ~AlphaTapeLoopAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void layoutKnobGroup(juce::Rectangle<int> area,
        juce::Slider& slider,
        juce::Label& label,
        const juce::String& text);

    AlphaTapeLoopAudioProcessor& processorRef;

    //==========================================================================
    // One knob + label pair per parameter
    struct KnobGroup
    {
        juce::Slider slider{ juce::Slider::RotaryVerticalDrag,
                               juce::Slider::TextBoxBelow };
        juce::Label  label;
    };

    KnobGroup m_delayKnob;
    KnobGroup m_loopGainKnob;
    KnobGroup m_tapeLPFKnob;
    KnobGroup m_satKnob;
    KnobGroup m_wowRateKnob;
    KnobGroup m_wowDepthKnob;
    KnobGroup m_flutterRateKnob;
    KnobGroup m_flutterDepthKnob;
    KnobGroup m_dryWetKnob;
    KnobGroup m_inputGainKnob;
    KnobGroup m_outputGainKnob;

    // APVTS attachments (keep alive with the sliders)
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_delayAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_loopGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_tapeLPFAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_satAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_wowRateAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_wowDepthAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_flutterRateAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_flutterDepthAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_dryWetAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_inputGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_outputGainAtt;

    //==========================================================================
    // Stability / loop-gain readout bar
    // Shows loop gain × 100 % with a red zone above 90 %
    juce::Label m_stabilityLabel;
    float       m_displayLoopGain = 0.0f;

    //==========================================================================
    // Colour palette (charcoal steel with amber accent)
    static constexpr juce::uint32 COL_BACKGROUND = 0xff1e1e1e;
    static constexpr juce::uint32 COL_PANEL = 0xff2a2a2a;
    static constexpr juce::uint32 COL_BORDER = 0xff444444;
    static constexpr juce::uint32 COL_KNOB_BODY = 0xff3c3c3c;
    static constexpr juce::uint32 COL_KNOB_TRACK = 0xff555555;
    static constexpr juce::uint32 COL_KNOB_THUMB = 0xffd4a017;   // amber
    static constexpr juce::uint32 COL_LABEL_TEXT = 0xffcccccc;
    static constexpr juce::uint32 COL_VALUE_TEXT = 0xffd4a017;   // amber
    static constexpr juce::uint32 COL_STABLE = 0xff4caf50;   // green
    static constexpr juce::uint32 COL_WARN = 0xffff9800;   // orange
    static constexpr juce::uint32 COL_DANGER = 0xffe53935;   // red
    static constexpr juce::uint32 COL_TITLE_TEXT = 0xffe0e0e0;

    // Custom look-and-feel for the tape machine aesthetic
    class TapeLAF : public juce::LookAndFeel_V4
    {
    public:
        TapeLAF()
        {
            setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(COL_KNOB_THUMB));
            setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(COL_KNOB_TRACK));
            setColour(juce::Slider::thumbColourId, juce::Colour(COL_KNOB_THUMB));
            setColour(juce::Slider::trackColourId, juce::Colour(COL_KNOB_TRACK));
            setColour(juce::Slider::textBoxTextColourId, juce::Colour(COL_VALUE_TEXT));
            setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(COL_PANEL));
            setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(COL_BORDER));
            setColour(juce::Label::textColourId, juce::Colour(COL_LABEL_TEXT));
        }

        void drawRotarySlider(juce::Graphics& g,
            int x, int y, int w, int h,
            float sliderPos,
            float rotaryStartAngle,
            float rotaryEndAngle,
            juce::Slider& slider) override
        {
            const float radius = (float)juce::jmin(w, h) * 0.5f - 4.0f;
            const float centreX = (float)x + (float)w * 0.5f;
            const float centreY = (float)y + (float)h * 0.5f;
            const float angle = rotaryStartAngle
                + sliderPos * (rotaryEndAngle - rotaryStartAngle);

            // Body
            g.setColour(juce::Colour(COL_KNOB_BODY));
            g.fillEllipse(centreX - radius, centreY - radius,
                radius * 2.0f, radius * 2.0f);

            // Outer ring
            g.setColour(juce::Colour(COL_KNOB_TRACK));
            g.drawEllipse(centreX - radius, centreY - radius,
                radius * 2.0f, radius * 2.0f, 2.0f);

            // Arc track
            juce::Path arc;
            arc.addCentredArc(centreX, centreY, radius - 3.0f, radius - 3.0f,
                0.0f, rotaryStartAngle, rotaryEndAngle, true);
            g.setColour(juce::Colour(COL_KNOB_TRACK).withAlpha(0.4f));
            g.strokePath(arc, juce::PathStrokeType(2.5f));

            // Fill arc
            juce::Path filled;
            filled.addCentredArc(centreX, centreY, radius - 3.0f, radius - 3.0f,
                0.0f, rotaryStartAngle, angle, true);
            g.setColour(juce::Colour(COL_KNOB_THUMB));
            g.strokePath(filled, juce::PathStrokeType(2.5f));

            // Pointer line
            const float px = centreX + (radius - 8.0f) * std::sin(angle);
            const float py = centreY - (radius - 8.0f) * std::cos(angle);
            g.setColour(juce::Colour(COL_KNOB_THUMB));
            g.drawLine(centreX, centreY, px, py, 2.5f);

            juce::ignoreUnused(slider);
        }
    };

    TapeLAF m_laf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AlphaTapeLoopAudioProcessorEditor)
};