#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of check_demonstration.py and demonstration.json (RSD-EXP-20)."""
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import check_demonstration
import check_replay

CHECKLIST = json.loads(check_demonstration.CHECKLIST.read_bytes())
DEFINED = {'items': [{**item, 'undefined': []} for item in CHECKLIST['items']]}
FILES = {'events.jsonl', 'test_results.json'}
RESUME = 'Outage and delayed RESUME'


def make_events():
    """Return the events that the checklist expects, in the order of their time."""
    events = []
    for item in CHECKLIST['items']:
        for expected in item['events']:
            event = {name: expected[name] for name in check_demonstration.IDENTITIES
                     if name in expected}
            for i in range(expected.get('count', 1)):
                time = expected['fromMs'] + 5000 * i
                events.append({**event, 'sim_time': time, 'payload': dict(expected['payload'])})
                if 'corrects' in expected:
                    events.append({'event_type': 'ObservationEvaluation', 'sim_time': 0,
                                   'payload': dict(expected['corrects']), 'of': events[-1]})
    for observer, state in (('UAV-4', 'Trusted'), ('UAV-12', 'Quarantined')):
        events.append({'event_type': 'LocalSecurityAssessment', 'observer_id': observer,
                       'subject_id': 'UAV-11', 'sim_time': 940000, 'payload': {'state': state}})
    events.sort(key=lambda e: e['sim_time'])
    for sequence, event in enumerate(events):
        event['sequence'] = sequence
        if 'of' in event:
            event.pop('of')['payload']['correctedSequence'] = sequence
    return events


EVENTS = make_events()


def missing(events=None, files=None, checklist=None):
    """Return {item: missing parts} for the items that are not present."""
    results = check_demonstration.check(checklist or DEFINED, events or EVENTS, files or FILES)
    return {name: parts for name, parts in results if parts}


def without(selected):
    return [event for event in EVENTS if not selected(event)]


def is_resume(event):
    return event['payload'].get('command') == 'RESUME'


def run_without_resume():
    """Run the command on a dataset without the RESUME of DP3."""
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder)
        (path / 'events.jsonl').write_text(''.join(json.dumps(e) + '\n' for e in without(is_resume)),
                                           encoding='utf-8')
        (path / 'test_results.json').write_text('{}', encoding='utf-8')
        (path / 'list.json').write_text(json.dumps(DEFINED), encoding='utf-8')
        result = subprocess.run(
            [sys.executable, check_demonstration.__file__, folder, '--checklist',
             str(path / 'list.json')], capture_output=True, text=True, check=False)
    lines = result.stdout.splitlines()
    return (result.returncode == 1 and lines[-1] == 'demonstration incomplete' and
            [line for line in lines if line.startswith('MISSING')] == [f'MISSING {RESUME}'])


def same_views():
    events = copy.deepcopy(EVENTS)
    for event in events:
        if event.get('subject_id') == 'UAV-11':
            event['payload']['state'] = 'Quarantined'
    return set(missing(events)) == {'Late records, partition and equivocation',
                                    'Observer switch and replay checks'}


def catalog_agrees():
    """Every expected event type and time is one of the replay catalog and the run."""
    catalog = json.loads(check_replay.SCHEMA.read_bytes())['properties']['event_type']['enum']
    return all(e['event_type'] in catalog and item['viewerTimeMs'][0] <= e['fromMs'] <= e['toMs']
               <= item['viewerTimeMs'][1] for item in CHECKLIST['items'] for e in item['events'])


CASES = [
    ('RSD-EXP-20a the list has the eight items of Table 5.11 with their links', lambda: len(
        CHECKLIST['items']) == 8 and all(item['input'] and item['viewerTimeMs'] and
                                         item['evidenceFiles'] and (item['events'] or 'views' in item)
                                         for item in CHECKLIST['items'])),
    ('RSD-EXP-20a the expected events are of the replay catalog and in the viewer time',
     catalog_agrees),
    ('RSD-EXP-20b a dataset with every event is complete', lambda: missing() == {}),
    ('RSD-EXP-20b a dataset without the RESUME of DP3 reports the missing item',
     lambda: list(missing(without(is_resume))) == [RESUME]),
    ('RSD-EXP-20b the command reports it and the demonstration stays incomplete',
     run_without_resume),
    ('RSD-EXP-20b every expected event is needed', lambda: all(
        missing(without(lambda e, one=event: e is one)) for event in EVENTS)),
    ('RSD-EXP-20b a correction of another claim does not count', lambda: list(missing(
        without(lambda e: e['payload'] == {'claimId': 'K5.exists'})))
        == ['Late records, partition and equivocation']),
    ('RSD-EXP-20b two equal views of a platform are reported', same_views),
    ('RSD-EXP-20b a missing evidence file is reported', lambda: missing(
        files={'events.jsonl'}) == {'Observer switch and replay checks': ['file test_results.json']}),
    ('RSD-EXP-20b evidence without a defined event keeps the demonstration incomplete',
     lambda: list(missing(checklist=CHECKLIST)) == ['Observer switch and replay checks']),
]


def main():
    passed = 0
    for name, test in CASES:
        ok = test()
        passed += ok
        print(f"{'PASS' if ok else 'FAIL'} {name}")
    print(f'test_check_demonstration: {passed}/{len(CASES)} passed')
    return 0 if passed == len(CASES) else 1


if __name__ == '__main__':
    sys.exit(main())
