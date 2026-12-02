# Signature evidence report — copy and fill in

Use one report per executable build. Write `unknown` rather than guessing.
Keep the template unchanged in the repository; submit your filled copy separately.

## Build identity

- Launcher: Steam / Xbox PC
- Executable/module filename:
- File/product version:
- SHA-256:
- Steam build ID, if known:
- Architecture:
- Ghidra version:
- Image base shown in Ghidra:
- Input: original on-disk PE / other (explain)
- Import summary and analysis errors:
- Build report attachment:

## Function candidate — repeat for each target

- Intended role: camo lookup / material override / refresh-related function
- Status: candidate / verified by static analysis / untested / unknown
- Module filename and SHA-256:
- Function address in Ghidra:
- Function RVA (address minus image base):
- Proposed signature, if any:
- Scan scope (sections/ranges):
- Match count and method used to count it:
- Match address and RVA:
- Match kind: function entry / call instruction / interior instruction
- If a call: instruction address, full bytes, signed displacement, resolved target:
- Calling convention, parameters, return type, and evidence:
- Why the function performs this role (cite instructions and caller behavior):
- Listing attachment (addresses + complete instruction bytes + assembly):
- Decompiler attachment:
- Caller/reference attachment:
- Other exact builds tested, if any:

## Model layout

- Record stride and supporting instructions:
- Camouflage pointer field offset and supporting instructions:
- Override flag offset and supporting instructions:
- Model count, array bounds, and evidence:
- Object ownership/lifetime evidence:

## Refresh field

- Owning object and evidence for its base:
- Full instruction bytes and assembly:
- Displacement location within the instruction:
- Decoded field offset:
- Evidence of the same field being read and cleared:
- Thread/lifetime requirements, if established:

## Findings still missing

- Unknown values:
- Ambiguous or absent matches:
- Further evidence needed:
- Runtime validation: not performed / describe actual results
