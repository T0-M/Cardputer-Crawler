#!/bin/sh
# Build static framebuffer binaries and wrap them in .deb packages.
# usage: sh tools/mkdeb.sh VERSION   (needs aarch64-linux-gnu-gcc / arm-linux-gnueabihf-gcc and dpkg-deb)
set -e
VER=${1:-0.2.0}
PKG=cardputer-crawler
SRC="src/core/game.c src/core/monst.c src/core/rng.c src/render/noise.c src/render/palette.c src/render/view3d.c src/render/ui.c src/keymap.c src/main.c"
mkdir -p dist
build() {   # arch cc cflags
    arch=$1; cc=$2; shift 2
    root=$(mktemp -d); chmod 755 "$root"
    mkdir -p "$root/DEBIAN" "$root/usr/games" "$root/usr/share/doc/$PKG"
    $cc -std=c11 -O2 -Wall -Wextra -static "$@" -o "$root/usr/games/$PKG" $SRC src/platform/fbdev.c -lm
    $cc -std=c11 -O2 -Wall -Wextra -static "$@" -o "$root/usr/games/$PKG-headless" $SRC src/platform/null.c -lm
    cp README.md "$root/usr/share/doc/$PKG/"
    cp docs/*.md "$root/usr/share/doc/$PKG/" 2>/dev/null || true
    cat > "$root/DEBIAN/control" <<CTRL
Package: $PKG
Version: $VER
Architecture: $arch
Maintainer: Cardputer Crawler project <noreply@example.invalid>
Section: games
Priority: optional
Description: First-person NetHack-style dungeon crawler for the CardputerZero
 Development build (Milestone 2: renderer, turn engine and combat).
 Draws straight to the Linux framebuffer; run it from the device console.
CTRL
    chmod 755 "$root/usr/games/$PKG" "$root/usr/games/$PKG-headless"
    dpkg-deb --root-owner-group --build "$root" "dist/${PKG}_${VER}_${arch}.deb" >/dev/null
    rm -rf "$root"
    echo "dist/${PKG}_${VER}_${arch}.deb"
}
build arm64 aarch64-linux-gnu-gcc -mcpu=cortex-a53
build armhf arm-linux-gnueabihf-gcc -march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard
