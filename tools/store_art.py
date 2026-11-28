"""Store art from the emulator shots that tools/store_shots.sh takes (build/shots):

  store/screenshots/<platform>_N.png       five looks per watch
  store/screenshots/<platform>_0_shuffle.gif   six shuffled looks, one after another
  store/icon_large.png (144x144), store/icon_small.png (48x48)
  (store/banner.png comes from tools/banner.py)

  python -I tools/store_art.py
"""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SHOTS = ROOT / "build" / "shots"
STORE = ROOT / "store"
PLATFORMS = ["basalt", "chalk", "diorite", "emery", "flint", "gabbro"]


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


if __name__ == "__main__":
    screenshots()
    icons()
    print("store art done")
