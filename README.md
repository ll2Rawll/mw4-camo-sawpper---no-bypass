# MW4 Camo Swapper — No Bypass

C++17 camo toolkit and experimental Steam runtime by [ll2Rawll](https://github.com/ll2Rawll).

**Status: experimental implementation; in-game behavior unverified.** The optional Windows DLL applies a selected loaded camo during reported weapon-rebuild callbacks on one exact Steam build. It requires an in-process host; no loader, UI, immediate refresh, Xbox runtime, or anti-cheat bypass is included.

## Included

- Camo-ID cycling with wraparound.
- Loaded-ID selection that skips holes and the reported default camo.
- Complete 24-byte camo-payload writes with explicit mode/extra values, plus bounds-checked refresh writes.
- Offline signature scanning that rejects missing or ambiguous matches, plus signed displacement and `E8` call-target decoding.
- Build-identification script, platform profile templates, and automated core tests.

## Build

**Windows:** install Visual Studio 2022's C++ build tools, open an **x64 Native Tools Command Prompt** in the repository root, then run:

```bat
build-windows.cmd
```

**Linux/macOS:** run `bash build.sh` with a C++17 compiler installed. Both scripts build `camo_inspect` and run `camo_tests`; outputs go in `build/`. A CMake project is also included.

**Experimental Windows DLL:** follow [runtime build and host API instructions](docs/WINDOWS_RUNTIME.md). It is opt-in, requires the exact reported executable hash, and refuses initialization if the expected code differs. Selection requests take effect only on a qualifying natural rebuild; it does not repeatedly apply overrides to an existing DObj.

## Offline inspector

```text
camo_inspect image.bin "E8 ? ? ? ? 8B 48 ?" --call
```

This old example pattern is **not a verified MW4 signature**. Call resolution requires a flat mapped-memory image; raw executable file offsets can differ from runtime offsets. The tool never attaches to a game.

## Get the camo signatures

[Review of the new Steam analysis report](docs/REPORT_REVIEW_A142B0C7.md) records its build-specific findings and the payload-helper fix. The PDF contains no binary dump, so its function/layout claims remain independently unverified. The [earlier candidates](docs/STEAM_CANDIDATE_REVIEW.md) are kept separate.

The [supplement review](docs/SUPPLEMENT_REVIEW.md) explains the loaded-ID and filter-field findings used by the runtime, and why immediate refresh remains unresolved.

Start with the [easy step-by-step guide](docs/SIGNATURE_GUIDE.md) or [watch/download the 90-second illustrated video](docs/media/signature-guide.mp4). The silent video has on-screen instructions and a [text transcript](docs/VIDEO_TRANSCRIPT.md).

1. Identify your executable and collect its build report.
2. Import a copy into Ghidra and analyze it.
3. Find candidate functions, check their behavior, then derive and test unique byte patterns.
4. Share the [evidence report](docs/SIGNATURE_REPORT.md) with a contributor or use the [copy-and-paste AI prompt](docs/AI_HANDOFF.md).

No coding is needed to collect the report, but verifying a function requires code analysis. The guide explains when to hand off to someone experienced. JSON profiles are evidence records, not active configuration; the experimental runtime has one explicit build binding in its source.

**Validation:** 229 core/catalog checks passed on Linux, including AddressSanitizer/UndefinedBehaviorSanitizer; the unchanged CLI previously passed 7 checks. The full project cross-compiled for Windows x64. [GitHub Actions](https://github.com/ll2Rawll/mw4-camo-sawpper---no-bypass/actions/workflows/build.yml) builds/tests on Windows and publishes an experimental DLL artifact when successful. In-game compatibility remains untested. Buffer checks do not validate arbitrary game pointers.

See [porting notes](docs/PORTING.md) for CMake commands, build-report examples, API details, and integration requirements.
