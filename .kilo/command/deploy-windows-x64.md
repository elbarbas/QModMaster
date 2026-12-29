---
description: Deploy qModMaster for Windows x64 (win64) and produce only the ZIP artifact.
---

# Deploy qModMaster - Windows x64 (ZIP only)

## Objective

Build, validate, and package qModMaster as a standalone Windows x64 (win64) release and produce exactly one distributable artifact: `dist/qModMaster-v<version>-win64.zip`. Do not produce an AppImage, installer, MSI, or any other platform artifact.

Authoritative skill: `.kilo/skills/qt-deploy/SKILL.md` (Windows section). This workflow is self-contained; follow the commands and acceptance checks below without needing to read the skill first.

## Target and artifact contract

- Target platform: Windows 10+ x64 (`AMD64`) with 64-bit PowerShell 5.1+ or PowerShell 7+ (`pwsh`).
- Run natively on the target Windows x64 machine. No cross-compilation.
- Project version: parsed at runtime from `project(qModMaster VERSION 1.1.0 LANGUAGES C CXX)` in `CMakeLists.txt`. Current version is `1.1.0`; never hard-code the version.
- Required final artifact: `dist/qModMaster-v<version>-win64.zip` (currently `dist/qModMaster-v1.1.0-win64.zip`).
- ZIP layout: the contents of `dist/bin/` at the ZIP root (no wrapper folder, no `bin/` prefix). This includes `qModMaster.exe`, Qt DLLs, Qt plugins under subdirectories (`platforms/`, `imageformats/`, `translations/`, `qml/`, etc.), and runtime project files (`ManModbus/`, `qModMaster.ini`, `qModmaster.exe.manifest`) when present.
- Intermediate output under `build/` and `dist/` (including `dist/bin/`) is expected; only the ZIP is a distributable artifact.
- Do not create or produce any Linux artifact (no `.AppImage`, no Linux `.zip`, no `tar.*`).

## Prerequisites

Verify these before running; if something is missing, fix it and rerun:

- 64-bit Windows and 64-bit PowerShell: `[Environment]::Is64BitOperatingSystem` and `[Environment]::Is64BitProcess` must both be true, and the effective architecture (`PROCESSOR_ARCHITEW6432` when set, otherwise `PROCESSOR_ARCHITECTURE`) must be `AMD64`. The deployment script aborts otherwise.
- CMake >= 3.16 on `PATH` (`cmake --version`).
- Build toolchain:
  - Ninja on `PATH` if `build\CMakeCache.txt` does not already exist (the script adds `-G Ninja` only for a fresh build directory).
  - For an MSVC Qt kit (e.g. `msvc2022_64`): a 64-bit Visual Studio Developer PowerShell (or initialized x64 developer environment) so `cl.exe`, `link.exe`, and the Windows SDK are available. If the current shell cannot build with MSVC, report that the deployment must be run from a 64-bit Developer PowerShell.
  - For a MinGW Qt kit (e.g. `mingw_64`): the MinGW toolchain (`gcc`, `g++`, Ninja/make) on `PATH`.
- A 64-bit Qt installation matching the toolchain: Qt 5 or Qt 6. The project's CMake defaults to `QT_MAJOR_VERSION=AUTO`, which prefers Qt 6 and falls back to Qt 5. The installation must contain `<QtDir>\bin\windeployqt.exe`. Typical kits: `C:\Qt\6.7.0\msvc2022_64`, `C:\Qt\6.7.0\mingw_64`, `C:\Qt\5.15.2\msvc2019_64`.
- A DLL dependency validator: `dumpbin` (auto-located through Visual Studio's `vswhere` when not on `PATH`) or `objdump` (on `PATH` or at `<QtDir>\bin\objdump.exe`). Dependency validation must actually run; a log warning that validation was skipped is a failure for this workflow.
- Optional project config `deploy.conf.ps1` in the project root. Do not create it unless the user requests config overrides.

Configuration precedence (lowest to highest): built-in defaults < `deploy.conf.ps1` < environment variables < command line.

Supported environment variables: `PROJECT_NAME`, `PROJECT_VERSION`, `BUILD_DIR`, `DIST_DIR`, `DEPLOY_DIR`, `SRC_DIR`, `RUNTIME_FILES` (comma-separated), `QT_DIR`, `QT_MAJOR_VERSION`, `FORCE`.

## Inputs and configuration

- `-QtDir <path>` or `QT_DIR`: explicit Qt installation directory. Required when Qt cannot be auto-detected. Auto-detection probes `qtpaths6`, `qmake6`, `qtpaths`, and `qmake` on `PATH` for `QT_INSTALL_PREFIX`.
- `-QtMajorVersion 5|6` or `QT_MAJOR_VERSION`: force the Qt major version. Omit to use CMake's AUTO selection (prefer Qt 6, fall back to Qt 5). The script forwards this as `-DQT_MAJOR_VERSION=<value>`.
- `-Force` or `FORCE=1|true|yes`: overwrite an existing ZIP artifact. Omit initially; add only when overwriting is intended.
- Invocation arguments (substituted for `$ARGUMENTS` when run as `/deploy-windows-x64`): if any Qt path, Qt major version, or force request is supplied, map it to the flags above. Never relax the ZIP-only contract.

## Procedure

Run all commands from the project root (the directory containing `CMakeLists.txt`; in this workspace `C:\github\QModMaster`).

1. Verify the host is 64-bit Windows x64 in 64-bit PowerShell and that CMake is available:

```powershell
$hostArch = if ($env:PROCESSOR_ARCHITEW6432) { $env:PROCESSOR_ARCHITEW6432 } else { $env:PROCESSOR_ARCHITECTURE }
if (-not ([Environment]::Is64BitOperatingSystem -and [Environment]::Is64BitProcess) -or $hostArch -ne 'AMD64') {
    throw "deploy-windows-x64 requires 64-bit Windows (AMD64) and 64-bit PowerShell; found $hostArch"
}
cmake --version
```

2. Determine the Qt installation:
   - If a Qt path is known, pass it with `-QtDir`.
   - Otherwise the script probes `qtpaths6`, `qmake6`, `qtpaths`, and `qmake` on `PATH`.
   - If auto-detection cannot work, locate the installed Qt kit (for example under `C:\Qt\<version>\<kit>`) and pass its directory as `-QtDir`. Do not pass a nonexistent path.

3. Run the deployment script. Primary command with an explicit Qt kit:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\.kilo\skills\qt-deploy\scripts\deploy.ps1 -QtDir "C:\Qt\<version>\<kit>"
```

If Qt auto-detection is configured (a matching `qmake`/`qtpaths` is on `PATH`), omit `-QtDir`:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\.kilo\skills\qt-deploy\scripts\deploy.ps1
```

Append optional parameters when needed, for example:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\.kilo\skills\qt-deploy\scripts\deploy.ps1 -QtDir "C:\Qt\<version>\<kit>" -QtMajorVersion 6 -Force
```

Notes:
- The host check in step 1 must pass before launching `powershell.exe`, so the child PowerShell process is also 64-bit.
- `.kilo\skills\qt-deploy\scripts\deploy_windows.ps1` is an equivalent dispatcher with the same parameters.
- `.kilo\skills\qt-deploy\scripts\deploy.sh` (MSYS2/MinGW/Git Bash) delegates to `deploy_windows.ps1`; the format flags it accepts are ignored because Windows always produces only the win64 ZIP.

4. Wait for the command to finish and inspect the exit code and output. The run succeeded only if the process exits with code 0 and the final line is `[deploy] Done. Artifact: <path to win64.zip>`.

5. The script performs these steps in order:
   1. Configures and builds `qModMaster` in Release mode into `build/` (with `-DBUILD_TESTING=OFF`, generator `Ninja` for a fresh build directory, Qt prefix from `-QtDir`/`QT_DIR`/probe) and installs to `dist/`.
   2. Copies runtime files (`ManModbus`, `qModMaster.ini`, `qModmaster.exe.manifest`) from the project root into `dist/bin/` when present.
   3. Runs `windeployqt.exe` on `dist/bin/qModMaster.exe` with `--dir dist/bin --release` to collect Qt DLLs, plugins, QML, and translations.
   4. Validates `dist/bin/qModMaster.exe` and every `dist/bin/**/*.dll` with `dumpbin /dependents` or `objdump -p`. Dependencies found in `dist/bin/` or Windows system directories (`System32`, `SysWOW64`) are accepted; `api-ms-win-*` and `ext-ms-win-*` DLLs are skipped; any other missing DLL is an error.
   5. Packages the contents of `dist/bin/` at the ZIP root into `dist/qModMaster-v<version>-win64.zip`.

6. Do not run the Linux deployment script and do not create AppImage or Linux archive artifacts.

## Verification (must pass)

Run this in the project root after the script exits:

```powershell
$VERSION = (Select-String -Path .\CMakeLists.txt -Pattern 'project\([^)]*VERSION\s+([0-9.]+)' |
    ForEach-Object { $_.Matches.Groups[1].Value } | Select-Object -First 1)
$zip = ".\dist\qModMaster-v$VERSION-win64.zip"

if (-not (Test-Path -LiteralPath $zip)) { throw "Missing artifact: $zip" }
if ((Get-Item -LiteralPath $zip).Length -le 0) { throw "Empty artifact: $zip" }

Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [System.IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $zip))
try {
    $entries = @($archive.Entries | ForEach-Object { $_.FullName })
} finally {
    $archive.Dispose()
}

if ($entries -notcontains 'qModMaster.exe') { throw "qModMaster.exe is not at the ZIP root" }
if ($entries | Where-Object { $_ -like 'bin/*' -or $_ -like 'bin\*' }) { throw "ZIP entries are wrapped in a bin/ folder" }
if (-not ($entries | Where-Object { $_ -match '^Qt[56]Core\.dll$' })) {
    throw "Qt Core DLL (Qt6Core.dll or Qt5Core.dll) is not at the ZIP root"
}

Write-Output "OK: $zip ($((Get-Item -LiteralPath $zip).Length) bytes, $($entries.Count) entries)"
```

Acceptance criteria:

- The verification commands derive `<version>` from `CMakeLists.txt` (currently `1.1.0`). If `PROJECT_VERSION` was explicitly overridden via `deploy.conf.ps1` or the environment, substitute that configured version in the ZIP path.
- The deployment command exited with code 0.
- The log contains `All DLL dependencies present.` and does not contain the warning `Neither dumpbin nor objdump found; skipping DLL dependency validation.`
- The ZIP exists, is non-empty, contains `qModMaster.exe` at its root, contains `Qt6Core.dll` or `Qt5Core.dll` at its root, and has no `bin/` wrapper prefix.
- The log ends with `[deploy] Done. Artifact:` pointing to `dist\qModMaster-v<version>-win64.zip`.
- No AppImage or Linux artifact was created by this workflow.

## Error handling

- `ZIP artifact already exists: ... (use -Force to overwrite)`: rerun with `-Force` only if overwriting is intended; otherwise move or remove the old ZIP.
- `Qt installation not found` or `windeployqt not found at ...`: pass the correct `-QtDir` (or set `QT_DIR`). The directory must exist and contain `bin\windeployqt.exe`.
- `A 64-bit Windows OS and 64-bit PowerShell are required` or `Unsupported Windows architecture`: run the workflow on 64-bit Windows x64 in 64-bit PowerShell; do not target 32-bit/x86 or ARM64.
- `CMake configure failed` or `CMake build failed`: verify the compiler toolchain matches the Qt kit (MSVC kit with a 64-bit Developer PowerShell; MinGW kit with MinGW on `PATH`), Ninja is available for a fresh build, and `-QtDir` points to the matching Qt installation. Fix the environment and rerun; add `-Force` only if a ZIP already exists.
- `Missing DLLs detected` or skipped DLL validation warning: do not bypass or hand-package. Ensure `windeployqt.exe` is from the same Qt kit, ensure `dumpbin` or `objdump` is available (run from a Visual Studio Developer PowerShell or place `objdump.exe` in `<QtDir>\bin`), then rerun with `-Force`.
- `Requested Qt ...` mismatch or configure selecting the wrong Qt: confirm the requested `-QtMajorVersion` is installed in the given Qt directory and matches the compiler kit; omit `-QtMajorVersion` to use AUTO.
- Never work around failures by manually zipping an unvalidated `dist\bin/`, and never substitute another archive format.

## Constraints

- Do not modify application source, `CMakeLists.txt`, or `.kilo/skills/qt-deploy/scripts/*` unless the user explicitly requests it; report blockers instead.
- Produce only the Windows x64 ZIP from this workflow. Do not create AppImage, MSI, installer, or Linux artifacts.
- Do not skip or fake validation; every acceptance criterion above must pass before reporting success.

## Reporting

On success, report: target platform (`Windows x64 / win64`), Qt kit/version used (from the script log), the exact ZIP artifact path and size, the number of ZIP entries, and confirmation that DLL validation passed and only the ZIP was produced.

On failure, report the failing step, the exact error output, and the corrective action needed. Do not claim success unless every verification check above passes.
