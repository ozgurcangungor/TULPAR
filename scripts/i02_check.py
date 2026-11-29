#!/usr/bin/env python3
"""Check the scheduled I-02 fixture effect against an unmodified ns-3 run."""

import argparse
from pathlib import Path

from i01_check import check_playback, read_rows, require


def check(directory, verify_viewer=False):
    baseline = read_rows(directory / "baseline.txt")
    require(len(baseline) == 8, "Expected four ticks for two nodes")
    node_a_at_pause = next(row for row in baseline if row[:2] == (2, "node-a"))
    expected = [
        (*row[:2], *node_a_at_pause[2:]) if row[1] == "node-a" and row[0] > 2 else row
        for row in baseline
    ]
    require(expected != baseline, "Baseline must show motion after the scheduled pause")
    acknowledgments = set()
    for name in ("i02-a", "i02-b"):
        positions = read_rows(directory / f"{name}.positions.txt")
        require(positions == expected, f"{name}: unexpected effect on simulator positions")
        acknowledgment = (directory / f"{name}.ack.txt").read_text().splitlines()
        require(acknowledgment == [f"{name} APPLIED 2000000000"],
                f"{name}: expected one acknowledgment for the scheduled event")
        acknowledgments.add(acknowledgment[0].split()[0])
        if verify_viewer:
            request_exit = (directory / f"{name}.request.exit.txt").read_text().strip()
            require(request_exit == "0", f"{name}: viewer request failed")
            request = (directory / f"{name}.request.txt").read_text().splitlines()
            require(request == [f"{name} PAUSE_NODE_A"], f"{name}: unexpected viewer request")
            check_playback(directory, f"{name}.playback", positions)
    require(len(acknowledgments) == 2, "Expected different acknowledgment IDs")
    require(not (directory / "invalid.positions.txt").exists(),
            "Rejected request produced positions")
    require(not (directory / "invalid.ack.txt").exists(),
            "Rejected request produced an acknowledgment")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--verify-viewer", action="store_true",
                        help="Also check the Windows request and playback logs")
    args = parser.parse_args()
    try:
        check(args.directory, args.verify_viewer)
    except (OSError, ValueError, StopIteration) as error:
        parser.exit(1, f"I-02 FAIL: {error}\n")
    print("PASS I-02 / RSD-SIM-03d: unique acknowledgments and scheduled ns-3 effect")


if __name__ == "__main__":
    main()
