#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Summarize a G0 simulation event log in a reproducible JSON format."""

import argparse
from collections import Counter
import json
from pathlib import Path
import re


EVENT_HEADER = re.compile(r"t=([0-9]+) veh=(\S+) mod=(\S+) ev=(\S+)(?: .*)?")
RUN_METADATA = re.compile(r"# run_id=[A-Za-z0-9_-]+ seed=[0-9]+ run=[0-9]+ trace_hash=[0-9a-f]{16}")


def summarize(path: Path) -> dict:
    by_type = Counter()
    by_vehicle = Counter()
    start_time = end_time = None

    with path.open(encoding="utf-8") as stream:
        for line_number, line in enumerate(stream, start=1):
            line = line.rstrip("\n")
            if line_number == 1 and RUN_METADATA.fullmatch(line):
                continue
            match = EVENT_HEADER.fullmatch(line)
            if match is None:
                raise ValueError(f"invalid event header at line {line_number}")

            time, vehicle, _module, event_type = match.groups()
            time_ns = int(time)
            by_type[event_type] += 1
            by_vehicle[vehicle] += 1
            start_time = time_ns if start_time is None else min(start_time, time_ns)
            end_time = time_ns if end_time is None else max(end_time, time_ns)

    if start_time is None:
        raise ValueError("event log is empty")

    return {
        "event_count": by_type.total(),
        "events_by_type": by_type,
        "events_by_vehicle": by_vehicle,
        "first_time_ns": start_time,
        "last_time_ns": end_time,
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("event_log", type=Path, help="Path to the simulation event log")
    args = parser.parse_args()
    try:
        summary = summarize(args.event_log)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{args.event_log}: {error}\n")

    print(json.dumps(summary, sort_keys=True, separators=(",", ":")))


if __name__ == "__main__":
    main()
