# setup-juce.ps1 — JUCE einmalig ins Repo klonen (wird via .gitignore nicht eingecheckt)
param(
    [string]$Branch = "master"
)

$ErrorActionPreference = "Stop"

$juceDir = Join-Path $PSScriptRoot ".." "JUCE"
if (Test-Path (Join-Path $juceDir "CMakeLists.txt")) {
    Write-Host "JUCE ist bereits vorhanden: $juceDir"
    exit 0
}

Write-Host "Klone JUCE nach $juceDir ..."
git clone --depth 1 --branch $Branch https://github.com/juce-framework/JUCE.git $juceDir
Write-Host "Fertig. Jetzt: .\scripts\build-windows.ps1"
