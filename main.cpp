#include <JuceHeader.h>
#include "../Source/PluginProcessor.h"

static void setP (StackFXProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static float run (StackFXProcessor& p, float amp, float freq, int n, float* firstOut = nullptr, bool noise = false)
{
    juce::AudioBuffer<float> b (2, n);
    juce::Random rnd (1);
    for (int i = 0; i < n; ++i)
    {
        float v = noise ? (rnd.nextFloat() * 2.f - 1.f) * amp : amp * std::sin (juce::MathConstants<float>::twoPi * freq * (float) i / 48000.f);
        b.setSample (0, i, v); b.setSample (1, i, v);
    }
    juce::MidiBuffer m;
    p.processBlock (b, m);
    if (firstOut) *firstOut = b.getSample (0, 0);
    float pk = 0.f;
    for (int i = n / 2; i < n; ++i)
    {
        auto v = b.getSample (0, i);
        if (! std::isfinite (v)) return -1.f;
        pk = juce::jmax (pk, std::abs (v));
    }
    return pk;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    int fails = 0;
    auto check = [&] (bool ok, const char* msg) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", msg); if (! ok) ++fails; };

    {   // defaults are transparent + zero latency
        StackFXProcessor p; p.prepareToPlay (48000, 4800);
        float first = 0.f; auto pk = run (p, 0.5f, 440.f, 4800, &first);
        check (std::abs (pk - 0.5f) < 0.01f, "defaults: unity gain");
        check (p.getLatencySamples() == 0, "reports 0 latency");
        juce::AudioBuffer<float> b (2, 64); b.clear(); b.setSample (0, 0, 1.f); b.setSample (1, 0, 1.f);
        juce::MidiBuffer m; p.processBlock (b, m);
        check (std::abs (b.getSample (0, 0) - 1.f) < 1e-3f, "impulse appears at sample 0 (no delay)");
    }
    {   // compressor reduces level, tube/preamp/eq finite
        StackFXProcessor p; p.prepareToPlay (48000, 9600);
        setP (p, "compRatio", 6.f); setP (p, "compInput", 15.f); setP (p, "compAttack", 2.f);
        auto pk = run (p, 0.8f, 440.f, 9600);
        std::printf ("     comp peak 0.8 -> %.3f\n", pk);
        check (pk > 0.f && pk < 0.6f, "opto comp reduces a loud signal");
    }
    {
        StackFXProcessor p; p.prepareToPlay (44100, 9600);
        setP (p, "preGain", 30.f); setP (p, "hpf", 3.f); setP (p, "eqLowFreq", 2.f); setP (p, "eqLow", 16.f);
        setP (p, "eqMidFreq", 5.f); setP (p, "eqMid", -18.f); setP (p, "eqHigh", 16.f);
        setP (p, "compRatio", 20.f); setP (p, "compInput", 30.f); setP (p, "compTube", 1.f); setP (p, "compMakeup", 24.f);
        setP (p, "deessAmt", 1.f); setP (p, "gateThresh", -40.f);
        setP (p, "satDrive", 1.f); setP (p, "chorusMix", 1.f); setP (p, "width", 2.f);
        setP (p, "delayMix", 1.f); setP (p, "reverbMix", 1.f);
        auto pk = run (p, 0.9f, 3000.f, 9600, nullptr, true);
        std::printf ("     everything maxed peak = %.3f\n", pk);
        check (pk >= 0.f && pk < 50.f, "everything maxed: finite and bounded");
    }
    {
        StackFXProcessor p; p.prepareToPlay (48000, 9600);
        setP (p, "eqMidFreq", 2.f); setP (p, "eqMid", 12.f);
        auto pk = run (p, 0.1f, 1600.f, 9600);
        std::printf ("     +12 dB mid @1.6k: 0.1 -> %.3f (expect ~0.4)\n", pk);
        check (pk > 0.3f && pk < 0.5f, "mid boost does what it says");
        StackFXProcessor q; q.prepareToPlay (48000, 9600);
        setP (q, "hpf", 4.f);
        auto lo = run (q, 0.5f, 60.f, 9600);
        std::printf ("     300 Hz high-pass: 60 Hz 0.5 -> %.4f\n", lo);
        check (lo < 0.05f, "high-pass removes low rumble");
    }
    std::printf ("%d failure(s)\n", fails);
    return fails;
}
