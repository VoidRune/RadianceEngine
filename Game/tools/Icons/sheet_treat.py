import os
import subprocess
import sys

CHROME = r"C:\Program Files\Google\Chrome\Application\chrome.exe"
COLUMNS = [("Original", "Original"), ("A_Painterly", "A  Painterly"), ("B_InkCel", "B  Ink + cel"), ("C_Watercolour", "C  Watercolour")]
STYLE = "body{margin:0;background:#141219;color:#cfc6b8;font:14px Segoe UI,sans-serif}h2{font-weight:600;margin:6px 0 2px}td{padding:3px;text-align:center;vertical-align:middle}.n{text-align:right;padding-right:10px;color:#9a917f;width:110px}"


def shoot(html, png, w, h):
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files", "--screenshot=" + png, "--window-size=%d,%d" % (w, h), "file:///" + html.replace("\\", "/")], check=True, capture_output=True)


def main():
    out = os.path.abspath(sys.argv[1])
    names = sorted(f[:-4] for f in os.listdir(os.path.join(out, "Original")) if f.endswith(".png"))
    half = (len(names) + 1) // 2
    head = "".join("<td><h2>%s</h2></td>" % label for _, label in COLUMNS)
    blocks = []
    for group in (names[:half], names[half:]):
        rows = "".join("<tr><td class=n>%s</td>%s</tr>" % (n, "".join("<td><img src='%s/%s.png' width=140></td>" % (d, n) for d, _ in COLUMNS)) for n in group)
        blocks.append("<table><tr><td></td>%s</tr>%s</table>" % (head, rows))
    page = "<html><head><style>%s</style></head><body><div style='display:flex;gap:20px;padding:10px'>%s</div></body></html>" % (STYLE, "".join(blocks))
    path = os.path.join(out, "_compare.html")
    open(path, "w").write(page)
    shoot(path, os.path.join(out, "_compare.png"), 1600, 1700)

    rows = []
    for d, label in COLUMNS:
        big = "".join("<img src='%s/%s.png' width=72 style='border-radius:50%%;box-shadow:0 0 0 2px #b8954f'>" % (d, n) for n in names)
        small = "".join("<img src='%s/%s.png' width=44 style='border-radius:7px;box-shadow:0 0 0 2px #6d6a7a'>" % (d, n) for n in names)
        rows.append("<h2>%s</h2><div style='display:flex;gap:8px;margin:6px 0'>%s</div><div style='display:flex;gap:10px;margin:8px 0 4px'>%s</div>" % (label, big, small))
    page = "<html><head><style>%s</style></head><body style='padding:12px 16px'>%s</body></html>" % (STYLE, "".join(rows))
    path = os.path.join(out, "_ingame.html")
    open(path, "w").write(page)
    shoot(path, os.path.join(out, "_ingame.png"), 1660, 720)


if __name__ == "__main__":
    main()
