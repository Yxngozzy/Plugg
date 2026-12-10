#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

    void addOn (Layout& l, const char* id, const char* name)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, true));
    }

    void addC (Layout& l, const char* id, const char* name, juce::StringArray items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    }

    const float hpfF[] = { 0.f, 50.f, 80.f, 160.f, 300.f };
    const float lowF[] = { 35.f, 60.f, 110.f, 220.f };
    const float midF[] = { 360.f, 700.f, 1600.f, 3200.f, 4800.f, 7200.f };

    inline float asymSat (float x, float k, float b)
    {
        const float t = std::tanh (k * b);
        return (std::tanh (k * (x + b)) - t) / (k * (1.0f - t * t));
    }

    void addF (Layout& l, const char* id, const char* name, float lo, float hi, float def,
               float skew = 1.0f, const char* unit = "")
    {
        juce::NormalisableRange<float> r (lo, hi);
        r.skew = skew;
        l.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, r, def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout StackFXProcessor::createLayout()
{
    Layout l;

    addOn (l, "cleanOn", "Clean On");
    addF (l, "gateThresh", "Gate Threshold", -90.f, -20.f, -90.f, 1.f, "dB");
    addF (l, "deessFreq", "De-Ess Freq", 3000.f, 12000.f, 7000.f, 0.5f, "Hz");
    addF (l, "deessAmt", "De-Ess Amount", 0.f, 1.f, 0.f);

    addOn (l, "eqOn", "Preamp/EQ On");
    addF (l, "preGain", "Preamp Drive", 0.f, 30.f, 0.f, 1.f, "dB");
    addC (l, "hpf", "High Pass", { "Off", "50 Hz", "80 Hz", "160 Hz", "300 Hz" }, 0);
    addC (l, "eqLowFreq", "Low Freq", { "35 Hz", "60 Hz", "110 Hz", "220 Hz" }, 1);
    addF (l, "eqLow", "Low Gain", -16.f, 16.f, 0.f, 1.f, "dB");
    addC (l, "eqMidFreq", "Mid Freq", { "360 Hz", "700 Hz", "1.6 kHz", "3.2 kHz", "4.8 kHz", "7.2 kHz" }, 2);
    addF (l, "eqMid", "Mid Gain", -18.f, 18.f, 0.f, 1.f, "dB");
    addF (l, "eqHigh", "High 12k", -16.f, 16.f, 0.f, 1.f, "dB");

    addOn (l, "compOn", "Comp On");
    addF (l, "compInput", "Comp Input", 0.f, 30.f, 0.f, 1.f, "dB");
    addF (l, "compRatio", "Comp Ratio", 1.f, 20.f, 1.f, 0.5f);
    addF (l, "compAttack", "Comp Attack", 0.5f, 300.f, 20.f, 0.4f, "ms");
    addF (l, "compRelease", "Comp Release", 50.f, 5000.f, 500.f, 0.35f, "ms");
    addF (l, "compMakeup", "Comp Gain", 0.f, 24.f, 0.f, 1.f, "dB");
    addF (l, "compTube", "Comp Tube", 0.f, 1.f, 0.f);

    addOn (l, "satOn", "Saturation On");
    addF (l, "satDrive", "Sat Drive", 0.f, 1.f, 0.f);
    addF (l, "satMix", "Sat Mix", 0.f, 1.f, 1.f);

    addOn (l, "modOn", "Chorus/Width On");
    addF (l, "chorusRate", "Chorus Rate", 0.1f, 5.f, 0.8f, 0.5f, "Hz");
    addF (l, "chorusDepth", "Chorus Depth", 0.f, 1.f, 0.25f);
    addF (l, "chorusMix", "Chorus Mix", 0.f, 1.f, 0.f);
    addF (l, "width", "Stereo Width", 0.f, 2.f, 1.f);

    addOn (l, "delayOn", "Delay On");
    addF (l, "delayTime", "Delay Time", 10.f, 1000.f, 300.f, 0.5f, "ms");
    addF (l, "delayFb", "Delay Feedback", 0.f, 0.9f, 0.35f);
    addF (l, "delayMix", "Delay Mix", 0.f, 1.f, 0.f);

    addOn (l, "reverbOn", "Reverb On");
    addF (l, "reverbSize", "Reverb Size", 0.f, 1.f, 0.5f);
    addF (l, "reverbMix", "Reverb Mix", 0.f, 1.f, 0.f);

    addF (l, "outGain", "Output Gain", -24.f, 12.f, 0.f, 1.f, "dB");
    return l;
}

StackFXProcessor::StackFXProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool StackFXProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet();
}

void StackFXProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate_ = sr;
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, 2 };

    gate.prepare (spec);
    gate.setRatio (10.0f);
    gate.setAttack (1.0f);
    gate.setRelease (150.0f);

    for (auto& f : sideHP) { f.reset(); }
    deEnv = 0.0f;
    lastDeFreq = -1.0f;

    hp2.prepare (spec);
    hp1.prepare (spec);
    eqLow.prepare (spec);
    eqMid.prepare (spec);
    eqHigh.prepare (spec);
    lastHp = lastLf = lastMf = -1;
    lastLowG = lastMidG = lastHighG = 1e9f;
    updateEq();

    grDb = 0.0f;

    chorus.prepare (spec);
    chorus.setCentreDelay (7.0f);
    chorus.setFeedback (0.0f);

    delay.prepare (spec);
    delay.reset();

    reverb.prepare (spec);
    reverb.reset();

    lastOutGain = juce::Decibels::decibelsToGain (param ("outGain"));
}

void StackFXProcessor::updateEq()
{
    using C = juce::dsp::IIR::Coefficients<float>;
    const int hp = juce::jlimit (0, 4, (int) std::lround (param ("hpf")));
    const int lf = juce::jlimit (0, 3, (int) std::lround (param ("eqLowFreq")));
    const int mf = juce::jlimit (0, 5, (int) std::lround (param ("eqMidFreq")));
    const float lowG = param ("eqLow"), midG = param ("eqMid"), highG = param ("eqHigh");

    if (hp != lastHp)
    {
        const float f = hp > 0 ? hpfF[hp] : hpfF[1];
        *hp2.state = *C::makeHighPass (sampleRate_, f, 0.707f);      // 12 dB/oct
        *hp1.state = *C::makeFirstOrderHighPass (sampleRate_, f);     // +6 = 18 dB/oct
        lastHp = hp;
    }
    if (lf != lastLf || lowG != lastLowG)
    {
        *eqLow.state = *C::makeLowShelf (sampleRate_, lowF[lf], 0.6f, juce::Decibels::decibelsToGain (lowG));
        lastLf = lf; lastLowG = lowG;
    }
    if (mf != lastMf || midG != lastMidG)
    {
        *eqMid.state = *C::makePeakFilter (sampleRate_, midF[mf], 0.9f, juce::Decibels::decibelsToGain (midG));
        lastMf = mf; lastMidG = midG;
    }
    if (highG != lastHighG)
    {
        *eqHigh.state = *C::makeHighShelf (sampleRate_, 12000.0f, 0.6f, juce::Decibels::decibelsToGain (highG));
        lastHighG = highG;
    }
}

void StackFXProcessor::processOpto (juce::AudioBuffer<float>& buf)
{
    const float inDb = param ("compInput");
    const float ratio = juce::jmax (1.0f, param ("compRatio"));
    const float atkMs = param ("compAttack"), relMs = param ("compRelease");
    const float makeup = juce::Decibels::decibelsToGain (param ("compMakeup"));
    const float tube = param ("compTube");
    const bool compress = ratio > 1.05f;

    const float sr = (float) sampleRate_;
    const float atkC = std::exp (-1.0f / (0.001f * atkMs * sr));
    const float relFast = std::exp (-1.0f / (0.001f * relMs * 0.25f * sr));
    const float relSlow = std::exp (-1.0f / (0.001f * relMs * sr));
    const float thr = -18.0f, knee = 12.0f, slope = 1.0f - 1.0f / ratio;

    const float tk = 1.0f + 3.0f * tube, tb = 0.15f * tube;

    auto* l = buf.getWritePointer (0);
    auto* r = buf.getWritePointer (1);

    for (int i = 0; i < buf.getNumSamples(); ++i)
    {
        if (compress)
        {
            const float lvlDb = juce::Decibels::gainToDecibels (juce::jmax (std::abs (l[i]), std::abs (r[i])), -100.0f) + inDb;
            const float over = lvlDb - thr;
            float target = 0.0f;
            if (2.0f * over > knee)               target = slope * over;
            else if (2.0f * over >= -knee)        target = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);

            // program-dependent release: deeper compression releases slower (opto-like)
            const float depth = juce::jlimit (0.0f, 1.0f, grDb / 10.0f);
            const float coef = target > grDb ? atkC : relFast + (relSlow - relFast) * depth;
            grDb = coef * grDb + (1.0f - coef) * target;

            const float g = juce::Decibels::decibelsToGain (-grDb) * makeup;
            l[i] *= g;
            r[i] *= g;
        }
        else
        {
            grDb = 0.0f;
            l[i] *= makeup;
            r[i] *= makeup;
        }

        if (tube > 0.001f)
        {
            l[i] = asymSat (l[i], tk, tb);
            r[i] = asymSat (r[i], tk, tb);
        }
    }
}

void StackFXProcessor::processDeEsser (juce::AudioBuffer<float>& buf, float freq, float amt)
{
    if (freq != lastDeFreq)
    {
        auto c = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate_, freq, 0.707f);
        for (auto& f : sideHP) f.coefficients = c;
        lastDeFreq = freq;
    }

    const float thrDb = -40.0f * amt;
    const float atk = 1.0f - std::exp (-1.0f / (0.001f * (float) sampleRate_));
    const float rel = 1.0f - std::exp (-1.0f / (0.05f * (float) sampleRate_));

    auto* l = buf.getWritePointer (0);
    auto* r = buf.getWritePointer (1);

    for (int i = 0; i < buf.getNumSamples(); ++i)
    {
        const float sl = sideHP[0].processSample (l[i]);
        const float sr = sideHP[1].processSample (r[i]);
        const float det = juce::jmax (std::abs (sl), std::abs (sr));
        deEnv += (det > deEnv ? atk : rel) * (det - deEnv);

        const float over = juce::Decibels::gainToDecibels (deEnv, -100.0f) - thrDb;
        const float g = over > 0.0f ? juce::Decibels::decibelsToGain (-over * 0.75f) : 1.0f;

        l[i] = l[i] - sl + sl * g;
        r[i] = r[i] - sr + sr * g;
    }
}

void StackFXProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    // 1. CLEAN: gate + de-esser
    if (param ("cleanOn") > 0.5f)
    {
        const float gt = param ("gateThresh");
        if (gt > -89.0f)
        {
            gate.setThreshold (gt);
            gate.process (ctx);
        }
        const float amt = param ("deessAmt");
        if (amt > 0.001f)
            processDeEsser (buffer, param ("deessFreq"), amt);
    }

    // 2. PREAMP + CONSOLE EQ
    if (param ("eqOn") > 0.5f)
    {
        const float pg = param ("preGain");
        if (pg > 0.2f)
        {
            const float d = pg / 30.0f;
            const float k = 0.01f + d * 2.5f, b = 0.06f * d;
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* x = buffer.getWritePointer (ch);
                for (int i = 0; i < n; ++i) x[i] = asymSat (x[i], k, b);
            }
        }

        updateEq();
        if (lastHp > 0) { hp2.process (ctx); hp1.process (ctx); }
        if (lastLowG != 0.0f)  eqLow.process (ctx);
        if (lastMidG != 0.0f)  eqMid.process (ctx);
        if (lastHighG != 0.0f) eqHigh.process (ctx);
    }

    // 3. TUBE OPTO COMPRESSOR
    if (param ("compOn") > 0.5f)
        processOpto (buffer);

    // 4. SATURATION
    if (param ("satOn") > 0.5f && param ("satDrive") > 0.001f)
    {
        const float k = 0.01f + param ("satDrive") * 12.0f;
        const float norm = 1.0f / std::tanh (k);
        const float mix = param ("satMix");
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                const float wet = std::tanh (k * d[i]) * norm;
                d[i] = d[i] + (wet - d[i]) * mix;
            }
        }
    }

    // 5. CHORUS + STEREO WIDTH
    if (param ("modOn") > 0.5f)
    {
        const float cm = param ("chorusMix");
        if (cm > 0.001f)
        {
            chorus.setRate (param ("chorusRate"));
            chorus.setDepth (param ("chorusDepth"));
            chorus.setMix (cm);
            chorus.process (ctx);
        }
        const float w = param ("width");
        if (std::abs (w - 1.0f) > 0.001f)
        {
            auto* l = buffer.getWritePointer (0);
            auto* r = buffer.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]);
                const float s = 0.5f * (l[i] - r[i]) * w;
                l[i] = m + s;
                r[i] = m - s;
            }
        }
    }

    // 6. DELAY
    if (param ("delayOn") > 0.5f && param ("delayMix") > 0.001f)
    {
        const float mix = param ("delayMix");
        const float fb = param ("delayFb");
        delay.setDelay (param ("delayTime") * 0.001f * (float) sampleRate_);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                const float x = d[i];
                const float y = delay.popSample (ch);
                delay.pushSample (ch, x + y * fb);
                d[i] = x + y * mix;
            }
        }
    }

    // 7. REVERB
    if (param ("reverbOn") > 0.5f && param ("reverbMix") > 0.001f)
    {
        const float mix = param ("reverbMix");
        juce::dsp::Reverb::Parameters p;
        p.roomSize = param ("reverbSize");
        p.damping = 0.5f;
        p.wetLevel = mix * 0.4f;
        p.dryLevel = 1.0f - 0.5f * mix;
        p.width = 1.0f;
        p.freezeMode = 0.0f;
        reverb.setParameters (p);
        reverb.process (ctx);
    }

    // OUTPUT
    const float g = juce::Decibels::decibelsToGain (param ("outGain"));
    buffer.applyGainRamp (0, n, lastOutGain, g);
    lastOutGain = g;
}

juce::AudioProcessorEditor* StackFXProcessor::createEditor()
{
    return new StackFXEditor (*this);
}

void StackFXProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void StackFXProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StackFXProcessor();
}
