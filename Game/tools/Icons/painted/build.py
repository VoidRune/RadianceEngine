import concurrent.futures
import importlib
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

CHROME = r"C:\Program Files\Google\Chrome\Application\chrome.exe"
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", "assets", "Icons", "Painted"))
PICKS = {"ember_bolt": 2, "crystal_sword": 5, "frost_rift": 1, "dark_orb": 2, "comet": 4, "purple_fireball": 1, "ashlings": 1, "eclipse": 3, "frost_nova": 1, "ice_spear": 1, "arc_lightning": 2,
         "storm_strike": 1, "void_gaze": 2, "obsidian_blades": 1, "earth_spike": 4, "hex_shield": 1, "diamond_ward": 1, "shadow_step": 3, "chronobreak": 2}
MODULES = ["fire_spells", "ice_spells", "void_spells", "storm_spells", "shadow_spells", "time_spells"]


def shoot(html, png, w, h, tag):
    profile = os.path.join(os.environ["TEMP"], "iconshot_" + tag)
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files", f"--user-data-dir={profile}", f"--screenshot={png}", f"--window-size={w},{h}",
                    "file:///" + html.replace("\\", "/")], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def build(spell, fns, png):
    out = os.path.join(ROOT, spell)
    os.makedirs(out, exist_ok=True)
    cells = ""
    for i, fn in enumerate(fns):
        with open(os.path.join(out, f"{i + 1}.svg"), "w", encoding="utf-8") as fh:
            fh.write(fn())
        if png:
            page = os.path.join(out, f"_{i}.html")
            with open(page, "w", encoding="utf-8") as fh:
                fh.write(f'<body style="margin:0"><img src="{i + 1}.svg" width="512" height="512" style="display:block">')
            shoot(page, os.path.join(out, f"{i + 1}.png"), 512, 512, spell)
            os.remove(page)
        src = f"{spell}/{i + 1}.svg"
        cells += f'<div><img src="{src}" width="380"><br><img src="{src}" width="64"> <img src="{src}" width="40"> {spell} {i + 1}</div>'
    page = os.path.join(ROOT, f"_{spell}.html")
    with open(page, "w", encoding="utf-8") as fh:
        fh.write('<body style="margin:8px;background:#12151d;color:#dde;font:15px Segoe UI;display:grid;grid-template-columns:repeat(5,380px);gap:8px">' + cells)
    shoot(page, os.path.join(ROOT, f"_{spell}.png"), 1950, 470, spell)
    os.remove(page)
    return spell


def pick():
    out = os.path.join(ROOT, "..", "Picks")
    os.makedirs(out, exist_ok=True)
    for spell, i in PICKS.items():
        shutil.copy2(os.path.join(ROOT, spell, f"{i}.png"), os.path.join(out, spell.title().replace("_", "") + ".png"))


def main():
    if "--pick" in sys.argv:
        return pick()
    args = [a for a in sys.argv[1:] if a != "--png"]
    jobs = []
    for m in MODULES:
        if os.path.exists(os.path.join(HERE, m + ".py")):
            for spell, fns in importlib.import_module(m).SETS.items():
                if not args or spell in args:
                    jobs.append((spell, fns))
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        for r in pool.map(lambda j: build(*j, "--png" in sys.argv), jobs):
            print(r)


main()
