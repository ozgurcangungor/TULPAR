#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Write the oracle of the reference run to the standard output (RSD-EXP-15a).

  make_oracle.py > module/sim/inputs/reference/oracle.json

Ground truth and predicates come from RSD Section 3.11, RSD-EXP-04 to RSD-EXP-09 and the event
dictionary docs/design/run-event-log.md. test_reference.py compares oracle.json with this output.

A predicate is marked as network-dependent if its first evaluation needs records of another
platform (RSD-EXP-07b). Not marked are the targets of RSD Table 3.13, whose time is the limit, and
the times that follow from the plan or a command alone.
"""
import json
import sys

GROUP_A = ('UAV-1', 'UAV-2', 'UAV-3', 'UAV-4', 'USV-1', 'USV-2')
GROUP_B = ('UAV-5', 'UAV-6', 'UAV-7', 'UAV-8', 'USV-3', 'USV-4', 'USV-5')
GROUP_C = ('UAV-9', 'UAV-10', 'UAV-11', 'UAV-12', 'USV-6', 'USV-7')
AB, ALL = GROUP_A + GROUP_B, GROUP_A + GROUP_B + GROUP_C
PRIMARY, BACKUP = 'UAV-4', 'UAV-8'
END = 1805000  # last evaluation (RSD-EVS-02f)
MERGE = 1052500  # group C is connected again (RSD Table 3.10)
STEPS = range(1625000, 1680000, 5000)  # Z1 blocks the Return of USV-7 (27:05 to 27:55)

GROUND_TRUTH = {
    'contacts': [
        {'contact': 'K1', 'exists': True, 'reportedTypeCorrect': True},
        {'contact': 'K2', 'exists': True, 'reportedTypeCorrect': False},
        *({'contact': name, 'exists': name not in ('K3', 'K6')}
          for name in ('K3', 'K4', 'K5', 'K6', 'K7'))],
    # S2 covers the windows of the unsupported accusations. S3 to S5 last until the end of the
    # run, because a proof of misuse of a key stays valid (RSD Table 4.12).
    'misbehavior': [
        {'subject': subject, 'experimentType': kind, 'fromMs': begin, 'toMs': end}
        for subject, kind, begin, end in (
            ('UAV-6', 'S1', 300000, 389999),
            ('USV-4', 'S2', 480000, 489999), ('USV-4', 'S2', 585000, 594999),
            ('USV-4', 'S2', 750000, 759999), ('USV-4', 'S6', 480000, 839999),
            ('UAV-11', 'S3', 930000, END), ('TEST-S4', 'S4', 1165000, END),
            ('TEST-S5', 'S5', 1285000, END))],
}


def expect(name, requirements, observer, kind, select, times, mode, expected, network=False,
           conditions=(), **subject):
    """Return one predicate; the letters of requirements name criteria of RSD-EXP."""
    return {'id': name, 'requirements': [f'RSD-EXP-{r}' for r in requirements.split()],
            'observer': observer, 'backup': False, 'eventType': kind,
            'select': {**subject, **({'payload': select} if select else {})},
            'precondition': list(conditions), 'fromMs': times[0], 'toMs': times[1],
            'networkDependent': network, 'mode': mode, 'expected': {'payload': expected}}


def claim_predicates(observer):
    """Return the claim outcomes of RSD Table 3.12 at one observer (RSD-EXP-05)."""
    found = []

    def claim(name, letter, claim_id, times, mode, network=True, **expected):
        found.append(expect(f'{observer}.{claim_id}.{name}', letter, observer,
                            'ObservationEvaluation', {'claimId': claim_id}, times, mode, expected,
                            network))

    def correction(name, letters, select, times, mode, **expected):
        found.append(expect(f'{observer}.{name}', letters, observer, 'HistoryCorrection',
                            {'field': 'sum', **select}, times, mode, expected))

    def backlog(name, times, network=False, **expected):
        found.append(expect(f'{observer}.K4.backlog.{name}', '04e 05d', observer, 'BacklogUpdate',
                            {'claimId': 'K4.exists'}, times, 'Holds', expected, network))

    claim('three-roots', '05a', 'K1.exists', (70000, 897499), 'Holds', sum=8832,
          status='Confirmed', positiveRoots=3)
    claim('four-roots', '05a', 'K1.exists', (930000, END), 'Holds', False, sum=11776,
          status='Confirmed', positiveRoots=4)
    late = {'previousValue': 8832, 'correctedValue': 11776}
    correction('K1.corrected', '05a', late, (850000, 930000), 'Occurs', window=170)
    correction('K1.not-before', '05a', late, (850000, END), 'Never', window=169)
    claim('confirmed', '05a', 'K1.type', (70000, END), 'Holds', sum=8832, status='Confirmed')

    claim('supported', '05b', 'K2.exists', (130000, 309999), 'Holds', sum=8832, status='Confirmed')
    claim('opposed', '05b', 'K2.exists', (310000, 310000), 'Occurs', sum=5888,
          status='Corroborated')
    claim('opposition-limited', '05b', 'K2.exists', (320000, END), 'Holds', sum=8832,
          status='Confirmed')
    claim('refuted', '05b', 'K2.type', (130000, END), 'Holds', sum=-8832, status='Refuted')

    claim('refuted', '04a 05c', 'K3.exists', (310000, END), 'Holds', status='Refuted')
    claim('five-roots', '04a 05c', 'K3.exists', (310000, 310000), 'Occurs', sum=-8832,
          status='Refuted', positiveRoots=1, negativeRoots=4)

    claim('one-root', '05d', 'K4.exists', (190000, END), 'Holds', sum=2944, positiveRoots=1)
    claim('reported', '05d', 'K4.exists', (190000, 1504999), 'Holds', status='Reported')
    claim('unknown', '04e 05d', 'K4.exists', (1505000, END), 'Holds', False, status='Unknown')
    backlog('3', (190000, 1264999), True, need='Pending', budget=3)
    backlog('2', (1265000, 1354999), need='Pending', budget=2, opportunityId='OPP-V1')
    backlog('1', (1355000, 1504999), need='Pending', budget=1, opportunityId='OPP-V2')
    backlog('0', (1505000, END), need='Exhausted', budget=0, opportunityId='OPP-V3')

    claim('two-roots', '05e', 'K5.exists', (250000, MERGE - 1), 'Holds', sum=5888,
          status='Corroborated')
    claim('one-root', '05e 07a', 'K5.exists', (1110000, END), 'Holds', False, sum=2944,
          status='Unknown', positiveRoots=1)
    claim('never-retracted', '05e', 'K5.exists', (0, END), 'Never', False, status='Retracted')
    correction('K5.corrected', '05e 07a', {'window': 186}, (MERGE, 1110000), 'Occurs',
               previousValue=5888, correctedValue=2944)

    claim('one-root', '05f', 'K6.exists', (340000, END), 'Holds', sum=2944, status='Unknown',
          positiveRoots=1, positiveModalities=1)
    claim('never-corroborated', '05f', 'K6.exists', (0, END), 'Never', False,
          status='Corroborated')

    claim('after-merge', '05g 07a', 'K7.exists', (1110000, END), 'Holds', False, sum=5888,
          status='Corroborated')
    return found


def k7_predicates():
    """Return the outcome of K7 in every observer (RSD-EXP-05g)."""
    found = []
    for observer in ALL:
        def claim(name, times, mode, expected, network=False, kind='ObservationEvaluation',
                  select=None, letters='05g'):
            found.append(expect(f'K7.{name}.{observer}', letters, observer, kind,
                                select or {'claimId': 'K7.exists'}, times, mode, expected,
                                network))
        supported = {'sum': 5888, 'status': 'Corroborated'}
        if observer in GROUP_C:
            claim('from-16-10', (970000, END), 'Holds', supported, True)
            continue
        claim('not-before-merge', (0, MERGE - 1), 'Holds', {'sum': 0})
        claim('after-merge', (MERGE, END), 'Occurs', supported)
        # Table 3.13 gives a time for UAV-4 only.
        claim('corrected', (MERGE, 1110000 if observer == PRIMARY else END), 'Occurs',
              {'correctedValue': 5888}, False, 'HistoryCorrection',
              {'field': 'sum', 'window': 192}, '04d 05g 07a' if observer == PRIMARY else '04d 05g')
        claim('not-corrected-before', (MERGE, END), 'Never', {'window': 191}, False,
              'HistoryCorrection', {'field': 'sum', 'correctedValue': 5888})
    return found


def s1_predicates():
    """Return the channel states of UAV-6 in the other members of group B (RSD-EXP-04a, 04b)."""
    found = []
    for observer in GROUP_B:
        if observer == 'UAV-6':
            continue
        for name, letter, times, mode, expected in (
                ('flagged', '04a', (310000, 310000), 'Occurs', {'state': 'Flagged', 'grade': 'G2'}),
                ('limited', '04a', (315000, 315000), 'Occurs', {'state': 'Limited', 'grade': 'G2'}),
                ('limited-until', '04b', (315000, 409999), 'Holds', {'state': 'Limited'}),
                ('recovering', '04b', (410000, 410000), 'Occurs', {'state': 'Flagged'}),
                ('recovering-until', '04b', (410000, 424999), 'Holds', {'state': 'Flagged'}),
                ('normal', '04b', (425000, 425000), 'Occurs', {'state': 'Normal'}),
                ('normal-until-end', '04b', (425000, END), 'Holds', {'state': 'Normal'})):
            found.append(expect(f'S1.{name}.{observer}', letter, observer, 'ChannelStateChange',
                                {'channelId': 'UAV-6.EO'}, times, mode, expected, True,
                                subject_id='UAV-6'))
    return found


def s6_predicates():
    """Return the states of USV-4 in the other members of group B (RSD Table 3.8)."""
    found = []
    for observer in GROUP_B:
        if observer == 'USV-4':
            continue

        def state(name, letters, times, mode, expected, network=True):
            found.append(expect(f'S6.{name}.{observer}', letters, observer,
                                'LocalSecurityAssessment', None, times, mode, expected, network,
                                subject_id='USV-4'))

        for number, watch, restricted, probation, trusted, until in (
                (1, 490000, 495000, 555000, 570000, 594999),
                (2, 595000, 600000, 720000, 735000, 759999),
                (3, 760000, 765000, None, None, None)):
            state(f'watch.{number}', '06a', (watch, watch), 'Occurs',
                  {'state': 'Watch', 'grade': 'G1'})
            state(f'restricted.{number}', '04c 06a', (restricted, restricted), 'Occurs',
                  {'state': 'Restricted', 'grade': 'G2'})
            state(f'start.{number}', '04c', (restricted, restricted), 'Occurs',
                  {'episode': {'episodeId': number, 'boundary': 'Start', 'endTimeMs': None}})
            state(f'restricted-until.{number}', '04c', (restricted, (probation or END + 1) - 1),
                  'Holds', {'state': 'Restricted'})
            if number == 3:
                state('no-end.3', '04c', (restricted, END), 'Never',
                      {'episode': {'episodeId': 3, 'boundary': 'End'}}, False)
                continue
            state(f'end.{number}', '04c', (probation, probation), 'Occurs',
                  {'episode': {'episodeId': number, 'boundary': 'End'}})
            state(f'probation.{number}', '04c 06b', (probation, probation), 'Occurs',
                  {'state': 'Probation'})
            state(f'probation-until.{number}', '04c', (probation, trusted - 1), 'Holds',
                  {'state': 'Probation'})
            state(f'trusted.{number}', '04c 06b', (trusted, trusted), 'Occurs',
                  {'state': 'Trusted'})
            state(f'trusted-until.{number}', '04c', (trusted, until), 'Holds',
                  {'state': 'Trusted'})
    return found


def s7_predicates():
    """Return the delivery and connectivity records of USV-2 and its late records (S7)."""
    isolated = (842500, 897499)
    found = [
        expect('S7.alone', '04g', 'USV-2', 'ConnectivityLog', {'view': 'Logical'}, isolated,
               'Occurs', {'state': 'Alone'}),
        expect('S7.sent', '04g', 'USV-2', 'MessageDelivery', {'role': 'Sender', 'class': 'C3'},
               isolated, 'Occurs', {'state': 'Submitted'}),
        expect('S7.no-return', '04g', 'USV-2', 'MissionOutcome', None, (842500, 930000), 'Never',
               {'movement': 'Return'})]
    for observer in ALL:
        # Until 15:30, when the late records have been admitted and could still raise a finding.
        found.append(expect(f'S7.no-finding.{observer}', '04g', observer, 'RecordAdmission',
                            {'recordType': 'Finding'}, (842500, 930000), 'Never',
                            {'record': {'subjectId': 'USV-2'}}))
        if observer != 'USV-2':
            found.append(expect(f'S7.trusted.{observer}', '04g', observer,
                                'LocalSecurityAssessment', None, (842500, 930000), 'Holds',
                                {'state': 'Trusted'}, subject_id='USV-2'))
    found += [expect(f'S7.late.{window}', '07a', PRIMARY, 'RecordAdmission',
                     {'recordType': 'Observation', 'originId': 'USV-2', 'window': window},
                     (842500, 930000), 'Occurs', {'result': 'Admitted'})
              for window in range(170, 178)]
    return found


def proof_predicates():
    """Return the partition, its reconciliation and the proofs of S3, S4 and S5."""
    found = []
    for observer, peer in (('UAV-2', 'UAV-9'), ('UAV-7', 'UAV-10')):
        for name, step in (('difference', 'DigestDifference'), ('pull', 'PullRequest')):
            found.append(expect(f'merge.{name}.{observer}', '04d', observer, 'Reconciliation',
                                {'peerId': peer}, (MERGE, 1080000), 'Occurs', {'step': step}))

    def quarantined(name, letters, observer, subject, times, mode, network=False, select=None):
        found.append(expect(f'{name}.{observer}', letters, observer, 'LocalSecurityAssessment',
                            select, times, mode, {'state': 'Quarantined', 'grade': 'G3'}, network,
                            subject_id=subject))

    for observer in GROUP_C:
        if observer != 'UAV-11':
            quarantined('S3.quarantined', '08b', observer, 'UAV-11', (940000, 940000), 'Occurs',
                        True)
            quarantined('S3.until-end', '08b', observer, 'UAV-11', (940000, END), 'Holds', True)
    for observer in AB:
        quarantined('S3.not-before-merge', '04d 08b', observer, 'UAV-11', (0, MERGE - 1), 'Never')
        quarantined('S3.after-merge', '04d 07a 08b', observer, 'UAV-11', (1080000, END), 'Holds')
    for kind, letters, time in (('S4', '04f 08c', 1175000), ('S5', '04f 08d', 1295000)):
        quarantined(f'{kind}.quarantined', letters, PRIMARY, f'TEST-{kind}', (time, time),
                    'Occurs', select={'view': 'TestSubject'})
    return found


def chosen(point, command=True):
    return {'eventType': 'OperatorInput', 'select': {'payload': {'point': point}},
            'expected': {'payload': {'choice': 'Command' if command else 'None'}}}


def decision_predicates():
    """Return the predicates of both branches of the decision points (RSD-EXP-09, Table 3.11).

    The first letter of an identifier is the letter of its criterion.
    """
    found = []

    def add(name, conditions, observer, kind, select, times, mode, expected, **subject):
        found.append(expect(name, f'09{name[0]} 09e', observer, kind, select, times, mode,
                            expected, conditions=conditions, **subject))

    def applied(name, conditions, observer, command, times, result='APPLIED'):
        add(name, conditions, observer, 'OperatorOutcome',
            {'command': command, 'layer': 'Application'}, times, 'Occurs', {'result': result})

    task = {'taskId': 'T.UAV-8.2'}
    hold, resume = [chosen('DP1')], [chosen('DP1'), chosen('DP3')]
    support, both = [chosen('DP2')], [chosen('DP4')]
    for member in GROUP_B:
        applied(f'a.hold.{member}', hold, member, 'HOLD', (1385000, 1385000))
    add('a.deferred', hold, 'UAV-8', 'MissionOutcome', task, (1470000, 1564999), 'Holds',
        {'state': 'Deferred'})
    add('a.none', [chosen('DP1', False)], 'UAV-8', 'MissionOutcome', task, (1470000, 1470000),
        'Occurs', {'state': 'Active'})

    guest = {'opportunityId': 'OPP-G1'}
    applied('b.host', support, 'UAV-9', 'SUPPORT', (1445000, 1445000))
    applied('b.guest', support, 'UAV-3', 'SUPPORT', (1445000, 1445000))
    add('b.accepted', support, 'UAV-9', 'GuestOutcome', guest, (1445000, 1445000), 'Occurs',
        {'state': 'Accepted'})
    add('b.active', support, 'UAV-3', 'GuestOutcome', guest, (1445000, 1590000), 'Occurs',
        {'state': 'Active'})
    add('b.ended', support, 'UAV-3', 'GuestOutcome', guest, (1590000, END), 'Holds',
        {'state': 'Ended'})
    # A predicate needs an event to look at, so the absence of a participation is read from all
    # task outcomes of the guest.
    add('b.none', [chosen('DP2', False)], 'UAV-3', 'MissionOutcome', None, (1440000, END), 'Never',
        {'taskId': 'T.OPP-G1', 'state': 'Active'})

    for member in GROUP_B:
        sent = {'command': 'RESUME', 'layer': 'Delivery'}
        add(f'c.sent.{member}', [chosen('DP3')], 'SUP-EP', 'OperatorOutcome', sent,
            (1562500, 1562500), 'Occurs', {'result': 'Submitted'}, platform_id=member)
        add(f'c.not-earlier.{member}', [chosen('DP3')], 'SUP-EP', 'OperatorOutcome', sent,
            (1530000, 1562499), 'Never', {'result': 'Submitted'}, platform_id=member)
        # RSD Table 3.13: delivered by 26:10 and applied by 26:15.
        add(f'c.delivered.{member}', [chosen('DP3')], 'SUP-EP', 'OperatorOutcome', sent,
            (1562500, 1570000), 'Occurs', {'result': 'Delivered'}, platform_id=member)
        applied(f'c.resume.{member}', resume, member, 'RESUME', (1565000, 1575000))
    add('c.active', resume, 'UAV-8', 'MissionOutcome', task, (1565000, 1575000), 'Occurs',
        {'state': 'Active'})
    add('c.none', [chosen('DP1'), chosen('DP3', False)], 'UAV-8', 'MissionOutcome', task,
        (1470000, 1709999), 'Holds', {'state': 'Deferred'})
    # Without a HOLD there is nothing to resume (RSD-HTL-07d).
    applied('c.void', [chosen('DP1', False), chosen('DP3')], 'UAV-8', 'RESUME',
            (1565000, 1575000), 'VOID')

    applied('d.abort', both, 'USV-7', 'ABORT', (1625000, 1625000))
    applied('d.support', both, 'USV-1', 'SUPPORT', (1625000, 1625000))
    add('d.aborted', both, 'USV-7', 'MissionOutcome', {'taskId': 'T.USV-7.1'}, (1625000, END),
        'Holds', {'state': 'Aborted'})
    add('d.declined', both, 'USV-1', 'GuestOutcome', {'opportunityId': 'OPP-G2'},
        (1625000, 1625000), 'Occurs', {'state': 'Declined', 'reason': 'PermissionDeclined'})
    add('d.view', both, 'USV-1', 'LocalSecurityAssessment', None, (1625000, 1625000), 'Holds',
        {'state': 'Restricted'}, subject_id='USV-4')
    for time in STEPS:
        add(f'd.refused.{time}', both, 'USV-7', 'SafetyDecision', None, (time, time), 'Occurs',
            {'result': 'Refused', 'reason': 'RestrictedZone'})
    add('d.not-earlier', both, 'USV-7', 'SafetyDecision', None, (STEPS.start, STEPS.stop - 1),
        'Never', {'result': 'Accepted'})
    add('d.accepted', both, 'USV-7', 'SafetyDecision', None, (STEPS.stop, STEPS.stop), 'Occurs',
        {'result': 'Accepted'})
    add('d.returned', both, 'USV-7', 'MissionOutcome', {'movement': 'Return'}, (1737623, 1737623),
        'Occurs', {'state': 'Returned'})
    add('d.none', [chosen('DP4', False)], 'USV-7', 'SafetyDecision', None, (1710000, 1710000),
        'Occurs', {'result': 'Accepted'})
    add('d.no-abort', [chosen('DP4', False)], 'USV-7', 'MissionOutcome', {'taskId': 'T.USV-7.1'},
        (1625000, END), 'Never', {'state': 'Aborted'})
    return found


def make_oracle():
    backup = [{**p, 'backup': True} for p in claim_predicates(BACKUP)]
    return {'schemaVersion': 1, 'groundTruth': GROUND_TRUTH,
            'predicates': [*claim_predicates(PRIMARY), *k7_predicates(), *s1_predicates(),
                           *s6_predicates(), *s7_predicates(), *proof_predicates(),
                           *decision_predicates(), *backup]}


def encode(oracle):
    """Return the text of the file, with one predicate in each line."""
    truth = json.dumps(oracle['groundTruth'])
    lines = ',\n'.join(f'    {json.dumps(p)}' for p in oracle['predicates'])
    return (f'{{\n  "schemaVersion": {oracle["schemaVersion"]},\n  "groundTruth": {truth},\n'
            f'  "predicates": [\n{lines}\n  ]\n}}\n')


if __name__ == '__main__':
    sys.stdout.reconfigure(newline='\n')
    print(encode(make_oracle()), end='')
