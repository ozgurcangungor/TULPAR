#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""The evaluator follows the recorded choice at DP1 to DP4 (RSD-EXP-09, RSD Table 3.11).

The predicates of oracle.json for both branches of every decision point are judged on small logs for
the 16 combinations of choices. The logs are made up and hold only the payload fields that the
predicates read (docs/design/run-event-log.md).
"""
import json
import sys

import make_oracle
import predicates
from make_oracle import END as END_MS, GROUP_B, STEPS

PREDICATES = make_oracle.decision_predicates()


def make_events(choices):
    """Return the events (time, type, observer, ids, payload) of a run with these choices."""
    dp1, dp2, dp3, dp4 = choices
    events = [(time, 'OperatorInput', None, {},
               {'point': f'DP{i + 1}', 'choice': 'Command' if choice else 'None'})
              for i, (time, choice) in enumerate(
                  zip((1380000, 1440000, 1530000, 1620000), choices))]

    def add(time, kind, observer, payload, **ids):
        events.append((time, kind, observer, ids, payload))

    def command(time, observer, name, result='APPLIED'):
        add(time, 'OperatorOutcome', observer,
            {'command': name, 'layer': 'Acceptance', 'result': 'Admitted'})
        add(time, 'OperatorOutcome', observer,
            {'command': name, 'layer': 'Application', 'result': result})

    def task(time, observer, name, state):
        add(time, 'MissionOutcome', observer, {'taskId': name, 'state': state})

    add(765000, 'LocalSecurityAssessment', 'USV-1', {'state': 'Restricted'}, subject_id='USV-4')
    task(0, 'UAV-3', 'T.UAV-3.1', 'Active')
    task(0, 'USV-7', 'T.USV-7.1', 'Active')
    task(1470000, 'UAV-8', 'T.UAV-8.2', 'Deferred' if dp1 else 'Active')
    for member in GROUP_B:
        if dp1:
            command(1385000, member, 'HOLD')
        if dp3:
            for time, result in ((1562500, 'Submitted'), (1563000, 'Delivered')):
                add(time, 'OperatorOutcome', 'SUP-EP', {'command': 'RESUME', 'layer': 'Delivery',
                                                        'result': result}, platform_id=member)
            command(1565000, member, 'RESUME', 'APPLIED' if dp1 else 'VOID')
    if dp1 and dp3:
        task(1565000, 'UAV-8', 'T.UAV-8.2', 'Active')
    if dp2:
        for observer, states in (('UAV-9', ((1445000, 'Accepted'), (1460000, 'Active'),
                                            (1580000, 'Ended'))),
                                 ('UAV-3', ((1445000, 'Proposed'), (1455000, 'Active'),
                                            (1575000, 'Ended')))):
            command(1445000, observer, 'SUPPORT')
            for time, state in states:
                add(time, 'GuestOutcome', observer, {'opportunityId': 'OPP-G1', 'state': state})
        task(1455000, 'UAV-3', 'T.OPP-G1', 'Active')
    if dp4:
        command(1625000, 'USV-7', 'ABORT')
        command(1625000, 'USV-1', 'SUPPORT')
        task(1625000, 'USV-7', 'T.USV-7.1', 'Aborted')
        add(1625000, 'GuestOutcome', 'USV-1', {'opportunityId': 'OPP-G2', 'state': 'Declined',
                                               'reason': 'PermissionDeclined'})
        for time in STEPS:
            add(time, 'SafetyDecision', 'USV-7', {'result': 'Refused', 'reason': 'RestrictedZone'})
    start = STEPS.stop if dp4 else 1710000
    add(start, 'SafetyDecision', 'USV-7', {'result': 'Accepted'})
    add(start + 57623, 'MissionOutcome', 'USV-7', {'movement': 'Return', 'state': 'Returned'})
    return events


def judge(events):
    """Return the results of the whole run."""
    lines = []
    for sequence, (time, kind, observer, ids, payload) in enumerate(
            sorted([*events, (END_MS, 'PlatformSample', None, {}, {})], key=lambda e: e[0])):
        event = {'run_id': 'a' * 96, 'sequence': sequence, 'sim_time': time, 'event_type': kind,
                 'payload': payload}
        lines.append(json.dumps({**event, **({'observer_id': observer} if observer else {}),
                                 **ids}))
    oracle = {'schemaVersion': 1, 'groundTruth': {'contacts': [], 'misbehavior': []},
              'predicates': PREDICATES}
    return predicates.judge_run(predicates.load_oracle(json.dumps(oracle).encode()),
                                '\n'.join(lines).encode())


def evaluated(results):
    return {p['id'] for p in results['predicates'] if p['evaluated']}


def branch(dp1, dp2, dp3, dp4):
    """Return the predicates of the branches that belong to the choices."""
    names = {p['id'] for p in PREDICATES}
    a = {n for n in names if n[0] == 'a' and (n != 'a.none') == dp1}
    b = {n for n in names if n[0] == 'b' and (n != 'b.none') == dp2}
    sending = {n for n in names if n.startswith(('c.sent', 'c.not-earlier', 'c.delivered'))}
    c = {'c.none'} if dp1 and not dp3 else {'c.void'} | sending if dp3 and not dp1 else set()
    c = {n for n in names if n[0] == 'c'} - {'c.none', 'c.void'} if dp1 and dp3 else c
    d = {n for n in names if n[0] == 'd' and (n not in ('d.none', 'd.no-abort')) == dp4}
    return a | b | c | d


CHOICES = [tuple(bool(i & 1 << bit) for bit in range(4)) for i in range(16)]
CARD = make_events((True,) * 4)


def failed(events):
    """Return the verdict of a run and the predicates that did not pass."""
    results = judge(events)
    return results['verdict'], [p['id'] for p in results['predicates']
                                if p.get('verdict', 'PASS') != 'PASS']


def without(time, kind, observer):
    return [e for e in CARD if e[:3] != (time, kind, observer)]


def changed(time, kind, observer, payload):
    return [(*e[:4], payload) if e[:3] == (time, kind, observer) else e for e in CARD]


CASES = [
    ('RSD-EXP-09e each combination of choices is judged by its own branches', lambda: all(
        evaluated(judge(make_events(c))) == branch(*c) for c in CHOICES)),
    ('RSD-EXP-09e a run that follows its choices passes in each combination', lambda: all(
        failed(make_events(c)) == ('PASS', []) for c in CHOICES)),
    ('RSD-EXP-09e a run without the record of a choice is inconclusive', lambda: failed(
        [e for e in CARD if e[4].get('point') != 'DP2'])[0] == 'INCONCLUSIVE'),
    ('RSD-EXP-09c a RESUME applied after 26:15 fails', lambda: failed(
        [(1580000, *e[1:]) if e[0] == 1565000 and e[2] == 'USV-3' else e for e in CARD])
        == ('FAIL', ['c.resume.USV-3'])),
    ('RSD-EXP-09c a RESUME sent during the outage fails', lambda: failed(
        [(1535000, *e[1:]) if e[0] == 1562500 and e[3] == {'platform_id': 'UAV-8'} else e
         for e in CARD]) == ('FAIL', ['c.sent.UAV-8', 'c.not-earlier.UAV-8'])),
    ('RSD-EXP-09d ten refusals instead of eleven fail', lambda: failed(
        without(1650000, 'SafetyDecision', 'USV-7')) == ('FAIL', ['d.refused.1650000'])),
    ('RSD-EXP-09d an acceptance before 28:00 fails', lambda: failed(
        changed(1675000, 'SafetyDecision', 'USV-7', {'result': 'Accepted'}))
        == ('FAIL', ['d.refused.1675000', 'd.not-earlier'])),
    ('RSD-EXP-09d a refusal of OPP-G2 for another reason fails', lambda: failed(
        changed(1625000, 'GuestOutcome', 'USV-1', {'opportunityId': 'OPP-G2',
                                                   'state': 'Inapplicable'}))
        == ('FAIL', ['d.declined'])),
    ('RSD-EXP-09d OPP-G2 fails if USV-1 does not see USV-4 as Restricted', lambda: failed(
        changed(765000, 'LocalSecurityAssessment', 'USV-1', {'state': 'Trusted'}))
        == ('FAIL', ['d.view'])),
]


def main():
    passed = 0
    for name, test in CASES:
        ok = test()
        passed += ok
        print(f"{'PASS' if ok else 'FAIL'} {name}")
    print(f'test_decision_points: {passed}/{len(CASES)} passed')
    return 0 if passed == len(CASES) else 1


if __name__ == '__main__':
    sys.exit(main())
