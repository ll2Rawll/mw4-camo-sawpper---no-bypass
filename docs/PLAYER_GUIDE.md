# MW4 Camo — player guide

This experimental Windows x64 package includes **camo_launcher.exe** and
**camo_runtime.dll**. It opens a separate control window while the game runs;
it is not a graphics overlay drawn inside the game. Use Alt+Tab to reach it.

## Start

1. Extract the entire ZIP to a folder. Keep the EXE and DLL together.
2. Start the supported Steam game normally and wait for it to finish loading.
3. Run **camo_launcher.exe**. Select the running **cod.exe** process. Use
   **Refresh** if it does not appear yet.
4. Click **Open camo controls**. The launcher checks the executable hash, loads
   the adjacent DLL, and opens its control window. The DLL checks the game code
   again before installing its override hook.
5. Click **Next loaded** to request an available camo, or enter a numeric camo ID
   and click **Apply ID**. Empty/default entries are skipped when cycling.
6. Wait for a qualifying weapon rebuild. A weapon swap may trigger one, but this
   has not been verified in-game. There is no forced immediate refresh.

If another camo request is made before a rebuild, the latest request replaces the
earlier one. Repeated Next clicks before a rebuild coalesce into one step.

**Disable overrides** queues disabling at the next supported rebuild. It does
not instantly restore a material on an existing weapon. Closing the control
window keeps the current selection active; click **Open camo controls** in the
launcher to reopen it. Closing the launcher does not unload the DLL. Restart the
game to unload it or change to another DLL version.

## Try the interface without the game

Click **Preview interface**, or run `camo_launcher.exe --preview`. This is a
clearly labeled demonstration using simulated IDs. It never opens a game process
or loads the runtime DLL. Preview results do not establish in-game compatibility.

## Status messages

- **Selection queued / waiting for a weapon rebuild:** the request is accepted,
  but it has not reached a supported rebuild callback yet.
- **Selection applied:** a payload-write batch completed; the counter measures
  those writes, not a verified visual change.
- **Camo catalog unavailable:** wait for assets/map loading, then request again.
- **Camo unavailable/default:** try Next loaded. Names are not listed; this build
  uses numeric IDs.
- **Unsupported build:** the launcher refuses to load into that executable.
- **Windows refused access/loading:** normal process access or DLL loading was
  denied. No bypass or alternate loading technique is attempted.
- **Loading timed out:** a Windows loader thread may still be running. Do not
  repeatedly retry; restart the game before another attempt.

## Requirements and current limits

- Windows 10/11 **x64**, with the Microsoft Visual C++ x64 runtime installed.
  The DLL imports MSVCP140.dll, VCRUNTIME140.dll, and VCRUNTIME140_1.dll.
- The exact reported **Steam** executable SHA-256:
  `A142B0C7F3CAF01F845E0C011DBF14F8224B612602F513966AE39278B909AD77`.
  Newer updates and Xbox PC builds are not automatically compatible.
- Normal Windows process access must be available. There is no privilege
  escalation, anti-cheat bypass, stealth loading, or manual mapping.
- This is a control window, not an in-game overlay. Global hotkeys and camo names
  are not included.
- The loader and interface are tested using a harmless test process and a mock
  camo backend. **Actual game loading and visual behavior remain unverified.**

[Source and build instructions](https://github.com/ll2Rawll/mw4-camo-sawpper---no-bypass)
· [Developer runtime API](https://github.com/ll2Rawll/mw4-camo-sawpper---no-bypass/blob/main/docs/WINDOWS_RUNTIME.md)

Keep THIRD_PARTY_NOTICES.txt with redistributed copies.
