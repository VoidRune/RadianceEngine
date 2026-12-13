import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from concepts import PILOT
from render import ROOT, shoot

def pascal(key):
    return "".join(part.capitalize() for part in key.split("_"))


FRAME = "border:2px solid #c9a35a;border-radius:8px;box-shadow:0 0 0 2px #000"


def main():
    generated = os.path.join(ROOT, "Generated")
    rows = []
    for key, _, kind, color, name, _ in PILOT:
        names = (pascal(key), key)
        path = next((os.path.join(generated, n + ext) for n in names for ext in (".png", ".webp", ".jpg") if os.path.exists(os.path.join(generated, n + ext))), None)
        if not path:
            continue
        src = os.path.basename(path)
        cells = [f'<img src="../Concepts/{key}.png" style="width:128px;height:128px;border-radius:8px;opacity:0.85">',
                 f'<img src="{src}" style="width:256px;height:256px;border-radius:8px">']
        cells += [f'<img src="{src}" style="width:{s}px;height:{s}px;{FRAME}">' for s in (80, 56, 44, 28)]
        cells.append(f'<img src="{src}" style="width:56px;height:56px;{FRAME};filter:grayscale(1) brightness(0.55)">')
        rows.append(f'<div class="row"><div class="lab" style="color:#{color:06x}">{name}<br><small>{kind} · {key}</small></div>' + "".join(cells) + "</div>")
    if not rows:
        print("no generated icons yet")
        return
    html = ('<!DOCTYPE html><html><head><style>body{margin:0;background:#0b0e15;font-family:Segoe UI,sans-serif;color:#cdd6e6;padding:8px}'
            '.row{display:flex;align-items:center;gap:14px;margin-bottom:10px}.lab{width:150px;font-weight:600}small{color:#6b7891;font-weight:400}'
            '</style></head><body>' + "".join(rows) + "</body></html>")
    tmp = os.path.join(generated, "_review.html")
    with open(tmp, "w", encoding="utf-8") as fh:
        fh.write(html)
    shoot(tmp, os.path.join(generated, "_review.png"), 1020, len(rows) * 276 + 16)
    os.remove(tmp)
    print(f"{len(rows)} icons -> Generated/_review.png")


if __name__ == "__main__":
    main()
