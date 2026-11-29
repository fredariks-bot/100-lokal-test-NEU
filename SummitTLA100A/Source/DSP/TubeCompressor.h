// TubeCompressor.h
// JUCE-unabhaengiger DSP-Kern im Stil eines Summit Audio TLA-100A
// (Tube Leveling Amplifier): Soft-Knee, program-abhaengige Release-Zeit,
// asymmetrische Roehren-Saettigung (2./3. Harmonische), Stereo-Link.
#pragma once

#include <algorithm>
#include <cmath>

namespace summit
{

class TubeCompressor
{
public:
    struct Params
    {
        float driveDb       = 0.0f;    // Input Drive in die Roehrenstufe (0..24 dB)
        float thresholdDb   = -20.0f;  // Schwelle (-60..0 dB)
        float ratio         = 4.0f;    // 1:1 .. 20:1
        float attackMs      = 10.0f;   // 0.1 .. 100 ms
        float releaseMs     = 250.0f;  // Basis-Release 20..2000 ms
        bool  autoRelease   = true;    // program-abhaengige Release (Leveling-Verhalten)
        float kneeDb        = 12.0f;   // Soft-Knee-Breite 0..24 dB
        float makeupDb      = 0.0f;    // Output Trim (-24..+24 dB)
        float mix           = 1.0f;    // Dry/Wet 0..1
        bool  stereoLink    = true;
    };

    void setSampleRate (double sr)
    {
        sampleRate = std::max (1.0, sr);
        updateCoeffs();
    }

    void setParams (const Params& p)
    {
        params = p;
        params.ratio      = std::clamp (params.ratio, 1.0f, 20.0f);
        params.mix        = std::clamp (params.mix, 0.0f, 1.0f);
        params.kneeDb     = std::clamp (params.kneeDb, 0.0f, 24.0f);
        updateCoeffs();
    }

    const Params& getParams() const { return params; }

    void reset()
    {
        envelopeDb = 0.0f;
        grSmoothed = 0.0f;
    }

    // Ein Sample verarbeiten (in-place, Stereo)
    void process (float& left, float& right) noexcept
    {
        // 1) Roehren-Eingangsstufe: Drive + asymmetrische Saettigung
        float inL = tubeStage (left,  0);
        float inR = tubeStage (right, 1);

        // 2) Pegeldetektor (Stereo-Link: groesster Kanal bestimmt)
        float level = params.stereoLink ? std::max (std::fabs (inL), std::fabs (inR))
                                        : 0.5f * (std::fabs (inL) + std::fabs (inR));
        float levelDb = dbFromLin (level);

        // 3) Gain-Computer (Soft-Knee, dB-Domaene)
        float targetGr = gainComputer (levelDb); // positiv = Reduktion in dB

        // 4) Huellkurve mit Attack + program-abhaengiger Release
        float gr = envelopeFollower (targetGr);

        // 5) Gewinn anwenden + Makeup + Mix
        float linGain = linFromDb (-gr + params.makeupDb);
        float wetL = inL * linGain;
        float wetR = inR * linGain;

        left  = dryWet (left,  wetL, params.mix);
        right = dryWet (right, wetR, params.mix);

        grSmoothed = gr; // fuer Meter
    }

    // Aktuelle Gain-Reduction in dB (fuer VU/GR-Anzeige)
    float getGainReductionDb() const noexcept { return grSmoothed; }

private:
    // ---- Gain-Computer: Soft-Knee im dB-Bereich ----
    float gainComputer (float levelDb) const noexcept
    {
        const float t = params.thresholdDb;
        const float w = params.kneeDb * 0.5f;
        const float r = params.ratio;

        if (w <= 0.0f)
        {
            // Hard knee
            return levelDb > t ? (levelDb - t) * (1.0f - 1.0f / r) : 0.0f;
        }

        if (levelDb <= t - w) return 0.0f;

        if (levelDb >= t + w)
            return (levelDb - t) * (1.0f - 1.0f / r);

        // Quadratischer Soft-Knee zwischen t-w und t+w (ueber = levelDb - t)
        const float over = levelDb - t; // -w..+w
        return (1.0f - 1.0f / r) * (over + w) * (over + w) / (4.0f * w);
    }

    // ---- Huellkurve: Attack + program-abhaengige Release ----
    float envelopeFollower (float targetGr) noexcept
    {
        // Attack: schnelle Reduktion
        if (targetGr > envelopeDb)
        {
            envelopeDb += (targetGr - envelopeDb) * attackCoeff;
        }
        else
        {
            // Release: bei "Auto" haengt die Zeit von der aktuellen Reduktion ab
            // (wenig GR -> langsame Erholung = typisches Leveling-Verhalten)
            float releaseScale = 1.0f;
            if (params.autoRelease)
            {
                const float norm = std::clamp (envelopeDb / 20.0f, 0.0f, 1.0f); // 20 dB = volle Skalierung
                releaseScale = 0.25f + 4.0f * norm; // 0.25x .. 4.25x
            }
            const float relCoeff = releaseCoeff * (1.0f / releaseScale);
            envelopeDb += (targetGr - envelopeDb) * relCoeff;
        }
        return std::clamp (envelopeDb, 0.0f, 60.0f);
    }

    // ---- Roehrenstufe: Drive + asymmetrische Saettigung ----
    // tanh begrenzt sanft (3. Harmonische). Die Negativ-Halbwelle wird
    // staerker begrenzt als die Positiv-Halbwelle -> Asymmetrie ->
    // 2. Harmonische (Röhren-Charakter). Division durch k stellt sicher,
    // dass die Kleinsignal-Verstärkung exakt 1 bleibt (Unity im Linearbereich).
    float tubeStage (float x, int /*channel*/) noexcept
    {
        const float drive = linFromDb (params.driveDb);
        const float v = x * drive;
        const float k = 1.0f;
        const float asym = 0.35f; // Verstaerkung der negativen Halbwelle

        return v >= 0.0f ? std::tanh (k * v) / k
                        : std::tanh (k * (1.0f + asym) * v) / (k * (1.0f + asym));
    }

    static float dryWet (float dry, float wet, float mix) noexcept
    {
        return dry + (wet - dry) * mix;
    }

    static float dbFromLin (float lin) noexcept
    {
        return 20.0f * std::log10 (std::max (lin, 1.0e-7f));
    }

    static float linFromDb (float db) noexcept
    {
        return std::pow (10.0f, db * 0.05f);
    }

    void updateCoeffs() noexcept
    {
        const float atkMs  = std::clamp (params.attackMs, 0.1f, 100.0f);
        const float relMs  = std::clamp (params.releaseMs, 20.0f, 2000.0f);
        attackCoeff  = 1.0f - std::exp (-1.0f / (0.001f * atkMs * (float) sampleRate));
        releaseCoeff = 1.0f - std::exp (-1.0f / (0.001f * relMs * (float) sampleRate));
    }

    Params params;
    double sampleRate = 44100.0;
    float attackCoeff  = 0.0f;
    float releaseCoeff = 0.0f;
    float envelopeDb = 0.0f;   // Huellkurve der Gain-Reduction (dB)
    float grSmoothed = 0.0f;   // fuer Anzeige
};

} // namespace summit
