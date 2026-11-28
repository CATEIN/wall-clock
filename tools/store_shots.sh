#!/usr/bin/env bash
# Store screenshots (run in WSL): five fixed looks at 10:10 and six shuffled frames for the GIF,
# for each watch. Usage: tools/store_shots.sh [platform...]   (default: all six)
# Writes build/shots/<platform>_store_N.png and _gif_N.png; tools/store_art.py turns them into
# store/screenshots.
export PATH="$HOME/.local/bin:$PATH"
here="$(cd "$(dirname "$0")/.." && pwd)"
platforms=${*:-basalt chalk diorite emery flint gabbro}

# wall rim face marks hands second
CLASSIC="WALL=239 RIM=192 FACE=255 MARKS=192 HANDS=192 SECOND=240"
SILVER="WALL=235 RIM=234 FACE=255 MARKS=213 HANDS=213 SECOND=244"
NIGHT="WALL=193 RIM=213 FACE=192 MARKS=255 HANDS=255 SECOND=248"
BRASS="WALL=214 RIM=228 FACE=254 MARKS=192 HANDS=192 SECOND=224"
MINT="WALL=238 RIM=255 FACE=255 MARKS=198 HANDS=198 SECOND=244"
LIGHT="WALL=255 RIM=192 FACE=255 MARKS=192 HANDS=192 SECOND=192"
DARK="WALL=192 RIM=255 FACE=192 MARKS=255 HANDS=255 SECOND=255"
FIXED="SHUFFLE_EVERY=0 PAN_X=0 PAN_Y=0 SECONDS=0 SHADOW=1 TICKS=1 NUMERALS=2"

for p in $platforms; do
  "$here/tools/emu_shots.sh" "$p" warm >/dev/null
  case $p in diorite|flint) c1=$LIGHT c2=$DARK c3=$LIGHT c4=$DARK c5=$LIGHT ;;
                         *) c1=$CLASSIC c2=$NIGHT c3=$BRASS c4=$SILVER c5=$MINT ;; esac
  n=1
  for look in "$c1 YAW=30 PITCH=12 ZOOM=100 PERSPECTIVE=5" \
              "$c2 YAW=-35 PITCH=-15 ZOOM=100 PERSPECTIVE=6" \
              "$c3 YAW=50 PITCH=25 ZOOM=92 PERSPECTIVE=7" \
              "$c4 YAW=0 PITCH=0 ZOOM=100 PERSPECTIVE=5" \
              "$c5 YAW=-55 PITCH=10 ZOOM=90 PERSPECTIVE=8"; do
    pebble emu-set-time --emulator "$p" 10:10:00 >/dev/null 2>&1
    "$here/tools/emu_settings.sh" "$p" "store_$n" $FIXED $look >/dev/null
    n=$((n + 1))
  done
  # Each settings message reshuffles, so these are six random looks.
  for n in 1 2 3 4 5 6; do
    pebble emu-set-time --emulator "$p" 10:10:00 >/dev/null 2>&1
    "$here/tools/emu_settings.sh" "$p" "gif_$n" SHUFFLE_EVERY=5 SHUFFLE_WHAT=31 \
      YAW_MIN=-50 YAW_MAX=50 PITCH_MIN=-30 PITCH_MAX=30 ZOOM_MIN=70 ZOOM_MAX=110 \
      PAN_X_MIN=-15 PAN_X_MAX=15 PAN_Y_MIN=-15 PAN_Y_MAX=15 PERSP_MIN=3 PERSP_MAX=8 \
      PRESETS=63 >/dev/null
  done
  echo "$p done"
done
