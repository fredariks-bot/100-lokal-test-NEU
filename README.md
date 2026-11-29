# Summit TLA-100A Style Compressor — VST für Windows

Stereo-Tube-Kompressor-Plugin (VST3 / Standalone) im Stil des Summit Audio
TLA-100A, gebaut mit JUCE. Projektdateien liegen in [`SummitTLA100A/`](SummitTLA100A/README.md).

## Schnellstart (Windows, PowerShell)

```powershell
# 1. JUCE beschaffen (einmalig, landet nicht im Repo)
.\scripts\setup-juce.ps1

# 2. Plugin bauen (VST3 + Standalone)
.\scripts\build-windows.ps1
```

Voraussetzungen: Git für Windows, CMake ≥ 3.22, Visual Studio 2022
(Desktopentwicklung mit C++ — auf GitHub- Actions-Runnern bereits vorinstalliert).

Die fertigen Binaries liegen danach in
`SummitTLA100A\build\SummitTLA100A_artefacts\Release\`.

## Repo aufsetzen

```powershell
cd D:\Gemini100
git init
git add .
git commit -m "Summit TLA-100A style VST compressor (JUCE)"
# Repo auf github.com anlegen, dann:
git remote add origin https://github.com/<dein-user>/<repo>.git
git branch -M main
git push -u origin main
```

## CI

`.github/workflows/build-windows.yml` baut bei jedem Push auf `main` das
VST3 auf `windows-latest` und stellt die Artefakte als Download bereit.

## Lizenz

MIT — siehe [LICENSE](LICENSE).
