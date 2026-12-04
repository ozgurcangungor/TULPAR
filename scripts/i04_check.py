#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Check an I-04 run with the live SIMDIS viewer (TULPAR-131, RSD-SIM-03f).

Pass condition of gate I-04: "ns-3 keeps running; viewer recovers with a snapshot".
Every position a viewer shows must also lie inside the visible area it reports (TULPAR-491).
RUN_DIR holds the outputs of scripts/i04_simulator.sh and scripts/i04_windows.ps1.
"""
import argparse
import json
import re
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def rows(path):
    return [(float(t), label, float(x), float(y))
            for t, label, x, y in (line.split() for line in path.read_text().splitlines())]


def viewer_frames(directory, name):
    require((directory / f"{name}.exit.txt").read_text().strip() == "0", f"{name}: bad exit")
    log = (directory / f"{name}.stdout.txt").read_text()
    require(re.search(r"^live connected ", log, re.M), f"{name}: never connected")
    end = re.search(r"^live frames=(\d+) end=(\w+) rendered_frames=(\d+)$", log, re.M)
    require(end is not None, f"{name}: no end line")
    applied = [(float(t), label, float(x), float(y)) for t, label, x, y in
               re.findall(r"^live tick=(\S+) label=(\S+) x=(\S+) y=(\S+)$", log, re.M)]
    rendered = [(float(t), int(n)) for t, n in re.findall(r"^live_frame=(\S+) rendered_frames=(\d+)$", log, re.M)]
    require(len(rendered) == int(end.group(1)) and all(n > 0 for _, n in rendered),
            f"{name}: a live frame did not render")
    views = {float(t): tuple(map(float, box)) for t, *box in
             re.findall(r"^live_view=(\S+) x_min=(\S+) y_min=(\S+) x_max=(\S+) y_max=(\S+)$", log, re.M)}
    require(sorted(views) == sorted(t for t, _ in rendered), f"{name}: a live frame has no visible area")
    for t, label, x, y in applied:
        x_min, y_min, x_max, y_max = views[t]
        require(x_min < x < x_max and y_min < y < y_max,
                f"{name}: {label} at tick {t:g} ({x:g}, {y:g}) is outside the visible area")
    return [t for t, _ in rendered], applied, end.group(2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    d = args.directory
    try:
        stats = re.search(r"^bridge connections=(\d+) disconnections=(\d+) snapshots=(\d+) ticks=(\d+)$",
                          (d / "ns3.stdout.txt").read_text(), re.M)
        require(stats is not None, "ns-3 printed no bridge counters")
        connections, disconnections, snapshots, ticks = map(int, stats.groups())
        live, reference = rows(d / "live-positions.txt"), rows(d / "reference-positions.txt")
        require(live == reference, "the run with the bridge differs from the run without it")
        all_ticks = sorted({row[0] for row in reference})
        require(all_ticks == [float(t) for t in range(ticks)], "ns-3 did not run every tick")
        by_tick = {t: [row for row in reference if row[0] == t] for t in all_ticks}

        first, first_rows, first_end = viewer_frames(d, "viewer-a")
        second, second_rows, second_end = viewer_frames(d, "viewer-b")
        for name, seen, applied in (("viewer-a", first, first_rows), ("viewer-b", second, second_rows)):
            require(seen == [float(t) for t in range(int(seen[0]), int(seen[0]) + len(seen))],
                    f"{name}: frames are not consecutive")
            require(applied == [row for t in seen for row in by_tick[t]],
                    f"{name}: displayed labels or positions differ from ns-3")
        require(first_end == "limit", "viewer-a was not cut by the test")
        require(second[0] > first[-1] + 1, "the cut did not span a tick, so nothing was recovered")
        require(second[-1] == all_ticks[-1] and second_end == "closed",
                "viewer-b did not follow ns-3 to its last tick")
        require(connections == 2 and disconnections >= 1 and snapshots >= 1,
                "the bridge did not see a cut and a reconnection with a snapshot")
    except (OSError, ValueError) as error:
        parser.exit(1, f"I-04 FAIL: {error}\n")
    report = {
        "gate": "I-04", "requirement": "RSD-SIM-03f", "result": "PASS", "seed": 11, "run": 1,
        "ticks": ticks, "viewer_a_ticks": [int(first[0]), int(first[-1])],
        "viewer_b_ticks": [int(second[0]), int(second[-1])], "snapshot_tick": int(second[0]),
        "missed_during_cut": int(second[0] - first[-1] - 1),
        "bridge": {"connections": connections, "disconnections": disconnections, "snapshots": snapshots},
        "live_equals_reference": True,
    }
    (d / "result.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))
    print("PASS I-04 / RSD-SIM-03f: ns-3 kept running; the viewer recovered with a snapshot")


if __name__ == "__main__":
    main()
