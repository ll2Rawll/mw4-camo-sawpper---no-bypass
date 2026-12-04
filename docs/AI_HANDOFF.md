# Copy-and-paste prompt for your AI

First attach your completed [signature report](SIGNATURE_REPORT.md), build JSON,
and any relevant Listing/Decompiler text. If you are still setting up, attach
the import summary or error instead. An AI without your files or suitable tools
cannot inspect your installed game just because you named it.

Copy this prompt:

```text
Help me collect and review build-specific evidence for this repository:
https://github.com/ll2Rawll/mw4-camo-sawpper---no-bypass

Read README.md, docs/SIGNATURE_GUIDE.md, docs/PORTING.md, and the attached report.
I am a beginner. Give me one concrete step at a time and explain unfamiliar terms.

1. Inventory the supplied files. Confirm the launcher, executable filename,
   version, SHA-256, architecture, module image base, and analysis tool version.
   Keep Steam and Xbox PC evidence separate. Ask for anything missing; do not
   claim to have accessed files or programs you cannot access.
2. If I have not imported the executable, guide me through creating a Ghidra
   project, importing the file, checking the summary, and running analysis.
   If analysis fails, diagnose the supplied report before proposing signatures.
3. Examine supplied candidate functions and callers for camo lookup, model
   material overrides, and the viewmodel refresh field. Distinguish candidates
   from verified findings. Refer to exact instructions and data flow for every
   claimed function role, parameter, stride, or field offset.
4. For each supported candidate, explain how to derive a distinctive byte
   pattern and why any operands are wildcarded. State whether the match is a
   function entry, call site, or interior instruction. Decode relative calls
   and field displacements using the actual instruction, not an old post's offsets.
5. Verify uniqueness against the supplied module if you have tools and the
   required bytes. Report the search scope, exact build, match count, and RVA.
   Otherwise say uniqueness is untested and tell me what evidence to collect.
6. Write a report separating verified, candidate, untested, and unknown values.
   Include module identity, image base, byte pattern, match location, any target
   resolution, function/caller excerpts, and the reasoning behind each finding.
7. Compare the findings with the repository's missing integration requirements.
   Explain what still needs implementing and testing. Changing the JSON profiles
   does not activate the optional Windows runtime. Read docs/WINDOWS_RUNTIME.md
   for its implemented scope and outstanding validation.

Do not fabricate signatures, camo IDs, field offsets, successful tests, or access
to my computer. Do not label a unique byte match as proof of a function's role.
Do not treat the old MW3/BO6 patterns or 80/56/64 layout as verified MW4 values.
Limit this task to offline analysis and reporting; ask before changing my files.
Start with the smallest missing piece of evidence needed to proceed.
```

If the AI can edit the repository, request documentation of the findings first.
Implementation should use only established values and preserve explicit unknowns
until there is evidence. A successful compile is not an in-game compatibility test.
