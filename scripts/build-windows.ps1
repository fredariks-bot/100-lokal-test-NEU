# build-windows.ps1 — VST3/AU/Standalone lokal auf Windows bauen
param(
    [string]$Config = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$juce = Join-Path $root "JUCE"

if (-not (Test-Path (Join-Path $juce "CMakeLists.txt"))) {
    Write-Host "JUCE fehlt — fuehre zuerst .\scripts\setup-juce.ps1 aus."
    exit 1
}

Push-Location (Join-Path $root "SummitTLA100A")
try {
    cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=$Config
    cmake --build build --config $Config --parallel
    Write-Host "Artefakte: $(Resolve-Path build\SummitTLA100A_artefacts\$Config)"
}
finally {
    Pop-Location
}
