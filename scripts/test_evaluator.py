#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of scripts/evaluator/evaluator.py (RSD-EXP-01b, RSD-EXP-15a)."""
import copy
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EVALUATOR = ROOT / 'scripts' / 'evaluator' / 'evaluator.py'
sys.path[:0] = [str(EVALUATOR.parent), str(ROOT / 'scripts')]

import check_replay  # noqa: E402
import evaluator  # noqa: E402
import predicates  # noqa: E402

HARNESS = ROOT / 'module' / 'sim' / 'inputs' / 'reference' / 'harness.json'
REFERENCE = json.loads(HARNESS.read_bytes())
EXPECTED = {'S1': 'F1', 'S2': 'F2', 'S3': 'F3', 'S4': 'F3', 'S5': 'F3', 'S6': 'F2',
            'S7': 'Delivery'}


def error_of(change):
    """Return the error for the reference harness after a change."""
    harness = copy.deepcopy(REFERENCE)
    change(harness)
    try:
        evaluator.map_fixtures(harness)
    except ValueError as error:
        return str(error)
    return None


def run(*args):
    return subprocess.run([sys.executable, str(EVALUATOR), *map(str, args)], capture_output=True,
                          text=True, check=False)


CASES = [
    ('RSD-EXP-01b every experiment type of the reference run maps to its finding type',
     lambda: evaluator.map_fixtures(REFERENCE) == EXPECTED),
    ('RSD-EXP-01b the signed fixtures of the reference run are evaluated through F3',
     lambda: {EXPECTED[f['experimentType']] for f in REFERENCE['signedFixtures']} == {'F3'}),
    ('RSD-EXP-01b another finding type is rejected', lambda: error_of(
        lambda h: h['experimentTypes'][0].update(evaluatedThrough='F2'))
        == 'S1 is not evaluated through F2'),
    ('RSD-EXP-01b S7 with a finding type is rejected', lambda: error_of(
        lambda h: h['experimentTypes'][6].update(evaluatedThrough='F1'))
        == 'S7 is not evaluated through F1'),
    ('RSD-EXP-01b an unknown experiment type is rejected', lambda: error_of(
        lambda h: h['experimentTypes'][0].update(experimentType='S8'))
        == 'S8 is not evaluated through F1'),
    ('RSD-EXP-01b a repeated experiment type is rejected', lambda: error_of(
        lambda h: h['experimentTypes'].append(h['experimentTypes'][0])) == 'S1 is listed twice'),
    ('RSD-EXP-01b a signed fixture of S7 is rejected', lambda: error_of(
        lambda h: h['signedFixtures'][0].update(experimentType='S7'))
        == 'signed fixture of S7, which has none'),
    ('RSD-EXP-01b the command prints the mapping', lambda: run('fixtures', HARNESS).stdout
        == ''.join(f'{name} {through}\n' for name, through in EXPECTED.items())),
    ('RSD-EXP-01b the command fails for a file that is no harness file',
     lambda: run('fixtures', HARNESS.with_name('scenario.json')).returncode == 1),
    ('the command fails for a missing file', lambda: run('fixtures', 'missing').returncode == 1),
    ('RSD-EXP-15a the schema uses only the keywords of the input schemas',
     lambda: check_replay.check_keywords(predicates.SCHEMA, predicates.SCHEMA) is None),
    ('RSD-EXP-15a the command refuses a file with another schema', lambda: run(
        'run', HARNESS, HARNESS).returncode == 1),
]


def main():
    passed = 0
    for name, test in CASES:
        ok = test()
        passed += ok
        print(f"{'PASS' if ok else 'FAIL'} {name}")
    print(f'test_evaluator: {passed}/{len(CASES)} passed')
    return 0 if passed == len(CASES) else 1


if __name__ == '__main__':
    sys.exit(main())
