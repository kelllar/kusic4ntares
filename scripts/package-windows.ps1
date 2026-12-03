# Builds and stages a Windows x64 preview package.
#
# Run from PowerShell on Windows:
#   .\scripts\package-windows.ps1
#   $env:VERSION="1.2.0"; .\scripts\package-windows.ps1
#
# Requires Visual Studio 2022 (Desktop C++) and CMake. This script has not been
# executed on Windows in the current development environment; validate it on a
# native Windows machine before sharing.
param(
    [string]$Version = "1.2.0",
    [string]$Configuration = "Release",
    [switch]$Slim
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent (Split-Path -Parent $PSCommandPath)
Set-Location $Root

$Build = Join-Path $Root "build-windows"
$Suffix = if ($Slim) { "-Slim" } else { "" }
$Stage = Join-Path $Root "dist\Kusic-Auto-Tune-Suite-Windows-x64-$Version$Suffix"
$Zip = Join-Path $Root "dist\Kusic-Auto-Tune-Suite-Windows-x64-$Version$Suffix-PREVIEW.zip"

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw "CMake is not on PATH. Install CMake and reopen PowerShell."
}

cmake -S $Root -B $Build -G "Visual Studio 17 2022" -A x64
cmake --build $Build --config $Configuration -j 8

$Pitch = Join-Path $Build "Kusic4ntares_artefacts\$Configuration"
$Key = Join-Path $Build "REATechKeyFinder_artefacts\$Configuration"

$PitchVst3 = Join-Path $Pitch "VST3\Kusic Auto-Tune Suite.vst3"
$PitchExe = Join-Path $Pitch "Standalone\Kusic Auto-Tune Suite.exe"
$KeyVst3 = Join-Path $Key "VST3\Kusic KeyFinder.vst3"
$KeyExe = Join-Path $Key "Standalone\Kusic KeyFinder.exe"

$Artifacts = @($PitchVst3, $PitchExe)
if (-not $Slim) { $Artifacts += @($KeyVst3, $KeyExe) }
foreach ($f in $Artifacts) {
    if (-not (Test-Path $f)) { throw "missing build artifact: $f" }
}

if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }
New-Item -ItemType Directory -Force -Path (Join-Path $Stage "Pitch Correction") | Out-Null
if (-not $Slim) {
    New-Item -ItemType Directory -Force -Path (Join-Path $Stage "KeyFinder") | Out-Null
}
New-Item -ItemType Directory -Force -Path (Join-Path $Stage "Standalone") | Out-Null

Copy-Item $PitchVst3 (Join-Path $Stage "Pitch Correction") -Recurse
Copy-Item $PitchExe (Join-Path $Stage "Standalone")
if (-not $Slim) {
    Copy-Item $KeyVst3 (Join-Path $Stage "KeyFinder") -Recurse
    Copy-Item $KeyExe (Join-Path $Stage "Standalone")
}

Copy-Item (Join-Path $Root "distribution\README-Windows.txt") $Stage
Copy-Item (Join-Path $Root "distribution\THIRD-PARTY-NOTICES.txt") $Stage
Copy-Item (Join-Path $Root "distribution\LICENSING-PENDING.txt") $Stage
if (Test-Path (Join-Path $Root "distribution\JUCE-LICENSE.md")) {
    Copy-Item (Join-Path $Root "distribution\JUCE-LICENSE.md") $Stage
}

@"
Kusic Auto-Tune Suite / Kusic KeyFinder
Version: $Version
Build date: $([DateTime]::UtcNow.ToString("yyyy-MM-ddTHH:mm:ssZ"))
Platform: Windows x64
Contents: $(if ($Slim) { "Pitch Correction only" } else { "Pitch Correction + KeyFinder" })
Format: VST3 + standalone
Signature: unsigned unless Authenticode signing was applied
"@ | Set-Content (Join-Path $Stage "VERSION.txt")

if (Test-Path $Zip) { Remove-Item -Force $Zip }
Compress-Archive -Path (Join-Path $Stage "*") -DestinationPath $Zip
$hash = Get-FileHash $Zip -Algorithm SHA256
"$($hash.Hash.ToLower())  $(Split-Path -Leaf $Zip)" | Set-Content "$Zip.sha256"

Write-Host ""
Write-Host "staged:  $Stage"
Write-Host "package: $Zip"
Get-Content "$Zip.sha256"
Write-Host ""
Write-Host "Windows runtime validation is still required. This package is not release-ready."
Write-Host ""
Write-Host "To ship one archive for both platforms: copy this staged folder to the Mac"
Write-Host "and run  ./scripts/package-macos.sh --with-windows <that folder>"
Write-Host "(add --slim if you also built with -Slim)."
