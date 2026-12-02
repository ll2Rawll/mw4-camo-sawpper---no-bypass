# MW4 Camo Swapper — No Bypass

C++17 camo-port toolkit by [ll2Rawll](https://github.com/ll2Rawll), targeting future MW4 integration on Steam and Xbox PC.

**Status: integration pending. This does not currently change camos inside MW4.** No verified MW4 addresses, injected DLL, installed hook, or anti-cheat bypass is included. Steam and Xbox PC profiles are explicitly unverified.

## Included

- Camo-ID cycling with wraparound.
- Model-buffer camo writes and refresh-flag writes with bounds and layout checks.
- Offline signature scanning that rejects missing or ambiguous matches, plus signed displacement and `E8` call-target decoding.
- Build-identification script, platform profile templates, and automated core tests.

## Build

**Windows:** install Visual Studio 2022's C++ build tools, open an **x64 Native Tools Command Prompt** in the repository root, then run:

```bat
build-windows.cmd
```

**Linux/macOS:** run `bash build.sh` with a C++17 compiler installed. Both scripts build `camo_inspect` and run `camo_tests`; outputs go in `build/`. A CMake project is also included.

## Offline inspector

```text
camo_inspect image.bin "E8 ? ? ? ? 8B 48 ?" --call
```

This old example pattern is **not a verified MW4 signature**. Call resolution requires a flat mapped-memory image; raw executable file offsets can differ from runtime offsets. The tool never attaches to a game.

## Remaining work

`tools/Collect-Build.ps1` records an executable's version and SHA-256. Each build still needs verified function signatures, calling conventions, model layout, and refresh field from disassembly, followed by live hook integration and in-game tests. Profile JSON files track missing information; they are not loaded at runtime.

**Validation:** 198 core checks and 7 CLI checks passed on Linux; core checks also passed AddressSanitizer/UndefinedBehaviorSanitizer. Windows compilation, PowerShell execution, and in-game compatibility remain untested. Buffer checks do not validate arbitrary game pointers.

See [porting notes](docs/PORTING.md) for CMake commands, build-report examples, API details, and integration requirements.
