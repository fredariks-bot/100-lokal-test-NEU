// PluginProcessor.cpp
#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto drive = std::make_unique<AudioParameterFloat>(
        ParameterID { "drive", 1 }, "Drive",
        NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f,
        String(), AudioProcessorParameter::genericParameter,
        [] (float v, int) { return String (v, 1) + " dB"; });

    auto threshold = std::make_unique<AudioParameterFloat>(
        ParameterID { "threshold", 1 }, "Threshold",
        NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -20.0f,
        String(), AudioProcessorParameter::genericParameter,
        [] (float v, int) { return String (v, 1) + " dB"; });

    auto ratio = std::make_unique<AudioParameterFloat>(
        ParameterID { "ratio", 1 }, "Ratio",
        NormalisableRange<float> (1.0f, 20.0f, 0.1f), 4.0f,
        String(), AudioProcessorParameter::genericParameter,
        [] (float v, int) { return String (v, 1) + " : 1"; });

    auto attack = std::make_unique<AudioParameterFloat>(
        ParameterID { "attack", 1 }, "Attack",
        NormalisableRange<float> (0.1f, 100.0f, 0.01f), 10.0f,
        String(), AudioProcessorParameter::genericParameter,
        [] (float v, int) { return String (v, 2) + " ms"; });

    auto release = std::make_unique<AudioParameterFloat>(
        ParameterID { "release", 1 }, "Release",
        NormalisableRange<float> (20.0f, 2000.0f, 1.0f), 250.0f,
        String(), AudioProcessorParameter::genericParameter,
        [] (float v, int) { return String (v, 0) + " ms"; });

    auto autoRel = std::make_unique<AudioParameterBool>(
        ParameterID { "autoRelease", 1 }, "Auto Release (Leveling)", true);

    auto knee = std::make_unique<AudioParameterFloat>(
        ParameterID { "knee", 1 }, "Knee",
        NormalisableRange<float> (0.0f, 24.0f, 0.1f), 12.0f,
        String(), AudioProcessorParameter::genericParameter,
        [] (float v, int) { return String (v, 1) + " dB"; });

    auto makeup = std::make_unique<AudioParameterFloat>(
        ParameterID { "makeup", 1 }, "Output",
        NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
        String(), AudioProcessorParameter::genericParameter,
        [] (float v, int) { return String (v, 1) + " dB"; });

    auto mix = std::make_unique<AudioParameterFloat>(
        ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f,
        String(), AudioProcessorParameter::genericParameter,
        [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; });

    auto link = std::make_unique<AudioParameterBool>(
        ParameterID { "stereoLink", 1 }, "Stereo Link", true);

    auto bypass = std::make_unique<AudioParameterBool>(
        ParameterID { "bypass", 1 }, "Bypass", false);

    layout.add (std::move (drive), std::move (threshold), std::move (ratio),
                std::move (attack), std::move (release), std::move (autoRel),
                std::move (knee), std::move (makeup), std::move (mix),
                std::move (link), std::move (bypass));
    return layout;
}

SummitTLA100AProcessor::SummitTLA100AProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto& p : { "drive", "threshold", "ratio", "attack", "release",
                     "autoRelease", "knee", "makeup", "mix", "stereoLink" })
        apvts.addParameterListener (p, this);

    syncDspFromApvts();
}

SummitTLA100AProcessor::~SummitTLA100AProcessor()
{
    for (auto& p : { "drive", "threshold", "ratio", "attack", "release",
                     "autoRelease", "knee", "makeup", "mix", "stereoLink" })
        apvts.removeParameterListener (p, this);
}

void SummitTLA100AProcessor::parameterChanged (const juce::String&, float)
{
    syncDspFromApvts();
}

void SummitTLA100AProcessor::syncDspFromApvts()
{
    summit::TubeCompressor::Params p;
    p.driveDb     = apvts.getRawParameterValue ("drive")->load();
    p.thresholdDb = apvts.getRawParameterValue ("threshold")->load();
    p.ratio       = apvts.getRawParameterValue ("ratio")->load();
    p.attackMs    = apvts.getRawParameterValue ("attack")->load();
    p.releaseMs   = apvts.getRawParameterValue ("release")->load();
    p.autoRelease = apvts.getRawParameterValue ("autoRelease")->load() > 0.5f;
    p.kneeDb      = apvts.getRawParameterValue ("knee")->load();
    p.makeupDb    = apvts.getRawParameterValue ("makeup")->load();
    p.mix         = apvts.getRawParameterValue ("mix")->load();
    p.stereoLink  = apvts.getRawParameterValue ("stereoLink")->load() > 0.5f;

    for (auto& ch : dsp)
        ch.setParams (p);
}

void SummitTLA100AProcessor::prepareToPlay (double sampleRate, int)
{
    for (auto& ch : dsp)
    {
        ch.setSampleRate (sampleRate);
        ch.reset();
    }
    syncDspFromApvts();
}

void SummitTLA100AProcessor::releaseResources() {}

bool SummitTLA100AProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

void SummitTLA100AProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midi);

    const bool bypassed = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    if (bypassed)
    {
        lastGainReduction = 0.0f;
        return;
    }

    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    const int n = buffer.getNumSamples();

    // Ein DSP-Objekt reicht: Stereo-Link ist intern gekapselt.
    // Kanal 0/1 im DSP entspricht L/R fuer die Tube-Stage.
    for (int i = 0; i < n; ++i)
    {
        float l = left[i], r = right[i];
        dsp[0].process (l, r);
        left[i]  = l;
        right[i] = r;
    }

    lastGainReduction = dsp[0].getGainReductionDb();
}

juce::AudioProcessorEditor* SummitTLA100AProcessor::createEditor()
{
    return new SummitTLA100AEditor (*this);
}

void SummitTLA100AProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = apvts.copyState())
        if (auto xml = state.createXml())
            copyXmlToBinary (*xml, destData);
}

void SummitTLA100AProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (auto state = juce::ValueTree::fromXml (*xml); state.isValid())
            apvts.replaceState (state);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SummitTLA100AProcessor();
}
