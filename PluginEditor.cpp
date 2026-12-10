#include "PluginEditor.h"

namespace
{
    const juce::Colour cream  { 0xffe9dfc6 };
    const juce::Colour panel  { 0xffd8cca9 };
    const juce::Colour ink    { 0xff2a2118 };
    const juce::Colour accent { 0xffd9531e };
    const juce::Colour ledOn  { 0xffff3b2f };
    const juce::Colour ledOff { 0xff5a1a15 };

    juce::Font mono (float size, bool bold = true)
    {
        return juce::Font (juce::FontOptions ("Courier New", size, bold ? juce::Font::bold : juce::Font::plain));
    }
}

//==============================================================================
RetroLookAndFeel::RetroLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, ink);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, ink);
}

void RetroLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // tick marks
    g.setColour (ink);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        g.drawLine (juce::Line<float> (c.getPointOnCircumference (r, a),
                                       c.getPointOnCircumference (r * 0.86f, a)), 1.5f);
    }

    // knob body
    const float kr = r * 0.74f;
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - kr + 2.0f, c.y - kr + 3.0f, kr * 2.0f, kr * 2.0f);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a5a5a), c.x - kr, c.y - kr,
                                             juce::Colour (0xff101010), c.x + kr, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (juce::Colours::black);
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.5f);

    // pointer
    juce::Path p;
    p.addRoundedRectangle (-2.0f, -kr + 3.0f, 4.0f, kr * 0.5f, 1.5f);
    g.setColour (accent);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void RetroLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto bb = b.getLocalBounds().toFloat();
    const float d = juce::jmin (bb.getWidth(), bb.getHeight()) - 10.0f;
    const auto c = bb.getCentre();
    const bool on = b.getToggleState();

    if (on)
    {
        g.setColour (ledOn.withAlpha (0.3f));
        g.fillEllipse (c.x - d * 0.9f, c.y - d * 0.9f, d * 1.8f, d * 1.8f);
    }
    g.setColour (on ? ledOn : ledOff);
    g.fillEllipse (c.x - d * 0.5f, c.y - d * 0.5f, d, d);
    g.setColour (juce::Colours::black);
    g.drawEllipse (c.x - d * 0.5f, c.y - d * 0.5f, d, d, 1.5f);
}

//==============================================================================
StackFXEditor::StackFXEditor (StackFXProcessor& p) : juce::AudioProcessorEditor (&p)
{
    setLookAndFeel (&laf);

    struct Def { const char* title; const char* onId; int row;
                 std::vector<std::pair<const char*, const char*>> knobs; };

    const std::vector<Def> defs = {
        { "CLEAN", "cleanOn", 0, { { "gateThresh", "GATE" }, { "deessFreq", "DE-ESS HZ" }, { "deessAmt", "DE-ESS" } } },
        { "PREAMP / EQ  (CLASSIC CONSOLE)", "eqOn", 0,
          { { "preGain", "DRIVE" }, { "hpf", "HI-PASS" }, { "eqLowFreq", "LOW HZ" }, { "eqLow", "LOW" },
            { "eqMidFreq", "MID HZ" }, { "eqMid", "MID" }, { "eqHigh", "HIGH 12K" } } },

        { "TUBE OPTO COMP", "compOn", 1,
          { { "compInput", "INPUT" }, { "compRatio", "RATIO" }, { "compAttack", "ATTACK" },
            { "compRelease", "RELEASE" }, { "compMakeup", "GAIN" }, { "compTube", "TUBE" } } },
        { "SATURATE", "satOn", 1, { { "satDrive", "DRIVE" }, { "satMix", "MIX" } } },
        { "CHORUS / WIDTH", "modOn", 1, { { "chorusRate", "RATE" }, { "chorusDepth", "DEPTH" },
                                          { "chorusMix", "CHORUS" }, { "width", "WIDTH" } } },

        { "DELAY", "delayOn", 2, { { "delayTime", "TIME" }, { "delayFb", "FEEDBACK" }, { "delayMix", "MIX" } } },
        { "REVERB", "reverbOn", 2, { { "reverbSize", "SIZE" }, { "reverbMix", "MIX" } } },
        { "OUTPUT", nullptr, 2, { { "outGain", "GAIN" } } },
    };

    for (auto& d : defs)
    {
        auto s = std::make_unique<Section>();
        s->title = d.title;
        s->row = d.row;

        if (d.onId != nullptr)
        {
            s->led.setClickingTogglesState (true);
            addAndMakeVisible (s->led);
            s->att = std::make_unique<ButtonAtt> (p.apvts, d.onId, s->led);
        }

        for (auto& k : d.knobs)
        {
            auto knob = std::make_unique<Knob>();
            knob->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            knob->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
            knob->att = std::make_unique<SliderAtt> (p.apvts, k.first, knob->slider);
            knob->label.setText (k.second, juce::dontSendNotification);
            knob->label.setJustificationType (juce::Justification::centred);
            knob->label.setFont (mono (12.0f));
            addAndMakeVisible (knob->slider);
            addAndMakeVisible (knob->label);
            s->knobs.push_back (std::move (knob));
        }
        sections.push_back (std::move (s));
    }

    setSize (980, 700);
}

StackFXEditor::~StackFXEditor()
{
    setLookAndFeel (nullptr);
}

void StackFXEditor::paint (juce::Graphics& g)
{
    g.fillAll (cream);

    g.setColour (ink);
    g.setFont (mono (30.0f));
    g.drawText ("STACKFX", 20, 12, 320, 40, juce::Justification::centredLeft);
    g.setFont (mono (12.0f, false));
    g.drawText ("MULTI-EFFECT CHANNEL STRIP", getWidth() - 340, 12, 320, 40, juce::Justification::centredRight);

    for (auto& s : sections)
    {
        auto r = s->area.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (ink);
        g.drawRoundedRectangle (r, 6.0f, 2.0f);

        // screws
        const float in = 9.0f;
        const juce::Point<float> pts[] = { { r.getX() + in, r.getY() + in }, { r.getRight() - in, r.getY() + in },
                                           { r.getX() + in, r.getBottom() - in }, { r.getRight() - in, r.getBottom() - in } };
        for (auto& pt : pts)
        {
            g.setColour (juce::Colour (0xff9a9078));
            g.fillEllipse (pt.x - 3.5f, pt.y - 3.5f, 7.0f, 7.0f);
            g.setColour (ink);
            g.drawEllipse (pt.x - 3.5f, pt.y - 3.5f, 7.0f, 7.0f, 1.0f);
            g.drawLine (pt.x - 2.5f, pt.y + 1.0f, pt.x + 2.5f, pt.y - 1.0f, 1.0f);
        }

        g.setColour (ink);
        g.setFont (mono (14.0f));
        g.drawText (s->title, s->area.getX() + 22, s->area.getY() + 8, s->area.getWidth() - 60, 24,
                    juce::Justification::centredLeft);
    }
}

void StackFXEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (56);

    const int gap = 10;
    const int numRows = 3;
    const int rowH = (area.getHeight() - 12 * (numRows - 1)) / numRows;
    juce::Rectangle<int> rows[numRows];
    for (int r = 0; r < numRows; ++r)
    {
        rows[r] = r == numRows - 1 ? area : area.removeFromTop (rowH);
        if (r < numRows - 1) area.removeFromTop (12);
    }

    for (int r = 0; r < numRows; ++r)
    {
        std::vector<Section*> secs;
        float totalWeight = 0.0f;
        for (auto& s : sections)
            if (s->row == r) { secs.push_back (s.get()); totalWeight += (float) s->knobs.size() + 0.6f; }

        const float avail = (float) (rows[r].getWidth() - gap * ((int) secs.size() - 1));

        for (size_t i = 0; i < secs.size(); ++i)
        {
            auto* s = secs[i];
            const int w = (i == secs.size() - 1)
                              ? rows[r].getWidth()
                              : juce::roundToInt (avail * ((float) s->knobs.size() + 0.6f) / totalWeight);
            s->area = rows[r].removeFromLeft (w);
            if (i + 1 < secs.size()) rows[r].removeFromLeft (gap);

            auto inner = s->area.reduced (10, 8);
            auto header = inner.removeFromTop (30);
            s->led.setBounds (header.removeFromRight (28).withSizeKeepingCentre (28, 28));

            const int cellW = inner.getWidth() / (int) s->knobs.size();
            for (auto& k : s->knobs)
            {
                auto cell = inner.removeFromLeft (cellW);
                k->label.setBounds (cell.removeFromTop (16));
                k->slider.setBounds (cell);
            }
        }
    }
}
