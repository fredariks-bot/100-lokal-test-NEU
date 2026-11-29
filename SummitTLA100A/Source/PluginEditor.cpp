// PluginEditor.cpp
#include "PluginEditor.h"

SummitTLA100AEditor::SummitTLA100AEditor (SummitTLA100AProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      driveKnob     (p.apvts, "drive",     "Drive"),
      thresholdKnob (p.apvts, "threshold", "Threshold"),
      ratioKnob     (p.apvts, "ratio",     "Ratio"),
      attackKnob    (p.apvts, "attack",    "Attack"),
      releaseKnob   (p.apvts, "release",   "Release"),
      kneeKnob      (p.apvts, "knee",      "Knee"),
      makeupKnob    (p.apvts, "makeup",    "Output"),
      mixKnob       (p.apvts, "mix",       "Mix")
{
    setSize (640, 300);
    setResizable (true, true);
    setResizeLimits (480, 240, 960, 480);

    title.setFont (juce::Font (20.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, juce::Colour (0xffd4a017));
    title.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (title);

    for (auto* k : { &driveKnob, &thresholdKnob, &ratioKnob, &attackKnob,
                     &releaseKnob, &kneeKnob, &makeupKnob, &mixKnob })
    {
        k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        addAndMakeVisible (*k);
    }

    auto styleToggle = [this] (juce::ToggleButton& b)
    {
        b.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
        addAndMakeVisible (b);
    };
    styleToggle (autoRelButton);
    styleToggle (linkButton);
    styleToggle (bypassButton);

    autoRelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "autoRelease", autoRelButton);
    linkAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "stereoLink", linkButton);
    bypassAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "bypass", bypassButton);

    addAndMakeVisible (meter);
    startTimerHz (30);
}

SummitTLA100AEditor::~SummitTLA100AEditor() { stopTimer(); }

void SummitTLA100AEditor::paint (juce::Graphics& g)
{
    // Gehaeuse im Look dunkler 1U-Rack-Einheit mit gebuesrtelter Front
    juce::ColourGradient bg (juce::Colour (0xff2b2f38), 0.0f, 0.0f,
                             juce::Colour (0xff14161c), 0.0f, (float) getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    g.setColour (juce::Colour (0xffd4a017));
    g.drawRect (getLocalBounds().reduced (1), 2.0f);
}

void SummitTLA100AEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    title.setBounds (area.removeFromTop (28));

    auto bottom = area.removeFromBottom (34);
    autoRelButton.setBounds (bottom.removeFromLeft (110).reduced (4));
    linkButton   .setBounds (bottom.removeFromLeft (100).reduced (4));
    bypassButton .setBounds (bottom.removeFromLeft (80).reduced (4));
    meter.setBounds (bottom.removeFromRight (60).reduced (2));

    auto knobs = area;
    const int n = 8;
    for (auto* k : { &driveKnob, &thresholdKnob, &ratioKnob, &attackKnob,
                     &releaseKnob, &kneeKnob, &makeupKnob, &mixKnob })
        k->setBounds (knobs.removeFromLeft (knobs.getWidth() / n).reduced (6));
}

void SummitTLA100AEditor::timerCallback()
{
    meter.gr = processor.lastGainReduction.load();
    meter.repaint();
}
