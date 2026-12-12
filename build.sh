#!/bin/bash
# Build the simulator ON THE CONSOLE (gcc, SDL2 and the GLES headers are part of dArkOS).
#   ./build.sh [output file]      default output: ~/.local/share/fpv/fpv-bin
cd "$(dirname "$0")" || exit 1
OUT=${1:-$HOME/.local/share/fpv/fpv-bin}
mkdir -p "$(dirname "$OUT")"
gcc -O2 -mcpu=cortex-a35 -std=gnu11 -Wall -o "$OUT.new" src/main.c src/sim.c src/world.c src/textures.c src/maps.c src/map_*.c \
    $(sdl2-config --cflags --libs) -lm 2>&1 | grep -v "dynsym local symbol"
[ -x "$OUT.new" ] || { echo "build failed"; exit 1; }
mv "$OUT.new" "$OUT"
cat src/*.c src/*.h | md5sum | cut -d' ' -f1 > "$OUT.sum"
echo "built $OUT"
