#!/usr/bin/env bash
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
#
# I-04 (TULPAR-131, RSD-SIM-03f), simulation side with a live SIMDIS viewer. Runs tulpar-i01 in real
# time with the display bridge and relays the bridge to TCP PORT for the Windows viewer
# (scripts/i04_windows.ps1). Then runs the same scenario without bridge as the reference.
# Check RUN_DIR with scripts/i04_check.py.
# Usage: scripts/i04_simulator.sh RUN_DIR [PORT] [TICKS]
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "$1"
run="$(cd "$1" && pwd)"
port="${2:-47100}"
ticks="${3:-30}"
socket_dir="$(mktemp -d)"
socket="$socket_dir/bridge.sock"

python3 "$root/scripts/i04_relay.py" "$socket" "$port" > "$run/relay.log" 2>&1 &
relay=$!
trap 'kill "$relay" 2>/dev/null || true; rm -rf "$socket_dir"' EXIT

cd "$root/external/ns-3"
./ns3 run --no-build tulpar-i01 -- "--positions=$run/live-positions.txt" "--bridge=$socket" \
    "--ticks=$ticks" --realtime > "$run/ns3.stdout.txt"
./ns3 run --no-build tulpar-i01 -- "--positions=$run/reference-positions.txt" "--ticks=$ticks" \
    > "$run/reference.stdout.txt"
echo "I-04 simulation side done in $run"
