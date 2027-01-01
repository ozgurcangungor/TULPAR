#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Compare the result manifests of two runs without their host measurements (RSD-EXP-11d).

The host measurements are the fields of the object hostMeasurements of manifest.schema.json. Every
other field must be equal. The run event logs hold no host measurement (RSD-IFC-06a); compare_logs.py
compares them byte by byte.

Exit status 0: the manifests are equal. 1: they differ; every differing field is printed.
2: a manifest cannot be read.
"""
import argparse
import json
from pathlib import Path
import sys

HOST_FIELD = 'hostMeasurements'
ABSENT = object()


def differences(first, second, path=''):
    """Yield (path, value, value) for every part in which two JSON values differ."""
    if type(first) is type(second) and isinstance(first, (dict, list)):
        if isinstance(first, list):
            first, second = dict(enumerate(first)), dict(enumerate(second))
        for name in [*first, *(n for n in second if n not in first)]:
            yield from differences(first.get(name, ABSENT), second.get(name, ABSENT),
                                   f'{path}/{name}')
    elif type(first) is not type(second) or first != second:
        yield path or '/', first, second


def read_manifest(path):
    """Return a manifest without its host measurements."""
    manifest = json.loads(path.read_bytes())
    if not isinstance(manifest, dict):
        raise ValueError('object expected')
    return {name: value for name, value in manifest.items() if name != HOST_FIELD}


def show(value):
    return '(none)' if value is ABSENT else json.dumps(value)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('manifest_a', type=Path)
    parser.add_argument('manifest_b', type=Path)
    args = parser.parse_args()
    manifests = []
    for path in (args.manifest_a, args.manifest_b):
        try:
            manifests.append(read_manifest(path))
        except (OSError, ValueError) as error:
            parser.exit(2, f'{path}: {error}\n')
    found = list(differences(*manifests))
    for path, first, second in found:
        print(f'{path}\n  A: {show(first)}\n  B: {show(second)}')
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
