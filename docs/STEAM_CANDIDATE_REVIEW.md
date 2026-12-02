# Steam signature candidates: review and missing evidence

These patterns were supplied by the repository owner, who identified the launcher
as **Steam**. They have not been matched against an executable. The exact build,
module name, SHA-256, address kind, and match counts are unknown.

The [candidate JSON](../profiles/mw4-steam-candidate.json) preserves the supplied
patterns and offsets. It is an evidence record, not runtime configuration. The
existing Steam and Xbox PC profiles remain unverified.

## Supplied locations

| Reported role | Reported offset | Status |
| --- | --- | --- |
| BG_Camo_GetCamo | `0xA914BC0` | Candidate function |
| BG_Camo_GetCamo call site | `0xA9B58D1` | Candidate E8 call |
| DObjSetCamoMaterialOverride | `0xC0EDB40` | Candidate function; prototype unresolved |
| Refresh instruction sequence | `0x1F90F24` | Candidate instruction location, not a decoded field offset |

Do not add a module base to these numbers until their meaning is confirmed.
Raw file offsets, RVAs, and virtual addresses are different.

## What the fixed bytes tell us

### Lookup function

The prefix decodes as:

```asm
mov eax, ecx
lea rax, [rax + rax*4]
shl rax, 3
add rax, qword ptr [rip + disp32]
```

It zero-extends the input's low 32 bits, scales the resulting index by 40, and
adds a value loaded through a RIP-relative address. That is consistent with a
table lookup, but does not establish the table's identity or the whole function's
behavior. The displacement and subsequent instructions are missing.

**40 is not evidence of the DObj model-record size.** The old model layout
`80 / 56 / 64` remains unverified.

### Lookup call-site consistency

If both lookup locations are in the same virtual address space, and the call
directly targets the supplied lookup entry:

```text
displacement = 0xA914BC0 - (0xA9B58D1 + 5)
             = -0xA0D16
expected call bytes = E8 EA F2 F5 FF
```

These are calculated bytes, not bytes read from a game file. Compare them with the
actual first five bytes at the call site. If they differ, investigate the build,
module, address interpretation, or an intermediate target instead of forcing the
two locations to agree.

### Material-override prototype needs review

The prefix saves registers, pushes three registers, and subtracts `0x30` from RSP.
The pushes and subtraction together lower RSP by `0x48`. It then executes:

```asm
movsd xmm2, qword ptr [rsp + 0x70]
```

**If the signature begins at function entry**, this reads `entry_rsp + 0x28`,
the fifth argument's stack slot under the standard Windows x64 calling convention.
That is evidence the original three-argument hook may have the wrong prototype.
It does not establish the complete parameter list or the meaning of that value.
We need the full function and a caller, including argument setup before its call.

### Refresh field is still unknown

The first instruction has this shape:

```asm
mov byte ptr [r12 + disp32], imm8
```

Its four-byte displacement starts at `match + 4`; its immediate byte is at
`match + 8`. Both are wildcarded in the supplied pattern. Neither the actual
offset nor whether it writes zero or one can be recovered from the pattern alone.

The second instruction is fixed:

```asm
mov byte ptr [r12 + 0xB0], 0
```

That does **not** make `0xB0` the requested refresh field. We still need evidence of
what R12 points to and where the relevant field is read and cleared.

## Smallest useful next evidence

1. Executable filename, build version, and SHA-256 from
   [Collect-Build.ps1](../tools/Collect-Build.ps1); confirm whether offsets are RVAs.
2. Actual **18 bytes** at the reported refresh match, plus surrounding assembly
   establishing R12's source and the field's use. A pattern containing question
   marks is not the actual bytes.
3. Actual call bytes at the lookup call site and the complete lookup function.
4. Complete material-override disassembly and one caller with its argument setup.
5. Model-array stride, pointer/flag fields, and array bounds supported by instructions.

Use the [beginner guide](SIGNATURE_GUIDE.md) and
[AI handoff prompt](AI_HANDOFF.md) to collect and review these.
A unique signature match and a successful compile do not establish a working port.

## Checks performed

The relative-call arithmetic was calculated independently. Fixed instruction bytes
were decoded with an x86-64 disassembler, using zeros only as temporary placeholders
for wildcards. Those placeholders are not observed game values. No MW4 binary,
signature uniqueness, or runtime behavior was tested.
