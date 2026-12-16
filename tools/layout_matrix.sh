#!/usr/bin/env bash
# Render a matrix of phone/tablet layout screenshots into build/layout/ for visual review.
set -euo pipefail
cd "$(dirname "$0")/.."

BIN="${1:-./build/arcade-lines}"
OUT_DIR="build/layout"
mkdir -p "$OUT_DIR"

DATA_FLAG=()
if [ -d assets/hd_2x ]; then
    DATA_FLAG=(--data assets/hd_2x)
fi

run_shot() {
    local name="$1"; shift
    SDL_VIDEODRIVER=offscreen "$BIN" "${DATA_FLAG[@]}" "$@" \
        --screenshot "$OUT_DIR/${name}.bmp" >/dev/null
    echo "wrote $OUT_DIR/${name}.bmp"
}

# Phone portrait & landscape (Pixel-class 1080x2400 @2.625 with notch/gesture insets)
run_shot phone-portrait-game     --form-factor phone --window 1080x2400 --scale 2.625 --insets 0,96,0,63 --mode 2 --moves 8 --seed 7 --screen game
run_shot phone-portrait-timed    --form-factor phone --window 1080x2400 --scale 2.625 --insets 0,96,0,63 --mode 7 --moves 8 --seed 7 --screen game
run_shot phone-landscape-timed   --form-factor phone --window 2400x1080 --scale 2.625 --insets 96,0,63,42 --mode 7 --moves 8 --seed 7 --screen game
run_shot phone-portrait-menu     --form-factor phone --window 1080x2400 --scale 2.625 --insets 0,96,0,63 --menu-path 0 --screen game

# Tablet landscape & portrait (2560x1600 @2.0)
run_shot tablet-landscape-timed  --form-factor tablet --window 2560x1600 --scale 2.0 --insets 0,48,0,32 --mode 7 --moves 8 --seed 7 --screen game
run_shot tablet-portrait-timed   --form-factor tablet --window 1600x2560 --scale 2.0 --insets 0,48,0,32 --mode 7 --moves 8 --seed 7 --screen game
run_shot tablet-4x3-timed        --form-factor tablet --window 2048x1536 --scale 2.0 --insets 0,40,0,28 --mode 7 --moves 8 --seed 7 --screen game

# Key phone portrait dialogs
for scr in gameover highscores statistics custom nameentry confirm tutorial rules strategy hint-magnet; do
    run_shot "phone-portrait-$scr" --form-factor phone --window 1080x2400 --scale 2.625 --insets 0,96,0,63 --screen "$scr"
done

echo "Done: screenshots in $OUT_DIR/"
