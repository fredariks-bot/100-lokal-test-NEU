// ============================================================================
// Summit TLA-100A Style Tube Compressor — Single-File VST3/Standalone (JUCE)
// Everything in one file: DSP core, AudioProcessor, Editor.
// ============================================================================
#include <JuceHeader.h>
#include <algorithm>
#include <cmath>

// ----------------------------- DSP-Kern ------------------------------------
// Tube Leveling Amplifier: Soft-Knee, program-abhaengige Release,
// asymmetrische Roehren-Saettigung (2./3. Harmonische), Stereo-Link.
namespace summit {

class TubeCompressor
{
public:
    struct Params
    {
        float driveDb     = 0.0f;    // 0..24 dB
        float thresholdDb = -20.0f;  // -60..0 dB
        float ratio       = 4.0f;    // 1..20
        float attackMs    = 10.0f;   // 0.1..100 ms
        float releaseMs   = 250.0f;  // 20..2000 ms
        bool  autoRelease = true;    // program-abhaengige Release
        float kneeDb      = 12.0f;   // 0..24 dB
        float makeupDb    = 0.0f;    // -24..+24 dB
        float mix         = 1.0f;    // 0..1
        bool  stereoLink  = true;
    };

    void setSampleRate (double sr)
    {
        sampleRate = std::max (1.0, sr);
        updateCoeffs();
    }

    void setParams (const Params& p)
    {
        params = p;
        params.ratio  = std::clamp (params.ratio, 1.0f, 20.0f);
        params.mix    = std::clamp (params.mix, 0.0f, 1.0f);
        params.kneeDb = std::clamp (params.kneeDb, 0.0f, 24.0f);
        updateCoeffs();
    }

    void reset() { envelopeDb = 0.0f; grSmoothed = 0.0f; }

    void process (float& left, float& right) noexcept
    {
        float inL = tubeStage (left);
        float inR = tubeStage (right);

        float level = params.stereoLink ? std::max (std::fabs (inL), std::fabs (inR))
                                        : 0.5f * (std::fabs (inL) + std::fabs (inR));
        float targetGr = gainComputer (dbFromLin (level));
        float gr = envelopeFollower (targetGr);

        float linGain = linFromDb (-gr + params.makeupDb);
        left  = left  + (inL * linGain - left)  * params.mix;
        right = right + (inR * linGain - right) * params.mix;
        grSmoothed = gr;
    }

    float getGainReductionDb() const noexcept { return grSmoothed; }

private:
    float gainComputer (float levelDb) const noexcept
    {
        const float t = params.thresholdDb;
        const float w = params.kneeDb * 0.5f;
        const float r = params.ratio;
        if (w <= 0.0f)
            return levelDb > t ? (levelDb - t) * (1.0f - 1.0f / r) : 0.0f;
        if (levelDb <= t - w) return 0.0f;
        if (levelDb >= t + w) return (levelDb - t) * (1.0f - 1.0f / r);
        const float over = levelDb - t;
        return (1.0f - 1.0f / r) * (over + w) * (over + w) / (4.0f * w);
    }

    float envelopeFollower (float targetGr) noexcept
    {
        if (targetGr > envelopeDb)
        {
            envelopeDb += (targetGr - envelopeDb) * attackCoeff;
        }
        else
        {
            float releaseScale = 1.0f;
            if (params.autoRelease)
            {
                const float norm = std::clamp (envelopeDb / 20.0f, 0.0f, 1.0f);
                releaseScale = 0.25f + 4.0f * norm;
            }
            envelopeDb += (targetGr - envelopeDb) * releaseCoeff / releaseScale;
        }
        return std::clamp (envelopeDb, 0.0f, 60.0f);
    }

    // tanh begrenzt sanft (3. Harmonische); negative Halbwelle staerker
    // begrenzt -> Asymmetrie -> 2. Harmonische. Division durch k keeps
    // Kleinsignal-Verstärkung exakt 1 (Unity im Linearbereich).
    float tubeStage (float x) noexcept
    {
        const float v = x * linFromDb (params.driveDb);
        const float k = 1.0f, asym = 0.35f;
        return v >= 0.0f ? std::tanh (k * v) / k
                        : std::tanh (k * (1.0f + asym) * v) / (k * (1.0f + asym));
    }

    static float dbFromLin (float lin) noexcept
    { return 20.0f * std::log10 (std::max (lin, 1.0e-7f)); }

    static float linFromDb (float db) noexcept
    { return std::pow (10.0f, db * 0.05f); }

    void updateCoeffs() noexcept
    {
        attackCoeff  = 1.0f - std::exp (-1.0f / (0.001f * std::clamp (params.attackMs, 0.1f, 100.0f) * (float) sampleRate));
        releaseCoeff = 1.0f - std::exp (-1.0f / (0.001f * std::clamp (params.releaseMs, 20.0f, 2000.0f) * (float) sampleRate));
    }

    Params params;
    double sampleRate = 44100.0;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f;
    float envelopeDb = 0.0f, grSmoothed = 0.0f;
};

} // namespace summit

// --------------------------- AudioProcessor --------------------------------
class SummitTLA100AProcessor : public juce::AudioProcessor,
                               public juce::AudioProcessorValueTreeState::Listener
{
public:
    SummitTLA100AProcessor()
        : AudioProcessor (BusesProperties()
              .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          apvts (*this, nullptr, "PARAMETERS", createLayout())
    {
        for (auto& id : paramIds)
            apvts.addParameterListener (id, this);
        syncDsp();
    }

    ~SummitTLA100AProcessor() override
    {
        for (auto& id : paramIds)
            apvts.removeParameterListener (id, this);
    }

    void prepareToPlay (double sampleRate, int) override
    {
        dsp.setSampleRate (sampleRate);
        dsp.reset();
        syncDsp();
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals noDenormals;
        juce::ignoreUnused (midi);
        if (apvts.getRawParameterValue ("bypass")->load() > 0.5f)
        {
            lastGainReduction = 0.0f;
            return;
        }
        auto* l = buffer.getWritePointer (0);
        auto* r = buffer.getWritePointer (1);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float a = l[i], b = r[i];
            dsp.process (a, b);
            l[i] = a;
            r[i] = b;
        }
        lastGainReduction = dsp.getGainReductionDb();
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override
    {
        if (auto state = apvts.copyState())
            if (auto xml = state.createXml())
                copyXmlToBinary (*xml, destData);
    }
    void setStateInformation (const void* data, int sizeInBytes) override
    {
        if (auto xml = getXmlFromBinary (data, sizeInBytes))
            if (auto state = juce::ValueTree::fromXml (*xml); state.isValid())
                apvts.replaceState (state);
    }

    void parameterChanged (const juce::String&, float) override { syncDsp(); }

    juce::AudioProcessorValueTreeState apvts;
    summit::TubeCompressor dsp;
    std::atomic<float> lastGainReduction { 0.0f };

private:
    const char* paramIds[10] = { "drive", "threshold", "ratio", "attack", "release",
                                 "autoRelease", "knee", "makeup", "mix", "stereoLink" };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout layout;
        auto f = [] (String id, String name, float lo, float hi, float def, int dp)
        {
            return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                NormalisableRange<float> (lo, hi, 0.1f), def, String(),
                AudioProcessorParameter::genericParameter,
                [dp] (float v, int) { return String (v, dp); });
        };
        layout.add (f ("drive",     "Drive",      0.0f, 24.0f, 6.0f, 1));
        layout.add (f ("threshold", "Threshold", -60.0f, 0.0f, -20.0f, 1));
        layout.add (f ("ratio",     "Ratio",      1.0f, 20.0f, 4.0f, 1));
        layout.add (f ("attack",    "Attack",     0.1f, 100.0f, 10.0f, 2));
        layout.add (f ("release",   "Release",    20.0f, 2000.0f, 250.0f, 0));
        layout.add (f ("knee",      "Knee",       0.0f, 24.0f, 12.0f, 1));
        layout.add (f ("makeup",    "Output",    -24.0f, 24.0f, 0.0f, 1));
        layout.add (f ("mix",       "Mix",        0.0f, 1.0f, 1.0f, 2));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "autoRelease", 1 }, "Auto Release", true));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "stereoLink", 1 }, "Stereo Link", true));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
        return layout;
    }

    void syncDsp()
    {
        summit::TubeCompressor::Params p;
        auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
        p.driveDb     = v ("drive");
        p.thresholdDb = v ("threshold");
        p.ratio       = v ("ratio");
        p.attackMs    = v ("attack");
        p.releaseMs   = v ("release");
        p.autoRelease = v ("autoRelease") > 0.5f;
        p.kneeDb      = v ("knee");
        p.makeupDb    = v ("makeup");
        p.mix         = v ("mix");
        p.stereoLink  = v ("stereoLink") > 0.5f;
        dsp.setParams (p);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SummitTLA100AProcessor)
};

// ------------------------------ Editor --------------------------------------
class SummitTLA100AEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SummitTLA100AEditor (SummitTLA100AProcessor& p)
        : AudioProcessorEditor (&p), processor (p)
    {
        setSize (640, 300);
        setResizable (true, true);
        setResizeLimits (480, 240, 960, 480);

        title.setFont (juce::Font (20.0f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, juce::Colour (0xffd4a017));
        title.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (title);

        struct Def { const char* id; const char* label; };
        for (auto& d : { Def { "drive", "Drive" }, Def { "threshold", "Threshold" },
                         Def { "ratio", "Ratio" }, Def { "attack", "Attack" },
                         Def { "release", "Release" }, Def { "knee", "Knee" },
                         Def { "makeup", "Output" }, Def { "mix", "Mix" } })
        {
            auto k = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag,
                                                     juce::Slider::TextBoxBelow);
            k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
            knobs.push_back (std::move (k));
            attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, d.id, *knobs.back()));
            addAndMakeVisible (*knobs.back());
        }

        for (auto* b : { &autoRelButton, &linkButton, &bypassButton })
        {
            b->setColour (juce::ToggleButton::textColourId, juce::Colours::white);
            addAndMakeVisible (*b);
        }
        autoRelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "autoRelease", autoRelButton);
        linkAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "stereoLink", linkButton);
        bypassAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "bypass", bypassButton);

        addAndMakeVisible (meter);
        startTimerHz (30);
    }

    ~SummitTLA100AEditor() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        juce::ColourGradient bg (juce::Colour (0xff2b2f38), 0.0f, 0.0f,
                                 juce::Colour (0xff14161c), 0.0f, (float) getHeight(), false);
        g.setGradientFill (bg);
        g.fillAll();
        g.setColour (juce::Colour (0xffd4a017));
        g.drawRect (getLocalBounds().reduced (1), 2.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10);
        title.setBounds (area.removeFromTop (28));
        auto bottom = area.removeFromBottom (34);
        autoRelButton.setBounds (bottom.removeFromLeft (110).reduced (4));
        linkButton   .setBounds (bottom.removeFromLeft (100).reduced (4));
        bypassButton .setBounds (bottom.removeFromLeft (80).reduced (4));
        meter.setBounds (bottom.removeFromRight (60).reduced (2));
        const int n = (int) knobs.size();
        for (auto& k : knobs)
            k->setBounds (area.removeFromLeft (area.getWidth() / n).reduced (6));
    }

private:
    void timerCallback() override
    {
        meter.gr = processor.lastGainReduction.load();
        meter.repaint();
    }

    struct GrMeter : juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat();
            g.setColour (juce::Colour (0xff14161c));
            g.fillRoundedRectangle (b, 4.0f);
            const float grDb = juce::jlimit (0.0f, 24.0f, gr);
            const float h = b.getHeight() * (grDb / 24.0f);
            juce::ColourGradient grad (juce::Colour (0xffd4a017), b.getCentreX(), b.getBottom(),
                                       juce::Colour (0xffc0392b), b.getCentreX(), b.getY(), false);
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
    std::vector<std::unique_ptr<juce::Slider>> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    juce::ToggleButton autoRelButton { "Auto Release" }, linkButton { "Stereo Link" }, bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoRelAtt, linkAtt, bypassAtt;
    GrMeter meter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SummitTLA100AEditor)
};

juce::AudioProcessorEditor* SummitTLA100AProcessor::createEditor()
{
    return new SummitTLA100AEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SummitTLA100AProcessor();
}
