#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of predicates.py (RSD-EXP-07b, RSD-EXP-11, RSD-EXP-15).

They are in this directory because no file outside it names the oracle (RSD-EXP-17a). Like the
evaluator, they write no file (RSD-EXP-17b).
"""
import hashlib
import json
import sys

import evaluator
import predicates

# The payload fields of these events are examples; RSD-IFC-07c defines the real ones.
K1 = {'id': 'K1-exists', 'requirements': ['RSD-EXP-05a'], 'observer': 'UAV-4', 'backup': False,
      'eventType': 'ObservationEvaluation', 'select': {'payload': {'claim': 'Exists(K1)'}},
      'precondition': [], 'fromMs': 100000, 'toMs': 200000, 'networkDependent': False,
      'mode': 'Holds', 'expected': {'payload': {'sum': 8832, 'status': 'Confirmed'}}}
GOOD, BAD = {'sum': 8832, 'status': 'Confirmed'}, {'sum': 5888, 'status': 'Corroborated'}
CHOICE = {'eventType': 'OperatorInput', 'select': {'payload': {'point': 'DP1'}},
          'expected': {'payload': {'choice': 'Command'}}}


def oracle_of(*changes):
    """Return an oracle with one predicate for each change of the K1 predicate."""
    return {'schemaVersion': 1,
            'groundTruth': {
                'contacts': [{'contact': 'K1', 'exists': True, 'reportedTypeCorrect': True},
                             {'contact': 'K3', 'exists': False}],
                'misbehavior': [{'subject': 'UAV-6', 'experimentType': 'S1', 'fromMs': 300000,
                                 'toMs': 390000}]},
            'predicates': [{**K1, 'id': f'P{i}', **change} for i, change in enumerate(changes)]}


def claim(time, values, observer='UAV-4'):
    return time, 'ObservationEvaluation', observer, {'claim': 'Exists(K1)', **values}


def choice(value):
    return 90000, 'OperatorInput', None, {'point': 'DP1', 'choice': value}


def log_of(*events, end=1805000):
    """Return the bytes of a run event log that ends with a position sample."""
    lines = []
    for sequence, (time, kind, observer, payload) in enumerate(
            (*events, (end, 'PlatformSample', None, {}))):
        event = {'schema_version': 1, 'run_id': 'a' * 96, 'sequence': sequence, 'sim_time': time,
                 'event_type': kind, 'reason_refs': [], 'payload': payload}
        lines.append(json.dumps({**event, **({'observer_id': observer} if observer else {})}))
    return '\n'.join(lines).encode() + b'\n'


def judge(change, *events, end=1805000):
    """Return the verdict and the first difference of one predicate."""
    oracle = predicates.load_oracle(json.dumps(oracle_of(change)).encode())
    result = predicates.judge_run(oracle, log_of(*events, end=end))['predicates'][0]
    return result.get('verdict'), result.get('firstDifference')


def verdict(change, *events, end=1805000):
    return judge(change, *events, end=end)[0]


def refused(change):
    """Return the error for a valid oracle after a change."""
    oracle = oracle_of({}, {})
    change(oracle)
    try:
        predicates.load_oracle(json.dumps(oracle).encode())
    except ValueError as error:
        return str(error)
    return None


def log_error(raw):
    try:
        predicates.load_log(raw, set())
    except ValueError as error:
        return str(error)
    return None


class Memory:
    """A file that exists in memory only."""

    def __init__(self, content):
        self.content = content

    def read_bytes(self):
        return self.content


def run_results():
    """Check the results of a run and the digests of the two files."""
    files = [json.dumps(oracle_of({})).encode(), log_of(claim(60000, GOOD))]
    result = evaluator.run(*map(Memory, files))
    return (result['verdict'] == 'PASS' and result['runId'] == 'a' * 96 and
            [result['oracleDigest'], result['eventLogDigest']]
            == [hashlib.sha384(content).hexdigest() for content in files] and
            result['requirements'] == {'RSD-EXP-05a': 'PASS'})


def backup_is_separate():
    oracle = oracle_of({}, {'observer': 'UAV-8', 'backup': True})
    result = predicates.judge_run(oracle, log_of(claim(60000, GOOD), claim(60000, BAD, 'UAV-8')))
    return (result['verdict'] == 'PASS' and result['backupPredicates'][0]['verdict'] == 'FAIL' and
            result['requirements'] == {'RSD-EXP-05a': 'PASS'})


def branches():
    """Evaluate the predicates of both branches of a decision point for both choices."""
    other = {**CHOICE, 'expected': {'payload': {'choice': 'None'}}}
    oracle = oracle_of({'precondition': [CHOICE]},
                       {'precondition': [other], 'expected': {'payload': BAD}})
    return [[p.get('verdict') for p in predicates.judge_run(
        oracle, log_of(claim(60000, values), choice(chosen)))['predicates']]
            for chosen, values in (('Command', GOOD), ('None', BAD))]


AT = {'mode': 'Occurs', 'fromMs': 100000, 'toMs': 100000}
LATE = {**AT, 'networkDependent': True}
NEVER = {'mode': 'Never', 'expected': {'payload': {'status': 'Retracted'}}}


CASES = [
    ('RSD-EXP-15a the schema accepts an oracle with ground truth and predicates',
     lambda: refused(lambda o: None) is None),
    *((f'RSD-EXP-15a a predicate without {name} is refused',
       lambda name=name: refused(lambda o: o['predicates'][1].pop(name))
       == f'/predicates/1/{name}: field missing')
      for name in ('observer', 'eventType', 'precondition', 'fromMs', 'toMs', 'expected')),
    ('RSD-EXP-15a an oracle without ground truth is refused', lambda: refused(
        lambda o: o.pop('groundTruth')) == '/groundTruth: field missing'),
    ('RSD-EXP-15a an unknown field is refused', lambda: refused(
        lambda o: o['predicates'][0].update(tolerance=1))
        == '/predicates/0/tolerance: field not permitted'),
    ('RSD-EXP-15a a value of another type is refused', lambda: refused(
        lambda o: o['predicates'][0].update(fromMs=True))
        == '/predicates/0/fromMs: integer expected'),
    ('RSD-EXP-15a an interval that ends before it starts is refused', lambda: refused(
        lambda o: o['predicates'][0].update(toMs=5)) == '/predicates/0/toMs: before fromMs'),
    ('RSD-EXP-15a a repeated predicate is refused', lambda: refused(
        lambda o: o['predicates'][1].update(id='P0')) == '/predicates/1/id: P0 is repeated'),
    ('RSD-EXP-15a a predicate that expects nothing is refused', lambda: refused(
        lambda o: o['predicates'][0].update(expected={}))
        == '/predicates/0/expected: no expected field'),

    ('RSD-EXP-15b RSD-EXP-11c precondition met and predicate satisfied: PASS', lambda: judge(
        {'precondition': [CHOICE]}, claim(60000, GOOD), choice('Command')) == ('PASS', None)),
    ('RSD-EXP-15b RSD-EXP-11c predicate violated: FAIL with the first differing record',
     lambda: judge({}, claim(60000, GOOD), claim(150000, BAD), claim(160000, BAD)) == (
         'FAIL', {'sequence': 1, 'simTimeMs': 150000, 'field': '/payload/sum', 'expected': 8832,
                  'found': 5888})),
    ('RSD-EXP-15b RSD-EXP-11c data missing: INCONCLUSIVE',
     lambda: judge({}, choice('Command')) == ('INCONCLUSIVE', None)),
    ('RSD-EXP-11c a log that ends before the interval does is INCONCLUSIVE', lambda: [
        verdict(change, claim(60000, values), end=150000) for change, values in (
            ({}, GOOD), (NEVER, GOOD), ({'mode': 'Occurs'}, BAD))] == ['INCONCLUSIVE'] * 3),
    ('RSD-EXP-11c a violation before the log ends is a FAIL', lambda: verdict(
        {}, claim(60000, BAD), end=150000) == 'FAIL'),
    ('RSD-EXP-11c one predicate without evidence makes the run INCONCLUSIVE, one violated FAIL',
     lambda: [predicates.combine(v) for v in (['PASS', 'INCONCLUSIVE'],
                                              ['INCONCLUSIVE', 'FAIL', 'PASS'], [])]
     == ['INCONCLUSIVE', 'FAIL', 'INCONCLUSIVE']),
    ('RSD-EXP-11b an event at its exact time passes', lambda: verdict(
        AT, claim(60000, BAD), claim(100000, GOOD)) == 'PASS'),
    ('RSD-EXP-11b one differing logical time gives FAIL', lambda: judge(
        AT, claim(60000, BAD), claim(100001, GOOD)) == (
            'FAIL', {'sequence': 1, 'simTimeMs': 100001, 'field': '/sim_time',
                     'expected': [100000, 100000], 'found': 100001})),
    ('RSD-EXP-11b a state that starts after the interval does gives FAIL', lambda: judge(
        {}, claim(100001, GOOD))[1]['field'] == '/sim_time'),
    ('RSD-EXP-11b true is not the number 1', lambda: predicates.difference({'n': 1}, {'n': True})
     == {'field': '/n', 'expected': 1, 'found': True}),
    ('RSD-EXP-11e events of UAV-8 do not replace the missing events of UAV-4', lambda: verdict(
        {}, claim(60000, GOOD, 'UAV-8')) == 'INCONCLUSIVE'),
    ('RSD-EXP-11e the results of UAV-8 are reported separately', backup_is_separate),
    ('RSD-EXP-07b a network-dependent event may come two steps late, not later', lambda: [
        verdict(LATE, claim(60000, BAD), claim(time, GOOD)) for time in (110000, 110001)]
     == ['PASS', 'FAIL']),
    ('RSD-EXP-07b a network-dependent state may start two steps late, not later', lambda: [
        verdict({'networkDependent': True}, claim(60000, BAD), claim(time, GOOD))
        for time in (110000, 110001)] == ['PASS', 'FAIL']),
    ('RSD-EXP-07b the allowance applies to marked predicates only', lambda: [
        verdict(change, claim(60000, BAD), claim(105000, GOOD)) for change in (AT, {})]
     == ['FAIL', 'FAIL']),
    ('RSD-EXP-07b Never has no allowance', lambda: refused(lambda o: o['predicates'][0].update(
        NEVER, networkDependent=True))
        == '/predicates/0/networkDependent: not permitted with Never'),
    ('RSD-EXP-05d an event that must not occur gives FAIL', lambda: [
        verdict(NEVER, claim(60000, GOOD), claim(time, {'status': 'Retracted'}))
        for time in (100000, 200000, 200001)] == ['FAIL', 'FAIL', 'PASS']),
    ('RSD-EXP-09e the predicates of the chosen branch are evaluated',
     lambda: branches() == [['PASS', None], [None, 'PASS']]),
    ('RSD-EXP-09e a decision point without a recorded choice is INCONCLUSIVE', lambda: verdict(
        {'precondition': [CHOICE]}, claim(60000, GOOD)) == 'INCONCLUSIVE'),
    ('RSD-EXP-15b an event without observer_id is a record of its platform', lambda: [
        predicates.select([{'event_type': 'ConnectivityLog', 'platform_id': platform}],
                          {'eventType': 'ConnectivityLog', 'observer': 'USV-2', 'select': {}}) != []
        for platform in ('USV-2', 'USV-1')] == [True, False]),
    ('RSD-EXP-15b an invalid log line is named', lambda: [log_error(raw) for raw in (
        log_of(claim(60000, GOOD)) + b'{}', log_of(claim(5, GOOD), claim(4, GOOD)),
        log_of().replace(b'1805000', b'1805000.0'))] == [
            'line 3: run_id missing or of another type', 'line 2: event out of order',
            'line 1: 1805000.0 is not an integer']),
    ('RSD-EXP-15b the results hold the digests of the two files', run_results),
]


def main():
    passed = 0
    for name, test in CASES:
        ok = test()
        passed += ok
        print(f"{'PASS' if ok else 'FAIL'} {name}")
    print(f'test_predicates: {passed}/{len(CASES)} passed')
    return 0 if passed == len(CASES) else 1


if __name__ == '__main__':
    sys.exit(main())
