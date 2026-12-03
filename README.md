# MW4 Camo Swapper — No Bypass

C++17 camo-port toolkit by [ll2Rawll](https://github.com/ll2Rawll), targeting future MW4 integration on Steam and Xbox PC.

**Status: integration pending. This does not currently change camos inside MW4.** No verified MW4 addresses, injected DLL, installed hook, or anti-cheat bypass is included. Steam and Xbox PC profiles are explicitly unverified.

## Included

- Camo-ID cycling with wraparound.
- Complete 24-byte camo-payload writes with explicit mode/extra values, plus bounds-checked refresh writes.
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

## Get the camo signatures

[Review of the new Steam analysis report](docs/REPORT_REVIEW_A142B0C7.md) records its build-specific findings and the payload-helper fix. The PDF contains no binary dump, so its function/layout claims remain independently unverified. The [earlier candidates](docs/STEAM_CANDIDATE_REVIEW.md) are kept separate.

Start with the [easy step-by-step guide](docs/SIGNATURE_GUIDE.md) or [watch/download the 90-second illustrated video](docs/media/signature-guide.mp4). The silent video has on-screen instructions and a [text transcript](docs/VIDEO_TRANSCRIPT.md).

1. Identify your executable and collect its build report.
2. Import a copy into Ghidra and analyze it.
3. Find candidate functions, check their behavior, then derive and test unique byte patterns.
4. Share the [evidence report](docs/SIGNATURE_REPORT.md) with a contributor or use the [copy-and-paste AI prompt](docs/AI_HANDOFF.md).

No coding is needed to collect the report, but verifying a function requires code analysis. The guide explains when to hand off to someone experienced. Signatures alone are not a finished port: model layout, refresh-field evidence, runtime integration, and testing are still needed. The JSON profiles are tracking documents, not active configuration.

**Validation:** 211 core checks passed on Linux, including AddressSanitizer/UndefinedBehaviorSanitizer; the unchanged CLI previously passed 7 checks. Windows compilation, PowerShell execution, and in-game compatibility remain untested. Buffer checks do not validate arbitrary game pointers.

See [porting notes](docs/PORTING.md) for CMake commands, build-report examples, API details, and integration requirements.
