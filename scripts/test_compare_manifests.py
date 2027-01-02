#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of compare_manifests.py (RSD-EXP-11d)."""
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import compare_manifests
import make_sample_dataset

INPUTS = Path(__file__).resolve().parent.parent / 'module' / 'sim' / 'inputs'
SCHEMA = json.loads((INPUTS / 'schema' / 'manifest.schema.json').read_bytes())
SCENARIO = json.loads((INPUTS / 'reference' / 'scenario.json').read_bytes())
MANIFEST = json.loads(make_sample_dataset.make_manifest(SCENARIO, 'a' * 96, ''))


def compare(change):
    """Return the exit status and the output for a manifest and its changed copy."""
    changed = copy.deepcopy(MANIFEST)
    change(changed)
    with tempfile.TemporaryDirectory() as folder:
        paths = [Path(folder) / name for name in ('a.json', 'b.json')]
        for path, manifest in zip(paths, (MANIFEST, changed)):
            path.write_text(json.dumps(manifest), encoding='utf-8')
        result = subprocess.run([sys.executable, compare_manifests.__file__, *map(str, paths)],
                                capture_output=True, text=True, check=False)
    return result.returncode, result.stdout


def every_other_field_counts():
    """Change each field of the schema except the host measurements."""
    names = [name for name in SCHEMA['properties'] if name != compare_manifests.HOST_FIELD]
    found = [list(compare_manifests.differences(MANIFEST, {**MANIFEST, name: None}))
             for name in names]
    return set(names) <= set(MANIFEST) and [f[0][0] for f in found] == [f'/{n}' for n in names]


CASES = [
    ('RSD-EXP-11d equal manifests', lambda: compare(lambda m: None) == (0, '')),
    ('RSD-EXP-11d a difference in a host measurement is no difference', lambda: compare(
        lambda m: m['hostMeasurements'].update(peakMemoryBytes=2)) == (0, '')),
    ('RSD-EXP-11d the host measurements are declared in the schema',
     lambda: compare_manifests.HOST_FIELD in SCHEMA['properties']),
    ('RSD-EXP-11d a difference in any other field is a difference', every_other_field_counts),
    ('RSD-EXP-11d the differing field is printed', lambda: compare(
        lambda m: m['timeBoundsMs'].update(end=5)) == (1, '/timeBoundsMs/end\n  A: 1805000\n  B: 5\n')),
    ('RSD-EXP-11d a missing field is a difference', lambda: compare(
        lambda m: m.pop('commit'))[1].endswith('B: (none)\n')),
    ('RSD-EXP-11d true is not the number 1',
     lambda: len(list(compare_manifests.differences({'a': 1}, {'a': True}))) == 1),
]


def main():
    passed = 0
    for name, test in CASES:
        ok = test()
        passed += ok
        print(f"{'PASS' if ok else 'FAIL'} {name}")
    print(f'test_compare_manifests: {passed}/{len(CASES)} passed')
    return 0 if passed == len(CASES) else 1


if __name__ == '__main__':
    sys.exit(main())
