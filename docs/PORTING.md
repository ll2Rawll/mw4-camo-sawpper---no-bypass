# MW4 camo port project — experimental integration

New to disassembly? Start with the [beginner signature guide](SIGNATURE_GUIDE.md),
[illustrated video](media/signature-guide.mp4), and [AI handoff prompt](AI_HANDOFF.md).

Buildable C++17 code for the camo method supplied in the conversation. An optional
[experimental Windows runtime](WINDOWS_RUNTIME.md) now implements the natural-rebuild
path. **In-game behavior remains unverified.** The reusable code and offline inspector work;
MW4 function signatures, calling conventions, object lifetimes, model layout,
and refresh field have not been independently established. A [Steam analysis
report](REPORT_REVIEW_A142B0C7.md) supplies excerpts and claims, but no binary or
IDA database was attached. Steam and Xbox PC remain unverified.

The default build is the offline tool. The optional runtime installs a hook only
after its host calls initialization and the exact Steam file/code checks pass.
The player launcher supplies conventional Windows DLL loading and a separate
control window; see the [player guide](PLAYER_GUIDE.md). The profile JSON files are tracking documents, not
runtime configuration. See its documentation for scope and lifecycle requirements.

## Build on Windows

Install Visual Studio 2022 Build Tools with **Desktop development with C++**.
Open its **x64 Native Tools Command Prompt**, change to the repository root, and run:

```bat
build-windows.cmd
```

This builds `build\camo_inspect.exe`, builds `build\camo_tests.exe`, and runs
the tests. The full CMake project was cross-compiled for Windows x64 on Linux;
see the repository's Build and test Actions workflow for native Windows results.

Alternatively, with CMake 3.20+ and a C++17 compiler:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On Linux/macOS, run `bash build.sh`. The direct build requires no dependencies
beyond a C++17 compiler. CMake also builds the reusable `camo_core` library.

## Implemented code

- `apply_camo_payload`: serializes the full reported 24-byte payload, including
  caller-supplied mode and extra values and cleared reserved bytes. Requires an
  explicit stride and payload offset; see the [report review](REPORT_REVIEW_A142B0C7.md).
- `apply_camo`: legacy pointer/flag-only primitive, insufficient for the newly
  reported payload. Writes a caller-supplied 64-bit camo address and override flag
  to every model entry, after checking the entire buffer capacity and layout.
  Uses byte writes instead of unaligned pointer dereferences.
- `request_refresh`: writes a one-byte refresh flag at a supplied field offset.
  The caller must use the correct object base and request it on the proper game
  thread when selection changes; no forced per-frame refresh is implemented.
- `CamoCycle`: cycles a caller-supplied list of IDs, including wraparound.
  No MW4 camo IDs are assumed or provided.
- `find_loaded_camo` / `next_loaded_camo`: select from caller-supplied current
  asset data, skipping holes and the reported none/default hash with bounded scans.
- Pattern parser and unique-match scanner, little-endian signed displacement
  reader, and `E8 rel32` call-target decoder.
- Tests for bounds, overflow counts, aliasing/alignment, unchanged surrounding
  memory, invalid layouts, ambiguity, backward calls, and cycle wraparound.

Buffer lengths and non-null checks do **not** prove arbitrary game pointers are
valid. Callers must provide accessible memory and correct lifetimes. The API
is single-threaded. Do not let C++ exceptions escape through a game hook.

## Identify your installed builds

In PowerShell, substitute the actual game executable path from your install:

```powershell
.\tools\Collect-Build.ps1 -Launcher Steam -ExecutablePath 'D:\ActualGameFolder\actual-game.exe' -OutputPath '.\steam-build.json'
.\tools\Collect-Build.ps1 -Launcher XboxPC -ExecutablePath 'D:\ActualXboxFolder\actual-game.exe' -OutputPath '.\xbox-build.json'
```

The script reads that file's version and SHA-256 and writes a local JSON report.
It does not upload anything or include your full installation path in the report.
Use the game's executable, not the Steam or Xbox launcher. File version fields
may be blank; the SHA-256 still identifies the file. `-SteamBuildId` is optional.
The script has not been executed on Windows in this environment.

## Inspect a flat image offline

```text
camo_inspect image.bin "E8 ? ? ? ? 8B 48 ?" --call
camo_inspect image.bin "41 C6 84 24 ? ? ? ? ?" --i32 4
```

These are **illustrations using old pattern fragments**, not MW4 signatures.
The inspector accepts a file containing a flat memory image and prints offsets
relative to its first byte. It rejects missing or ambiguous matches. `--i32 N`
reads the signed four-byte value at `match + N`; `--call` resolves an E8 call.
Neither operation proves that the matched code has the intended function.

Raw PE files use section file offsets that can differ from virtual offsets.
Do not use `--call` output from a raw `.exe` as a runtime address. This program
does not parse PE sections or acquire a process-memory image.

## What is still needed for a real MW4 integration

For each supported executable build, inspect the relevant code to establish:

1. Camo lookup and material-override functions, exact calling conventions and
   parameters, and a unique signature or verified module-relative address.
2. Model record stride, camo-pointer field, override-flag field, and true array
   bounds. The report claims `80/56/64` plus fields at +65 and +72, but these
   remain report-derived assumptions in our synthetic tests.
3. Refresh field offset, correct enclosing object, its lifetime, and valid thread.
4. Validate the experimental hook and original-function trampoline. It forwards
   the original arguments once even when the override is disabled or rejected;
   shutdown disables it while retaining its code until process exit.
5. In-game checks for both builds: disabled behavior, valid/invalid camo IDs,
   viewmodel-only targeting if desired, model/weapon changes, immediate refresh,
   and teardown without dangling callbacks.

The old post's MW3 `match + 21` and BO6 `match + 4` refer to displacement locations,
not the displacement values or absolute refresh addresses. Those old instructions
do not establish the MW4 offsets. A build report alone also cannot supply them;
the relevant executable code/disassembly is required next.

## Validation status

Only the reusable implementation and offline CLI can be checked here. Synthetic
tests are not evidence of compatibility with Steam or Xbox PC MW4. The project
intentionally contains no guessed replacement MW4 signatures.
