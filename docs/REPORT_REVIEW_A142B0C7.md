# Review of the Steam analysis report (A142B0C7)

**Follow-up:** the [supplement](SUPPLEMENT_REVIEW.md) clarifies loaded-ID selection
and the filter fields. An [experimental natural-rebuild DLL](WINDOWS_RUNTIME.md)
is now implemented. The review below records the first report's findings and gaps
at that stage; it is not a claim that the runtime has been tested in-game.

The repository owner supplied a 17-page PDF titled **MW4 (cod.exe, Steam) Offline
Camo Porting & Signature Report**. The attachment contains no embedded binary
and no download links. It is a report of another analysis session, not the game
dump or IDA database itself.

**Evidence status:** addresses, layout, function roles, uniqueness counts, and
the executable hash below are reported by the document. They have not been
independently checked against the executable here. The document's own labels
such as “Verified (static)” do not change that distinction.

## Reported build and locations

| Item | Reported value |
| --- | --- |
| Launcher/module | Steam / cod.exe |
| Executable SHA-256 | `A142B0C7F3CAF01F845E0C011DBF14F8224B612602F513966AE39278B909AD77` |
| Image base | `0x140000000` |
| PE timestamp | `0x6B0296AE` |
| Direct camo lookup RVA | `0x02B22A90` |
| Disambiguating lookup caller RVA | `0x06E8D820`, E8 instruction at match +27 |
| Primary material override RVA | `0x0B0E4990` |
| Per-model override helper RVA | `0x0B0E37F0` |
| DObjModel initializer RVA | `0x0B0F2D20` |

The [report-derived profile](../profiles/mw4-steam-report-a142b0c7.json) keeps these
claims separate from the [earlier candidates](STEAM_CANDIDATE_REVIEW.md), whose
build identity was not supplied. The locations differ; do not mix the sets.
All profile JSON files remain evidence records and are not consumed by the program.

## What could be checked without the binary

The report's three quoted relative calls are arithmetically consistent:

| Instruction VA | Quoted call bytes | Calculated target VA |
| --- | --- | --- |
| `0x146E8D83B` | `E8 50 52 C9 FB` | `0x142B22A90` |
| `0x145ECBD71` | `E8 1A 8C 21 05` | `0x14B0E4990` |
| `0x14642B7B8` | `E8 D3 91 CB 04` | `0x14B0E4990` |

The timestamp converts to 2026-11-22 07:15:58 UTC, matching the document. This
does not establish a release date or prove the file identity. The executable's
SHA-256 was quoted, not recomputed, because the executable was not attached.

The direct lookup pattern is reported to match **two** functions. The report
instead uses a unique caller pattern and decodes its E8 at match +27. A resolver
must not blindly choose the first match of the ambiguous entry pattern.

The report's new material-override candidate uses a different entry sequence
from the earlier candidate and is described as taking RCX, RDX, and R8D.
The earlier fifth-argument concern applies to the earlier bytes, not automatically
to this new function. Full function and caller exports are still needed to
independently establish the prototype and whether other inputs are consumed.

## Model payload issue and implemented change

Pages 12–13 report an 80-byte model record with a 24-byte override payload at +56:

| Relative to model | Relative to payload | Reported meaning |
| --- | --- | --- |
| +56 | +0 | 64-bit camo pointer |
| +64 | +8 | Override enabled byte |
| +65 | +9 | Mode byte |
| +66 through +71 | +10 through +15 | Reserved/padding |
| +72 | +16 | Extra 64-bit value |

The document says some disabled entries leave the other payload fields
uninitialized. Flipping only the enabled byte after writing the pointer can
therefore expose stale mode/extra values if that description is accurate.

`apply_camo_payload` now serializes all 24 bytes into caller-provided buffers.
It requires an explicit layout, camo address, mode, and extra value. It sets the
enabled byte to 1 and clears the six reserved bytes. It checks the whole record
and array capacity before writing. It does not copy the padded C++ struct.
The caller must establish the field layout and meaningful values; zero mode/extra
is not assumed to be correct for every camo or model.

The old `apply_camo` API is retained as a documented pointer/flag-only primitive;
it is insufficient for this reported payload. No live game integration calls
either helper. The new helper passed regression checks for stale data, nonzero
mode/extra values, record boundaries, unaligned buffers, and rejecting invalid
input before any write. All 211 core checks passed on Linux with and without
AddressSanitizer/UndefinedBehaviorSanitizer.

## Why this still is not an operational swapper

- The actual module/IDA database is absent, so signature uniqueness and the
  report's interpreted layouts cannot be reproduced here.
- The report explicitly leaves valid camo IDs and asset compatibility unresolved.
- It does not establish the first-person weapon refresh mechanism. Its listed
  fields refer to several different entities and paths; none is promoted to an
  active refresh offset in this project.
- It reports an obfuscated enclosing pointer and unreadable code regions. These
  observations were not independently confirmed, and no pointer-resolution or
  protected-code workaround was implemented.
- Runtime hook integration, object lifetime/thread handling, and in-game tests
  remain outstanding. Updating a JSON profile does not implement them.

## Next evidence to share

Provide the actual binary/dump with its format identified (on-disk PE, flat mapped
module, or minidump), **or** targeted IDA exports containing original bytes,
addresses, function boundaries, and caller argument setup for:

1. The camo lookup and its disambiguating caller.
2. The material override, per-model helper, and model initializer.
3. The candidate first-person refresh path and evidence establishing its object.

Include the dump's independently computed SHA-256, image base/section map, and
the analysis tool's version. A dump may have a different hash from the installed
executable; identify which file each hash belongs to. Those exports can establish
static facts, but they still do not substitute for runtime validation.

Source PDF SHA-256 (for provenance only):
`c9697deec7a032b7c923067a60088ee0f13e73eff18ab9b6b8784497b2e7911f`.
