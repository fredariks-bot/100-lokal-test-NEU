# Summit TLA-100A Style Compressor (VST3, Windows)

Single-File-JUCE-Plugin. Nur **2 Code-Dateien** nötig: `CMakeLists.txt` + `Plugin.cpp`.

## Build (Windows PowerShell)

```powershell
git clone --depth 1 https://github.com/juce-framework/JUCE.git JUCE   # einmalig
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```

Fertiges VST3: `build\SummitTLA100A_artefacts\Release\VST3\`

Voraussetzungen: Git, CMake ≥ 3.22, Visual Studio 2022 (C++-Workload).

## Funktionsumfang

Tube-Kompressor im Stil des Summit TLA-100A: Drive + asymmetrische
Röhren-Sättigung, Soft-Knee, Ratio 1:1–20:1, Attack/Release mit
program-abhängigem Auto-Release, Output, Mix, Stereo-Link, Bypass,
GR-Anzeige (VU-Stil). Lizenz: MIT.
