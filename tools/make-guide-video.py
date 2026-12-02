"""Rebuild the silent illustrated guide. Requires Python, Pillow, FFmpeg, DejaVu fonts.

Run from any directory: python3 tools/make-guide-video.py
This renders instructional slides; it does not capture Ghidra or inspect MW4.
"""
from pathlib import Path
import shutil
import subprocess
import tempfile

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
MEDIA = ROOT / "docs" / "media"
FONT_DIR = Path("/usr/share/fonts/truetype/dejavu")
SECONDS = 10
SLIDES = [
    ("START HERE", "Finding camo signatures", [
        "A beginner's route from a game file to an evidence report.",
        "A signature locates code. A camo ID selects a camo.",
        "Illustrated overview: no verified MW4 signatures are shown."],
        "Read docs/SIGNATURE_GUIDE.md alongside this video."),
    ("01 / IDENTIFY", "Know your exact build", [
        "Copy the actual game executable into an analysis folder.",
        "Run tools/Collect-Build.ps1 with its real path.",
        "Keep the version + SHA-256 report. Separate Steam and Xbox PC."],
        "The build report identifies a file; it does not find signatures."),
    ("02 / IMPORT", "Open the file in Ghidra", [
        "Install Ghidra and its required Java version.",
        "File > New Project > Non-Shared. Then File > Import File.",
        "Check the format and architecture. Open it and run Auto-Analysis."],
        "If import or analysis fails, save the summary and errors."),
    ("03 / SEARCH", "Find a candidate", [
        "Have a candidate pattern? Use Search > Memory > Search All.",
        "Otherwise, inspect relevant strings and their code references.",
        "Old MW3 / BO6 patterns are leads, not verified MW4 signatures."],
        "No match? Record that result. Do not invent replacement bytes."),
    ("04 / CHECK", "A match is not proof", [
        "Inspect the function, its callers, and how its data is used.",
        "Check the intended role: lookup, material override, or refresh.",
        "Cannot explain it yet? Mark it candidate and ask for review."],
        "Keep assembly addresses, full instruction bytes, and decompiler text."),
    ("05 / DERIVE", "Build a distinctive pattern", [
        "Start from complete instructions in a verified candidate.",
        "Mask changing operands only when the instruction explains why.",
        "Record whether it matches an entry, a call, or inside a function."],
        "This step needs code analysis. Use the detailed guide or AI prompt."),
    ("06 / VALIDATE", "Check every claimed build", [
        "Search the documented code scope and count every match.",
        "Confirm a unique match still identifies the correct function.",
        "Record the module, image base, RVA, and any call resolution."],
        "RVA means relative virtual address. It is not a raw file offset."),
    ("07 / HAND OFF", "Give your AI real evidence", [
        "Fill in docs/SIGNATURE_REPORT.md; unknown is a valid answer.",
        "Attach build JSON, assembly, decompiler output, and callers.",
        "Paste docs/AI_HANDOFF.md into your AI conversation."],
        "An AI cannot infer your installed build's offsets from its name."),
    ("NEXT STEPS", "Finish the evidence first", [
        "Verify model stride, pointer and flag fields, and refresh object.",
        "Keep verified, candidate, and unknown findings separate.",
        "Live integration and in-game testing remain separate work."],
        "Start here: docs/SIGNATURE_GUIDE.md | ll2Rawll"),
]


def font(size, bold=False):
    return ImageFont.truetype(str(FONT_DIR / ("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf")), size)


def wrap_pixels(draw, text, typeface, width):
    lines, line = [], ""
    for word in text.split():
        candidate = (line + " " + word).strip()
        if draw.textlength(candidate, font=typeface) > width and line:
            lines.append(line)
            line = word
        else:
            line = candidate
    return lines + [line]


def render(index, slide):
    image = Image.new("RGB", (1280, 720), "#0c1422")
    d = ImageDraw.Draw(image)
    d.rounded_rectangle((38, 30, 1242, 690), radius=24, fill="#121f32", outline="#2c4059", width=2)
    d.text((74, 58), "ll2Rawll  /  MW4 CAMO TOOLKIT", font=font(20, True), fill="#7ae3cd")
    d.text((1124, 58), f"{index+1:02d} / 09", font=font(18), fill="#a3b4c9")
    tag, title, bullets, note = slide
    d.text((74, 113), tag, font=font(18, True), fill="#91a9c9")
    d.text((74, 155), title, font=font(46, True), fill="#f0f6ff")
    y = 252
    for text in bullets:
        d.ellipse((78, y + 9, 88, y + 19), fill="#7ae3cd")
        lines = wrap_pixels(d, text, font(29), 1060)
        for line in lines:
            d.text((111, y), line, font=font(29), fill="#dce7f6")
            y += 41
        y += 26
    if y > 590:
        raise ValueError(f"Slide {index+1} overflows: {y}")
    d.line((74, 596, 1206, 596), fill="#2c4059", width=2)
    for j, line in enumerate(wrap_pixels(d, note, font(20), 1120)):
        d.text((74, 614 + j*27), line, font=font(20), fill="#a9bfd9")
    d.rectangle((74, 679, 74 + int(1132*(index+1)/len(SLIDES)), 683), fill="#7ae3cd")
    return image


def main():
    if not shutil.which("ffmpeg"):
        raise SystemExit("FFmpeg is required.")
    MEDIA.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as temporary:
        folder = Path(temporary)
        contact = Image.new("RGB", (1920, 1080), "#0c1422")
        for i, slide in enumerate(SLIDES):
            image = render(i, slide)
            image.save(folder / f"step-{i:02d}.png")
            contact.paste(image.resize((640, 360)), ((i % 3)*640, (i // 3)*360))
            if i == 0:
                image.save(MEDIA / "signature-guide.png", optimize=True)
        contact.save(ROOT.parent / "signature-guide-contact.png")
        subprocess.run([
            "ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
            "-framerate", f"1/{SECONDS}", "-i", str(folder / "step-%02d.png"),
            "-c:v", "libx264", "-preset", "slow", "-tune", "stillimage",
            "-crf", "28", "-r", "10", "-pix_fmt", "yuv420p",
            "-movflags", "+faststart", "-an", str(MEDIA / "signature-guide.mp4")
        ], check=True)
    transcript = ["# Illustrated video transcript", "",
                  "[Watch/download the video](media/signature-guide.mp4). Silent slides; 90 seconds total.",
                  "This overview is illustrated, not a screen recording of MW4 analysis.",
                  "For complete instructions, use [the written guide](SIGNATURE_GUIDE.md).", ""]
    for i, (tag, title, bullets, note) in enumerate(SLIDES):
        start = i*SECONDS
        transcript += [f"## {start//60:02d}:{start%60:02d} — {title}", ""]
        transcript += [f"- {line}" for line in bullets]
        transcript += ["", note, ""]
    transcript += ["## Rebuild the video", "",
                   "Run `python3 tools/make-guide-video.py` from the repository root on Linux.",
                   "Requires Python with Pillow, FFmpeg with libx264, and DejaVu Sans fonts at",
                   "`/usr/share/fonts/truetype/dejavu`. The script includes the slide text and regenerates",
                   "the MP4, thumbnail, and this transcript. It does not inspect game files.", ""]
    (ROOT / "docs" / "VIDEO_TRANSCRIPT.md").write_text("\n".join(transcript))
    print(f"Created {MEDIA / 'signature-guide.mp4'}")


if __name__ == "__main__":
    main()
