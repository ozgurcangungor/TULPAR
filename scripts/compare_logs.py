#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Compare the event logs of two runs line by line (RSD-EXP-10e).

Exit status 0: the logs are byte-identical. 1: they differ; the first differing event is printed.
2: a log cannot be read or holds no event.

The first line of a log may hold run metadata with the trace hash. The hash of two different runs
differs from the start, so the metadata is compared but never reported as the first differing event.
"""
import argparse
from itertools import zip_longest
from pathlib import Path
import sys


def read_log(path):
    """Return the metadata line, or None, and the event lines, all as bytes with their line ends."""
    lines = path.read_bytes().splitlines(keepends=True)
    metadata = lines.pop(0) if lines and lines[0].startswith(b'#') else None
    if not lines:
        raise ValueError('the log holds no event')
    return metadata, lines


def difference(first, second):
    """Return None for equal logs, or a report of the first difference."""
    (metadata_a, events_a), (metadata_b, events_b) = first, second
    for number, (a, b) in enumerate(zip_longest(events_a, events_b), start=1):
        if a != b:
            return f'first differing event: {number}\n  A: {show(a)}\n  B: {show(b)}'
    if metadata_a != metadata_b:
        return f'equal events, different run metadata\n  A: {show(metadata_a)}\n  B: {show(metadata_b)}'
    return None


def show(line):
    return '(none)' if line is None else ascii(line.decode('utf-8', 'backslashreplace'))


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('log_a', type=Path)
    parser.add_argument('log_b', type=Path)
    args = parser.parse_args()
    logs = []
    for path in (args.log_a, args.log_b):
        try:
            logs.append(read_log(path))
        except (OSError, ValueError) as error:
            parser.exit(2, f'{path}: {error}\n')
    report = difference(*logs)
    if report is None:
        return 0
    print(f'A: {args.log_a}\nB: {args.log_b}\n{report}')
    return 1


if __name__ == '__main__':
    sys.exit(main())
