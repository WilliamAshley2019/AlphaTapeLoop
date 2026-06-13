#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
AlphaTapeLoopAudioProcessorEditor::AlphaTapeLoopAudioProcessorEditor(
    AlphaTapeLoopAudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p)
{
    setLookAndFeel(&m_laf);

    // Helper lambda to configure each knob
    auto setupKnob = [this](KnobGroup& kg, const juce::String& labelText)
        {
            kg.slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            kg.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
            kg.slider.setScrollWheelEnabled(true);
            addAndMakeVisible(kg.slider);

            kg.label.setText(labelText, juce::dontSendNotification);
            kg.label.setJustificationType(juce::Justification::centred);
            kg.label.setFont(juce::FontOptions(11.0f, juce::Font::plain));
            addAndMakeVisible(kg.label);
        };

    setupKnob(m_inputGainKnob, "INPUT GAIN");
    setupKnob(m_delayKnob, "DELAY TIME");
    setupKnob(m_loopGainKnob, "LOOP GAIN");
    setupKnob(m_tapeLPFKnob, "TAPE HF DAMP");
    setupKnob(m_satKnob, "SATURATION");
    setupKnob(m_wowRateKnob, "WOW RATE");
    setupKnob(m_wowDepthKnob, "WOW DEPTH");
    setupKnob(m_flutterRateKnob, "FLUTTER RATE");
    setupKnob(m_flutterDepthKnob, "FLUTTER DEPTH");
    setupKnob(m_dryWetKnob, "DRY / WET");
    setupKnob(m_outputGainKnob, "OUTPUT GAIN");

    // Attachments
    auto& tree = processorRef.apvts;
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;

    m_inputGainAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_INPUT_GAIN, m_inputGainKnob.slider);
    m_delayAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_DELAY_MS, m_delayKnob.slider);
    m_loopGainAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_LOOP_GAIN, m_loopGainKnob.slider);
    m_tapeLPFAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_TAPE_LPF, m_tapeLPFKnob.slider);
    m_satAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_SATURATION, m_satKnob.slider);
    m_wowRateAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_WOW_RATE, m_wowRateKnob.slider);
    m_wowDepthAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_WOW_DEPTH, m_wowDepthKnob.slider);
    m_flutterRateAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_FLUTTER_RATE, m_flutterRateKnob.slider);
    m_flutterDepthAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_FLUTTER_DEPTH, m_flutterDepthKnob.slider);
    m_dryWetAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_DRY_WET, m_dryWetKnob.slider);
    m_outputGainAtt = std::make_unique<Att>(tree, AlphaTapeLoopAudioProcessor::PID_OUTPUT_GAIN, m_outputGainKnob.slider);

    // Stability label (loop-gain readout)
    m_stabilityLabel.setJustificationType(juce::Justification::centred);
    m_stabilityLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    addAndMakeVisible(m_stabilityLabel);

    setSize(780, 340);
    startTimerHz(30);
}

AlphaTapeLoopAudioProcessorEditor::~AlphaTapeLoopAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

//==============================================================================
void AlphaTapeLoopAudioProcessorEditor::timerCallback()
{
    // Poll loop gain for the stability readout
    m_displayLoopGain = processorRef.apvts
        .getRawParameterValue(AlphaTapeLoopAudioProcessor::PID_LOOP_GAIN)
        ->load();
    const float pct = m_displayLoopGain * 100.0f;

    juce::Colour barCol;
    if (pct < 70.0f)       barCol = juce::Colour(COL_STABLE);
    else if (pct < 90.0f)  barCol = juce::Colour(COL_WARN);
    else                    barCol = juce::Colour(COL_DANGER);

    m_stabilityLabel.setColour(juce::Label::textColourId, barCol);
    m_stabilityLabel.setText(
        juce::String("LOOP GAIN  ") + juce::String(pct, 1) + juce::String("%  ")
        + (pct < 70.0f ? "[STABLE]" : pct < 90.0f ? "[WARN]" : "[DANGER]"),
        juce::dontSendNotification);

    repaint();
}

//==============================================================================
void AlphaTapeLoopAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Background gradient: dark charcoal
    g.setGradientFill(juce::ColourGradient(
        juce::Colour(0xff252525), 0.0f, 0.0f,
        juce::Colour(0xff181818), 0.0f, bounds.getHeight(),
        false));
    g.fillRect(bounds);

    // Title bar
    const auto titleRect = bounds.removeFromTop(36.0f);
    g.setColour(juce::Colour(0xff111111));
    g.fillRect(titleRect);

    g.setColour(juce::Colour(COL_TITLE_TEXT));
    g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    g.drawText("ALPHA  TAPE  LOOP", titleRect, juce::Justification::centred);

    // AlphaAudio badge (top right)
    g.setFont(juce::FontOptions(10.0f));
    g.setColour(juce::Colour(COL_KNOB_THUMB));
    g.drawText("AlphaAudio", titleRect.reduced(8, 0),
        juce::Justification::centredRight);

    // Separator line below title
    g.setColour(juce::Colour(COL_BORDER));
    g.drawHorizontalLine(36, 0.0f, (float)getWidth());

    // Separator between the two knob rows
    g.setColour(juce::Colour(COL_BORDER).withAlpha(0.4f));
    g.drawHorizontalLine(240, 20.0f, (float)getWidth() - 20.0f);

    // Loop-gain stability bar (drawn behind the label text for glow effect)
    const auto meterBounds = juce::Rectangle<int>(20, 296, getWidth() - 40, 14);
    g.setColour(juce::Colour(0xff111111));
    g.fillRoundedRectangle(meterBounds.toFloat(), 3.0f);

    const float fillFrac = m_displayLoopGain / 0.97f;
    juce::Colour fillCol;
    if (fillFrac < 0.72f)      fillCol = juce::Colour(COL_STABLE);
    else if (fillFrac < 0.93f) fillCol = juce::Colour(COL_WARN);
    else                        fillCol = juce::Colour(COL_DANGER);

    g.setColour(fillCol.withAlpha(0.7f));
    g.fillRoundedRectangle(
        meterBounds.toFloat().withWidth(meterBounds.getWidth() * fillFrac), 3.0f);

    g.setColour(juce::Colour(COL_BORDER));
    g.drawRoundedRectangle(meterBounds.toFloat(), 3.0f, 1.0f);
}

//==============================================================================
void AlphaTapeLoopAudioProcessorEditor::resized()
{
    const int W = getWidth();
    const int KNOB_W = 90;
    const int KNOB_H = 90;
    const int LABEL_H = 18;
    const int ROW1_Y = 44;
    const int ROW2_Y = 152;
    const int STAB_Y = 314;

    // Helper to place knob + label in a column
    auto place = [&](KnobGroup& kg, int x, int rowY)
        {
            const juce::Rectangle<int> knobArea(x, rowY, KNOB_W, KNOB_H);
            kg.slider.setBounds(knobArea);
            kg.label.setBounds(x, rowY + KNOB_H + 2, KNOB_W, LABEL_H);
        };

    // --- Row 1 (5 knobs, spread across full width) ---
    const int row1Count = 5;
    const int row1Span = W - 40;
    const int row1Step = row1Span / row1Count;
    int x = 20;

    place(m_inputGainKnob, x, ROW1_Y); x += row1Step;
    place(m_delayKnob, x, ROW1_Y); x += row1Step;
    place(m_loopGainKnob, x, ROW1_Y); x += row1Step;
    place(m_tapeLPFKnob, x, ROW1_Y); x += row1Step;
    place(m_satKnob, x, ROW1_Y);

    // --- Row 2 (6 knobs) ---
    const int row2Count = 6;
    const int row2Step = row1Span / row2Count;
    x = 20;

    place(m_wowRateKnob, x, ROW2_Y); x += row2Step;
    place(m_wowDepthKnob, x, ROW2_Y); x += row2Step;
    place(m_flutterRateKnob, x, ROW2_Y); x += row2Step;
    place(m_flutterDepthKnob, x, ROW2_Y); x += row2Step;
    place(m_dryWetKnob, x, ROW2_Y); x += row2Step;
    place(m_outputGainKnob, x, ROW2_Y);

    // Stability label below meter
    m_stabilityLabel.setBounds(20, STAB_Y, W - 40, 20);
}