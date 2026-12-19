#!/usr/bin/env bash
# =============================================================================
# EH3D-NODE-BUNGARD - tools/build_node.sh
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
# EH3D-NODE-BUNGARD - builds the firmware in the official ESP-IDF container.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#
#   tools/build_node.sh [s3-eth|s3-wifi|p4-eth]      # writes dist/eh3d-node-bungard-BOARD.bin (one merged image, flashed at address 0)
#
# BOARD is s3-eth (Waveshare ESP32-S3-ETH, W5500 Ethernet with PoE), s3-wifi (ESP32-S3-WROOM-1 N16R8, Wi-Fi only) or p4-eth (Waveshare ESP32-P4-ETH, experimental). The chip comes from the board: s3-* is the ESP32-S3, p4-* the ESP32-P4. An image is
# for ONE board: flash it only to that board.
#
# Nothing secret goes into the image: the access token of the control link, the Wi-Fi network and the pins are settings edited from the node's
# panel after it has been flashed. Without a token the node refuses to be controlled.
# Run it from Linux, or from WSL on Windows (Docker needed).
set -euo pipefail
BOARD="${1:-s3-eth}"
case "$BOARD" in
  s3-eth|s3-wifi) CHIP=esp32s3 ;;
  p4-eth) CHIP=esp32p4 ;;
  *) echo "the board is s3-wifi, s3-eth or p4-eth, not '$BOARD'" >&2; exit 2 ;;
esac
IMAGE="eh3d-node-bungard-$BOARD"
IDF_IMAGE="${EH3D_IDF_IMAGE:-espressif/idf:v5.5.5}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.$CHIP;sdkconfig.board.$BOARD"

DOCKER="docker"
docker info >/dev/null 2>&1 || DOCKER="sudo docker"
mkdir -p "$ROOT/dist" "$ROOT/build"
# One build at a time and only some of the cores, so the computer keeps answering while it builds.
$DOCKER run --rm --cpuset-cpus="${EH3D_BUILD_CPUSET:-0-3}" -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$ROOT":/project -w /project "$IDF_IMAGE" bash -c "
  set -e
  BUILD=build/$IMAGE
  idf.py -B \$BUILD -D SDKCONFIG=\$BUILD/sdkconfig -D 'SDKCONFIG_DEFAULTS=$DEFAULTS' set-target $CHIP >/dev/null
  idf.py -B \$BUILD -D SDKCONFIG=\$BUILD/sdkconfig -D 'SDKCONFIG_DEFAULTS=$DEFAULTS' build
  cd \$BUILD
  python -m esptool --chip $CHIP merge_bin -o /project/dist/$IMAGE.bin @flash_args
"
ls -l "$ROOT/dist/$IMAGE.bin"
sha256sum "$ROOT/dist/$IMAGE.bin" | cut -d' ' -f1 | sed "s/^/sha256 /"
echo "flash it (to a $BOARD board only) with: python -m esptool --chip $CHIP -p COMx write_flash 0x0 dist/$IMAGE.bin"
