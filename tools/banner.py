"""store/banner.png (720x320): "Wall Clock" lettered on the wall beside the clock, both drawn with
the face's own 3D model (the drawing code is taken from settings/page.html), seen at an angle so
the lettering recedes along the wall.

  python -I tools/banner.py

Writes build/banner.html and renders it with headless Edge.
"""
import subprocess
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
PAGE = ROOT / "wall_clock" / "settings" / "page.html"
EDGE = Path(r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe")
W, H = 720, 320

LOOK = {"wall": 0xEF, "rim": 0xC0, "face": 0xFF, "marks": 0xC0, "hands": 0xC0, "second": 0xF0,
        "yaw": -32, "pitch": 0, "zoom": 78, "pan_x": 27, "pan_y": 0, "persp": 7,
        "numerals": 2, "ticks": True, "seconds": False, "shadow": True}

SCRIPT = """
var RealDate = Date;
Date = function() { return new RealDate(2026, 0, 1, 10, 10, 0); };  // the classic 10:10
var SCREEN = { w: %(W)d, h: %(H)d, color: true, round: false };
var s = %(LOOK)s;
%(MODEL)s

var canvas = document.getElementById('c');
var ctx = canvas.getContext('2d');
render(ctx, %(W)d, %(H)d, s);

// The same camera as render(), to put the lettering on the wall (z = 0).
var ya = s.yaw * Math.PI / 180, d = 10.8 - 0.8 * s.persp;
var k0 = 0.44 * Math.min(%(W)d, %(H)d) * s.zoom / 100, f = k0 * d;
var cx = %(W)d / 2 + s.pan_x * %(W)d / 100, cy = %(H)d / 2;
function proj(x, y) {  // pitch is 0, so the wall's verticals stay vertical
  var x1 = x * Math.cos(ya), z1 = x * Math.sin(ya), k = f / (d - z1);
  return [cx + x1 * k, cy - y * k];
}

// Letter the words flat, then lay them on the wall one column at a time.
var X0 = -3.75, X1 = -1.32, Y0 = -0.33, Y1 = 0.33;   // the lettering's box on the wall
var TW = 2400, TH = 660;
var text = document.createElement('canvas');
text.width = TW; text.height = TH;
var t = text.getContext('2d');
t.fillStyle = 'rgb(0,85,85)';
t.textBaseline = 'middle';
t.textAlign = 'center';
t.font = 'bold 380px "Segoe UI", sans-serif';
var scale = Math.min(1, (TW - 40) / t.measureText('Wall Clock').width);
t.save(); t.translate(TW / 2, TH / 2); t.scale(scale, scale * 1.15);
t.fillText('Wall Clock', 0, 0);
t.restore();
for (var c = 0; c < TW; c++) {
  var xa = X0 + (X1 - X0) * c / TW, xb = X0 + (X1 - X0) * (c + 1) / TW;
  var p0 = proj(xa, Y1), p1 = proj(xa, Y0), p2 = proj(xb, Y1);  // ("top" is taken by window.top)
  ctx.drawImage(text, c, 0, 1, TH, p0[0], p0[1], Math.max(0.6, p2[0] - p0[0]) + 0.4,
                p1[1] - p0[1]);
}
"""


def main():
    page = PAGE.read_text(encoding="utf-8")
    a = page.index("// ----- Pebble colours")
    b = page.index("// ----- Preview -----")
    import json
    html = ("<!DOCTYPE html><html><head><meta charset='utf-8'><style>"
            "html,body{margin:0;overflow:hidden;background:#000}canvas{display:block}</style>"
            f"</head><body><canvas id='c' width='{W}' height='{H}'></canvas><script>"
            + SCRIPT % {"W": W, "H": H, "LOOK": json.dumps(LOOK), "MODEL": page[a:b]}
            + "</script></body></html>")
    out = ROOT / "build"
    out.mkdir(exist_ok=True)
    (out / "banner.html").write_text(html, encoding="utf-8")
    shot = out / "banner_shot.png"
    subprocess.run([str(EDGE), "--headless", "--disable-gpu", "--hide-scrollbars",
                    "--force-device-scale-factor=1", f"--window-size={W},{H + 200}",
                    f"--screenshot={shot}", (out / "banner.html").as_uri()],
                   check=True, capture_output=True)
    Image.open(shot).convert("RGB").crop((0, 0, W, H)).save(ROOT / "store" / "banner.png")
    print("store/banner.png")


if __name__ == "__main__":
    main()
