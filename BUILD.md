# Building StretchCTL

## Prerequisites

- CMake 3.16 or newer
- Ninja (recommended) or Visual Studio / MSBuild generator
- C++17 compiler targeting Windows x64:
  - MinGW-w64 GCC (`g++` 11+ with Win32/DXGI headers), **or**
  - MSVC (Visual Studio 2019 / 2022 Build Tools with Windows 10 SDK)

No third-party libraries (vcpkg, Boost, nlohmann/json, etc.) are required.

## Build Release x64 (MinGW + Ninja)

```powershell
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
```

Output binary: `build\release\stretchctl.exe`

## Build Debug x64 (MinGW + Ninja)

```powershell
cmake -S . -B build/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
```

Output binary: `build\debug\stretchctl.exe`

## Build with MSVC (Visual Studio)

```powershell
cmake -S . -B build/msvc -G "Visual Studio 17 2022" -A x64
cmake --build build/msvc --config Release
cmake --build build/msvc --config Debug
```

## Run Automated Unit Tests

```powershell
ctest --test-dir build/release --output-on-failure
# or directly:
.\build\release\stretchctl_tests.exe
```

## Create Portable ZIP Package

```powershell
mkdir dist\StretchCTL-1.0.0-win64 -Force
copy build\release\stretchctl.exe dist\StretchCTL-1.0.0-win64\
copy README.md, INSTALL.md, USAGE.md, BUILD.md, TROUBLESHOOTING.md dist\StretchCTL-1.0.0-win64\
Compress-Archive -Path dist\StretchCTL-1.0.0-win64\* -DestinationPath dist\StretchCTL-1.0.0-win64.zip -Force
```
