#!/usr/bin/env python3
"""Check I-01 producer data, Windows scene telemetry and negative playback."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
MOCKUP = ROOT / "module/examples/simdis-i01/mockups/two-nodes.txt"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def rows(lines):
    return [(int(tick), label, float(x), float(y)) for tick, label, x, y in lines]


def read_rows(path):
    return rows(line.split() for line in path.read_text().splitlines())


def check_playback(directory, name, expected):
    require(int((directory / f"{name}.exit.txt").read_text()) == 0, f"{name}: bad exit")
    log = (directory / f"{name}.stdout.txt").read_text()
    applied = rows(re.findall(r"^tick=(\d+) label=(\S+) x=(\S+) y=(\S+)$", log, re.M))
    require(applied == expected, f"{name}: rendered labels or coordinates differ")
    counts = [(int(tick), int(frames)) for tick, frames in re.findall(
        r"^snapshot=(\d+) rendered_frames=(\d+)$", log, re.M
    )]
    require([tick for tick, _ in counts] == sorted({row[0] for row in expected})
            and all(frames > 0 for _, frames in counts), f"{name}: missing rendered snapshot")
    require(re.search(r"^nodes=2 moved=2 snapshots=4 rendered_frames=[1-9]\d*$", log, re.M),
            f"{name}: expected two moving nodes and four snapshots")
    return {"rows_matched": len(applied), "frames_per_snapshot": dict(counts)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--prepare", action="store_true")
    parser.add_argument("--mockup-dir", type=Path)
    args = parser.parse_args()
    directory = args.directory
    positions = directory / "ns3-positions.txt"
    expected = [
        row for tick in range(4) for row in (
            (tick, "node-a", 130 + 75 * tick, 175 + 25 * tick),
            (tick, "node-b", 420 - 35 * tick, 340 + 40 * tick),
        )
    ]
    source = read_rows(positions)
    require(source == expected, "ns-3 positions do not match the configured motion")
    if args.prepare:
        lines = positions.read_text().splitlines()
        lines[1] = lines[0]
        (directory / "invalid-positions.txt").write_text("\n".join(lines) + "\n")
        print("I-01 ns-3 positions PASS (8 rows)")
        return

    ns3 = check_playback(directory, "ns3", source)
    if args.mockup_dir is not None:
        mockup_path = args.mockup_dir.resolve()
        run_path = directory.resolve()
        require(not mockup_path.is_relative_to(run_path) and not run_path.is_relative_to(mockup_path),
                "RSD-SIM-03g: use a separate directory for mockup outputs")
        check_playback(mockup_path, "mockup", read_rows(MOCKUP))
    require(int((directory / "invalid.exit.txt").read_text()) == 1
            and "Invalid position row 2" in (directory / "invalid.stderr.txt").read_text(),
            "Duplicate-label input was not rejected")
    report = {
        "gate": "I-01", "requirement": "RSD-SIM-03", "result": "PASS",
        "run_id": directory.resolve().name, "seed": 11, "run": 1,
        "base_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "positions_sha256": hashlib.sha256(positions.read_bytes()).hexdigest(),
        "ns3": ns3, "duplicate_label": "PASS",
    }
    rendered = json.dumps(report, indent=2) + "\n"
    (directory / "result.json").write_text(rendered)
    print(rendered, end="")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        raise SystemExit(f"I-01 FAIL: {error}") from error
