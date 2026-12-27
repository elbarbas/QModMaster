---
description: Build and run the Qt unit tests on Linux or Windows with Qt 5 or Qt 6
---
# Build and Run Unit Tests

Configure, build, and run this project's Qt Test suite with CTest, then show the
test results. The workflow must work on Linux and Windows and with either Qt 5
or Qt 6.

Invocation arguments: $ARGUMENTS

If the invocation line above is blank, use the defaults (`auto`, all tests).
Otherwise parse it as:

- Optional first token: Qt version `5`, `6`, or `auto` (default `auto`).
- Optional remaining text: a CTest test-name regex (for example `tst_rtu` or
  `tst_tcp`). If omitted, run all tests.

Before running the build/test commands, map the invocation tokens to
environment variables and use those variables in the commands below (do not
rely on shell positional parameters, which are empty in agent bash tool
calls):

- `QMOD_QT_MAJOR`: first token (`5`, `6`, or `auto`), default `auto`.
- `QMOD_TEST_FILTER`: remaining token(s), default empty.
- Examples: `/run-unit-tests 6 tst_rtu` sets `QMOD_QT_MAJOR=6` and
  `QMOD_TEST_FILTER=tst_rtu`; `/run-unit-tests 5` sets `QMOD_QT_MAJOR=5` and
  an empty filter.

Environment overrides:

- `QMOD_QT_MAJOR`: `5`, `6`, or `auto` (invocation first token wins).
- `QMOD_TEST_FILTER`: CTest regex filter (invocation remaining tokens win).
- `QMOD_BUILD_CONFIG`: `Debug` or `Release` (default `Debug`).
- `QMOD_CMAKE_PREFIX_PATH` or `CMAKE_PREFIX_PATH`: Qt installation prefix.
- `QMOD_QT_DIR`: Qt kit directory on Windows (for example
  `C:\Qt\6.8.2\msvc2022_64`).

## Requirements

- CMake 3.16 or newer, a C++17 compiler, and CTest (included with CMake).
- Qt Core, Gui, Widgets, and **Test** development files for the selected Qt
  version. The project resolves `Qt5::Test` or `Qt6::Test` only when
  `BUILD_TESTING=ON`; a missing Test module fails configure with a clear error.
- The repository's bundled libmodbus is not used by tests. Tests link the fake
  libmodbus and do not open serial ports or network sockets.
- Tests set `QT_QPA_PLATFORM=offscreen` through CTest properties, so no display
  server is required. Qt's offscreen platform plugin must be installed with the
  Qt kit.

Use a separate build directory per Qt version (`build-tests-qt5` and
`build-tests-qt6`) because the CMake cache is tied to one Qt backend. Do not
reuse the application's existing `build/` directory for a different Qt major
version.

## 1. Linux

Install the Qt development package that includes Qt Test:

```sh
# Debian / Ubuntu
sudo apt-get install qt6-base-dev        # Qt 6 (includes Qt6Test)
sudo apt-get install qtbase5-dev         # Qt 5 (includes Qt5Test)

# Arch Linux
sudo pacman -S qt6-base                  # Qt 6
sudo pacman -S qt5-base                  # Qt 5
```

Verify the Qt Test CMake package is present when using a non-standard install:

```sh
find "${CMAKE_PREFIX_PATH:-/usr}" -name 'Qt5TestConfig.cmake' -o -name 'Qt6TestConfig.cmake'
```

If Qt is installed outside the system prefix, set `CMAKE_PREFIX_PATH` or pass
`-DCMAKE_PREFIX_PATH=...`:

```sh
export CMAKE_PREFIX_PATH="/opt/Qt/6.8.2/gcc_64"   # Qt 6 example
# export CMAKE_PREFIX_PATH="/opt/Qt/5.15.2/gcc_64" # Qt 5 example
```

Configure, build, and run from the repository root:

```sh
QT_MAJOR="${QMOD_QT_MAJOR:-auto}"
BUILD_DIR="build-tests-qt${QT_MAJOR}"
BUILD_TYPE="${QMOD_BUILD_CONFIG:-Debug}"
FILTER="${QMOD_TEST_FILTER:-}"
QT_PREFIX="${QMOD_CMAKE_PREFIX_PATH:-${CMAKE_PREFIX_PATH:-}}"

cmake -S . -B "$BUILD_DIR" \
  -DQT_MAJOR_VERSION="$QT_MAJOR" \
  -DBUILD_TESTING=ON \
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  ${QT_PREFIX:+-DCMAKE_PREFIX_PATH="$QT_PREFIX"}

cmake --build "$BUILD_DIR" --parallel

if [ -n "$FILTER" ]; then
  ctest --test-dir "$BUILD_DIR" --output-on-failure -R "$FILTER"
else
  ctest --test-dir "$BUILD_DIR" --output-on-failure
fi
```

## 2. Windows (PowerShell)

Run these commands from a **Developer PowerShell** (or a shell where CMake, a
matching C++ compiler, and Ninja/Visual Studio are on `PATH`).

Install Qt with the Qt Online Installer and select a kit matching the compiler,
for example:

- Qt 6: `C:\Qt\6.8.2\msvc2022_64`
- Qt 5: `C:\Qt\5.15.2\msvc2019_64`
- MinGW kits: use the matching Qt `mingw*_64` kit and the matching MinGW
  compiler/toolchain.

Qt Test (`Qt5Test` / `Qt6Test`) is part of the Qt Base development kit; ensure
the selected kit includes it. Set `QMOD_QT_DIR` to the kit directory:

```powershell
$env:QMOD_QT_DIR = "C:\Qt\6.8.2\msvc2022_64"   # Qt 6 example
# $env:QMOD_QT_DIR = "C:\Qt\5.15.2\msvc2019_64" # Qt 5 example
```

Set the Qt version, build configuration, and optional filter. Also put the Qt
`bin` directory on `PATH` so test executables can load Qt DLLs and the offscreen
platform plugin during build/test:

```powershell
$QtMajor = if ($env:QMOD_QT_MAJOR) { $env:QMOD_QT_MAJOR } else { "auto" }
$BuildDir = "build-tests-qt$QtMajor"
$BuildConfig = if ($env:QMOD_BUILD_CONFIG) { $env:QMOD_BUILD_CONFIG } else { "Debug" }
$Filter = if ($env:QMOD_TEST_FILTER) { $env:QMOD_TEST_FILTER } else { "" }

$QtDir = if ($env:QMOD_QT_DIR) {
  $env:QMOD_QT_DIR
} elseif ($env:QMOD_CMAKE_PREFIX_PATH) {
  $env:QMOD_CMAKE_PREFIX_PATH
} else {
  $env:CMAKE_PREFIX_PATH
}

if ($QtDir) {
  $env:CMAKE_PREFIX_PATH = $QtDir
  $env:PATH = "$QtDir\bin;$env:PATH"
  # Optional if the Qt installation was relocated:
  # $env:QT_PLUGIN_PATH = "$QtDir\plugins"
}
```

Configure. For Ninja (single-config generator):

```powershell
cmake -S . -B $BuildDir `
  -G Ninja `
  -DQT_MAJOR_VERSION="$QtMajor" `
  -DBUILD_TESTING=ON `
  -DCMAKE_BUILD_TYPE="$BuildConfig"
```

Alternatively, for Visual Studio (multi-config generator), omit `-G Ninja` and
add the generator/architecture explicitly, for example:

```powershell
cmake -S . -B $BuildDir `
  -G "Visual Studio 17 2022" -A x64 `
  -DQT_MAJOR_VERSION="$QtMajor" `
  -DBUILD_TESTING=ON
```

For MinGW use `-G "MinGW Makefiles"` (or Ninja) with the matching Qt MinGW kit
and ensure both Qt's `bin` and MinGW's `bin` directory are on `PATH`.

Build and run. Pass `--config` / `-C` for multi-config generators; they are
ignored by single-config generators, so the same commands work for both:

```powershell
cmake --build $BuildDir --config $BuildConfig --parallel

if ($Filter -ne "") {
  ctest --test-dir $BuildDir -C $BuildConfig --output-on-failure -R $Filter
} else {
  ctest --test-dir $BuildDir -C $BuildConfig --output-on-failure
}
```

If `cmake` or `ctest` is not found, open the Visual Studio Developer PowerShell
for the compiler matching the Qt kit, or add CMake's `bin` directory to `PATH`.

## Qt 5 vs Qt 6 notes

- Force a backend with `-DQT_MAJOR_VERSION=5` or `-DQT_MAJOR_VERSION=6`, or
  leave it `auto` to prefer Qt 6 and fall back to Qt 5.
- Qt 5 requires a compiler ABI matching the Qt 5 kit (for example Qt 5.15
  `msvc2019_64` with MSVC 2019/2022-compatible toolsets, or the matching MinGW
  kit). Qt 6 requires the matching MSVC 2019+ or MinGW kit.
- Qt 5 and Qt 6 use the same source tree but must use separate build
  directories. To test both on one machine, repeat the configure/build/test
  block with `QT_MAJOR_VERSION=5` and `QT_MAJOR_VERSION=6`.
- On Linux with headless CI, the CTest environment already provides
  `QT_QPA_PLATFORM=offscreen`. If a test binary is launched manually instead of
  through CTest, set it explicitly:

```sh
QT_QPA_PLATFORM=offscreen ./build-tests-qt6/tests/tst_rtu_read_functions
```

```powershell
$env:QT_QPA_PLATFORM = "offscreen"
# Single-config generators (Ninja, MinGW Makefiles):
.\$BuildDir\tests\tst_rtu_read_functions.exe
# Multi-config generators (Visual Studio):
.\$BuildDir\tests\$BuildConfig\tst_rtu_read_functions.exe
```

- To build/run tests without the Test module, configure with
  `-DBUILD_TESTING=OFF` for a normal application build.

## Displaying results

CTest prints each test name, pass/fail status, timing, and a summary, and
`--output-on-failure` prints the failing test's full Qt Test output. Useful
inspection and filtering commands:

```sh
# List the 14 test executables without running them
ctest --test-dir "$BUILD_DIR" -N

# Run one area/label
ctest --test-dir "$BUILD_DIR" --output-on-failure -L common
ctest --test-dir "$BUILD_DIR" --output-on-failure -L rtu
ctest --test-dir "$BUILD_DIR" --output-on-failure -L tcp

# Run a single test with full Qt Test output
ctest --test-dir "$BUILD_DIR" --output-on-failure -V -R tst_rtu_read_functions
```

Windows equivalents add `-C $BuildConfig` to each `ctest` command. If any test
fails, leave the build directory in place, show the failing test's output, and
report the exit code and test name; do not treat a nonzero CTest exit code as
success.
