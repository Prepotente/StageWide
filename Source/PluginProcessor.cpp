#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float kCarveCentreHz = 2200.0f;
    constexpr float kCarveQ        = 0.6f;
    constexpr float kCarveMaxDb    = 8.0f;   // maximum dip at 100 % "Dialogue Space"

    // Decorrelator: a cascade of first-order all-passes. Its output has the same
    // spectrum as the mid signal but a frequency-dependent phase shift, so it is
    // largely uncorrelated with it - ideal material to inject into the side.
    constexpr float kApCoef[4] = { 0.92f, 0.70f, -0.55f, -0.85f };

    constexpr float kSurroundMaxHeadphone = 0.80f;
    constexpr float kSurroundMaxSpeaker   = 0.50f;
}

//==============================================================================
void StageWideProcessor::Biquad::setPeak (double sampleRate, double freq, double q, double gainDb)
{
    const double A     = std::pow (10.0, gainDb / 40.0);
    const double w0    = juce::MathConstants<double>::twoPi * freq / sampleRate;
    const double alpha = std::sin (w0) / (2.0 * q);
    const double cw    = std::cos (w0);

    const double a0 = 1.0 + alpha / A;
    b0 = (float) ((1.0 + alpha * A) / a0);
    b1 = (float) ((-2.0 * cw) / a0);
    b2 = (float) ((1.0 - alpha * A) / a0);
    a1 = (float) ((-2.0 * cw) / a0);
    a2 = (float) ((1.0 - alpha / A) / a0);
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout StageWideProcessor::createLayout()
{
    using APF  = juce::AudioParameterFloat;
    using APB  = juce::AudioParameterBool;
    using Attr = juce::AudioParameterFloatAttributes;
    using PID  = juce::ParameterID;

    auto dbText  = [] (float v, int) { return juce::String (v, 1) + " dB"; };
    auto pctText = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };
    auto hzText  = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " Hz"; };
    auto parse   = [] (const juce::String& t) { return t.getFloatValue(); };

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<APF> (PID { "inGain", 1 }, "Input Gain",
                                       juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction (dbText).withValueFromStringFunction (parse)));

    layout.add (std::make_unique<APF> (PID { "outGain", 1 }, "Output Gain",
                                       juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction (dbText).withValueFromStringFunction (parse)));

    layout.add (std::make_unique<APF> (PID { "width", 1 }, "Width",
                                       juce::NormalisableRange<float> (0.0f, 200.0f, 1.0f), 130.0f,
                                       Attr().withStringFromValueFunction (pctText).withValueFromStringFunction (parse)));

    juce::NormalisableRange<float> freqRange (40.0f, 1000.0f, 1.0f);
    freqRange.setSkewForCentre (240.0f);
    layout.add (std::make_unique<APF> (PID { "bassFreq", 1 }, "Bass Mono Frequency", freqRange, 210.0f,
                                       Attr().withStringFromValueFunction (hzText).withValueFromStringFunction (parse)));

    layout.add (std::make_unique<APB> (PID { "safeBass", 1 }, "Bass Protection", true));

    layout.add (std::make_unique<APF> (PID { "surround", 1 }, "Surround",
                                       juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 30.0f,
                                       Attr().withStringFromValueFunction (pctText).withValueFromStringFunction (parse)));

    layout.add (std::make_unique<APF> (PID { "dialogue", 1 }, "Dialogue Space",
                                       juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
                                       Attr().withStringFromValueFunction (pctText).withValueFromStringFunction (parse)));

    layout.add (std::make_unique<APB> (PID { "headphone", 1 }, "Headphone Mode", true));
    layout.add (std::make_unique<APB> (PID { "monoCheck", 1 }, "Mono Check", false));
    layout.add (std::make_unique<APB> (PID { "bypass", 1 }, "Bypass", false));

    return layout;
}

//==============================================================================
StageWideProcessor::StageWideProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pIn        = apvts.getRawParameterValue ("inGain");
    pOut       = apvts.getRawParameterValue ("outGain");
    pWidth     = apvts.getRawParameterValue ("width");
    pFreq      = apvts.getRawParameterValue ("bassFreq");
    pSafeBass  = apvts.getRawParameterValue ("safeBass");
    pSurround  = apvts.getRawParameterValue ("surround");
    pDialogue  = apvts.getRawParameterValue ("dialogue");
    pHeadphone = apvts.getRawParameterValue ("headphone");
    pMonoCheck = apvts.getRawParameterValue ("monoCheck");
    pBypass    = apvts.getRawParameterValue ("bypass");

    for (size_t i = 0; i < ap.size(); ++i)
        ap[i].a = kApCoef[i];
}

bool StageWideProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

//==============================================================================
void StageWideProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), 2 };
    xover.prepare (spec);
    xover.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    xover.reset();

    lastFc = -1.0f;
    lastCarveDb = 1000.0f;

    for (auto& a : ap) a.reset();
    carve.reset();

    const double ramp = 0.03;
    auto init = [&] (Lin& s, float v) { s.reset (sampleRate, ramp); s.setCurrentAndTargetValue (v); };

    init (inGain,     juce::Decibels::decibelsToGain (pIn->load()));
    init (outGain,    juce::Decibels::decibelsToGain (pOut->load()));
    init (widthSm,    pWidth->load() * 0.01f);
    init (surroundSm, 0.0f);
    init (dialogueSm, pDialogue->load() * 0.01f);
    init (lowMonoSm,  pSafeBass->load() > 0.5f ? 1.0f : 0.0f);
    init (monoSm,     pMonoCheck->load() > 0.5f ? 1.0f : 0.0f);
    init (bypassSm,   pBypass->load() > 0.5f ? 1.0f : 0.0f);

    {
        const bool hp = pHeadphone->load() > 0.5f;
        surroundSm.setCurrentAndTargetValue (pSurround->load() * 0.01f * (hp ? kSurroundMaxHeadphone : kSurroundMaxSpeaker));
    }

    freqSm.reset (sampleRate, 0.05);
    freqSm.setCurrentAndTargetValue (pFreq->load());

    corrSmoothed = 1.0f;
}

//==============================================================================
void StageWideProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    //== parameters -> smoothers ===============================================
    inGain.setTargetValue  (juce::Decibels::decibelsToGain (pIn->load()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    widthSm.setTargetValue (pWidth->load() * 0.01f);

    const bool headphone = pHeadphone->load() > 0.5f;
    surroundSm.setTargetValue (pSurround->load() * 0.01f * (headphone ? kSurroundMaxHeadphone : kSurroundMaxSpeaker));

    dialogueSm.setTargetValue (pDialogue->load() * 0.01f);
    lowMonoSm.setTargetValue  (pSafeBass->load()  > 0.5f ? 1.0f : 0.0f);
    monoSm.setTargetValue     (pMonoCheck->load() > 0.5f ? 1.0f : 0.0f);
    bypassSm.setTargetValue   (pBypass->load()    > 0.5f ? 1.0f : 0.0f);

    freqSm.setTargetValue (juce::jlimit (20.0f, 1000.0f, pFreq->load()));
    const float fc = freqSm.skip (n);
    if (std::abs (fc - lastFc) > 0.01f)
    {
        xover.setCutoffFrequency (fc);
        lastFc = fc;
    }

    const float carveDb = -kCarveMaxDb * dialogueSm.getCurrentValue();
    if (std::abs (carveDb - lastCarveDb) > 0.01f)
    {
        carve.setPeak (sr, kCarveCentreHz, kCarveQ, carveDb);
        lastCarveDb = carveDb;
    }

    //== per-sample processing =================================================
    float inPkL = 0.0f, inPkR = 0.0f, outPkL = 0.0f, outPkR = 0.0f;
    double sumLR = 0.0, sumLL = 0.0, sumRR = 0.0;
    int sp = scopePos.load (std::memory_order_relaxed);

    for (int i = 0; i < n; ++i)
    {
        const float dryL = L[i];
        const float dryR = R[i];

        inPkL = juce::jmax (inPkL, std::abs (dryL));
        inPkR = juce::jmax (inPkR, std::abs (dryR));

        const float ig = inGain.getNextValue();
        const float xl = dryL * ig;
        const float xr = dryR * ig;

        // 1. crossover
        float lowL, highL, lowR, highR;
        xover.processSample (0, xl, lowL, highL);
        xover.processSample (1, xr, lowR, highR);

        // 2. safe bass: fold the low band to mono
        const float lm     = lowMonoSm.getNextValue();
        const float lowMid = 0.5f * (lowL + lowR);
        lowL += lm * (lowMid - lowL);
        lowR += lm * (lowMid - lowR);

        // 3. mid / side on the high band
        float mid  = 0.5f * (highL + highR);
        float side = 0.5f * (highL - highR);

        // 4. surround: add a decorrelated copy of the mid to the side. Because it
        //    only touches the side, (L + R) / 2 is unchanged - mono-safe by design.
        float dec = mid;
        for (auto& a : ap) dec = a.process (dec);
        side += surroundSm.getNextValue() * dec;

        //    width on the side, dialogue-space dip on the mid
        side *= widthSm.getNextValue();
        mid   = carve.process (mid);
        highL = mid + side;
        highR = mid - side;

        // 5. recombine
        const float og = outGain.getNextValue();
        float yl = (lowL + highL) * og;
        float yr = (lowR + highR) * og;

        // 6. mono check
        const float ms   = monoSm.getNextValue();
        const float mono = 0.5f * (yl + yr);
        yl += ms * (mono - yl);
        yr += ms * (mono - yr);

        // 7. bypass (click-free crossfade to the untouched input)
        const float bp = bypassSm.getNextValue();
        yl += bp * (dryL - yl);
        yr += bp * (dryR - yr);

        L[i] = yl;
        R[i] = yr;

        outPkL = juce::jmax (outPkL, std::abs (yl));
        outPkR = juce::jmax (outPkR, std::abs (yr));
        sumLR += (double) yl * yr;
        sumLL += (double) yl * yl;
        sumRR += (double) yr * yr;

        scopeL[(size_t) sp] = yl;
        scopeR[(size_t) sp] = yr;
        sp = (sp + 1) & (scopeSize - 1);
    }

    scopePos.store (sp, std::memory_order_release);

    //== metering ==============================================================
    const float decay = std::exp (-(float) n / (float) (sr * 0.25));
    inPeakL.store  (juce::jmax (inPkL,  inPeakL.load()  * decay));
    inPeakR.store  (juce::jmax (inPkR,  inPeakR.load()  * decay));
    outPeakL.store (juce::jmax (outPkL, outPeakL.load() * decay));
    outPeakR.store (juce::jmax (outPkR, outPeakR.load() * decay));

    const double denom = std::sqrt (sumLL * sumRR);
    if (denom > 1.0e-9)
    {
        const float c = (float) juce::jlimit (-1.0, 1.0, sumLR / denom);
        const float coef = 1.0f - std::exp (-(float) n / (float) (sr * 0.15));
        corrSmoothed += (c - corrSmoothed) * coef;
        correlation.store (corrSmoothed);
    }
}

//==============================================================================
juce::AudioProcessorEditor* StageWideProcessor::createEditor()
{
    return new StageWideEditor (*this);
}

void StageWideProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void StageWideProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StageWideProcessor();
}
