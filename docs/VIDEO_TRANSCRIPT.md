# Illustrated video transcript

[Watch/download the video](media/signature-guide.mp4). Silent slides; 90 seconds total.
This overview is illustrated, not a screen recording of MW4 analysis.
For complete instructions, use [the written guide](SIGNATURE_GUIDE.md).

## 00:00 — Finding camo signatures

- A beginner's route from a game file to an evidence report.
- A signature locates code. A camo ID selects a camo.
- Illustrated overview: no verified MW4 signatures are shown.

Read docs/SIGNATURE_GUIDE.md alongside this video.

## 00:10 — Know your exact build

- Copy the actual game executable into an analysis folder.
- Run tools/Collect-Build.ps1 with its real path.
- Keep the version + SHA-256 report. Separate Steam and Xbox PC.

The build report identifies a file; it does not find signatures.

## 00:20 — Open the file in Ghidra

- Install Ghidra and its required Java version.
- File > New Project > Non-Shared. Then File > Import File.
- Check the format and architecture. Open it and run Auto-Analysis.

If import or analysis fails, save the summary and errors.

## 00:30 — Find a candidate

- Have a candidate pattern? Use Search > Memory > Search All.
- Otherwise, inspect relevant strings and their code references.
- Old MW3 / BO6 patterns are leads, not verified MW4 signatures.

No match? Record that result. Do not invent replacement bytes.

## 00:40 — A match is not proof

- Inspect the function, its callers, and how its data is used.
- Check the intended role: lookup, material override, or refresh.
- Cannot explain it yet? Mark it candidate and ask for review.

Keep assembly addresses, full instruction bytes, and decompiler text.

## 00:50 — Build a distinctive pattern

- Start from complete instructions in a verified candidate.
- Mask changing operands only when the instruction explains why.
- Record whether it matches an entry, a call, or inside a function.

This step needs code analysis. Use the detailed guide or AI prompt.

## 01:00 — Check every claimed build

- Search the documented code scope and count every match.
- Confirm a unique match still identifies the correct function.
- Record the module, image base, RVA, and any call resolution.

RVA means relative virtual address. It is not a raw file offset.

## 01:10 — Give your AI real evidence

- Fill in docs/SIGNATURE_REPORT.md; unknown is a valid answer.
- Attach build JSON, assembly, decompiler output, and callers.
- Paste docs/AI_HANDOFF.md into your AI conversation.

An AI cannot infer your installed build's offsets from its name.

## 01:20 — Finish the evidence first

- Verify model stride, pointer and flag fields, and refresh object.
- Keep verified, candidate, and unknown findings separate.
- Live integration and in-game testing remain separate work.

Start here: docs/SIGNATURE_GUIDE.md | ll2Rawll

## Rebuild the video

Run `python3 tools/make-guide-video.py` from the repository root on Linux.
Requires Python with Pillow, FFmpeg with libx264, and DejaVu Sans fonts at
`/usr/share/fonts/truetype/dejavu`. The script includes the slide text and regenerates
the MP4, thumbnail, and this transcript. It does not inspect game files.
