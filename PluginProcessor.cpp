#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
// Parameter ID string constants
const juce::String AlphaTapeLoopAudioProcessor::PID_DELAY_MS = "delayMs";
const juce::String AlphaTapeLoopAudioProcessor::PID_LOOP_GAIN = "loopGain";
const juce::String AlphaTapeLoopAudioProcessor::PID_TAPE_LPF = "tapeLPF";
const juce::String AlphaTapeLoopAudioProcessor::PID_SATURATION = "saturation";
const juce::String AlphaTapeLoopAudioProcessor::PID_WOW_RATE = "wowRate";
const juce::String AlphaTapeLoopAudioProcessor::PID_WOW_DEPTH = "wowDepth";
const juce::String AlphaTapeLoopAudioProcessor::PID_FLUTTER_RATE = "flutterRate";
const juce::String AlphaTapeLoopAudioProcessor::PID_FLUTTER_DEPTH = "flutterDepth";
const juce::String AlphaTapeLoopAudioProcessor::PID_DRY_WET = "dryWet";
const juce::String AlphaTapeLoopAudioProcessor::PID_INPUT_GAIN = "inputGain";
const juce::String AlphaTapeLoopAudioProcessor::PID_OUTPUT_GAIN = "outputGain";

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
AlphaTapeLoopAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Tape delay time: 1 – 2000 ms, default 250 ms (quarter-note @ 120 BPM)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_DELAY_MS, "Delay Time",
        juce::NormalisableRange<float>(1.0f, 2000.0f, 0.1f, 0.4f),  // skewed toward short
        250.0f, "ms"));

    // Loop gain:  0 – 0.97 (hard ceiling; never >= 1)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_LOOP_GAIN, "Loop Gain (Feedback)",
        juce::NormalisableRange<float>(0.0f, MAX_LOOP_GAIN, 0.001f),
        0.5f, ""));

    // Tape LPF cutoff: 500 Hz – 22 kHz (simulates oxide HF loss)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_TAPE_LPF, "Tape HF Damp",
        juce::NormalisableRange<float>(500.0f, 22000.0f, 1.0f, 0.35f),
        6000.0f, "Hz"));

    // Saturation drive: 0 – 24 dB equivalent
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_SATURATION, "Saturation",
        juce::NormalisableRange<float>(0.0f, MAX_SATURATION_DB, 0.1f),
        3.0f, "dB"));

    // Wow (slow capstan speed variation)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_WOW_RATE, "Wow Rate",
        juce::NormalisableRange<float>(0.1f, 4.0f, 0.01f),
        0.5f, "Hz"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_WOW_DEPTH, "Wow Depth",
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f),
        1.5f, "ms"));

    // Flutter (fast speed variation from reel irregularity)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_FLUTTER_RATE, "Flutter Rate",
        juce::NormalisableRange<float>(4.0f, 30.0f, 0.1f),
        9.0f, "Hz"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_FLUTTER_DEPTH, "Flutter Depth",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f),
        0.2f, "ms"));

    // Dry/wet mix
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_DRY_WET, "Dry / Wet",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
        0.5f, ""));

    // Input / output gain (trim)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_INPUT_GAIN, "Input Gain",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f),
        0.0f, "dB"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        PID_OUTPUT_GAIN, "Output Gain",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f),
        0.0f, "dB"));

    return layout;
}

//==============================================================================
AlphaTapeLoopAudioProcessor::AlphaTapeLoopAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
    apvts(*this, nullptr, "AlphaTapeLoopState", createParameterLayout())
{
    // Register as listener for all parameters
    apvts.addParameterListener(PID_DELAY_MS, this);
    apvts.addParameterListener(PID_LOOP_GAIN, this);
    apvts.addParameterListener(PID_TAPE_LPF, this);
    apvts.addParameterListener(PID_SATURATION, this);
    apvts.addParameterListener(PID_WOW_RATE, this);
    apvts.addParameterListener(PID_WOW_DEPTH, this);
    apvts.addParameterListener(PID_FLUTTER_RATE, this);
    apvts.addParameterListener(PID_FLUTTER_DEPTH, this);
    apvts.addParameterListener(PID_DRY_WET, this);
    apvts.addParameterListener(PID_INPUT_GAIN, this);
    apvts.addParameterListener(PID_OUTPUT_GAIN, this);
}

AlphaTapeLoopAudioProcessor::~AlphaTapeLoopAudioProcessor()
{
    apvts.removeParameterListener(PID_DELAY_MS, this);
    apvts.removeParameterListener(PID_LOOP_GAIN, this);
    apvts.removeParameterListener(PID_TAPE_LPF, this);
    apvts.removeParameterListener(PID_SATURATION, this);
    apvts.removeParameterListener(PID_WOW_RATE, this);
    apvts.removeParameterListener(PID_WOW_DEPTH, this);
    apvts.removeParameterListener(PID_FLUTTER_RATE, this);
    apvts.removeParameterListener(PID_FLUTTER_DEPTH, this);
    apvts.removeParameterListener(PID_DRY_WET, this);
    apvts.removeParameterListener(PID_INPUT_GAIN, this);
    apvts.removeParameterListener(PID_OUTPUT_GAIN, this);
}

//==============================================================================
void AlphaTapeLoopAudioProcessor::parameterChanged(const juce::String& paramID, float newValue)
{
    // Store raw values; derived ones recalculated in updateDerivedParams()
    if (paramID == PID_WOW_RATE)        m_wowRateHz = newValue;
    else if (paramID == PID_WOW_DEPTH)  m_wowDepthMs = newValue;
    else if (paramID == PID_FLUTTER_RATE)   m_flutterRateHz = newValue;
    else if (paramID == PID_FLUTTER_DEPTH)  m_flutterDepthMs = newValue;
    else if (paramID == PID_TAPE_LPF)
    {
        // One-pole LPF coefficient:  a = e^( -2π·fc / fs )
        const float fc = newValue;
        m_lpfCoeff = std::exp(-juce::MathConstants<float>::twoPi
            * fc / static_cast<float> (m_sampleRate));
    }
    else if (paramID == PID_SATURATION)
    {
        // Map 0..MAX_SATURATION_DB → k drive for tanh saturator
        // k = 0 → linear,  k = ~6 → strong soft clip
        m_saturationK = (newValue / MAX_SATURATION_DB) * 6.0f;
    }

    updateDerivedParams();
}

void AlphaTapeLoopAudioProcessor::updateDerivedParams() noexcept
{
    if (m_sampleRate <= 0.0) return;

    // LFO rates in radians/sample for oscillator tick()
    m_wowRateSamples = juce::MathConstants<float>::twoPi
        * m_wowRateHz / static_cast<float> (m_sampleRate);
    m_flutterRateSamples = juce::MathConstants<float>::twoPi
        * m_flutterRateHz / static_cast<float> (m_sampleRate);
}

//==============================================================================
void AlphaTapeLoopAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    m_sampleRate = sampleRate;

    const int maxDelaySamples = static_cast<int> (
        std::ceil(static_cast<double> (MAX_DELAY_MS) * 0.001 * sampleRate)) + 4;

    for (int ch = 0; ch < NUM_CH; ++ch)
    {
        m_delayLine[ch].prepare(maxDelaySamples);
        m_loopLPF[ch].reset();
        m_wowLfo[ch].reset();
        m_flutterLfo[ch].reset();

        // Smoother: 50 ms ramp for delay time (avoids pitch glitch on fast moves)
        m_delaySamplesSmooth[ch].reset(sampleRate, 0.05);
        m_delaySamplesSmooth[ch].setCurrentAndTargetValue(
            *apvts.getRawParameterValue(PID_DELAY_MS) * 0.001f
            * static_cast<float> (sampleRate));
    }

    m_loopGainSmooth.reset(sampleRate, 0.01);
    m_dryWetSmooth.reset(sampleRate, 0.02);
    m_inputGainSmooth.reset(sampleRate, 0.01);
    m_outputGainSmooth.reset(sampleRate, 0.01);

    m_loopGainSmooth.setCurrentAndTargetValue(
        juce::jmin(apvts.getRawParameterValue(PID_LOOP_GAIN)->load(), MAX_LOOP_GAIN));
    m_dryWetSmooth.setCurrentAndTargetValue(
        *apvts.getRawParameterValue(PID_DRY_WET));
    m_inputGainSmooth.setCurrentAndTargetValue(
        juce::Decibels::decibelsToGain(
            apvts.getRawParameterValue(PID_INPUT_GAIN)->load()));
    m_outputGainSmooth.setCurrentAndTargetValue(
        juce::Decibels::decibelsToGain(
            apvts.getRawParameterValue(PID_OUTPUT_GAIN)->load()));

    // Seed non-smoothed params from current APVTS values
    m_wowRateHz = *apvts.getRawParameterValue(PID_WOW_RATE);
    m_wowDepthMs = *apvts.getRawParameterValue(PID_WOW_DEPTH);
    m_flutterRateHz = *apvts.getRawParameterValue(PID_FLUTTER_RATE);
    m_flutterDepthMs = *apvts.getRawParameterValue(PID_FLUTTER_DEPTH);

    const float fc = *apvts.getRawParameterValue(PID_TAPE_LPF);
    m_lpfCoeff = std::exp(-juce::MathConstants<float>::twoPi
        * fc / static_cast<float> (sampleRate));

    m_saturationK = (*apvts.getRawParameterValue(PID_SATURATION) / MAX_SATURATION_DB) * 6.0f;

    updateDerivedParams();

    juce::ignoreUnused(samplesPerBlock);
}

void AlphaTapeLoopAudioProcessor::releaseResources()
{
    for (int ch = 0; ch < NUM_CH; ++ch)
        m_delayLine[ch].reset();
}

//==============================================================================
void AlphaTapeLoopAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin(buffer.getNumChannels(), NUM_CH);

    // Update smoother targets from APVTS (non-latency-critical)
    const float targetDelaySamples =
        *apvts.getRawParameterValue(PID_DELAY_MS) * 0.001f
        * static_cast<float> (m_sampleRate);

    for (int ch = 0; ch < numChannels; ++ch)
        m_delaySamplesSmooth[ch].setTargetValue(targetDelaySamples);

    m_loopGainSmooth.setTargetValue(
        juce::jmin(apvts.getRawParameterValue(PID_LOOP_GAIN)->load(), MAX_LOOP_GAIN));
    m_dryWetSmooth.setTargetValue(
        *apvts.getRawParameterValue(PID_DRY_WET));
    m_inputGainSmooth.setTargetValue(
        juce::Decibels::decibelsToGain(
            apvts.getRawParameterValue(PID_INPUT_GAIN)->load()));
    m_outputGainSmooth.setTargetValue(
        juce::Decibels::decibelsToGain(
            apvts.getRawParameterValue(PID_OUTPUT_GAIN)->load()));

    // Cache saturation k & LPF coeff (rarely change mid-block but cheap to grab)
    const float satK = m_saturationK;
    const float lpfA = m_lpfCoeff;
    const float wowDs = m_wowRateSamples;
    const float flutDs = m_flutterRateSamples;
    const float wowDpth = m_wowDepthMs * 0.001f * static_cast<float> (m_sampleRate);
    const float fltDpth = m_flutterDepthMs * 0.001f * static_cast<float> (m_sampleRate);

    // Sample loop
    for (int n = 0; n < numSamples; ++n)
    {
        // Shared per-sample smoothed values (gain, wet)
        const float inputGain = m_inputGainSmooth.getNextValue();
        const float outputGain = m_outputGainSmooth.getNextValue();
        const float loopGain = m_loopGainSmooth.getNextValue();
        const float dryWet = m_dryWetSmooth.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& dl = m_delayLine[ch];
            auto& lpf = m_loopLPF[ch];
            auto& wLfo = m_wowLfo[ch];
            auto& fLfo = m_flutterLfo[ch];

            float* data = buffer.getWritePointer(ch);

            // --- Input gain ---
            const float xn = data[n] * inputGain;

            // --- Modulated delay time (wow + flutter) ---
            const float baseSamples = m_delaySamplesSmooth[ch].getNextValue();
            const float wowMod = wLfo.tick(wowDs) * wowDpth;
            const float fltMod = fLfo.tick(flutDs) * fltDpth;
            const float delaySamples = juce::jmax(1.0f, baseSamples + wowMod + fltMod);

            // --- Read from delay (feedback path: y[n - D]) ---
            const float delayed = dl.read(delaySamples);

            // --- Recursive feedback sum: x[n] + g · y[n-D] ---
            const float loopIn = xn + loopGain * delayed;

            // --- Tape saturation (soft clip inside loop) ---
            const float saturated = tanhSaturate(loopIn, satK);

            // --- Tape HF loss: one-pole LP inside the loop ---
            const float loopOut = lpf.process(saturated, lpfA);

            // --- Write back into delay line ---
            dl.write(loopOut);

            // --- Dry / wet crossfade ---
            const float yn = (1.0f - dryWet) * xn + dryWet * loopOut;

            // --- Output gain ---
            data[n] = yn * outputGain;
        }
    }
}

//==============================================================================
const juce::String AlphaTapeLoopAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

double AlphaTapeLoopAudioProcessor::getTailLengthSeconds() const
{
    // Worst case: max delay × enough repeats to decay to −60 dB at min gain
    // For UI purposes just return max delay + some tail
    return static_cast<double> (MAX_DELAY_MS) * 0.001 * 10.0;
}

int AlphaTapeLoopAudioProcessor::getNumPrograms() { return 1; }
int AlphaTapeLoopAudioProcessor::getCurrentProgram() { return 0; }
void AlphaTapeLoopAudioProcessor::setCurrentProgram(int) {}
const juce::String AlphaTapeLoopAudioProcessor::getProgramName(int) { return {}; }
void AlphaTapeLoopAudioProcessor::changeProgramName(int, const juce::String&) {}

//==============================================================================
void AlphaTapeLoopAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void AlphaTapeLoopAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState.get() != nullptr)
        if (xmlState->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AlphaTapeLoopAudioProcessor();
}

//==============================================================================
juce::AudioProcessorEditor* AlphaTapeLoopAudioProcessor::createEditor()
{
    // Return a new instance of our editor, passing a reference to this processor
    return new AlphaTapeLoopAudioProcessorEditor(*this);
}

bool AlphaTapeLoopAudioProcessor::hasEditor() const
{
    // Return true because we definitely have an editor!
    return true;
}