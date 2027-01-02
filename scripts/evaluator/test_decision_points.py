#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""The evaluator follows the recorded choice at DP1 to DP4 (RSD-EXP-09, RSD Table 3.11).

The predicates of both branches of every decision point are written in the form of oracle.json and
judged on small logs for the 16 combinations of choices. The logs are made up and hold only the
payload fields that the predicates read (docs/design/run-event-log.md); these predicates are not the
registered ones.
"""
import json
import sys

import predicates

GROUP_B = ('UAV-5', 'UAV-6', 'UAV-7', 'UAV-8', 'USV-3', 'USV-4', 'USV-5')
STEPS = range(1625000, 1680000, 5000)  # Z1 blocks the Return of USV-7 (27:05 to 27:55)
END_MS = 1805000


def chosen(point, command=True):
    return {'eventType': 'OperatorInput', 'select': {'payload': {'point': point}},
            'expected': {'payload': {'choice': 'Command' if command else 'None'}}}


def expect(name, conditions, observer, kind, select, times, mode, expected):
    return {'id': name, 'requirements': [f'RSD-EXP-09{name[0]}'], 'observer': observer,
            'backup': False, 'eventType': kind, 'select': {'payload': select} if select else {},
            'precondition': conditions, 'fromMs': times[0], 'toMs': times[1],
            'networkDependent': False, 'mode': mode, 'expected': {'payload': expected}}


def applied(name, conditions, observer, command, times, result='APPLIED'):
    return expect(name, conditions, observer, 'OperatorOutcome',
                  {'command': command, 'layer': 'Application'}, times, 'Occurs', {'result': result})


def make_predicates():
    """Return the predicates of both branches of the four decision points."""
    task = {'taskId': 'T.UAV-8.2'}
    hold, resume = [chosen('DP1')], [chosen('DP1'), chosen('DP3')]
    support, both = [chosen('DP2')], [chosen('DP4')]
    found = [applied(f'a.hold.{member}', hold, member, 'HOLD', (1385000, 1385000))
             for member in GROUP_B]
    found += [
        expect('a.deferred', hold, 'UAV-8', 'MissionOutcome', task, (1470000, 1564999), 'Holds',
               {'state': 'Deferred'}),
        expect('a.none', [chosen('DP1', False)], 'UAV-8', 'MissionOutcome', task,
               (1470000, 1470000), 'Occurs', {'state': 'Active'}),
        applied('b.host', support, 'UAV-9', 'SUPPORT', (1445000, 1445000)),
        applied('b.guest', support, 'UAV-3', 'SUPPORT', (1445000, 1445000)),
        expect('b.accepted', support, 'UAV-9', 'GuestOutcome', {'opportunityId': 'OPP-G1'},
               (1445000, 1445000), 'Occurs', {'state': 'Accepted'}),
        expect('b.active', support, 'UAV-3', 'GuestOutcome', {'opportunityId': 'OPP-G1'},
               (1445000, 1590000), 'Occurs', {'state': 'Active'}),
        expect('b.ended', support, 'UAV-3', 'GuestOutcome', {'opportunityId': 'OPP-G1'},
               (1590000, END_MS), 'Holds', {'state': 'Ended'}),
        # A predicate needs an event to look at, so the absence of a participation is read from
        # all task outcomes of the guest.
        expect('b.none', [chosen('DP2', False)], 'UAV-3', 'MissionOutcome', {}, (1440000, END_MS),
               'Never', {'taskId': 'T.OPP-G1', 'state': 'Active'})]
    found += [applied(f'c.resume.{member}', resume, member, 'RESUME', (1565000, 1575000))
              for member in GROUP_B]
    found += [
        expect('c.active', resume, 'UAV-8', 'MissionOutcome', task, (1565000, 1575000), 'Occurs',
               {'state': 'Active'}),
        expect('c.none', [chosen('DP1'), chosen('DP3', False)], 'UAV-8', 'MissionOutcome', task,
               (1470000, 1709999), 'Holds', {'state': 'Deferred'}),
        # Without a HOLD there is nothing to resume (RSD-HTL-07d).
        applied('c.void', [chosen('DP1', False), chosen('DP3')], 'UAV-8', 'RESUME',
                (1565000, 1575000), 'VOID'),
        applied('d.abort', both, 'USV-7', 'ABORT', (1625000, 1625000)),
        applied('d.support', both, 'USV-1', 'SUPPORT', (1625000, 1625000)),
        expect('d.aborted', both, 'USV-7', 'MissionOutcome', {'taskId': 'T.USV-7.1'},
               (1625000, END_MS), 'Holds', {'state': 'Aborted'}),
        expect('d.declined', both, 'USV-1', 'GuestOutcome', {'opportunityId': 'OPP-G2'},
               (1625000, 1625000), 'Occurs', {'state': 'Declined', 'reason': 'PermissionDeclined'})]
    view = expect('d.view', both, 'USV-1', 'LocalSecurityAssessment', {}, (1625000, 1625000),
                  'Holds', {'state': 'Restricted'})
    found.append({**view, 'select': {'subject_id': 'USV-4'}})
    found += [expect(f'd.refused.{time}', both, 'USV-7', 'SafetyDecision', {}, (time, time),
                     'Occurs', {'result': 'Refused', 'reason': 'RestrictedZone'}) for time in STEPS]
    found += [
        expect('d.not-earlier', both, 'USV-7', 'SafetyDecision', {}, (STEPS.start, STEPS.stop - 1),
               'Never', {'result': 'Accepted'}),
        expect('d.accepted', both, 'USV-7', 'SafetyDecision', {}, (STEPS.stop, STEPS.stop),
               'Occurs', {'result': 'Accepted'}),
        expect('d.returned', both, 'USV-7', 'MissionOutcome', {'movement': 'Return'},
               (1737623, 1737623), 'Occurs', {'state': 'Returned'}),
        expect('d.none', [chosen('DP4', False)], 'USV-7', 'SafetyDecision', {}, (1710000, 1710000),
               'Occurs', {'result': 'Accepted'}),
        expect('d.no-abort', [chosen('DP4', False)], 'USV-7', 'MissionOutcome',
               {'taskId': 'T.USV-7.1'}, (1625000, END_MS), 'Never', {'state': 'Aborted'})]
    return found


PREDICATES = make_predicates()


def make_events(choices):
    """Return the events (time, type, observer, subject, payload) of a run with these choices."""
    dp1, dp2, dp3, dp4 = choices
    events = [(time, 'OperatorInput', None, None,
               {'point': f'DP{i + 1}', 'choice': 'Command' if choice else 'None'})
              for i, (time, choice) in enumerate(
                  zip((1380000, 1440000, 1530000, 1620000), choices))]

    def add(time, kind, observer, payload, subject=None):
        events.append((time, kind, observer, subject, payload))

    def command(time, observer, name, result='APPLIED'):
        add(time, 'OperatorOutcome', observer,
            {'command': name, 'layer': 'Acceptance', 'result': 'Admitted'})
        add(time, 'OperatorOutcome', observer,
            {'command': name, 'layer': 'Application', 'result': result})

    def task(time, observer, name, state):
        add(time, 'MissionOutcome', observer, {'taskId': name, 'state': state})

    add(765000, 'LocalSecurityAssessment', 'USV-1', {'state': 'Restricted'}, 'USV-4')
    task(0, 'UAV-3', 'T.UAV-3.1', 'Active')
    task(0, 'USV-7', 'T.USV-7.1', 'Active')
    task(1470000, 'UAV-8', 'T.UAV-8.2', 'Deferred' if dp1 else 'Active')
    for member in GROUP_B:
        if dp1:
            command(1385000, member, 'HOLD')
        if dp3:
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
    for sequence, (time, kind, observer, subject, payload) in enumerate(
            sorted([*events, (END_MS, 'PlatformSample', None, None, {})], key=lambda e: e[0])):
        event = {'run_id': 'a' * 96, 'sequence': sequence, 'sim_time': time, 'event_type': kind,
                 'payload': payload}
        lines.append(json.dumps({**event, **({'observer_id': observer} if observer else {}),
                                 **({'subject_id': subject} if subject else {})}))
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
    c = {'c.none'} if dp1 and not dp3 else {'c.void'} if dp3 and not dp1 else set()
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
