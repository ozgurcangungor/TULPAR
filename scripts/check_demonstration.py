#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Report the items of the demonstration list that a replay dataset lacks (RSD-EXP-20b).

demonstration.json links every item of RSD Table 5.11 to its input, its expected events, its viewer
time and its evidence files (RSD-EXP-20a). An expected event is present if an event of events.jsonl
in its interval has all its fields; "corrects" holds the payload fields of the event that a
HistoryCorrection corrects, and "views" two observers whose states of a subject differ at a time.
Evidence for which no event is defined yet is reported as missing.

Exit status 0: the demonstration is complete. 1: every missing part is printed with its item.
2: a file cannot be read.
"""
import argparse
import json
from pathlib import Path
import sys

CHECKLIST = Path(__file__).with_name('demonstration.json')
IDENTITIES = ('event_type', 'platform_id', 'observer_id', 'subject_id')


def has(payload, fields):
    """Return whether a payload holds the fields with these values; 1 and true differ."""
    return all(name in payload and json.dumps(payload[name]) == json.dumps(value)
               for name, value in fields.items())


def count(expected, events, payloads):
    """Count the events that an entry of the checklist expects."""
    return sum(expected['fromMs'] <= event['sim_time'] <= expected['toMs'] and
               all(event.get(name) == expected[name] for name in IDENTITIES if name in expected) and
               has(event['payload'], expected['payload']) and
               has(payloads.get(event['payload'].get('correctedSequence'), {}),
                   expected.get('corrects', {}))
               for event in events)


def state_of(events, observer, subject, time):
    """Return the state of a subject that an observer had recorded at a time, or None."""
    state = None
    for event in events:
        if (event['event_type'] == 'LocalSecurityAssessment' and event['sim_time'] <= time and
                (event.get('observer_id'), event.get('subject_id')) == (observer, subject)):
            state = event['payload'].get('state')
    return state


def describe(expected):
    names = [expected[name] for name in IDENTITIES if name in expected]
    time = ' to '.join(str(t) for t in sorted({expected['fromMs'], expected['toMs']}))
    return f"{' '.join(names)} {json.dumps({**expected['payload'], **expected.get('corrects', {})})} at {time} ms"


def missing_parts(item, events):
    """Yield one text for every part of an item that the events do not hold."""
    payloads = {event['sequence']: event['payload'] for event in events}
    for expected in item['events']:
        found, needed = count(expected, events, payloads), expected.get('count')
        if found == 0 or (needed and found != needed):
            yield describe(expected) + (f', {found} of {needed}' if needed else '')
    if 'views' in item:
        views = item['views']
        states = [state_of(events, observer, views['subject_id'], views['atMs'])
                  for observer in views['observer_ids']]
        if None in states or states[0] == states[1]:
            yield (f"different views of {views['subject_id']} in {' and '.join(views['observer_ids'])}"
                   f" at {views['atMs']} ms")
    for text in item['undefined']:
        yield f'{text} (no event is defined yet)'


def check(checklist, events, files):
    """Return (item, missing parts) for every item of the checklist."""
    return [(item['item'], [*(f'file {name}' for name in item['evidenceFiles'] if name not in files),
                            *missing_parts(item, events)]) for item in checklist['items']]


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('dataset', type=Path, help='directory of the replay dataset')
    parser.add_argument('--checklist', type=Path, default=CHECKLIST)
    args = parser.parse_args()
    try:
        checklist = json.loads(args.checklist.read_bytes())
        lines = (args.dataset / 'events.jsonl').read_bytes().splitlines()
        events = [json.loads(line) for line in lines]
        files = {path.name for path in args.dataset.iterdir()}
    except (OSError, ValueError) as error:
        parser.exit(2, f'{error}\n')
    results = check(checklist, events, files)
    for name, missing in results:
        print(f"{'MISSING' if missing else 'PRESENT'} {name}")
        for text in missing:
            print(f'  {text}')
    complete = not any(missing for _, missing in results)
    print(f"demonstration {'complete' if complete else 'incomplete'}")
    return 0 if complete else 1


if __name__ == '__main__':
    sys.exit(main())
