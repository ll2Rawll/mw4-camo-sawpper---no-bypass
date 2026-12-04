# Supplemental report: what it establishes and what it does not

The second attachment is a four-page follow-up from the same described IDA
analysis. It contains no binary, embedded files, or download links. It does not
repeat the executable SHA-256, so the prototype associates it with the first
report's A142B0C7 Steam build; this association still needs binary verification.

## New reported findings

- The camo loader uses asset type `0x71` and fills a table with at most 8191 slots.
  The loaded count and pointers are runtime data, so the executable alone does
  not provide a fixed list of usable numeric IDs.
- Non-null entries can be filtered using the reported default/none hash
  `0x7E0137D62354ADF9`, ignoring the high bit of the name hash. This gives a
  concrete loaded-ID selection strategy without blindly assuming IDs 1, 2, 3 work.
- Model fields +65 and +72 are reported as a filter-model count and `XModel**`
  pointer. Setting both to zero selects the unfiltered path in the existing
  per-model applicator. The earlier generic `mode`/`extra` API names are retained
  for source compatibility and now documented with these meanings.
- Repeated calls to the override on an existing DObj may accumulate override
  nodes. The natural-rebuild prototype therefore only modifies the arguments of
  an existing weapon-builder invocation and forwards the original call once.

These are report-derived findings, not independently observed game behavior.
The new [Windows runtime](WINDOWS_RUNTIME.md) implements that limited path,
with exact-file hash, instruction, call-target, and decoded-global checks before
hook installation. Its loaded-ID selection operates on the current table at the
eligible callback; it does not retain asset pointers between rebuilds.

## Still unresolved

The supplement explicitly says the immediate first-person refresh mechanism
remains behind unreadable/protected code paths and needs live validation. It does
not supply a verified refresh setter or a complete tested enclosing-pointer
resolver. Neither is needed for the implemented natural-rebuild approach, and
neither is implemented. Xbox PC remains unsupported by the experimental runtime.

## Validation boundary

The implementation can be compiled and its buffer/catalog logic tested without
the binary. Those checks cannot establish game ABI correctness, object lifetimes,
model scope, or visual results. No claim of a working in-game swapper follows
from this document or a successful build.

Supplement PDF SHA-256:
`fb4f2d5c427dcc9f6797fc7254f4a2183bb34f1b2b6e25b854f2c436768bfe94`.
