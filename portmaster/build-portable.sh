#!/bin/bash
# Build the PortMaster binary ON THE CONSOLE, against an old glibc (Debian 10 "buster", glibc 2.28) so it runs on
# older firmware too (ArkOS, AmberELEC, ...). Downloads the buster C library packages once into a user-space
# sysroot (no sudo, nothing installed system-wide). SDL2 headers come from the console; SDL is linked dynamically
# (its functions are unversioned, so any SDL 2 on the device works).
#   bash build-portable.sh <src dir> <out binary>
set -e
SRC=${1:-src}; OUT=${2:-fpvsim.aarch64}
SYS=$HOME/.cache/fpv-sysroot-buster
MIRROR=http://archive.debian.org/debian
if [ ! -f "$SYS/.done" ]; then
    rm -rf "$SYS"; mkdir -p "$SYS/debs"
    curl -fsSL "$MIRROR/dists/buster/main/binary-arm64/Packages.xz" | xz -d > "$SYS/Packages"
    for p in libc6 libc6-dev linux-libc-dev; do
        f=$(awk -v p="$p" '$1=="Package:"{n=$2} $1=="Filename:" && n==p {print $2; exit}' "$SYS/Packages")
        echo "sysroot: $f"
        curl -fsSL -o "$SYS/debs/$p.deb" "$MIRROR/$f"
        dpkg-deb -x "$SYS/debs/$p.deb" "$SYS"
    done
    # absolute symlinks (libm.so -> /lib/...) would point at the console's own newer libraries: point them inside
    find "$SYS" -type l -lname "/*" | while read -r l; do ln -sfn "$SYS$(readlink "$l")" "$l"; done
    rm -rf "$SYS/debs" "$SYS/Packages"
    touch "$SYS/.done"
fi
# libc's linker scripts name absolute paths; --sysroot makes them resolve inside the sysroot
gcc -O2 -mcpu=cortex-a35 -std=gnu11 -Wall --sysroot="$SYS" \
    -idirafter /usr/include/SDL2 -idirafter /usr/include/aarch64-linux-gnu -idirafter /usr/include -D_REENTRANT \
    -o "$OUT" "$SRC"/main.c "$SRC"/sim.c "$SRC"/world.c "$SRC"/textures.c "$SRC"/maps.c "$SRC"/map_*.c \
    -L"$SYS/usr/lib/aarch64-linux-gnu" -L"$SYS/lib/aarch64-linux-gnu" \
    /usr/lib/aarch64-linux-gnu/libSDL2-2.0.so.0 -lm -Wl,--allow-shlib-undefined
strip "$OUT"
echo "built $OUT; needs glibc $(objdump -T "$OUT" | grep -o 'GLIBC_[0-9.]*' | sort -t. -k2,2n -k3,3n -u | tail -1)"
