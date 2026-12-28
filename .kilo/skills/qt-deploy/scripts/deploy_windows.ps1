#!/usr/bin/env pwsh
#
# deploy_windows.ps1 — Windows deployment for Qt 5/6 C++/QML apps (CMake).
#
# Produces a standalone Windows 64-bit (win64) package:
#   1. Builds the app in Release mode and installs to dist/
#   2. Runs windeployqt on the deployed .exe to collect Qt DLLs, plugins,
#      QML, and translations into dist/bin/
#   3. Copies runtime project files into dist/bin/
#   4. Validates that every non-system DLL listed by dumpbin /dependents
#      (or objdump under MinGW) is present for the executable and all DLLs
#   5. Packages the contents of dist/bin/ into dist/<name>-v<ver>-win64.zip
#
# Run on the target Windows 64-bit machine using 64-bit PowerShell
# (MSVC or MinGW toolchain).
#
# Usage:
#   ./deploy_windows.ps1
#   ./deploy_windows.ps1 -QtDir "C:\Qt\<version>\msvc2022_64"
#   ./deploy_windows.ps1 -QtDir "C:\Qt\<version>\msvc2022_64" -QtMajorVersion 6
#   ./deploy_windows.ps1 -Force
#
# Configuration precedence (lowest to highest):
#   built-in defaults < deploy.conf.ps1 < environment variables < command line
#
[CmdletBinding()]
param(
    [string]$QtDir,
    [ValidateSet("5", "6")]
    [string]$QtMajorVersion,
    [switch]$Force
)

$ErrorActionPreference = "Stop"

#-----------------------------------------------------------------------------
# Locate project root and source project-specific deploy config if present
#-----------------------------------------------------------------------------
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Definition
$RootDir = $null
if (Get-Command git -ErrorAction SilentlyContinue) {
    try {
        $gitTop = & git -C $ScriptDir rev-parse --show-toplevel 2>$null
        if ($LASTEXITCODE -eq 0 -and $gitTop) {
            $RootDir = (@($gitTop)[0]).ToString().Trim()
        }
    } catch {
        $RootDir = $null
    }
}
if (-not $RootDir -or -not (Test-Path $RootDir)) {
    $RootDir = (Resolve-Path (Join-Path $ScriptDir "..\..\..\..")).Path
}

# Built-in defaults (lowest precedence)
$ProjectName = "qModMaster"
$ProjectVersion = ""
$BuildDir = Join-Path $RootDir "build"
$DistDir = Join-Path $RootDir "dist"
$DeployDir = Join-Path $RootDir "deploy"
$SrcDir = $RootDir
$RuntimeFiles = @("ManModbus", "qModMaster.ini", "qModmaster.exe.manifest")
$ForceEnabled = [bool]$Force

$ConfigFile = Join-Path $RootDir "deploy.conf.ps1"
if (Test-Path $ConfigFile) {
    . $ConfigFile
}

# Environment overrides (deploy.conf.ps1 < environment), unless overridden by
# an explicit command-line parameter.
if ($env:PROJECT_NAME)   { $ProjectName = $env:PROJECT_NAME }
if ($env:PROJECT_VERSION) { $ProjectVersion = $env:PROJECT_VERSION }
if ($env:BUILD_DIR)      { $BuildDir = $env:BUILD_DIR }
if ($env:DIST_DIR)       { $DistDir = $env:DIST_DIR }
if ($env:DEPLOY_DIR)     { $DeployDir = $env:DEPLOY_DIR }
if ($env:SRC_DIR)        { $SrcDir = $env:SRC_DIR }
if ($env:RUNTIME_FILES)  { $RuntimeFiles = @($env:RUNTIME_FILES -split ',') }
if ($env:QT_DIR -and -not $PSBoundParameters.ContainsKey("QtDir")) { $QtDir = $env:QT_DIR }
if ($env:QT_MAJOR_VERSION -and -not $PSBoundParameters.ContainsKey("QtMajorVersion")) { $QtMajorVersion = $env:QT_MAJOR_VERSION }
if ($env:FORCE -and -not $PSBoundParameters.ContainsKey("Force")) { $ForceEnabled = $env:FORCE -match '^(1|true|yes)$' }
elseif ($Force) { $ForceEnabled = $true }

if ($QtMajorVersion) {
    if ($QtMajorVersion -notin @("5", "6")) {
        throw "[deploy] ERROR: Invalid Qt major version: $QtMajorVersion (use 5 or 6)"
    }
}

# Normalize runtime file list
if ($RuntimeFiles -is [string]) {
    $RuntimeFiles = @($RuntimeFiles -split ',')
}
$RuntimeFiles = @($RuntimeFiles | ForEach-Object { $_.ToString().Trim() } | Where-Object { $_ })

# Project version: use configured value or parse project() VERSION.
if (-not $ProjectVersion) {
    $cmakeLists = Join-Path $RootDir "CMakeLists.txt"
    if (Test-Path $cmakeLists) {
        $ProjectVersion = (Select-String -Path $cmakeLists -Pattern 'project\([^)]*VERSION\s+([0-9.]+)' |
            ForEach-Object { $_.Matches.Groups[1].Value } | Select-Object -First 1)
    }
}
if (-not $ProjectVersion) {
    throw "[deploy] ERROR: Unable to determine project version from project() in $RootDir\CMakeLists.txt"
}

$AppName = $ProjectName
$BinDir = Join-Path $DistDir "bin"
$BinaryPath = Join-Path $BinDir "$AppName.exe"
$ZipOut = Join-Path $DistDir "$ProjectName-v$ProjectVersion-win64.zip"

# Ensure we are really targeting Windows 64-bit (win64).
if (-not [Environment]::Is64BitOperatingSystem -or -not [Environment]::Is64BitProcess) {
    throw "[deploy] ERROR: A 64-bit Windows OS and 64-bit PowerShell are required for the win64 package."
}
$HostArch = if ($env:PROCESSOR_ARCHITEW6432) { $env:PROCESSOR_ARCHITEW6432 } else { $env:PROCESSOR_ARCHITECTURE }
if ($HostArch -ne "AMD64") {
    throw "[deploy] ERROR: Unsupported Windows architecture: $HostArch (win64 build requires AMD64)."
}

Write-Host "[deploy] Host OS: Windows ($HostArch)"
Write-Host "[deploy] Project: $ProjectName v$ProjectVersion"

#-----------------------------------------------------------------------------
# Prerequisites
#-----------------------------------------------------------------------------
function Require-Tool($name, $hint) {
    if (-not (Get-Command $name -ErrorAction SilentlyContinue)) {
        throw "[deploy] ERROR: Required tool not found: $name ($hint)"
    }
}

Require-Tool "cmake" "CMake >= 3.16 (project minimum)"
if (-not (Test-Path (Join-Path $BuildDir "CMakeCache.txt"))) {
    Require-Tool "ninja" "Ninja build system"
}

#-----------------------------------------------------------------------------
# Locate Qt and windeployqt
#-----------------------------------------------------------------------------
if ($QtDir) {
    if (-not (Test-Path $QtDir)) { throw "[deploy] ERROR: -QtDir does not exist: $QtDir" }
    $QtInstallDir = (Resolve-Path $QtDir).Path
} else {
    $QtInstallDir = $env:QT_DIR
}

if (-not $QtInstallDir) {
    $probes = @(
        @("qtpaths6", "--query", "QT_INSTALL_PREFIX"),
        @("qmake6",   "-query",  "QT_INSTALL_PREFIX"),
        @("qtpaths",  "--query", "QT_INSTALL_PREFIX"),
        @("qmake",    "-query",  "QT_INSTALL_PREFIX")
    )
    foreach ($probe in $probes) {
        $cmd = Get-Command $probe[0] -ErrorAction SilentlyContinue
        if (-not $cmd) { continue }
        $out = & $cmd.Path $probe[1] $probe[2] 2>$null
        if ($LASTEXITCODE -eq 0 -and $out) {
            $candidate = (@($out)[0]).ToString().Trim()
            if ($candidate) { $QtInstallDir = $candidate; break }
        }
    }
}

if (-not $QtInstallDir) {
    throw "[deploy] ERROR: Qt installation not found. Pass -QtDir <path> or set QT_DIR."
}

$QtBinDir = Join-Path $QtInstallDir "bin"
$WinDeployQt = Join-Path $QtBinDir "windeployqt.exe"
if (-not (Test-Path $WinDeployQt)) {
    throw "[deploy] ERROR: windeployqt not found at $WinDeployQt"
}
$env:PATH = "$QtBinDir;$env:PATH"

Write-Host "[deploy] Using Qt install dir: $QtInstallDir"
Write-Host "[deploy] Using windeployqt: $WinDeployQt"

# Fail before the expensive build if the final ZIP already exists.
if ((Test-Path $ZipOut) -and -not $ForceEnabled) {
    throw "[deploy] ERROR: ZIP artifact already exists: $ZipOut (use -Force to overwrite)"
}

#-----------------------------------------------------------------------------
# Step 1: Build and install to dist/
#-----------------------------------------------------------------------------
Write-Host "[deploy] Configuring and building in Release mode (install prefix: $DistDir)"
$cmakeArgs = @(
    "-S", $SrcDir,
    "-B", $BuildDir,
    "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_INSTALL_PREFIX=$DistDir",
    "-DCMAKE_PREFIX_PATH=$QtInstallDir",
    "-DBUILD_TESTING=OFF"
)
if ($QtMajorVersion) {
    $cmakeArgs += "-DQT_MAJOR_VERSION=$QtMajorVersion"
}
if (-not (Test-Path (Join-Path $BuildDir "CMakeCache.txt"))) {
    $cmakeArgs += @("-G", "Ninja")
}

& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "[deploy] ERROR: CMake configure failed with exit code $LASTEXITCODE." }

& cmake --build $BuildDir --config Release
if ($LASTEXITCODE -ne 0) { throw "[deploy] ERROR: CMake build failed with exit code $LASTEXITCODE." }
Write-Host "[deploy] Build complete."

Write-Host "[deploy] Installing to $DistDir"
& cmake --install $BuildDir --prefix $DistDir
if ($LASTEXITCODE -ne 0) { throw "[deploy] ERROR: CMake install failed with exit code $LASTEXITCODE." }

if (-not (Test-Path $BinaryPath)) {
    throw "[deploy] ERROR: Installed binary not found: $BinaryPath"
}

#-----------------------------------------------------------------------------
# Step 2: Copy runtime project files into dist/bin/
#-----------------------------------------------------------------------------
Write-Host "[deploy] Copying runtime project files into $BinDir"
foreach ($f in $RuntimeFiles) {
    $src = Join-Path $SrcDir $f
    if (Test-Path $src) {
        $dest = Join-Path $BinDir (Split-Path $src -Leaf)
        if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
        Copy-Item -Path $src -Destination $BinDir -Recurse -Force
        Write-Host "  copied $f"
    } else {
        Write-Host "  (skip, not found) $f"
    }
}

#-----------------------------------------------------------------------------
# Step 3: Run windeployqt on the deployed .exe
#-----------------------------------------------------------------------------
Write-Host "[deploy] Running windeployqt on $BinaryPath"
& $WinDeployQt $BinaryPath --dir $BinDir --release
if ($LASTEXITCODE -ne 0) { throw "[deploy] ERROR: windeployqt failed with exit code $LASTEXITCODE." }

#-----------------------------------------------------------------------------
# Step 4: Validate DLL dependencies (dumpbin on MSVC, objdump on MinGW)
#-----------------------------------------------------------------------------
Write-Host "[deploy] Validating DLL dependencies"

function Find-DependencyTool {
    $cmd = Get-Command "dumpbin" -ErrorAction SilentlyContinue
    if ($cmd) { return @{ Path = $cmd.Path; Mode = "dumpbin" } }

    $cmd = Get-Command "objdump" -ErrorAction SilentlyContinue
    if ($cmd) { return @{ Path = $cmd.Path; Mode = "objdump" } }

    $pf86 = ${env:ProgramFiles(x86)}
    if ($pf86) {
        $vswhere = Join-Path $pf86 "Microsoft Visual Studio\Installer\vswhere.exe"
        if (Test-Path $vswhere) {
            $vsPath = & $vswhere -latest -products * `
                -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
                -property installationPath 2>$null | Select-Object -First 1
            if ($vsPath) {
                $msvcRoot = Join-Path $vsPath "VC\Tools\MSVC"
                if (Test-Path $msvcRoot) {
                    $candidate = Get-ChildItem -Path $msvcRoot -Filter "dumpbin.exe" -Recurse -ErrorAction SilentlyContinue |
                        Where-Object { $_.FullName -match '\\Hostx64\\x64\\dumpbin\.exe$' } |
                        Sort-Object FullName -Descending | Select-Object -First 1
                    if ($candidate) { return @{ Path = $candidate.FullName; Mode = "dumpbin" } }
                }
            }
        }
    }

    $qtObjdump = Join-Path $QtBinDir "objdump.exe"
    if (Test-Path $qtObjdump) { return @{ Path = $qtObjdump; Mode = "objdump" } }

    return $null
}

$DepTool = Find-DependencyTool
$missing = @()

if ($DepTool) {
    $systemDirs = @()
    if ($env:WINDIR) {
        $systemDirs += Join-Path $env:WINDIR "System32"
        $systemDirs += Join-Path $env:WINDIR "SysWOW64"
    }

    $filesToCheck = @()
    if (Test-Path $BinaryPath) { $filesToCheck += Get-Item $BinaryPath }
    if (Test-Path $BinDir) {
        $filesToCheck += Get-ChildItem -Path $BinDir -Filter "*.dll" -File -Recurse
    }

    foreach ($file in $filesToCheck) {
        if ($DepTool.Mode -eq "dumpbin") {
            $dependents = & $DepTool.Path /dependents $file.FullName 2>$null
            $rx = '^\s+([^\s]+\.dll)\s*$'
        } else {
            $dependents = & $DepTool.Path -p $file.FullName 2>$null
            $rx = 'DLL Name:\s*([^\s]+\.dll)'
        }
        foreach ($line in @($dependents)) {
            if ($line -match $rx) {
                $dep = $Matches[1]
                if ($dep -match '^(api-ms-win|ext-ms-win)-') { continue }

                $found = Test-Path (Join-Path $BinDir $dep)
                if (-not $found) {
                    foreach ($sysDir in $systemDirs) {
                        if (Test-Path (Join-Path $sysDir $dep)) { $found = $true; break }
                    }
                }
                if (-not $found) {
                    $missing += "$dep (required by $($file.Name))"
                }
            }
        }
    }
} else {
    Write-Host "[deploy] WARNING: Neither dumpbin nor objdump found; skipping DLL dependency validation." -ForegroundColor Yellow
}

if ($missing.Count -gt 0) {
    Write-Host "[deploy] ERROR: Missing DLLs detected:" -ForegroundColor Red
    $missing | Sort-Object -Unique | ForEach-Object { Write-Host "  - $_" -ForegroundColor Red }
    exit 1
}
Write-Host "[deploy] All DLL dependencies present."

#-----------------------------------------------------------------------------
# Step 5: Package the contents of dist/bin/ into a ZIP
#-----------------------------------------------------------------------------
Write-Host "[deploy] Creating ZIP package: $ZipOut"

if (Test-Path $ZipOut) { Remove-Item -Force $ZipOut }
Compress-Archive -Path (Join-Path $BinDir "*") -DestinationPath $ZipOut -Force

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
