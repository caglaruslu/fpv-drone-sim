#!/bin/bash
# Started by the Apps menu launcher (working directory = this folder). Builds the binary the first
# time (or after the sources changed), then runs it.
cd "$(dirname "$0")" || exit 1
BIN=$HOME/.local/share/fpv/fpv-bin
SUM=$(cat src/*.c src/*.h | md5sum | cut -d' ' -f1)
if [ ! -x "$BIN" ] || [ "$(cat "$BIN.sum" 2>/dev/null)" != "$SUM" ]; then
    printf "\033c\n\n   FPV Sim: building, about one minute...\n" > /dev/tty1 2>/dev/null
    bash ./build.sh "$BIN" || exit 1
fi
export SDL_VIDEO_EGL_DRIVER=libEGL.so
exec "$BIN" "$@"
