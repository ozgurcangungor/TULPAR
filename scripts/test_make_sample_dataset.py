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


def test_RSD_VIS_01a_only_the_five_files():
    return (set(FILES) == {'scenario.json', 'manifest.json', 'events.jsonl', 'metrics.json',
                           'test_results.json'} and
            FILES['scenario.json'].encode() == SCENARIO)


def test_RSD_VIS_04a_samples_at_1_hz():
    times = {}
    for event in EVENTS:
        if event['event_type'] == 'PlatformSample':
            times.setdefault(event['platform_id'], []).append(event['sim_time'])
    return len(times) == 19 and all(value == list(range(0, 1805001, 1000)) for value in times.values())


def position(platform, time):
    """Return the recorded position of a platform in meters."""
    return next((e['payload']['xMm'] / 1000, e['payload']['yMm'] / 1000) for e in EVENTS
                if e['event_type'] == 'PlatformSample' and e.get('platform_id') == platform and
                e['sim_time'] == time)


def records(kind, platform):
    """Return (time, payload) of the events of one type about a platform."""
    return [(e['sim_time'], e['payload']) for e in EVENTS
            if e['event_type'] == kind and e.get('platform_id') == platform]


def test_usv7_waits_for_the_end_of_z1_as_in_rsd_3_11_6():
    decisions = [(time, p['result'], p.get('reason')) for time, p in records('SafetyDecision', 'USV-7')]
    return (decisions == [(time, 'Refused', 'RestrictedZone')
                          for time in range(1625000, 1675001, 5000)] + [(1680000, 'Accepted', None)] and
            all(position('USV-7', time) == (850, 350) for time in range(1625000, 1680001, 5000)) and
            records('MissionOutcome', 'USV-7')[-1][0] == 1737623 and
            position('USV-7', 1738000) == (500, 50))


def test_movements_follow_the_commands_of_rsd_table_3_11():
    return (position('UAV-8', 1565000) == (860, 1000) and position('UAV-8', 1569000) == (960, 1000) and
            position('UAV-3', 1575000) == (400, 200) and position('UAV-3', 1710000) == (40, 1000) and
            position('USV-4', 1710000) == (900, 1000))


def test_guest_states_are_those_of_rsd_table_4_16():
    found = {(e['payload']['opportunityId'], e['observer_id']): e['payload'] for e in EVENTS
             if e['event_type'] == 'GuestOutcome'}
    names = {'Proposed', 'Accepted', 'Declined', 'Inapplicable', 'Active', 'Ended'}
    return ({key: (p['state'], p['reason']) for key, p in found.items()} == {
                ('OPP-G1', 'UAV-9'): ('Ended', 'ParticipationCompleted'),
                ('OPP-G1', 'UAV-3'): ('Ended', 'ParticipationCompleted'),
                ('OPP-G2', 'USV-1'): ('Declined', 'PermissionDeclined'),
                ('OPP-G2', 'USV-4'): ('Declined', 'PermissionDeclined')} and
            all(e['payload']['state'] in names for e in EVENTS if e['event_type'] == 'GuestOutcome'))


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
