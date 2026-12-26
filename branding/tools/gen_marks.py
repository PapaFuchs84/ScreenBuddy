#!/usr/bin/env python3
"""Erzeugt cpp/src/brand_marks.inc aus screenbuddy-icon.svg und fuchslabs-zeichen.svg (Pfade bleiben zeichengenau)."""
import re, pathlib
ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT.parent / "cpp" / "src" / "brand_marks.inc"

def elems(svg):
    out = []
    for m in re.finditer(r'<(path|rect)\b([^>]*?)/?>', svg):
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(2)))
        out.append((m.group(1), a))
    return out

def col(v):
    if v in (None, "none"): return 0
    v = v.lstrip("#")
    if len(v) == 3: v = "".join(c * 2 for c in v)
    return 0x1000000 | int(v, 16)       # Bit 24 = gesetzt

def ops(svg):
    lines = []
    for kind, a in elems(svg):
        if kind != "path": continue
        d = re.sub(r"h0(?![\d.])", "h0.01", a["d"])
        sw = float(a.get("stroke-width", 0) or 0)
        stroke = col(a.get("stroke")) if sw > 0 else 0
        lines.append(f'    {{R"p({d})p", 0x{col(a.get("fill")):X}u, 0x{stroke:X}u, {sw}f, {1 if a.get("stroke-linecap") == "round" else 0}}},')
    return "\n".join(lines)

tile = (ROOT / "screenbuddy-icon.svg").read_text(encoding="utf-8")
zeichen = (ROOT / "fuchslabs-zeichen.svg").read_text(encoding="utf-8")
OUT.write_text(
    "// © 2026 FuchsLabs – erzeugt von branding/tools/gen_marks.py, nicht von Hand ändern.\n"
    "// Pfade stammen zeichengenau aus branding/screenbuddy-icon.svg und branding/fuchslabs-zeichen.svg.\n"
    "// Farbwert: Bit 24 gesetzt = Farbe 0xRRGGBB, 0 = keine.\n"
    "struct MarkOp { const char* d; unsigned fill; unsigned stroke; float sw; int round_cap; };\n"
    "inline constexpr MarkOp SCREENBUDDY_OPS[] = {\n" + ops(tile.split("<g", 1)[1]) + "\n};\n"
    "inline constexpr MarkOp ZEICHEN_OPS[] = {\n" + ops(zeichen) + "\n};\n", encoding="utf-8", newline="\n")
print("geschrieben", OUT)
