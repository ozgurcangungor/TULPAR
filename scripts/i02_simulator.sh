#!/usr/bin/env bash
# RSD-SIM-03d, I-02: check the simulation side of the viewer request round trip.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out="${OUT:-$root/out/g0/i02}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"
run="$(mktemp -d "$out/run.XXXXXX")"

cd "$root/external/ns-3"
./ns3 run --no-build tulpar-i01 -- "--positions=$run/baseline.txt"
for id in i02-a i02-b; do
    printf '%s PAUSE_NODE_A\n' "$id" > "$run/$id.request.txt"
    ./ns3 run --no-build tulpar-i01 -- "--testRequest=$run/$id.request.txt" \
        "--ack=$run/$id.ack.txt" "--positions=$run/$id.positions.txt"
done

printf 'invalid UNKNOWN\n' > "$run/invalid.request.txt"
status=0
./ns3 run --no-build tulpar-i01 -- "--testRequest=$run/invalid.request.txt" \
    "--ack=$run/invalid.ack.txt" "--positions=$run/invalid.positions.txt" \
    2> "$run/invalid.stderr.txt" || status=$?
if [ "$status" -ne 2 ]; then
    echo "Invalid I-02 request exited with $status, expected 2" >&2
    exit 1
fi
python3 "$root/scripts/i02_check.py" "$run" | tee "$run/summary.txt"
