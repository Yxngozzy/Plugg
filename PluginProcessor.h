#pragma once
#include <JuceHeader.h>

class StackFXProcessor : public juce::AudioProcessor
{
public:
    StackFXProcessor();
    ~StackFXProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "StackFX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

private:
    using Filt = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                                juce::dsp::IIR::Coefficients<float>>;

    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void updateEq();
    void processDeEsser (juce::AudioBuffer<float>&, float freq, float amount);
    void processOpto (juce::AudioBuffer<float>&);

    double sampleRate_ = 44100.0;

    // 1. clean
    juce::dsp::NoiseGate<float> gate;
    juce::dsp::IIR::Filter<float> sideHP[2];
    float deEnv = 0.0f, lastDeFreq = -1.0f;

    // 2. eq
    Filt hp2, hp1, eqLow, eqMid, eqHigh;
    int lastHp = -1, lastLf = -1, lastMf = -1;
    float lastLowG = 1e9f, lastMidG = 1e9f, lastHighG = 1e9f;

    // 3. tube opto compressor (zero lookahead = zero latency)
    float grDb = 0.0f;

    // 5. chorus + width
    juce::dsp::Chorus<float> chorus;

    // 6. delay
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delay { 192001 };

    // 7. reverb
    juce::dsp::Reverb reverb;

    float lastOutGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StackFXProcessor)
};
