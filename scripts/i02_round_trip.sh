#!/usr/bin/env bash
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
#
# SIMDIS integration gate I-02 (TULPAR-129, RSD-SIM-03d), simulation side of the Windows round trip.
# RUN_DIR holds i02-a.request.txt and i02-b.request.txt written by the viewer
# (scripts/i02_windows.ps1 -Request). Writes the baseline, the acknowledgments and the positions of
# each request, and checks that a request outside the allow list is rejected with exit code 2.
# Usage: scripts/i02_round_trip.sh RUN_DIR
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
run="$(cd "$1" && pwd)"

cd "$root/external/ns-3"
./ns3 run --no-build tulpar-i01 -- "--positions=$run/baseline.txt"
for id in i02-a i02-b; do
    test -s "$run/$id.request.txt" || { echo "missing viewer request $run/$id.request.txt" >&2; exit 1; }
    ./ns3 run --no-build tulpar-i01 -- "--testRequest=$run/$id.request.txt" \
        "--ack=$run/$id.ack.txt" "--positions=$run/$id.positions.txt"
done

printf 'invalid UNKNOWN\n' > "$run/invalid.request.txt"
status=0
./ns3 run --no-build tulpar-i01 -- "--testRequest=$run/invalid.request.txt" \
    "--ack=$run/invalid.ack.txt" "--positions=$run/invalid.positions.txt" \
    2> "$run/invalid.stderr.txt" || status=$?
echo "$status" > "$run/invalid.exit.txt"
if [ "$status" -ne 2 ]; then
    echo "Invalid I-02 request exited with $status, expected 2" >&2
    exit 1
fi
echo "I-02 simulation side done in $run"
