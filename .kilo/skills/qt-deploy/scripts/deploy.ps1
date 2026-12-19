#!/usr/bin/env pwsh
# deploy.ps1 — Validate and package the Windows deployment into a versioned zip
param(
    [string]$ProjectDir = (git -C "$PSScriptRoot" rev-parse --show-toplevel 2>$null),
    [string]$DistDir = "$ProjectDir\dist",
    [string]$AppName = "qModMaster"
)

if (-not $ProjectDir) {
    $ProjectDir = (Resolve-Path "$PSScriptRoot\..\..\..").Path
}

$ErrorActionPreference = "Stop"

# Extract version from CMakeLists.txt
$Version = (Select-String -Path "$ProjectDir\CMakeLists.txt" -Pattern 'VERSION\s+([\d.]+)' |
    ForEach-Object { $_.Matches[0].Groups[1].Value })

$Exe = Join-Path $DistDir "bin\${AppName}.exe"
if (-not (Test-Path $Exe)) {
    Write-Error "Deployed exe not found at $Exe. Run 'cmake --install build' first."
    exit 1
}

# --- Validate dependencies ---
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

# --- Package ---
$OutName = "${AppName}-v${Version}-win64.zip"
$OutPath = Join-Path $DistDir $OutName
if (Test-Path $OutPath) { Remove-Item $OutPath }

Compress-Archive -Path (Join-Path $DistDir "bin") -DestinationPath $OutPath -Force
Write-Host "Done: $OutPath"
