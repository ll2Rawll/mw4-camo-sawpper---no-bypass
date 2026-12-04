# Finding camo signatures: a beginner's guide

[Watch/download the 90-second illustrated guide](media/signature-guide.mp4) · [Video transcript](VIDEO_TRANSCRIPT.md) · [Copy the AI prompt](AI_HANDOFF.md)

[![Watch the illustrated guide](media/signature-guide.png)](media/signature-guide.mp4)

The video is a silent, captioned overview, not a recording of a successful MW4 port.
Follow the steps below for the details. You do not need to write C++ to collect
the evidence, but identifying the correct functions requires code analysis.
This repository does not yet contain verified MW4 signatures.

## First: what are you looking for?

A **signature** is a pattern of machine-code bytes used to locate code inside a
specific executable. It is not a camo ID. A **camo ID** is the number passed to a
lookup function to select a camo. A **field offset** is a position inside an object.

The old method needs three things. These names describe their intended roles;
you might only see names like `FUN_140123456` in Ghidra.

| Target | What needs to be established |
| --- | --- |
| `BG_Camo_GetCamo` | Function that accepts a camo identifier and returns the corresponding camo data. |
| `DObjSetCamoMaterialOverride` | Function that consumes model information and applies material/camo overrides. |
| Viewmodel refresh field | Byte field used to request rebuilding the viewmodel's material overrides, plus the correct object base. |

## 1. Get the tools and identify your file

Download this repository using **Code → Download ZIP** and extract it. Download
[Ghidra's release ZIP](https://github.com/NationalSecurityAgency/ghidra/releases)
and install the Java version named in its included Getting Started instructions.

Open your game's installation folder through Steam or the Xbox PC app. Make an
analysis copy of the actual game executable. Do not choose the launcher or an
uninstaller. If you cannot identify it, collect the executable filenames and ask
for help instead of guessing. Analyze Steam and Xbox PC separately.

Open PowerShell in the extracted repository folder and run this, replacing the
example path with your copied executable's actual path:

```powershell
.\tools\Collect-Build.ps1 -Launcher Steam -ExecutablePath 'D:\Analysis\actual-game.exe' -OutputPath '.\steam-build.json'
```

For Xbox PC, use `-Launcher XboxPC` and `-OutputPath '.\xbox-build.json'`.
Keep the generated JSON. It records the file version and SHA-256 fingerprint;
it does not discover any signatures. If PowerShell blocks the script, share the
error and collect the executable's version from Properties and its hash with
`Get-FileHash -Algorithm SHA256 -LiteralPath 'D:\Analysis\actual-game.exe'`.

**You should have:** a known executable copy and a report identifying it.

## 2. Open the copy in Ghidra

1. Start `ghidraRun.bat`.
2. Choose **File → New Project → Non-Shared Project** and give it a name.
3. Choose **File → Import File** and select your executable copy.
4. Check the import summary. A recognized x64 Windows executable should import
   as Portable Executable with a 64-bit x86 language. If it appears only as raw
   binary or has an unexpected architecture, share the summary before proceeding.
5. Open the imported program in CodeBrowser and accept **Auto-Analysis**. Wait for
   it to finish. Keep both the **Listing** and **Decompiler** panels visible.

Listing contains assembly and addresses. Decompiler contains Ghidra's reconstructed
C-like explanation, not the original source code. Incomplete or protected code may
not analyze usefully; record the errors rather than treating random bytes as code.

**You should have:** readable functions, or an import/analysis report explaining
what stopped you. That report is useful even if you cannot finish the next steps.

## 3. Find candidates, then check what they do

If an experienced contributor supplies a candidate pattern, open **Search → Memory**
in CodeBrowser, select hexadecimal input, and search the imported program's code.
Use **Search All** so you can record every match. Use that dialog's F1 help for its
wildcard syntax. In this project's own scanner, `?` and `??` each mean one unknown byte.
The word “Memory” here refers to the imported program; you do not need a live debugger.

The [original forum post](https://www.unknowncheats.me/forum/call-of-duty-black-ops-7-a/783276-cod-camo-spoof-cycle-method.html)
supplied MW3/BO6 patterns. They are historical search leads, not MW4 signatures.
No match means that lead did not work for this file. Multiple matches mean the
pattern is ambiguous. One match is only a candidate, not proof of its purpose.

If you have no candidate, use **Search → for Strings** to look for relevant camo
or material text, if present. Follow references to those strings and inspect the
referencing functions and their callers. A string mentioning “camo” can belong
to UI, logging, or asset loading; it does not establish the required function.
Functions can also be in another module. Missing names or strings are normal.

For each candidate, collect its Listing, Decompiler output, and callers. Look for
evidence of the role in the table above: where the camo ID comes from, how the
returned value is used, and how model/material data flows between functions.
The refresh candidate also needs evidence of where the same field is read and
cleared. A generic instruction writing `1` to a byte is not enough.

**Beginner stopping point:** if you cannot explain a candidate's purpose, keep its
status as **candidate** and use the [AI handoff](AI_HANDOFF.md). Do not rename it
as a confirmed MW4 function merely because its bytes matched.

## 4. Turn a verified candidate into a signature

An experienced reviewer or an AI with the supplied code can help with this step.

1. Select a distinctive run of complete instructions in the verified function
   or its caller. Copy the instruction bytes from Listing.
2. Record whether the first byte is a **function entry**, a **call instruction**,
   or an instruction **inside** a function. These are not interchangeable.
3. Replace operands expected to change, such as address-dependent displacements,
   with `??`. Preserve enough distinctive bytes to avoid unrelated matches.
   Do not wildcard bytes blindly; explain each mask using the decoded instruction.
4. Search all relevant executable code again. Require one match in the documented
   scan scope and verify it is the same function. Record the scope and match count.
5. Repeat separately for each exact build you claim to support. A signature that
   works on one build is not automatically valid on another launcher or update.

**Made-up example, not a game signature:**

```text
Instruction bytes: E8 12 34 56 00 48 85 C0
Candidate pattern: E8 ?? ?? ?? ?? 48 85 C0
```

The `E8` is a call instruction; the following four bytes encode a signed relative
distance. The pattern locates the call site, not directly the called function.
That short example may match many places; it is not ready to use as a signature.

For an actual `E8 rel32`, decode:

```text
target = call_address + 5 + signed_32_bit_displacement_at(call_address + 1)
RVA    = address_in_Ghidra - image_base_in_Ghidra
```

RVA means relative virtual address. Save it with the module identity and image
base. A raw PE file offset is different; do not interchange the two. Ghidra loads
PE sections, but this repository's offline CLI does not parse PE section mappings.

## 5. Collect the layout and refresh evidence too

A function signature alone cannot finish the port. Supply evidence for the model
record size, camo-pointer field offset, override-flag offset, true array length,
function parameters, and object lifetimes. The old `80 / 56 / 64` values have not
been verified for MW4.

For the refresh flag, copy the complete instruction and its context. Record the
object base and decoded field displacement separately. The old post's `+21` and
`+4` describe where to read a displacement in those old instructions; they are
not MW4 field offsets. Always decode the actual instruction in your build.

## 6. Hand off the evidence

Fill in [SIGNATURE_REPORT.md](SIGNATURE_REPORT.md), attach the small assembly and
decompiler excerpts, and give your AI the [ready-to-copy prompt](AI_HANDOFF.md).
Use text files where possible; screenshots are useful for import errors, but
text preserves all instruction bytes and addresses. Share only material you
can share; the template does not require publishing a whole game executable.

You can submit a partial report. Write **unknown** for missing values. A build
report alone identifies the executable; it cannot establish the missing functions.

After review, verified findings can inform a build-specific integration. Editing
the profile JSON does not activate anything: the offline program does not load
those profiles or install hooks. The optional [Windows runtime](WINDOWS_RUNTIME.md)
has one explicit report-derived build binding and an included player launcher;
it still requires in-game validation. Finding a signature alone does not establish compatibility.

## Quick troubleshooting

| What happened | What to do next |
| --- | --- |
| The old function name is absent | Use code references; stripped functions may only have generated names. |
| A pattern finds nothing | Record “no match” and the build hash; do not invent a replacement. |
| A pattern finds several places | Record them; use verified surrounding instructions to distinguish them. |
| One match appears | Check function behavior and callers before labeling it verified. |
| Ghidra shows errors or mostly undefined data | Share the import summary and errors; do not assume analysis succeeded. |
| The AI returns a ready-made offset without evidence | Ask which supplied instruction establishes that value. Leave it unknown if unsupported. |

Tool instructions: [Ghidra's official beginner guide](https://ghidra.re/ghidra_docs/GhidraClass/Beginner/Introduction_to_Ghidra_Student_Guide.html)
covers importing, auto-analysis, byte searches, instruction searches, and references.
