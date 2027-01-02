#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of oracle.json, the oracle of the reference run (RSD-EXP-15a, integration test I-07).

The expected sums are computed again from observations.jsonl, and the names and times are compared
with the scenario, the harness file and the event dictionary.
"""
import json
import sys
from pathlib import Path

import make_oracle
import predicates

ROOT = Path(__file__).resolve().parents[2]
INPUTS = ROOT / 'module' / 'sim' / 'inputs' / 'reference'
RAW = (INPUTS / 'oracle.json').read_bytes()
ORACLE = predicates.load_oracle(RAW)
SCENARIO = json.loads((INPUTS / 'scenario.json').read_bytes())
HARNESS = json.loads((INPUTS / 'harness.json').read_bytes())
OBSERVATIONS = [json.loads(line) for line in
                (INPUTS / 'observations.jsonl').read_text('utf-8').splitlines()]
DICTIONARY = json.loads((ROOT / 'docs' / 'design' / 'run-event.schema.json').read_bytes())['$defs']
CHOICES = [tuple(bool(i & 1 << bit) for bit in range(4)) for i in range(16)]
WEIGHT = {'D': 2944, 'T': 2944, 'N': -2944, 'O': -2944, 'U': 0}  # RSD-FUS-02a
# Criteria of RSD-EXP-04 to 09 that predicates check. 06c compares the references of a transition
# with RSD Table 3.7, 07c is a descriptive measure and 08a reads the packet trace.
CRITERIA = {f'RSD-EXP-{name}' for name in (
    '04a 04b 04c 04d 04e 04f 04g 05a 05b 05c 05d 05e 05f 05g 06a 06b 07a 08b 08c 08d '
    '09a 09b 09c 09d 09e').split()}


def members(value, name=None):
    """Yield (field name, value) for every value inside a JSON value."""
    if isinstance(value, dict):
        for key, member in value.items():
            yield key, member
            yield from members(member, key)
    elif isinstance(value, list):
        for member in value:
            yield name, member
            yield from members(member, name)


def parts(predicate):
    """Yield the event type and every field set of a predicate and its preconditions."""
    for entry in (predicate, *predicate['precondition']):
        yield entry['eventType'], entry['select']
        yield entry['eventType'], entry['expected']


def misfits(schema, value, path):
    """Yield the fields that the event dictionary does not permit; missing ones are no misfit."""
    while '$ref' in schema:
        schema = DICTIONARY[schema['$ref'].rsplit('/', 1)[1]]
    if isinstance(value, dict) and 'properties' in schema:
        for name, member in value.items():
            if name in schema['properties']:
                yield from misfits(schema['properties'][name], member, f'{path}/{name}')
            else:
                yield f'{path}/{name}'
    elif not isinstance(value, dict):
        yield from predicates.violations({k: v for k, v in schema.items() if k in (
            'type', 'enum')}, value, path)


def dictionary_misfits():
    return [text for p in ORACLE['predicates'] for kind, fields in parts(p)
            for text in misfits(DICTIONARY[kind]['properties']['payload'],
                                fields.get('payload', {}), p['id'])]


def unknown_names():
    """Return the identifiers of the oracle that the scenario does not define."""
    platforms = {p['platformId'] for p in SCENARIO['platforms']}
    known = {'claimId': {c['claimId'] for c in SCENARIO['claims']},
             'taskId': {t['taskId'] for _, v in members(SCENARIO) if isinstance(v, dict)
                        for t in [v] if 'taskId' in t},
             'opportunityId': {v for k, v in members(SCENARIO) if k == 'opportunityId'},
             'channelId': {o['channelId'] for o in OBSERVATIONS},
             'observer': platforms | {'SUP-EP'}, 'peerId': platforms, 'originId': platforms,
             'platform_id': platforms, 'subject_id': platforms | {'TEST-S4', 'TEST-S5'}}
    return [(k, v) for k, v in members(ORACLE['predicates']) if k in known and v not in known[k]]


def claim_sum(claim, window, excluded):
    """Return the sum and the numbers of positive and negative roots of a claim (RSD-FUS-03, 04)."""
    build = {p['platformId']: p['buildClass'] for p in SCENARIO['platforms']}
    roots = {}
    for o in OBSERVATIONS:
        weight = WEIGHT[o['modeledOutcome']]
        if (o['claimId'] == claim and o['eventTimeMs'] < 5000 * (window + 1) and weight and
                o['platformId'] not in excluded):
            roots.setdefault((o['profileId'], build[o['platformId']]), set()).add(weight)
    values = [v for root in roots.values() for v in root if len(root) == 1]
    return sum(values), sum(v > 0 for v in values), sum(v < 0 for v in values)


def differing_sums():
    """Return the claim predicates of UAV-4 that the observations do not give.

    The records of USV-2 and of group C reach UAV-4 after the links open, UAV-6 counts 0 while its
    channel is Limited, and UAV-11 counts 0 after the proof.
    """
    found = []
    for p in ORACLE['predicates']:
        if p['eventType'] != 'ObservationEvaluation' or p['observer'] != 'UAV-4':
            continue
        expected, claim = p['expected']['payload'], p['select']['payload']['claimId']
        if 'sum' not in expected:
            continue
        for time in {p['fromMs'], p['toMs']}:
            excluded = set()
            if time < 900000:
                excluded.add('USV-2')
            if time < make_oracle.MERGE and claim == 'K7.exists':
                excluded |= set(make_oracle.GROUP_C)
            if 320000 <= time < 415000:
                excluded.add('UAV-6')
            if time >= 1080000:
                excluded.add('UAV-11')
            total, positive, negative = claim_sum(claim, time // 5000 - 2, excluded)
            if (total, expected.get('positiveRoots', positive),
                    expected.get('negativeRoots', negative)) != (expected['sum'], positive,
                                                                 negative):
                found.append((p['id'], time, total, positive, negative))
    return found


def merged(a, b):
    """Return the fields of a, replaced and completed by those of b."""
    return {**a, **{k: merged(a[k], v) if isinstance(v, dict) and isinstance(a.get(k), dict) else v
                    for k, v in b.items()}}


def expected_log(choices):
    """Return a log that holds exactly the events that the predicates of a branch expect."""
    def met(condition):
        point = condition['select']['payload']['point']
        return choices[int(point[-1]) - 1] == (
            condition['expected']['payload']['choice'] == 'Command')

    wanted = [(time, 'OperatorInput', None, {'payload': {
        'point': f'DP{i + 1}', 'choice': 'Command' if choices[i] else 'None'}}, {})
              for i, time in enumerate((1380000, 1440000, 1530000, 1620000))]
    # A predicate with Never needs an event of its selection, such as the initial state.
    for p in ORACLE['predicates']:
        if all(map(met, p['precondition'])):
            fields = {} if p['mode'] == 'Never' else p['expected']
            time = 0 if p['mode'] == 'Never' else p['fromMs']
            wanted.append((time, p['eventType'], p['observer'], p['select'], fields))
    wanted.append((make_oracle.END, 'PlatformSample', None, {}, {}))
    state, lines = {}, []
    for sequence, (time, kind, observer, select, fields) in enumerate(
            sorted(wanted, key=lambda w: w[0])):
        key = json.dumps([kind, observer, select], sort_keys=True)
        state[key] = merged(state.get(key, {'payload': {}, **select}), fields)
        event = {'run_id': 'a' * 96, 'sequence': sequence, 'sim_time': time, 'event_type': kind,
                 **state[key]}
        lines.append(json.dumps({**event, **({'observer_id': observer} if observer else {})}))
    return '\n'.join(lines).encode()


def not_passed(log):
    results = predicates.judge_run(ORACLE, log)
    return [(p['id'], p['verdict'], p.get('firstDifference'))
            for p in results['predicates'] + results['backupPredicates']
            if p.get('verdict', 'PASS') != 'PASS']


def without(text):
    """Return the identifiers that do not pass without the events that contain a text."""
    lines = [line for line in expected_log((True,) * 4).split(b'\n') if text not in line]
    return {name for name, _, _ in not_passed(b'\n'.join(lines))}


def ground_truth_follows_the_harness():
    """Compare the subjects and times of misbehavior with the fixtures of harness.json."""
    labels = ORACLE['groundTruth']['misbehavior']

    def covered(subject, kind, time):
        return any(m['subject'] == subject and m['experimentType'] == kind and
                   m['fromMs'] <= time <= m['toMs'] for m in labels)

    opposed = [o['eventTimeMs'] for o in OBSERVATIONS if o['platformId'] == 'UAV-6' and (
        o['claimId'], o['modeledOutcome']) in (('K2.exists', 'N'), ('K3.exists', 'D'))]
    return (all(covered('UAV-6', 'S1', time) for time in opposed) and
            all(covered(f['issuerId'], 'S6', 5000 * f['window'])
                for f in HARNESS['scriptedFindings']) and
            all(covered(f['issuerId'], 'S2', 5000 * f['window']) != f['findingId'].endswith('.c')
                for f in HARNESS['scriptedFindings']) and
            all(covered(f['signerId'], f['experimentType'], f['atMs'])
                for f in HARNESS['signedFixtures']) and
            {m['experimentType'] for m in labels} == {'S1', 'S2', 'S3', 'S4', 'S5', 'S6'})


def leaked():
    """Return what the inputs of the agents hold of the ground truth or the expected outcomes."""
    truth = {k for k, _ in members(ORACLE['groundTruth'])} - {'contacts', 'subject', 'contact'}
    outcomes = {v for p in ORACLE['predicates'] for k, v in members(p['expected'])
                if k in ('state', 'status', 'sum', 'need', 'result', 'correctedValue')}
    outcomes = {v for v in outcomes if isinstance(v, str) or v and abs(v) > 1000}
    outcomes |= {p['id'] for p in ORACLE['predicates']}
    return [(k, v) for source in (SCENARIO, OBSERVATIONS) for k, v in members(source)
            if k in truth or not isinstance(v, (dict, list)) and v in outcomes]


CASES = [
    ('RSD-EXP-15a oracle.json is the output of make_oracle.py',
     lambda: RAW.decode() == make_oracle.encode(make_oracle.make_oracle())),
    ('RSD-EXP-15a RSD-IFC-07c every field and value is in the event dictionary',
     lambda: dictionary_misfits() == []),
    ('RSD-EXP-15a every identifier is defined by the scenario', lambda: unknown_names() == []),
    ('RSD-EXP-15a every criterion that the run event log can show has a predicate',
     lambda: {r for p in ORACLE['predicates'] for r in p['requirements']} == CRITERIA),
    ('RSD-EXP-15a the contacts of the ground truth are those of the scenario',
     lambda: sorted(c['contact'] for c in ORACLE['groundTruth']['contacts'])
        == sorted({c['contactId'] for c in SCENARIO['claims']})),
    ('RSD-EXP-15a the labels of misbehavior cover the fixtures of harness.json',
     ground_truth_follows_the_harness),
    ('RSD-EXP-05 the observations give the expected sums and roots',
     lambda: differing_sums() == []),
    ('RSD-EXP-09e the predicates agree with each other in each combination of choices',
     lambda: all(not_passed(expected_log(c)) == [] for c in CHOICES)),
    ('RSD-EXP-11e a run without the K1 results of UAV-4 does not pass', lambda: {
        'UAV-4.K1.exists.three-roots', 'UAV-4.K1.exists.four-roots'} <= without(
            b'"claimId": "K1.exists"')),
    ('RSD-EXP-07b the targets of RSD Table 3.13 have no allowance',
     lambda: not any(p['networkDependent'] for p in ORACLE['predicates']
                     if 'RSD-EXP-07a' in p['requirements'])),
    ('RSD-FUS-06d I-07 the inputs of the agents hold no ground truth and no expected outcome',
     lambda: leaked() == []),
]


def main():
    passed = 0
    for name, test in CASES:
        ok = test()
        passed += ok
        print(f"{'PASS' if ok else 'FAIL'} {name}")
    print(f'test_reference: {passed}/{len(CASES)} passed')
    return 0 if passed == len(CASES) else 1


if __name__ == '__main__':
    sys.exit(main())
