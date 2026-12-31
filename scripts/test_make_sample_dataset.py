#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of the sample dataset against the schemas of the producer (RSD-VIS-02a)."""
import json
import sys
from pathlib import Path

import check_replay as cr
import make_sample_dataset as msd

INPUTS = Path(__file__).resolve().parent.parent / 'module' / 'sim' / 'inputs'
SCENARIO = (INPUTS / 'reference' / 'scenario.json').read_bytes()
FILES = msd.make_dataset(SCENARIO)
EVENTS = [json.loads(line) for line in FILES['events.jsonl'].splitlines()]


def test_RSD_VIS_02a_events_follow_the_replay_schema():
    schema = cr.load_schema(cr.SCHEMA.read_text(encoding='utf-8'))
    return cr.check_events(FILES['events.jsonl'].encode(), schema) == []


def test_RSD_EXP_16b_manifest_follows_its_schema():
    schema = json.loads((INPUTS / 'schema' / 'manifest.schema.json').read_text(encoding='utf-8'))
    cr.check_keywords(schema, schema)
    manifest = json.loads(FILES['manifest.json'])
    return (list(cr.check(schema, manifest, schema)) == [] and list(FILES)[-1] == 'manifest.json' and
            manifest['sessionLabel'] == 'SAMPLE' and manifest['commit'] == '0' * 40)


def test_RSD_VIS_01a_five_files_without_oracle():
    return (set(FILES) == {'scenario.json', 'manifest.json', 'events.jsonl', 'metrics.json',
                           'test_results.json'} and
            FILES['scenario.json'].encode() == SCENARIO and 'oracle' not in FILES['scenario.json'])


def test_RSD_VIS_04a_samples_at_1_hz():
    times = {}
    for event in EVENTS:
        if event['event_type'] == 'PlatformSample':
            times.setdefault(event['platform_id'], []).append(event['sim_time'])
    return len(times) == 19 and all(value == list(range(0, 1805001, 1000)) for value in times.values())


def test_the_same_input_gives_the_same_bytes():
    return msd.make_dataset(SCENARIO) == FILES


def main():
    tests = [(name, test) for name, test in globals().items() if name.startswith('test_')]
    failed = 0
    for name, test in tests:
        passed = test()
        failed += not passed
        print(f"{'PASS' if passed else 'FAIL'} {name}")
    print(f'{len(tests) - failed} of {len(tests)} tests passed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
