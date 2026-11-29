// PluginEditor.h
#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class SummitTLA100AEditor : public juce::AudioProcessorEditor,
                            private juce::Timer
{
public:
    explicit SummitTLA100AEditor (SummitTLA100AProcessor& p);
    ~SummitTLA100AEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob : juce::Slider
    {
        Knob (juce::AudioProcessorValueTreeState& apvts,
              const juce::String& paramID, const juce::String& label)
            : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow),
              attachment (apvts, paramID, slider)
        {
            setName (label);
            setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff3a3f4b));
            setLookAndFeel (nullptr);
        }
        juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    };

    // GR-Anzeige im VU-Stil
    struct GrMeter : juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat();
            g.setColour (juce::Colour (0xff14161c));
            g.fillRoundedRectangle (b, 4.0f);

            const float grDb = juce::jlimit (0.0f, 24.0f, gr);
            const float h = b.getHeight() * (grDb / 24.0f);
            juce::ColourGradient grad (juce::Colour (0xffd4a017),
                                       b.getCentreX(), b.getBottom(),
                                       juce::Colour (0xffc0392b),
                                       b.getCentreX(), b.getY(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (b.removeFromBottom (h).reduced (2.0f), 3.0f);

            g.setColour (juce::Colours::white.withAlpha (0.7f));
            g.setFont (10.0f);
            g.drawText (grDb > 0.05f ? juce::String (-grDb, 1) + " dB" : "0.0",
                        b.removeFromTop (14.0f), juce::Justification::centred);
        }
        float gr = 0.0f;
    };

    SummitTLA100AProcessor& processor;
    juce::Label title { "TLA-100A", "TLA-100A Style Tube Compressor" };

    Knob driveKnob, thresholdKnob, ratioKnob, attackKnob, releaseKnob,
         kneeKnob, makeupKnob, mixKnob;
    juce::ToggleButton autoRelButton { "Auto Release" };
    juce::ToggleButton linkButton { "Stereo Link" };
    juce::ToggleButton bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoRelAttachment, linkAttachment, bypassAttachment;

    GrMeter meter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SummitTLA100AEditor)
};
