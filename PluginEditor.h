#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class RetroLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RetroLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

class StackFXEditor : public juce::AudioProcessorEditor
{
public:
    explicit StackFXEditor (StackFXProcessor&);
    ~StackFXEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };

    struct Section
    {
        juce::String title;
        int row = 0;
        juce::ToggleButton led;
        std::unique_ptr<ButtonAtt> att;
        std::vector<std::unique_ptr<Knob>> knobs;
        juce::Rectangle<int> area;
    };

    RetroLookAndFeel laf; // must be declared first so it is destroyed last
    std::vector<std::unique_ptr<Section>> sections;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StackFXEditor)
};
