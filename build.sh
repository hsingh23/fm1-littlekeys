#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Build Little Keys firmware, host simulator, or browser emulator via tidelands/fm1-base.
#   ./build.sh              -> app/build/littlekeys.fwsc (for M-VAVE FM-1)
#   ./build.sh --host       -> host simulator
#   ./build.sh --web        -> browser emulator (WASM)
set -e
cd "$(dirname "$0")"
exec python3 base/tools/build.py app "$@"
