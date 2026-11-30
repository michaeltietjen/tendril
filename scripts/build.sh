#!/usr/bin/env bash
# Build the flashable image: scripts/build.sh  ->  dist/sp1_glide_strum.bin
#
# Needs the toolchain from scripts/setup-toolchain.sh. The repo path must not
# contain spaces (Zephyr's devicetree step splits on whitespace).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
case "$ROOT" in *" "*) echo "repo path contains a space: $ROOT" >&2; exit 1 ;; esac

WS="$HOME/zephyrproject"
# shellcheck disable=SC1091
source "$WS/.venv/bin/activate"
export ZEPHYR_BASE="$WS/zephyr"
export ZEPHYR_SDK_INSTALL_DIR="$HOME/zephyr-sdk-0.17.4"
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr

cd "$ROOT"
west build -p always -b stem_player -d build firmware -- -DBOARD_ROOT="$ROOT"

mkdir -p dist
cp build/zephyr/zephyr.bin dist/sp1_glide_strum.bin

# Sanity: the image must be linked for the TE bootloader's app slot.
OBJDUMP="$ZEPHYR_SDK_INSTALL_DIR/arm-zephyr-eabi/bin/arm-zephyr-eabi-objdump"
VMA=$("$OBJDUMP" -h build/zephyr/zephyr.elf | awk '$2=="rom_start"{print $4}')
if [ "$VMA" != "00020000" ]; then
  echo "ERROR: vector table at 0x$VMA, expected 0x00020000. Do not flash." >&2
  exit 1
fi
SIZE=$(wc -c < dist/sp1_glide_strum.bin | tr -d ' ')
echo "OK: dist/sp1_glide_strum.bin  ($SIZE bytes, linked at 0x00020000)"
shasum -a 256 dist/sp1_glide_strum.bin
