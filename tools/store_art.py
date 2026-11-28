"""Store art from the emulator shots that tools/store_shots.sh takes (build/shots):

  store/screenshots/<platform>_N.png       five looks per watch
  store/screenshots/<platform>_0_shuffle.gif   six shuffled looks, one after another
  store/icon_large.png (144x144), store/icon_small.png (48x48)
  store/banner.png (720x320)

  python -I tools/store_art.py
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
SHOTS = ROOT / "build" / "shots"
STORE = ROOT / "store"
PLATFORMS = ["basalt", "chalk", "diorite", "emery", "flint", "gabbro"]
FONTS = Path("C:/Windows/Fonts")


def shot(name):
    return Image.open(SHOTS / f"{name}.png").convert("RGB")


def screenshots():
    out = STORE / "screenshots"
    out.mkdir(parents=True, exist_ok=True)
    for p in PLATFORMS:
        for n in range(1, 6):
            shot(f"{p}_store_{n}").save(out / f"{p}_{n}.png")
        frames = [shot(f"{p}_gif_{n}") for n in range(1, 7)]
        frames[0].save(out / f"{p}_0_shuffle.gif", save_all=True, append_images=frames[1:],
                       duration=1500, loop=0)


def icons():
    im = shot("emery_store_1")  # 200x228: the clock in a centred 200x200 square
    square = im.crop((0, 14, 200, 214))
    square.resize((144, 144), Image.LANCZOS).save(STORE / "icon_large.png")
    square.resize((48, 48), Image.LANCZOS).save(STORE / "icon_small.png")


def rounded(im, radius):
    mask = Image.new("L", im.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, im.width - 1, im.height - 1), radius, fill=255)
    return im, mask


def banner():
    b = Image.new("RGB", (720, 320), (34, 36, 40))
    d = ImageDraw.Draw(b)
    title = ImageFont.truetype(str(FONTS / "segoeuib.ttf"), 44)
    sub = ImageFont.truetype(str(FONTS / "segoeui.ttf"), 19)
    d.text((32, 96), "Wall Clock", font=title, fill=(255, 255, 255))
    d.text((34, 156), "A 3D wall clock on your wrist,", font=sub, fill=(190, 194, 200))
    d.text((34, 182), "seen from a new angle", font=sub, fill=(190, 194, 200))
    d.text((34, 208), "every few minutes.", font=sub, fill=(190, 194, 200))
    x = 296
    for i, name in enumerate(["emery_store_1", "emery_store_2", "emery_store_3"]):
        im, mask = rounded(shot(name).resize((132, 150), Image.LANCZOS), 12)
        y = 85 if i != 1 else 70
        b.paste(im, (x, y), mask)
        x += 140
    b.save(STORE / "banner.png")


if __name__ == "__main__":
    screenshots()
    icons()
    banner()
    print("store art done")
