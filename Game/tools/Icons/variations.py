import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib

CHROME = r"C:\Program Files\Google\Chrome\Application\chrome.exe"
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "assets", "Icons", "Spells"))
STYLES = ["emblem", "ink", "facet", "painted", "engraved", "glass", "filament", "sculpted", "stardust", "scene"]
SPELLS = [("ember_bolt", "variations_ember"), ("hex_shield", "variations_hex"), ("comet", "variations_comet")]


def shoot(html, png, w, h):
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files", f"--screenshot={png}", f"--window-size={w},{h}",
                    "file:///" + html.replace("\\", "/")], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main():
    only = set(sys.argv[1:])
    for spell, module in SPELLS:
        if only and spell not in only:
            continue
        out = os.path.join(ROOT, spell)
        os.makedirs(out, exist_ok=True)
        cells = ""
        for i, fn in enumerate(importlib.import_module(module).ICONS):
            name = f"{i + 1:02d}_{STYLES[i]}.svg"
            with open(os.path.join(out, name), "w", encoding="utf-8") as fh:
                fh.write(fn())
            src = f"{spell}/{name}"
            cells += (f'<div><img src="{src}" width="290"><br><img src="{src}" width="84"> <img src="{src}" width="56"> <img src="{src}" width="36"> <b>{i + 1} {STYLES[i]}</b></div>')
        page = os.path.join(ROOT, "_sheet.html")
        with open(page, "w", encoding="utf-8") as fh:
            fh.write('<body style="margin:10px;background:#12151d;color:#dde;font:15px Segoe UI;display:grid;grid-template-columns:repeat(5,290px);gap:14px">' + cells)
        shoot(page, os.path.join(ROOT, f"_{spell}.png"), 1530, 800)
        os.remove(page)


main()
