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
        # Make Qt bin tools (e.g. objdump) available for dependency validation.
        $env:PATH = "$QtBinDir;$env:PATH"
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

# --- Validate dependencies with dumpbin (MSVC) or objdump (MinGW) ---
Write-Host "Validating DLL dependencies..."
$DepTool = Get-Command dumpbin -ErrorAction SilentlyContinue
if (-not $DepTool) {
    $DepTool = Get-Command objdump -ErrorAction SilentlyContinue
    $DepMode = "objdump"
} else {
    $DepMode = "dumpbin"
}
if (-not $DepTool) {
    # Fall back to locating the tool inside a Qt installation (windeployqt and
    # objdump/dumpbin live under C:\Qt).
    $DepTool = Get-ChildItem -Path "C:\Qt" -Recurse -Filter "objdump.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($DepTool) {
        $DepMode = "objdump"
        $DepTool = $DepTool.FullName
    } else {
        $DepTool = Get-ChildItem -Path "C:\Qt" -Recurse -Filter "dumpbin.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($DepTool) {
            $DepMode = "dumpbin"
            $DepTool = $DepTool.FullName
        }
    }
}
if (-not $DepTool) {
    Write-Warning "Neither dumpbin nor objdump found. Skipping dependency validation."
} else {
    $distBin = Split-Path $Exe -Parent
    if ($DepMode -eq "dumpbin") {
        $deps = & $DepTool /dependents $Exe 2>$null
        $dllRx = '^\s+(\w+\.dll)'
    } else {
        $deps = & $DepTool -p $Exe 2>$null
        $dllRx = 'DLL Name:\s*(\S+\.dll)'
    }
    $missing = @()
    $systemDir = Join-Path $env:windir "System32"
    foreach ($line in $deps) {
        if ($line -match $dllRx) {
            $dll = $Matches[1]
            $inDist = Test-Path (Join-Path $distBin $dll)
            $inSystem = Test-Path (Join-Path $systemDir $dll)
            if (-not $inDist -and -not $inSystem) {
                $missing += $dll
            }
        }
    }
    if ($missing.Count -gt 0) {
        Write-Warning "Missing DLLs: $($missing -join ', ')"
        Write-Warning "Re-run windeployqt or check your CMake deploy script."
        exit 1
    }
    Write-Host "  All dependencies present ($DepMode)."
}

# --- Package into versioned standalone zip ---
$OutName = "${AppName}-v${Version}-win64.zip"
$OutPath = Join-Path $DistDir $OutName
if (Test-Path $OutPath) { Remove-Item $OutPath }

Compress-Archive -Path (Join-Path $DistDir "bin") -DestinationPath $OutPath -Force
Write-Host "✅ Standalone Windows package: $OutPath"
