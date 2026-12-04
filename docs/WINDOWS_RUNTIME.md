# Experimental Steam runtime: natural weapon rebuilds

The optional `camo_runtime.dll` implements a report-based prototype for the Steam
executable whose SHA-256 is:

```text
A142B0C7F3CAF01F845E0C011DBF14F8224B612602F513966AE39278B909AD77
```

It selects a loaded camo and writes the complete override payload when one of
the two reported weapon-builder call sites invokes the material-override function.
The original function is always forwarded once with its original arguments.
It does not force a rebuild or call the override repeatedly on an existing DObj.

**The project now includes `camo_launcher.exe` and a player-control window.**
See the [player guide](PLAYER_GUIDE.md) for normal use. The launcher checks the
game build, uses conventional Windows LoadLibraryW loading, and invokes the
exported `CamoOpenPlayerInterface` bootstrap. The controls run on their own thread
inside the target process, in a separate native window rather than a render overlay.
Process-access failures are reported without escalation or bypass. Source/build
success is not evidence of in-game compatibility.

## Build on Windows

Install Visual Studio 2022 C++ tools, CMake 3.20+, and Git. In an x64 Native Tools
Command Prompt at the repository root:

```bat
cmake -S . -B build-runtime -A x64 -DCAMO_BUILD_WINDOWS_RUNTIME=ON
cmake --build build-runtime --config Release
ctest --test-dir build-runtime -C Release --output-on-failure
```

The DLL and launcher are `build-runtime\Release\camo_runtime.dll` and
`build-runtime\Release\camo_launcher.exe`. The CMake build downloads
MinHook at pinned commit `c3fcafdc10146beb5919319d0683e44e3c30d537` (v1.3.4).
An internet connection is needed for that first dependency fetch. Keep
[THIRD_PARTY_NOTICES.txt](../THIRD_PARTY_NOTICES.txt) with any binary distribution.

The normal `build-windows.cmd` continues to build only the offline tool and tests.

The repository's **Actions → Build and test** workflow also builds the runtime on
Windows and runs the core tests and unrelated-host rejection test. A successful
run publishes the `camo-runtime-windows-x64-experimental` artifact for 30 days.
It contains the DLL, import library, guard-test executable, API header, runtime
guide, and third-party notices. These checks do not run the game.

The additional `camo-player-windows-x64-experimental` artifact contains the
launcher, DLL, player guide, build information, and notices. A fixture suite
tests loading and export invocation in a harmless child process, Unicode DLL
paths, reuse of an already loaded DLL, missing files/exports, the build guard,
and UI input/status behavior. The preview screenshot uses simulated data.

## Host lifecycle and controls

The API is in [runtime_api.hpp](../include/camo/runtime_api.hpp). Use it from an
existing in-process host that has loaded this DLL; the included launcher is
another entry path. Do not call initialization or
shutdown from `DllMain` or while holding loader-lock-sensitive callbacks.

1. Call `CamoInitialize()` after normal module initialization. Return **0** means
   initialization succeeded; the override selection starts disabled. A nonzero
   return is a failure code. Hashing the on-disk executable may take time.
2. Call `CamoSelectNext()` to request the next loaded, non-default camo, or
   `CamoSelectId(id)` for a specific nonzero ID. A `true` return means the request
   was queued, not that a camo was found or applied.
3. Wait for a natural rebuild through a supported weapon builder. A weapon change
   may cause one, but that behavior has not been tested here. Controls do not
   force an immediate visual update. Read status and selected ID after the callback.
4. `CamoDisable()` queues disabling. It stops future overrides when that request
   is processed; it does not undo the existing DObj's material state immediately.
5. Call `CamoShutdown()` to stop further processing and disable the hook. It waits
   for any payload-writing section to finish. Restarting requires a new process.

The DLL pins itself once the hook is prepared. Shutdown deliberately keeps the
DLL and trampoline allocated until process exit, so an in-flight original call
cannot return into freed code. Do not forcibly unmap either. No shutdown code
waits for the whole original game function to return.

Only the latest unprocessed selection/next/disable request is kept. Repeated
“next” requests before a rebuild coalesce into one step. Invalid or unavailable
selections clear the current choice and make the callback pass through; request
a selection again after the catalog is loaded.

`CamoGetSelectedId()` reports the last resolved ID. `CamoGetLoadedCount()` reports
the last observed table count, not the number of usable non-default entries.
`CamoGetAppliedRebuildCount()` counts payload-write batches, not verified visual
changes. Names are not enumerated by this implementation; it exposes numeric IDs.
`CamoGetPendingAction()` reports 0 (none), 1 (select ID), 2 (next), or 3 (disable).

`CamoOpenPlayerInterface(nullptr)` is a DWORD-compatible Windows thread entry.
It initializes the runtime, then starts or reopens its control window. Return 0
means the window was opened or a reopen was requested; 12 means window creation
failed and 13 means startup is still pending. Other errors are the existing
runtime codes. It does no work from DllMain. The launcher uses an absolute DLL
path beside its EXE, resolves the Windows loader's owning module in the target
to account for ASLR/forwarded exports, and finds the remote HMODULE using module
enumeration rather than truncating it to a 32-bit thread exit value. A timeout
does not cancel a remote thread; a pending path allocation is retained until
process exit so that thread cannot read freed memory. The DLL remains loaded
for the game session. Replacing it requires a game restart.

## Status codes

| Code | Meaning / next step |
| --- | --- |
| 0 | Ready; or a payload-write batch completed. |
| 1 | Initialize has not completed successfully. |
| 2 | Executable hash or PE layout differs from the reported build. Stop; collect new evidence. |
| 3 | Executable could not be read/hashed. No hook was installed. |
| 4 | Initialization failed to access/allocate required data. |
| 5 | Expected instructions, calls, or decoded globals do not match. No hook was installed. |
| 6 | Hook installation or shutdown failed. Check the host/lifecycle; do not assume active operation. |
| 7 | Initialized with no selection, or a disable request was processed. |
| 8 | The reported camo table is unloaded, unreadable, or has an unsupported count. |
| 9 | Requested/previous ID is missing, default, or unreadable. |
| 10 | Model buffer/count failed validation, or a C++ payload error occurred. |
| 11 | Shutdown completed. The DLL cannot restart in this process. |
| 12 | Player control window could not be created (bootstrap result). |
| 13 | Player control startup is still pending (bootstrap result). |

`CamoGetStatus()` returns the last status; status can change when a callback runs.

## Checks and exact implementation scope

- Initialization hashes the **actual host executable on disk** and requires the
  report's hash, AMD64/PE32+ format, and reported SizeOfImage.
- It checks the lookup/caller/material-override patterns at the reported RVAs,
  resolves the lookup call, and checks both weapon-builder calls resolve to the
  material override. It does not perform or claim a whole-image uniqueness scan.
- Count/table globals are decoded from the checked lookup instructions and must
  equal the report's locations. The old unidentified-build candidates are unused.
- On each eligible rebuild, it reads the current table, rejects count >8191,
  reserves ID zero, and skips null/default assets by their reported name hash.
  It uses the shared table directly instead of invoking the lookup function from
  an arbitrary control thread. Asset pointers are not cached between rebuilds.
- Only calls returning to the two documented weapon-builder call sites are
  modified. Other callers pass through. This is report-based scoping, not a
  verified guarantee that every affected model is the desired viewmodel.
- The full payload uses pointer + enable flag + zero filter count/pointer, as
  described by the supplement. Counts outside 1..255 are rejected. Bounds and
  writable-memory checks do not prove ownership or eliminate lifetime races.
- It never writes a speculative refresh byte, resolves the protected `cg_t`
  pointer, or attempts to decrypt code. Existing override nodes are not repeatedly
  appended by a timer: the game drives the original override invocation.

## Validation limits

Portable selection/payload tests exercise holes, default hashes, wraparound,
missing assets, bounded counts, stale fields, and buffer limits. The Windows guard
test runs in its own ordinary executable and must reject that executable before
hook installation. Neither test proves the report's function ABI or runtime layout.

The complete project was cross-compiled for Windows x64 with Zig 0.13.0's Clang
toolchain on Linux. All 229 portable core/catalog checks also passed on Linux,
including AddressSanitizer/UndefinedBehaviorSanitizer. Cross-compilation does not
execute the Windows DLL; see the Actions run for native build/test results.

The supplied documents remain secondary evidence; no game executable was attached.
In-game validation of catalog lifetime, callback arguments, model scope, requests,
and shutdown remains outstanding. Immediate refresh and Xbox PC support are not
implemented.
