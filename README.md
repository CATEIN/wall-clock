# Wall Clock

![Wall Clock](store/banner.png)

A Pebble watchface of a simple metal wall clock hanging on a wall, drawn as a small 3D model. Turn
the view to see the clock from the side, above or below: the frame's depth, the face set back
inside it, and the shadows move with the angle. By default it shuffles to a new angle, size,
position and colour scheme every 5 minutes.

| Time 2 | Round 2 | 2 Duo |
| --- | --- | --- |
| ![](store/screenshots/emery_0_shuffle.gif) | ![](store/screenshots/gabbro_0_shuffle.gif) | ![](store/screenshots/flint_0_shuffle.gif) |

**Get it:** [Wall Clock on the Pebble app store](https://apps.rePebble.com/0846838e411e4a0d8ad079d8)

Runs on Pebble Time (`basalt`), Time Round (`chalk`), Pebble 2 (`diorite`), Time 2 (`emery`),
2 Duo (`flint`) and Round 2 (`gabbro`). The black and white watches leave out shading and shadows.

## Settings

Open the face's settings (the gear in the Pebble app). The page has a live preview of your watch's
screen; drag it to change the angle.

- **View:** left/right angle, up/down angle (±70°), size (50–150%), horizontal and vertical
  position, perspective (flat to strong), and a reset.
- **Colours:** wall, clock frame, clock face, numbers & ticks, hour & minute hands, second hand
  (any of the 64 Pebble colours, or black/white on the black and white watches), and presets.
- **Shuffle:** a new look every 1, 5 (the default), 30 or 60 minutes, or off. Choose what changes (angle, size,
  position, perspective, colours) and, for each, the range it is picked from (from/to sliders) or,
  for colours, which presets it picks from. "Try a shuffle" shows a pick in the preview. Parts
  that aren't shuffled keep the View and Colours settings.
- **Details:** numbers 1 to 12, only 12/3/6/9, or none; minute ticks; second hand (off by
  default); shadows.

With the second hand off, the face redraws once a minute instead of every second, which uses less
battery. The watch picks the shuffled values itself, so shuffling works without the phone.

## How it draws

`wall_clock/src/c/main.c` builds the clock from a few parts (the outer radius is 1; +z comes out of
the wall): the rim's outside (a cylinder from the wall to `Z_FRONT`), the face set back at
`Z_FACE`, the rim's inside above the face, ticks and numerals (a small stroke font, so they lie
flat on the face), the hands at slightly different heights, and the rim's front ring on top. The
camera orbits the clock's centre; parts are painted back to front and surfaces turned away from the
camera are skipped. A light from the upper left shades the rim and casts the shadows.

The settings preview (`wall_clock/settings/page.html`) draws the same model in JavaScript. Keep the
two in step when changing either.

## Layout

```
wall_clock/                  the Pebble project; build/wall_clock.pbw is the installable face
  src/c/main.c               the face
  src/pkjs/index.js          settings: opens the page, sends the choices to the watch
  src/pkjs/settings_page.js  generated from settings/page.html
  settings/page.html         the settings page and its preview
tools/build_settings_page.py packs the page into settings_page.js (--preview PLATFORM also writes
                             build/settings_PLATFORM.html to open in a browser)
tools/emu_shots.sh           (WSL) build, install on an emulator, screenshots into build/shots
tools/emu_settings.sh        (WSL) send settings to the emulator and screenshot, e.g. YAW=-45 PITCH=-20
tools/store_shots.sh         (WSL) store screenshots and GIF frames for every watch into build/shots
tools/store_art.py           store/screenshots and icons from those shots
tools/banner.py              store/banner.png, drawn with the face's 3D model (headless Edge)
tools/make_icon.py           wall_clock/resources/images/menu_icon.png, the 25x25 menu icon
store/                       app store listing text, icons, banner, screenshots and GIFs
```

## Building

```sh
python -I tools/build_settings_page.py   # after editing settings/page.html
cd wall_clock
pebble build                             # -> build/wall_clock.pbw
pebble install --phone <phone IP>
```

## Publishing

`store/listing.md` has the name, description and release notes. To regenerate the store art, run
`tools/store_shots.sh` in WSL, then `python -I tools/store_art.py` and
`python -I tools/banner.py`. To upload with the store's CLI:

```sh
cd wall_clock
pebble publish --non-interactive --name "Wall Clock" \
  --description "$(sed -n '/^## Description/,/^## Release/p' ../store/listing.md | sed '1d;$d')" \
  --source https://github.com/CATEIN/wall-clock \
  --icon-small ../store/icon_small.png --icon-large ../store/icon_large.png \
  --screenshots ../store/screenshots/*.png --release-notes "First release."
```

## License

MIT (see `LICENSE`).
