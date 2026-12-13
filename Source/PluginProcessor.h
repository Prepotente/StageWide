#pragma once

#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

//==============================================================================
// StageWide - bass-safe stereo widener / pseudo-surround for music beds.
//
// Signal flow (per sample):
//   input gain
//     -> Linkwitz-Riley 24 dB/oct crossover (sums back flat)
//          LOW  band : optionally folded to mono ("Safe Bass")
//          HIGH band : mid/side. A decorrelated copy of the mid is added to the
//                        side ("Surround" - mono sum stays unchanged), then
//                        side * Width, mid * dialogue-space dip
//     -> low + high -> output gain -> optional mono check -> bypass crossfade
//==============================================================================
class StageWideProcessor : public juce::AudioProcessor
{
public:
    StageWideProcessor();
    ~StageWideProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "StageWide"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    //== metering data shared with the GUI (written on the audio thread) =======
    std::atomic<float> inPeakL { 0.0f }, inPeakR { 0.0f };
    std::atomic<float> outPeakL { 0.0f }, outPeakR { 0.0f };
    std::atomic<float> correlation { 1.0f };

    static constexpr int scopeSize = 2048;
    std::array<float, scopeSize> scopeL {}, scopeR {};
    std::atomic<int> scopePos { 0 };

private:
    //== tiny DSP helpers =====================================================
    struct AllPass1
    {
        float a = 0.0f, x1 = 0.0f, y1 = 0.0f;
        float process (float x) noexcept
        {
            const float y = a * x + x1 - a * y1;
            x1 = x;
            y1 = y;
            return y;
        }
        void reset() noexcept { x1 = y1 = 0.0f; }
    };

    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;

        void setPeak (double sampleRate, double freq, double q, double gainDb);
        float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() noexcept { z1 = z2 = 0.0f; }
    };

    juce::dsp::LinkwitzRileyFilter<float> xover;
    std::array<AllPass1, 4> ap;   // decorrelator, fed from the mid signal
    Biquad carve;

    using Lin = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;
    using Mul = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>;
    Lin inGain, outGain, widthSm, surroundSm, dialogueSm, lowMonoSm, monoSm, bypassSm;
    Mul freqSm;

    double sr = 44100.0;
    float lastFc = -1.0f;
    float lastCarveDb = 1000.0f;
    float corrSmoothed = 1.0f;

    std::atomic<float>* pIn = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pWidth = nullptr;
    std::atomic<float>* pFreq = nullptr;
    std::atomic<float>* pSafeBass = nullptr;
    std::atomic<float>* pSurround = nullptr;
    std::atomic<float>* pDialogue = nullptr;
    std::atomic<float>* pHeadphone = nullptr;
    std::atomic<float>* pMonoCheck = nullptr;
    std::atomic<float>* pBypass = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StageWideProcessor)
};
