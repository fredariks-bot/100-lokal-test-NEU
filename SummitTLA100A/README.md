# Summit TLA-100A Style Tube Compressor (VST3 / AU / Standalone)

Ein Stereo-Kompressor-Plugin im Stil des Summit Audio TLA-100A (Tube Leveling
Amplifier), umgesetzt mit JUCE.

## Features

- **Tube-Eingangsstufe**: Drive-Regler + asymmetrische tanh-Sättigung
  (2. Harmonische durch Asymmetrie, 3. Harmonische durch tanh), Unity im
  Kleinsignalbereich
- **Soft-Knee Gain-Computer** in der dB-Domäne (0–24 dB Kniebreite)
- **Program-abhängige Release** ("Auto Release"): je tiefer die Gain-Reduction,
  desto langsamer die Erholung — typisches Leveling-Verhalten
- Ratio 1:1–20:1, Attack 0.1–100 ms, Release 20–2000 ms
- Output (Makeup), Mix (Dry/Wet), Stereo-Link, Bypass
- GR-Anzeige im VU-Stil (30 fps)

## Projektstruktur

```
SummitTLA100A/
├── CMakeLists.txt
└── Source/
    ├── DSP/TubeCompressor.h     # JUCE-unabhängiger DSP-Kern (header-only)
    ├── PluginProcessor.h/.cpp   # APVTS, Parameter, State, processBlock
    └── PluginEditor.h/.cpp      # GUI: 8 Regler, Toggles, GR-Meter
```

## Build

Voraussetzung: CMake ≥ 3.22 und ein C++17-Compiler (MSVC/Clang/GCC).

```powershell
# JUCE beschaffen (einmalig)
git clone --depth 1 https://github.com/juce-framework/JUCE.git JUCE

# Konfigurieren & bauen
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Die Plugins landen unter `build/SummitTLA100A_artefacts/Release/`.

## DSP-Design (Kurzfassung)

1. Röhrenstufe: `y = tanh(k·v)/k` (positiv) bzw. `tanh(k·(1+a)·v)/(k·(1+a))`
   (negativ) mit `v = x · 10^(drive/20)` — Kleinsignalverstärkung = 1,
   positive Halbwelle weicher begrenzt → röhrenartige Asymmetrie.
2. Pegeldetektor: Maximum von L/R (Stereo-Link).
3. Gain-Computer: quadratischer Soft-Knee zwischen `T−w` und `T+w`.
4. Hüllkurve: Attack-Koeffizient, Release program-abhängig
   (`releaseScale = 0.25 + 4 · GR/20`).
5. Anwendung: `out = dry + (in · 10^((makeup−GR)/20) − dry) · mix`.

Der DSP-Kern wurde per Simulation verifiziert (Gain-Computer-Sollwerte,
Stetigkeit des Knie, Unity unter Schwelle, Auto-Release-Verhalten,
Harmonischen der Röhrenstufe, Begrenzung auf |x| ≤ 1).
