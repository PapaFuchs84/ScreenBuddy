#!/usr/bin/env python3
"""Erzeugt aus den SVG-Quellen die Wortmarken-Fassungen, PNG-Größen und ICO.
Aufruf: python branding/tools/build_assets.py   (benötigt Microsoft Edge, kein Pillow)
"""
import pathlib, subprocess, struct, tempfile, shutil, sys
ROOT = pathlib.Path(__file__).resolve().parent.parent
PNG = ROOT / "png"; PNG.mkdir(exist_ok=True)
SIZES = [16, 32, 48, 64, 128, 180, 192, 256, 512, 1024]
EDGE = next((p for p in (r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
                         r"C:\Program Files\Microsoft\Edge\Application\msedge.exe") if pathlib.Path(p).exists()), None)

def wortmarken():
    hell = (ROOT / "fuchslabs-logo.svg").read_text(encoding="utf-8")
    for name, a, b in (("dark", "#FF6B38", "#F3F5F9"), ("weiss", "#FFFFFF", "#FFFFFF"), ("schwarz", "#000000", "#000000")):
        (ROOT / f"fuchslabs-logo-{name}.svg").write_text(hell.replace('fill="#FA541C"', f'fill="{a}"').replace('fill="#161A23"', f'fill="{b}"'), encoding="utf-8", newline="\n")
    z = (ROOT / "fuchslabs-zeichen.svg").read_text(encoding="utf-8")
    (ROOT / "fuchslabs-zeichen-dark.svg").write_text(z.replace("#FA541C", "#FF6B38"), encoding="utf-8", newline="\n")
    (ROOT / "fuchslabs-zeichen-weiss.svg").write_text(z.replace("#FA541C", "#FFFFFF"), encoding="utf-8", newline="\n")

def render(svg: pathlib.Path, size: int, out: pathlib.Path):
    svg, out = svg.resolve(), out.resolve()
    if not EDGE: sys.exit("Microsoft Edge nicht gefunden")
    with tempfile.TemporaryDirectory() as t:
        html = pathlib.Path(t) / "x.html"
        html.write_text(f'<body style="margin:0;background:transparent"><img src="{svg.as_uri()}" width="{size}" height="{size}" style="display:block">', encoding="utf-8")
        subprocess.run([EDGE, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--default-background-color=00000000",
                        f"--window-size={size},{size}", f"--screenshot={out}", "--allow-file-access-from-files", html.as_uri()],
                       check=True, capture_output=True, timeout=60)

def ico(pngs, out):
    data = [p.read_bytes() for p in pngs]
    head = struct.pack("<HHH", 0, 1, len(data)); off = 6 + 16 * len(data); ent = b""
    for p, d in zip(pngs, data):
        s = int(p.stem.rsplit("-", 1)[1]); ent += struct.pack("<BBBBHHII", 0 if s >= 256 else s, 0 if s >= 256 else s, 0, 0, 1, 32, len(d), off); off += len(d)
    out.write_bytes(head + ent + b"".join(data))

if __name__ == "__main__":
    wortmarken()
    for stem in ("fuchslabs-icon", "screenbuddy-icon"):
        for s in SIZES:
            render(ROOT / f"{stem}.svg", s, PNG / f"{stem}-{s}.png")
    for stem in ("fuchslabs-icon", "screenbuddy-icon"):
        ico([PNG / f"{stem}-{s}.png" for s in (16, 32, 48, 64, 128, 256)], ROOT / (("favicon" if stem == "fuchslabs-icon" else "screenbuddy") + ".ico"))
    print("fertig")
