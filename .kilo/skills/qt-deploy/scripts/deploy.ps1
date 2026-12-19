#!/usr/bin/env pwsh
# deploy.ps1 — Validate and package the Windows deployment into a versioned standalone zip
param(
    [string]$ProjectDir = (git -C "$PSScriptRoot" rev-parse --show-toplevel 2>$null),
    [string]$DistDir = "$ProjectDir\dist",
    [string]$AppName = "qModMaster",
    [switch]$NoDeployQt
)

if (-not $ProjectDir) {
    $ProjectDir = (Resolve-Path "$PSScriptRoot\..\..\..\..").Path
}

$ErrorActionPreference = "Stop"

# Extract version from project() line in CMakeLists.txt
$Version = (Select-String -Path "$ProjectDir\CMakeLists.txt" -Pattern 'project\([^)]*VERSION\s+([\d.]+)' |
    ForEach-Object { $_.Matches[0].Groups[1].Value })

if (-not $Version) {
    Write-Error "Could not extract version from CMakeLists.txt project() line."
    exit 1
}

$Exe = Join-Path $DistDir "bin\${AppName}.exe"
if (-not (Test-Path $Exe)) {
    Write-Error "Deployed exe not found at $Exe. Run 'cmake --install build' first."
    exit 1
}

# --- Run windeployqt to collect all required Qt DLLs, plugins, QML ---
if (-not $NoDeployQt) {
    $QtBinDir = Get-ChildItem -Path "C:\Qt" -Recurse -Filter "windeployqt.exe" | Select-Object -First 1
    if (-not $QtBinDir) {
        Write-Warning "windeployqt.exe not found. Skipping Qt dependency deployment."
        Write-Warning "Install Qt 6.5+ and ensure windeployqt is on PATH."
    } else {
        $QtBinDir = Split-Path $QtBinDir.FullName -Parent
        Write-Host "Running windeployqt on $Exe using Qt at $QtBinDir"
        & "$QtBinDir\windeployqt.exe" $Exe
        if ($LASTEXITCODE -ne 0) {
            Write-Error "windeployqt failed with exit code $LASTEXITCODE."
            exit 1
        }
        Write-Host "  windeployqt completed."
    }
} else {
    Write-Host "Skipping windeployqt (-NoDeployQt)."
}

# --- Copy project files needed at runtime ---
Write-Host "Copying runtime project files..."
$ProjectFiles = @(
    Join-Path $ProjectDir "ManModbus"
    Join-Path $ProjectDir "qModMaster.ini"
    Join-Path $ProjectDir "qModmaster.exe.manifest"
)
$DistBin = Split-Path $Exe -Parent
foreach ($pf in $ProjectFiles) {
    if (Test-Path $pf) {
        $dest = Join-Path $DistBin (Split-Path $pf -Leaf)
        if (Test-Path $dest -PathType Container) {
            Remove-Item $dest -Recurse -Force
        }
        Copy-Item $pf -Destination $dest -Recurse -Force
        Write-Host "  Copied $(Split-Path $pf -Leaf)"
    }
}

# --- Validate dependencies with dumpbin ---
Write-Host "Validating DLL dependencies..."
$deps = & dumpbin /dependents $Exe 2>$null
$distBin = Split-Path $Exe -Parent
$missing = @()
foreach ($line in $deps) {
    if ($line -match '^\s+(\w+\.dll)') {
        $dll = $Matches[1]
        if (-not (Test-Path (Join-Path $distBin $dll))) {
            $missing += $dll
        }
    }
}
if ($missing.Count -gt 0) {
    Write-Warning "Missing DLLs: $($missing -join ', ')"
    Write-Warning "Re-run windeployqt or check your CMake deploy script."
    exit 1
}
Write-Host "  All dependencies present."

# --- Package into versioned standalone zip ---
$OutName = "${AppName}-v${Version}-win64.zip"
$OutPath = Join-Path $DistDir $OutName
if (Test-Path $OutPath) { Remove-Item $OutPath }

Compress-Archive -Path (Join-Path $DistDir "bin") -DestinationPath $OutPath -Force
Write-Host "✅ Standalone Windows package: $OutPath"
