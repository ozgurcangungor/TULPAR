#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of compare_logs.py: each planted difference is reported at the right event (RSD-EXP-10e)."""
from pathlib import Path
import subprocess
import sys
import tempfile

TOOL = Path(__file__).with_name('compare_logs.py')
HEAD = '# run_id=seed-1-run-1 seed=1 run=1 trace_hash=00000000000000aa\n'
OTHER_HEAD = HEAD.replace('aa', 'bb')
E1, E2, E3 = (f't={t} veh=UAV-1 mod=com ev=tx seq={t}\n' for t in (1, 2, 3))
LOG = HEAD + E1 + E2 + E3

# name, log A, log B, expected exit status, expected text in the output
CASES = [
    ('equal logs', LOG, LOG, 0, ''),
    ('one changed event', LOG, HEAD + E1 + E2.replace('UAV-1', 'UAV-2') + E3, 1, 'event: 2\n'),
    ('changed event and trace hash', LOG, OTHER_HEAD + E1 + E3 + E2, 1, 'event: 2\n'),
    ('two events in the other order', LOG, HEAD + E2 + E1 + E3, 1, 'event: 1\n'),
    ('log B ends early', LOG, HEAD + E1 + E2, 1, 'B: (none)'),
    ('log A ends early', HEAD + E1 + E2, LOG, 1, 'A: (none)'),
    ('only the metadata differs', LOG, OTHER_HEAD + E1 + E2 + E3, 1, 'different run metadata'),
    ('missing metadata', LOG, E1 + E2 + E3, 1, 'different run metadata'),
    ('missing last line end', LOG, LOG[:-1], 1, 'event: 3\n'),
    ('other line end', LOG, HEAD + E1 + E2[:-1] + '\r\n' + E3, 1, 'event: 2\n'),
    ('two empty logs', '', '', 2, 'no event'),
    ('two logs without events', HEAD, HEAD, 2, 'no event'),
    ('missing log', LOG, None, 2, 'No such file'),
]


def main():
    failures = 0
    for name, log_a, log_b, status, text in CASES:
        with tempfile.TemporaryDirectory() as tmp:
            paths = [Path(tmp) / 'a.log', Path(tmp) / 'b.log']
            for path, log in zip(paths, (log_a, log_b)):
                if log is not None:
                    path.write_bytes(log.encode())
            result = subprocess.run([sys.executable, str(TOOL), *map(str, paths)],
                                    capture_output=True, text=True, check=False)
        output = result.stdout + result.stderr
        passed = result.returncode == status and text in output and bool(output) == (status != 0)
        failures += not passed
        print(f'{"PASS" if passed else "FAIL"} RSD-EXP-10e {name}')
        if not passed:
            print(f'  exit {result.returncode}, expected {status}; output: {output!r}')
    print(f'test_compare_logs: {len(CASES) - failures}/{len(CASES)} passed')
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
