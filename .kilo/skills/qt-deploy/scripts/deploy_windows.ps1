#!/usr/bin/env pwsh
#
# deploy_windows.ps1 — Windows deployment for Qt 6 C++/QML apps (CMake).
#
# Produces a standalone Windows package:
#   1. Builds the app in Release mode and installs to dist/
#   2. Runs windeployqt on the deployed .exe to collect Qt DLLs, plugins,
#      QML, and translations into dist/bin/
#   3. Copies runtime project files into dist/bin/
#   4. Validates that every DLL listed by dumpbin /dependents is present
#   5. Packages dist/bin/ into dist/<name>-v<ver>-win64.zip
#
# Run on the target Windows machine (MSVC or MinGW toolchain).
#
# Usage:
#   ./deploy_windows.ps1
#   ./deploy_windows.ps1 -QtDir "C:\Qt\6.5.0\msvc2019_64"
#   ./deploy_windows.ps1 -Force
#
# Configuration can be overridden via environment variables or a
# deploy.conf.ps1 file sourced from the project root.
#
[CmdletBinding()]
param(
    [string]$QtDir,
    [switch]$Force
)

$ErrorActionPreference = "Stop"

#-----------------------------------------------------------------------------
# Source project-specific deploy config if present
#-----------------------------------------------------------------------------
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Definition
$RootDir   = Resolve-Path (Join-Path $ScriptDir "..\..\..")

$ConfigFile = Join-Path $RootDir "deploy.conf.ps1"
if (Test-Path $ConfigFile) {
    . $ConfigFile
}

#-----------------------------------------------------------------------------
# Configuration (overridable via environment)
#-----------------------------------------------------------------------------
$ProjectName   = $env:PROJECT_NAME   -as [string] -or "qModMaster"
$ProjectVersion= $env:PROJECT_VERSION -as [string] -or "1.0.0"
$BuildDir      = $env:BUILD_DIR      -as [string] -or (Join-Path $RootDir "build")
$DistDir       = $env:DIST_DIR       -as [string] -or (Join-Path $RootDir "dist")
$DeployDir     = $env:DEPLOY_DIR     -as [string] -or (Join-Path $RootDir "deploy")
$SrcDir        = $env:SRC_DIR        -as [string] -or $RootDir
$AppName       = $ProjectName

$BinaryPath    = Join-Path $DistDir "bin\$AppName.exe"
$ZipOut        = Join-Path $DistDir "$ProjectName-v$ProjectVersion-win64.zip"

# Runtime files copied alongside the binary
$DefaultRuntimeFiles = @("ManModbus", "qModMaster.ini", "qModmaster.exe.manifest")
$RuntimeFiles = if ($env:RUNTIME_FILES) { $env:RUNTIME_FILES -split ',' } else { $DefaultRuntimeFiles }

Write-Host "[deploy] Host OS: Windows"
Write-Host "[deploy] Project: $ProjectName v$ProjectVersion"

#-----------------------------------------------------------------------------
# Prerequisites
#-----------------------------------------------------------------------------
function Require-Tool($name, $hint) {
    if (-not (Get-Command $name -ErrorAction SilentlyContinue)) {
        throw "[deploy] ERROR: Required tool not found: $name ($hint)"
    }
}

Require-Tool "cmake" "CMake >= 3.22"
Require-Tool "ninja" "Ninja build system"
Require-Tool "7z"    "7-Zip (or use Compress-Archive fallback)"
Require-Tool "dumpbin" "MSVC dumpbin (for DLL dependency validation)"

#-----------------------------------------------------------------------------
# Locate Qt and windeployqt
#-----------------------------------------------------------------------------
if ($QtDir) {
    if (-not (Test-Path $QtDir)) { throw "[deploy] ERROR: -QtDir does not exist: $QtDir" }
    $QtInstallDir = $QtDir
} else {
    $QtInstallDir = $env:QT_DIR -as [string]
}

if (-not $QtInstallDir) {
    # Try to locate Qt via qtpaths6 on PATH
    $qtpaths = Get-Command "qtpaths6" -ErrorAction SilentlyContinue
    if ($qtpaths) {
        $QtInstallDir = & qtpaths6 --install 2>$null
    }
}

if (-not $QtInstallDir) {
    throw "[deploy] ERROR: Qt installation not found. Pass -QtDir <path> or set QT_DIR."
}

$WinDeployQt = Join-Path $QtInstallDir "bin\windeployqt.exe"
if (-not (Test-Path $WinDeployQt)) {
    throw "[deploy] ERROR: windeployqt not found at $WinDeployQt"
}

Write-Host "[deploy] Using Qt install dir: $QtInstallDir"
Write-Host "[deploy] Using windeployqt: $WinDeployQt"

#-----------------------------------------------------------------------------
# Step 1: Build and install to dist/
#-----------------------------------------------------------------------------
Write-Host "[deploy] Configuring and building in Release mode (install prefix: $DistDir)"
& cmake -S $SrcDir -B $BuildDir `
    -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_INSTALL_PREFIX=$DistDir `
    -G Ninja >$null

& cmake --build $BuildDir --config Release >$null
Write-Host "[deploy] Build complete."

Write-Host "[deploy] Installing to $DistDir"
& cmake --install $BuildDir --prefix $DistDir >$null

if (-not (Test-Path $BinaryPath)) {
    throw "[deploy] ERROR: Installed binary not found: $BinaryPath"
}

#-----------------------------------------------------------------------------
# Step 2: Copy runtime project files into dist/bin/
#-----------------------------------------------------------------------------
Write-Host "[deploy] Copying runtime project files into $DistDir\bin"
foreach ($f in $RuntimeFiles) {
    $src = Join-Path $SrcDir $f
    if (Test-Path $src) {
        Copy-Item -Recurse -Force $src (Join-Path $DistDir "bin")
        Write-Host "  copied $f"
    } else {
        Write-Host "  (skip, not found) $f"
    }
}

#-----------------------------------------------------------------------------
# Step 3: Run windeployqt on the deployed .exe
#-----------------------------------------------------------------------------
Write-Host "[deploy] Running windeployqt on $BinaryPath"
& $WinDeployQt $BinaryPath `
    --dir (Join-Path $DistDir "bin") `
    --release `
    --no-translations `
    --no-compiler-runtime 2>$null

#-----------------------------------------------------------------------------
# Step 4: Validate DLL dependencies with dumpbin /dependents
#-----------------------------------------------------------------------------
Write-Host "[deploy] Validating DLL dependencies with dumpbin /dependents"

$dllFiles = Get-ChildItem -Path (Join-Path $DistDir "bin") -Filter "*.dll" -File
$missing = @()

foreach ($dll in $dllFiles) {
    $dependents = & dumpbin /dependents $dll.FullName 2>$null
    foreach ($line in $dependents) {
        if ($line -match "^\s+(\S+\.dll)\s*$") {
            $dep = $Matches[1]
            $depPath = Join-Path (Join-Path $DistDir "bin") $dep
            if (-not (Test-Path $depPath)) {
                $missing += "$dep (required by $($dll.Name))"
            }
        }
    }
}

if ($missing.Count -gt 0) {
    Write-Host "[deploy] WARNING: Missing DLLs detected:" -ForegroundColor Yellow
    $missing | ForEach-Object { Write-Host "  - $_" -ForegroundColor Yellow }
} else {
    Write-Host "[deploy] All DLL dependencies present."
}

#-----------------------------------------------------------------------------
# Step 5: Package dist/bin/ into a ZIP
#-----------------------------------------------------------------------------
if (Test-Path $ZipOut -and -not $Force) {
    throw "[deploy] ERROR: ZIP artifact already exists: $ZipOut (use -Force to overwrite)"
}

Write-Host "[deploy] Creating ZIP package: $ZipOut"

# Use 7-Zip if available, otherwise PowerShell Compress-Archive
$binDir = Join-Path $DistDir "bin"
if (Get-Command "7z" -ErrorAction SilentlyContinue) {
    & 7z a -tzip $ZipOut (Join-Path $binDir "*") >$null
} else {
    Compress-Archive -Path (Join-Path $binDir "*") -DestinationPath $ZipOut -Force
}

if (-not (Test-Path $ZipOut)) {
    throw "[deploy] ERROR: ZIP was not produced: $ZipOut"
}

$size = (Get-Item $ZipOut).Length
$sizeMb = [math]::Round($size / 1MB, 2)
Write-Host "[deploy] ZIP created: $ZipOut ($sizeMb MB)"

#-----------------------------------------------------------------------------
# Done
#-----------------------------------------------------------------------------
Write-Host "[deploy] Done. Artifact: $ZipOut"
