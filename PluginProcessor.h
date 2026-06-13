#pragma once

#include <JuceHeader.h>

//==============================================================================
// AlphaTapeLoop — Feed-Forward / Controlled Recursive Tape Echo Emulator
//
// DSP model:
//   y[n] = dry·x[n] + wet·( LPF( Sat( x[n] + g · y[n-D(n)] ) ) )
//
// where D(n) is modulated by wow/flutter, g is loop gain (< 1),
// and Sat() is a tanh soft-clipper replicating tape saturation.
//
// Stability is guaranteed by clamping g strictly below 1.0 and by
// applying a one-pole LPF inside the loop (HF energy burns off on
// each pass, exactly as oxide coats it).
//==============================================================================

class AlphaTapeLoopAudioProcessor : public juce::AudioProcessor,
    public juce::AudioProcessorValueTreeState::Listener
{
public:
    AlphaTapeLoopAudioProcessor();
    ~AlphaTapeLoopAudioProcessor() override;

    //==========================================================================
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void parameterChanged(const juce::String& parameterID, float newValue) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;

    // Parameter IDs — used by both processor and editor
    static const juce::String PID_DELAY_MS;
    static const juce::String PID_LOOP_GAIN;
    static const juce::String PID_TAPE_LPF;
    static const juce::String PID_SATURATION;
    static const juce::String PID_WOW_RATE;
    static const juce::String PID_WOW_DEPTH;
    static const juce::String PID_FLUTTER_RATE;
    static const juce::String PID_FLUTTER_DEPTH;
    static const juce::String PID_DRY_WET;
    static const juce::String PID_INPUT_GAIN;
    static const juce::String PID_OUTPUT_GAIN;

private:
    //==========================================================================
    // APVTS layout builder
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    //==========================================================================
    // One-pole LPF state per channel (inside the loop)
    // H(z) = (1-a) / (1 - a·z⁻¹),  a derived from cutoff
    struct OnePoleLP
    {
        float z1 = 0.0f;   // single state sample

        float process(float x, float a) noexcept
        {
            z1 = (1.0f - a) * x + a * z1;
            return z1;
        }

        void reset() noexcept { z1 = 0.0f; }
    };

    //==========================================================================
    // Per-channel delay line
    struct DelayLine
    {
        juce::AudioBuffer<float> buffer;
        int writePos = 0;

        void prepare(int maxDelaySamples)
        {
            buffer.setSize(1, maxDelaySamples + 1, false, true, false);
            writePos = 0;
        }

        void reset()
        {
            buffer.clear();
            writePos = 0;
        }

        void write(float sample) noexcept
        {
            buffer.setSample(0, writePos, sample);
            if (++writePos >= buffer.getNumSamples())
                writePos = 0;
        }

        // Linearly-interpolated read at fractional delay
        float read(float delaySamples) const noexcept
        {
            const int totalSamples = buffer.getNumSamples();
            const float readPosF = static_cast<float> (writePos) - delaySamples - 1.0f;
            const float wrapped = readPosF - static_cast<float> (totalSamples)
                * std::floor(readPosF / static_cast<float> (totalSamples));

            const int   idx0 = static_cast<int> (wrapped) % totalSamples;
            const int   idx1 = (idx0 + 1) % totalSamples;
            const float frac = wrapped - static_cast<float> (idx0);

            return buffer.getSample(0, idx0) * (1.0f - frac)
                + buffer.getSample(0, idx1) * frac;
        }
    };

    //==========================================================================
    // LFO for wow / flutter modulation
    struct Lfo
    {
        float phase = 0.0f;

        float tick(float rateSamples) noexcept
        {
            phase += rateSamples;
            if (phase >= juce::MathConstants<float>::twoPi)
                phase -= juce::MathConstants<float>::twoPi;
            return std::sin(phase);
        }

        void reset() noexcept { phase = 0.0f; }
    };

    //==========================================================================
    static constexpr int   MAX_DELAY_MS = 2000;
    static constexpr float MAX_SATURATION_DB = 18.0f;

    double                       m_sampleRate = 44100.0;

    // Per-stereo-channel resources (index 0 = L, 1 = R)
    static constexpr int NUM_CH = 2;
    DelayLine   m_delayLine[NUM_CH];
    OnePoleLP   m_loopLPF[NUM_CH];
    Lfo         m_wowLfo[NUM_CH];
    Lfo         m_flutterLfo[NUM_CH];

    // Smoothed parameter values to avoid zipper noise
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> m_delaySamplesSmooth[NUM_CH];
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> m_loopGainSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> m_dryWetSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> m_inputGainSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> m_outputGainSmooth;

    // Non-smoothed (set at block boundary is fine for these)
    float m_lpfCoeff = 0.3f;   // a in one-pole, derived from tape LPF cutoff
    float m_saturationK = 1.0f;   // drive amount fed into tanh
    float m_wowRateHz = 0.5f;
    float m_wowDepthMs = 2.0f;
    float m_flutterRateHz = 8.0f;
    float m_flutterDepthMs = 0.3f;

    // Derived each prepare/sample-rate change
    float m_wowRateSamples = 0.0f;
    float m_flutterRateSamples = 0.0f;

    // Safety clamp for loop gain — no matter what user does, NEVER exceed this
    static constexpr float MAX_LOOP_GAIN = 0.97f;

    // tanh soft clipper — tape saturation model
    // Uses the standard DSP tanh drive: Sat(x) = tanh(k·x) / tanh(k)
    // For small k this is nearly linear; large k → hard clip.
    static float tanhSaturate(float x, float k) noexcept
    {
        if (k < 0.01f) return x;
        return std::tanh(k * x) / std::tanh(k);
    }

    void updateDerivedParams() noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AlphaTapeLoopAudioProcessor)
};