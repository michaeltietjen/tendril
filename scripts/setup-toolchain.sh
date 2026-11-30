#!/usr/bin/env bash
# One-time toolchain setup for sp1-glide-strum (macOS, Apple Silicon or Intel).
#
# Installs the smallest toolchain that builds this firmware:
#   - Homebrew: cmake ninja dtc gperf (host tools)
#   - ~/zephyrproject : Zephyr v4.3.1 (shallow) + ONLY the modules the nRF52840
#                       needs (hal_nordic, cmsis, cmsis_6), in a Python venv with west
#   - ~/zephyr-sdk-0.17.4 : the Zephyr SDK with ONLY the arm-zephyr-eabi compiler
#
# Same Zephyr / SDK versions as sp1-remote (which this firmware is built on), so the
# board definition and drivers are the combination proven on hardware.
# Re-running skips finished steps. Total disk: ~3 GB.
set -euo pipefail

ZEPHYR_VER="v4.3.1"
SDK_VER="0.17.4"
WS="$HOME/zephyrproject"
SDK_DIR="$HOME/zephyr-sdk-$SDK_VER"
case "$(uname -m)" in
  arm64) SDK_ARCH="aarch64" ;;
  *)     SDK_ARCH="x86_64" ;;
esac
log() { echo "[$(date +%H:%M:%S)] $*"; }

log "1/5 Homebrew host tools"
for pkg in cmake ninja dtc gperf; do
  if brew list "$pkg" >/dev/null 2>&1 || command -v "$pkg" >/dev/null 2>&1; then
    log "  $pkg present"
  else
    brew install "$pkg"
  fi
done

log "2/5 Python venv + west"
mkdir -p "$WS"
if [ ! -x "$WS/.venv/bin/west" ]; then
  python3 -m venv "$WS/.venv"
  "$WS/.venv/bin/pip" install --quiet --upgrade pip
  "$WS/.venv/bin/pip" install --quiet west
fi
# shellcheck disable=SC1091
source "$WS/.venv/bin/activate"

log "3/5 Zephyr $ZEPHYR_VER (shallow) + Nordic modules only"
if [ ! -d "$WS/zephyr/.git" ]; then
  git clone --depth 1 --branch "$ZEPHYR_VER" https://github.com/zephyrproject-rtos/zephyr "$WS/zephyr"
fi
cd "$WS"
[ -d "$WS/.west" ] || west init -l zephyr
west config manifest.project-filter -- '-.*,+hal_nordic,+cmsis,+cmsis_6'
west update --narrow --fetch-opt=--depth=1
west zephyr-export
pip install --quiet -r "$WS/zephyr/scripts/requirements-base.txt"

log "4/5 Zephyr SDK $SDK_VER (arm-zephyr-eabi only)"
if [ ! -x "$SDK_DIR/arm-zephyr-eabi/bin/arm-zephyr-eabi-gcc" ]; then
  TARBALL="zephyr-sdk-${SDK_VER}_macos-${SDK_ARCH}_minimal.tar.xz"
  URL="https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v${SDK_VER}/${TARBALL}"
  curl -fL --retry 3 -o "$HOME/$TARBALL" "$URL"
  tar xf "$HOME/$TARBALL" -C "$HOME"
  rm -f "$HOME/$TARBALL"
  (cd "$SDK_DIR" && ./setup.sh -t arm-zephyr-eabi -c)
fi

log "5/5 verify"
"$SDK_DIR/arm-zephyr-eabi/bin/arm-zephyr-eabi-gcc" --version | head -1
west --version
log "DONE. Build with: scripts/build.sh"
