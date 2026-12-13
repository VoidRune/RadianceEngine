import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from concepts import PILOT

CHROME = r"C:\Program Files\Google\Chrome\Application\chrome.exe"
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "assets", "Icons"))


def ramp(rgb, fid):
    r, g, b = [((rgb >> s) & 255) / 255 for s in (16, 8, 0)]
    tab = lambda v: f"0 {v * 0.28:.3f} {v * 0.58:.3f} {v:.3f} {v + (1 - v) * 0.72:.3f}"
    return (f'<filter id="{fid}" color-interpolation-filters="sRGB"><feComponentTransfer>'
            f'<feFuncR type="table" tableValues="{tab(r)}"/><feFuncG type="table" tableValues="{tab(g)}"/>'
            f'<feFuncB type="table" tableValues="{tab(b)}"/></feComponentTransfer></filter>')


def page(body, filters, width):
    return (f'<!DOCTYPE html><html><head><style>body{{margin:0;background:#0b0e15;font-family:Segoe UI,sans-serif;color:#cdd6e6;width:{width}px}}'
            '.row{display:flex;align-items:center;gap:10px;margin:6px 10px}.lab{width:150px;font-size:14px;font-weight:600}'
            '.cell{display:flex;align-items:center;justify-content:center;background:radial-gradient(circle,#161d2c,#0b0e15 70%);border:1px solid #1e2738;border-radius:8px}'
            f'</style></head><body><svg width="0" height="0" style="position:absolute">{filters}</svg>{body}</body></html>')


def shoot(html_path, png_path, w, h):
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files",
                    f"--screenshot={png_path}", f"--window-size={w},{h}", "file:///" + html_path.replace("\\", "/")],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main():
    concepts = os.path.join(ROOT, "Concepts")
    svg = os.path.join(concepts, "svg")
    tmp = os.path.join(concepts, "_render.html")
    only = set(sys.argv[1:])
    for key, _, _, color, *_ in PILOT:
        if only and key not in only:
            continue
        body = f'<img src="svg/{key}.svg" style="display:block;width:1024px;height:1024px;filter:url(#c)">'
        with open(tmp, "w", encoding="utf-8") as fh:
            fh.write(page(body, ramp(color, "c"), 1024))
        shoot(tmp, os.path.join(concepts, key + ".png"), 1024, 1024)
    rows, filters = [], []
    for i, (key, _, kind, color, name, _) in enumerate(PILOT):
        filters.append(ramp(color, f"f{i}"))
        cells = "".join(f'<div class="cell" style="width:{s + 24}px;height:{s + 24}px"><img src="svg/{key}.svg" style="width:{s}px;filter:url(#f{i})"></div>' for s in (128, 80, 44))
        rows.append(f'<div class="row"><div class="lab" style="color:#{color:06x}">{name}<br><small style="color:#6b7891">{kind}</small></div>{cells}</div>')
    half = (len(rows) + 1) // 2
    body = f'<div style="display:flex"><div>{"".join(rows[:half])}</div><div>{"".join(rows[half:])}</div></div>'
    with open(tmp, "w", encoding="utf-8") as fh:
        fh.write(page(body, "".join(filters), 1060))
    shoot(tmp, os.path.join(concepts, "_sheet.png"), 1060, half * 164 + 20)
    os.remove(tmp)


if __name__ == "__main__":
    main()
