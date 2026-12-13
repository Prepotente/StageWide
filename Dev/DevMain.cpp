// Developer tool (not part of the plugin): numerically checks the DSP and
// renders a PNG of the editor so the GUI can be reviewed without a DAW.
//
//   StageWideDev tests
//   StageWideDev shot  out.png
#include <cmath>
#include <cstdio>
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

static constexpr double kSr = 48000.0;
static constexpr int kBlock = 512;

static void setParam (StageWideProcessor& p, const char* id, float plain)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
}

static void defaults (StageWideProcessor& p)
{
    setParam (p, "inGain", 0);   setParam (p, "outGain", 0);
    setParam (p, "width", 100);  setParam (p, "bassFreq", 210);
    setParam (p, "safeBass", 0); setParam (p, "surround", 0);
    setParam (p, "dialogue", 0); setParam (p, "headphone", 1);
    setParam (p, "monoCheck", 0); setParam (p, "bypass", 0);
}

using Gen = std::function<void (int n, float& l, float& r)>;

struct Result { double rmsInL, rmsInR, rmsInM, rmsInS, rmsOutL, rmsOutR, rmsOutM, rmsOutS, corr; };

// run `seconds` of audio through p; measure the last half
static Result run (StageWideProcessor& p, double seconds, const Gen& gen)
{
    p.prepareToPlay (kSr, kBlock);
    juce::AudioBuffer<float> buf (2, kBlock);
    juce::MidiBuffer midi;
    const int total = (int) (seconds * kSr);
    const int measureFrom = total / 2;

    double iL = 0, iR = 0, iM = 0, iS = 0, oL = 0, oR = 0, oM = 0, oS = 0, lr = 0;
    int cnt = 0, n = 0;

    while (n < total)
    {
        const int len = juce::jmin (kBlock, total - n);
        buf.setSize (2, len, false, false, true);
        std::vector<float> inL ((size_t) len), inR ((size_t) len);
        for (int i = 0; i < len; ++i)
        {
            float l, r; gen (n + i, l, r);
            inL[(size_t) i] = l; inR[(size_t) i] = r;
            buf.setSample (0, i, l); buf.setSample (1, i, r);
        }
        p.processBlock (buf, midi);
        for (int i = 0; i < len; ++i)
        {
            if (n + i < measureFrom) continue;
            const double l = inL[(size_t) i], r = inR[(size_t) i];
            const double ol = buf.getSample (0, i), orr = buf.getSample (1, i);
            iL += l * l; iR += r * r; iM += std::pow (0.5 * (l + r), 2); iS += std::pow (0.5 * (l - r), 2);
            oL += ol * ol; oR += orr * orr; oM += std::pow (0.5 * (ol + orr), 2); oS += std::pow (0.5 * (ol - orr), 2);
            lr += ol * orr; ++cnt;
        }
        n += len;
    }
    auto rms = [cnt] (double v) { return std::sqrt (v / cnt); };
    return { rms (iL), rms (iR), rms (iM), rms (iS), rms (oL), rms (oR), rms (oM), rms (oS),
             lr / std::sqrt (std::max (1e-20, oL * oR)) };
}

static double db (double x) { return 20.0 * std::log10 (std::max (1e-12, x)); }

static Gen sine (double f, double gl, double gr)
{
    return [=] (int n, float& l, float& r)
    {
        const double s = std::sin (juce::MathConstants<double>::twoPi * f * n / kSr);
        l = (float) (gl * s); r = (float) (gr * s);
    };
}

static int failures = 0;
static void check (bool ok, const char* what, double value)
{
    std::printf ("  [%s] %-58s %8.2f\n", ok ? " ok " : "FAIL", what, value);
    if (! ok) ++failures;
}

static void runTests()
{
    StageWideProcessor p;

    std::printf ("1) crossover is magnitude-flat when everything else is neutral\n");
    for (double f : { 40.0, 80.0, 150.0, 210.0, 300.0, 600.0, 1500.0, 5000.0, 12000.0 })
    {
        defaults (p);
        auto r = run (p, 1.0, sine (f, 0.5, 0.5));
        char name[96]; std::snprintf (name, sizeof name, "gain @ %.0f Hz (dB, expect 0)", f);
        check (std::abs (db (r.rmsOutL / r.rmsInL)) < 0.15, name, db (r.rmsOutL / r.rmsInL));
    }

    std::printf ("2) bass below the crossover stays mono, however wide you go\n");
    for (double f : { 40.0, 60.0, 90.0 })
    {
        defaults (p);
        setParam (p, "safeBass", 1); setParam (p, "width", 200);
        auto r = run (p, 1.5, sine (f, 0.5, -0.5));      // pure side signal
        char name[96]; std::snprintf (name, sizeof name, "side @ %.0f Hz, width 200 (dB re input, want < -20)", f);
        check (db (r.rmsOutS / r.rmsInS) < -20.0, name, db (r.rmsOutS / r.rmsInS));
    }

    std::printf ("3) with Safe Bass off the bass is left alone\n");
    {
        defaults (p);
        setParam (p, "safeBass", 0); setParam (p, "width", 200);
        auto r = run (p, 1.5, sine (60.0, 0.5, -0.5));
        check (std::abs (db (r.rmsOutS / r.rmsInS)) < 1.0, "side @ 60 Hz untouched (dB, expect ~0)", db (r.rmsOutS / r.rmsInS));
    }

    std::printf ("4) highs above the crossover are widened by the Width setting\n");
    for (double w : { 0.0, 50.0, 100.0, 150.0, 200.0 })
    {
        defaults (p);
        setParam (p, "safeBass", 1); setParam (p, "width", (float) w);
        auto r = run (p, 1.0, sine (3000.0, 0.8, 0.2));
        const double expected = w * 0.01;
        char name[96]; std::snprintf (name, sizeof name, "side gain @ 3 kHz, width %.0f %% (expect %.2f)", w, expected);
        check (std::abs (r.rmsOutS / r.rmsInS - expected) < 0.03, name, r.rmsOutS / r.rmsInS);
        if (w == 200.0)
            check (std::abs (r.rmsOutM / r.rmsInM - 1.0) < 0.03, "mid level unchanged when widening", r.rmsOutM / r.rmsInM);
    }

    std::printf ("5) dialogue space dips only the mid, around the speech band\n");
    {
        defaults (p); setParam (p, "dialogue", 100);
        auto r1 = run (p, 1.0, sine (2200.0, 0.5, 0.5));
        check (std::abs (db (r1.rmsOutM / r1.rmsInM) + 8.0) < 0.6, "mid @ 2.2 kHz (dB, expect -8)", db (r1.rmsOutM / r1.rmsInM));
        auto r2 = run (p, 1.0, sine (150.0, 0.5, 0.5));
        check (std::abs (db (r2.rmsOutM / r2.rmsInM)) < 0.5, "mid @ 150 Hz (dB, expect 0)", db (r2.rmsOutM / r2.rmsInM));
        auto r3 = run (p, 1.0, sine (2200.0, 0.8, -0.8));
        check (std::abs (db (r3.rmsOutS / r3.rmsInS)) < 0.3, "side @ 2.2 kHz untouched (dB, expect 0)", db (r3.rmsOutS / r3.rmsInS));
    }

    std::printf ("6) surround turns mono into wide stereo; bass stays centred\n");
    {
        juce::Random rnd (1234);
        auto noise = [&rnd] (int, float& l, float& r) { l = r = 0.25f * (rnd.nextFloat() * 2.0f - 1.0f); };
        defaults (p); setParam (p, "safeBass", 1); setParam (p, "surround", 100);
        auto r = run (p, 2.0, noise);
        check (r.rmsOutS / r.rmsOutM > 0.4, "side/mid ratio from a mono source (want > 0.4)", r.rmsOutS / r.rmsOutM);
        check (r.corr < 0.8, "L/R correlation (want < 0.8)", r.corr);
        check (std::abs (db (r.rmsOutM / r.rmsInM)) < 0.3, "mono sum unchanged (dB, want ~0)", db (r.rmsOutM / r.rmsInM));
        std::printf ("      info: headphone mode, 100%% surround: S/M %.2f, corr %.2f, mono sum %.2f dB\n",
                     r.rmsOutS / r.rmsOutM, r.corr, db (r.rmsOutM / r.rmsInM));

        setParam (p, "headphone", 0);
        auto s = run (p, 2.0, noise);
        std::printf ("      info: speaker mode,   100%% surround: S/M %.2f, corr %.2f, mono sum %.2f dB\n",
                     s.rmsOutS / s.rmsOutM, s.corr, db (s.rmsOutM / s.rmsInM));

        defaults (p); setParam (p, "safeBass", 1); setParam (p, "surround", 100);
        auto b = run (p, 1.5, sine (60.0, 0.5, 0.5));
        check (b.rmsOutS / b.rmsOutM < 0.02, "60 Hz stays centred with surround on (S/M, want < 0.02)", b.rmsOutS / b.rmsOutM);
    }

    std::printf ("7) mono check and bypass\n");
    {
        defaults (p); setParam (p, "width", 200); setParam (p, "surround", 100); setParam (p, "monoCheck", 1);
        auto r = run (p, 1.0, sine (3000.0, 0.8, 0.2));
        check (r.rmsOutS < 1.0e-4, "mono check output has no side signal", r.rmsOutS);

        defaults (p); setParam (p, "width", 200); setParam (p, "surround", 100); setParam (p, "bypass", 1);
        auto b = run (p, 1.0, sine (3000.0, 0.8, 0.2));
        check (std::abs (b.rmsOutL / b.rmsInL - 1.0) < 1.0e-3 && std::abs (b.rmsOutS / b.rmsInS - 1.0) < 1.0e-3,
               "bypass is bit-transparent (ratio, expect 1)", b.rmsOutS / b.rmsInS);
    }

    std::printf ("8) extended crossover range (up to 1 kHz)\n");
    for (double f : { 100.0, 450.0, 900.0, 2000.0 })
    {
        defaults (p); setParam (p, "bassFreq", 1000);
        auto r = run (p, 1.0, sine (f, 0.5, 0.5));
        char name[96]; std::snprintf (name, sizeof name, "flat @ %.0f Hz with crossover 1000 Hz (dB)", f);
        check (std::abs (db (r.rmsOutL / r.rmsInL)) < 0.15, name, db (r.rmsOutL / r.rmsInL));
    }
    {
        defaults (p); setParam (p, "bassFreq", 1000); setParam (p, "safeBass", 1); setParam (p, "width", 200);
        auto r = run (p, 1.5, sine (300.0, 0.5, -0.5));
        check (db (r.rmsOutS / r.rmsInS) < -20.0, "side @ 300 Hz, crossover 1 kHz (dB, want < -20)", db (r.rmsOutS / r.rmsInS));
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures, failures == 1 ? "" : "s");
}

static void renderShot (const juce::File& out)
{
    juce::ScopedJuceInitialiser_GUI gui;

    StageWideProcessor p;
    defaults (p);
    setParam (p, "width", 140); setParam (p, "surround", 35); setParam (p, "safeBass", 1);
    p.prepareToPlay (kSr, kBlock);

    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (StageWideEditor::baseWidth, StageWideEditor::baseHeight);

    juce::Random rnd (42);
    juce::AudioBuffer<float> buf (2, kBlock);
    juce::MidiBuffer midi;
    long long n = 0;

    for (int frame = 0; frame < 45; ++frame)
    {
        for (int b = 0; b < 2; ++b)
        {
            for (int i = 0; i < kBlock; ++i, ++n)
            {
                const double t = (double) n / kSr;
                const double bass = 0.30 * std::sin (juce::MathConstants<double>::twoPi * 55.0 * t);
                const double padL = 0.14 * std::sin (juce::MathConstants<double>::twoPi * 440.0 * t)
                                  + 0.07 * std::sin (juce::MathConstants<double>::twoPi * 1320.0 * t + 0.7);
                const double padR = 0.14 * std::sin (juce::MathConstants<double>::twoPi * 440.0 * t + 0.9)
                                  + 0.07 * std::sin (juce::MathConstants<double>::twoPi * 1760.0 * t);
                const float hiss = 0.04f * (rnd.nextFloat() * 2.0f - 1.0f);
                buf.setSample (0, i, (float) (bass + padL) + hiss);
                buf.setSample (1, i, (float) (bass + padR) - hiss * 0.6f);
            }
            p.processBlock (buf, midi);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }

    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    out.deleteFile();
    juce::FileOutputStream fos (out);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, fos);
    std::printf ("wrote %s (%d x %d)\n", out.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

int main (int argc, char* argv[])
{
    const juce::String mode = argc > 1 ? argv[1] : "tests";

    if (mode == "tests")
        runTests();
    else if (mode == "shot" && argc > 2)
        renderShot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    else
        std::printf ("usage: StageWideDev tests | shot out.png\n");

    return failures == 0 ? 0 : 1;
}
