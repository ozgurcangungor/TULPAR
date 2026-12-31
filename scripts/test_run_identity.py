#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of scripts/run_identity.py. The suite tulpar-manifest reads the same vectors in C++, so
both languages agree if both pass (RSD-EXP-16c, RSD-EXP-16e)."""
import json
import sys
from pathlib import Path

import run_identity

VECTORS = json.loads((Path(__file__).resolve().parent.parent / 'module' / 'test' /
                      'tulpar-run-identity-vectors.json').read_text(encoding='utf-8'))


def refused(digest):
    try:
        run_identity.run_id(digest, 'a' * 96, 1, 1, '')
    except ValueError:
        return True
    return False


def main():
    results = [(f"RSD-EXP-16e digest of {v['text']!r}",
                run_identity.file_digest(v['text'].encode('utf-8')) == v['sha384'])
               for v in VECTORS['digests']]
    results += [(f"RSD-EXP-16c RunId of {v['name']}",
                 run_identity.run_id(v['scenarioDigest'], v['policyDigest'], v['seed'], v['run'],
                                     v['sessionLabel']) == v['runId'])
                for v in VECTORS['runIds']]
    ids = [v['runId'] for v in VECTORS['runIds']]
    results += [('RSD-EXP-16c every input changes the RunId', len(set(ids)) == len(ids) >= 6),
                ('RSD-EXP-16c an uppercase digest is refused', refused('A' * 96)),
                ('RSD-EXP-16c a digest of 95 characters is refused', refused('a' * 95))]
    for name, ok in results:
        print(f'{"PASS" if ok else "FAIL"} {name}')
    passed = sum(ok for _, ok in results)
    print(f'test_run_identity: {passed}/{len(results)} passed')
    return 0 if passed == len(results) else 1


if __name__ == '__main__':
    sys.exit(main())
