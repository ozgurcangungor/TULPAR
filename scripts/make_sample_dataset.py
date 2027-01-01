#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Write a sample replay dataset for the viewer (RSD Section 7.2, gate G2).

The dataset is made up. No simulation ran: the platforms move in straight lines between the
waypoints of the scenario, and the other events are copied from the timelines that RSD Section 3.11
expects of the reference run. It shows that a dataset can be loaded and displayed and is no evidence
about the system. In the manifest, the session label is SAMPLE and the digests of the commit, of the
image and of the inputs are zero.

RSD-IFC-07c leaves the payload of most event types open; their fields here are placeholders.

Usage: scripts/make_sample_dataset.py --scenario FILE --out DIRECTORY
"""
import argparse
import hashlib
import json
import math
from pathlib import Path

from run_identity import file_digest, run_id

END_MS = 1805000
LABEL = 'SAMPLE'
POLICY = 'sample-policy'
ZERO = '0' * 96
# Start of the tasks that wait for a command (RSD Table 3.11); the session set-up of OPP-G1 ends at
# a time chosen here. OPP-G2 is declined, so its task never starts.
COMMANDED_STARTS = {'T.UAV-8.2': '26:05', 'T.OPP-G1': '24:15', 'T.OPP-G2': None}
GUEST_END = '26:15'  # 120 s after the start of OPP-G1
REFUSALS = range(1625000, 1680000, 5000)  # steps at which Z1 blocks the Return of USV-7


def ms(text):
    """Return the logical time of mm:ss or mm:ss.s in milliseconds."""
    minutes, seconds = text.split(':')
    return int(minutes) * 60000 + round(float(seconds) * 1000)


def record(name):
    """Return a made-up RecordId."""
    return hashlib.sha384(f'{LABEL} {name}'.encode()).hexdigest()


def get_track(scenario, platform):
    """Return the movements of a platform as (start in ms, end in ms, from, to), in meters.

    The movements follow the decision points of RSD Section 3.11.6. An arrival is rounded up to the
    whole millisecond (RSD-EVS-01d).
    """
    speed = {entry['kind']: entry['speedMps'] for entry in scenario['motion']}[platform['kind']]
    position = (platform['startM']['xM'], platform['startM']['yM'])
    goals = []
    for task in scenario['tasks']:
        start = COMMANDED_STARTS.get(task['taskId'], '')
        if task['platformId'] == platform['platformId'] and start is not None:
            start = ms(start) if start else task['earliestStartMs']
            goals += [(start, (point['xM'], point['yM'])) for point in task['waypoints']]
    if platform['platformId'] == 'UAV-3':
        goals.append((ms(GUEST_END), goals[0][1]))  # back to its own task (RSD-MSN-11g)
    home = (platform['returnM']['xM'], platform['returnM']['yM'])
    home_start = REFUSALS.stop if platform['platformId'] == 'USV-7' else scenario['planEndMs']
    track = []
    for start, goal in [*sorted(goals), (home_start, home)]:
        start = max(start, track[-1][1] if track else 0)
        end = start + math.ceil(math.dist(position, goal) / speed * 1000)
        if end > start:
            track.append((start, end, position, goal))
        position = goal
    return track


def get_samples(scenario, platform):
    """Yield (time, payload) of the platform for every second (RSD-VIS-04a)."""
    height = {entry['kind']: entry['heightM'] for entry in scenario['motion']}[platform['kind']]
    track = get_track(scenario, platform)
    for time in range(0, END_MS + 1, 1000):
        x, y = platform['startM']['xM'], platform['startM']['yM']
        heading = 0
        for start, end, (x0, y0), (x1, y1) in track:
            if time > start:
                part = min(1.0, (time - start) / (end - start))
                x, y = x0 + part * (x1 - x0), y0 + part * (y1 - y0)
                heading = round(math.degrees(math.atan2(x1 - x0, y1 - y0)) * 1000) % 360000
        yield time, {'xMm': round(x * 1000), 'yMm': round(y * 1000), 'heightMm': height * 1000,
                     'headingMdeg': heading}


def get_assessments(scenario):
    """Yield (time, observer, subject, state, records) (RSD Tables 3.6 to 3.8, S3 and S6)."""
    members = {}
    for platform in scenario['platforms']:
        members.setdefault(platform['groupId'], []).append(platform['platformId'])
    everyone = [platform['platformId'] for platform in scenario['platforms']]
    for observer in everyone:
        for subject in everyone:
            if observer != subject:
                yield 0, observer, subject, 'Trusted', []
    usv4 = [('08:10', 'Watch', ['F.096.a']), ('08:15', 'Restricted', ['F.096.a', 'F.096.b']),
            ('09:15', 'Probation', []), ('09:30', 'Trusted', []), ('09:55', 'Watch', ['F.117.a']),
            ('10:00', 'Restricted', ['F.117.a', 'F.117.b']), ('12:00', 'Probation', []),
            ('12:15', 'Trusted', []), ('12:40', 'Watch', ['F.150.a']),
            ('12:45', 'Restricted', ['F.150.a', 'F.150.b'])]
    for observer in members['B']:
        for time, state, findings in usv4 if observer != 'USV-4' else []:
            yield ms(time), observer, 'USV-4', state, findings
    # Groups A and B learn of the proof after the merge at 17:32.5; 17:40 is chosen here.
    for group, time in (('C', '15:40'), ('A', '17:40'), ('B', '17:40')):
        for observer in members[group]:
            if observer != 'UAV-11':
                yield ms(time), observer, 'UAV-11', 'Quarantined', ['P.UAV-11.186']


def get_changes(scenario):
    """Yield (time, type, identities, payload) of the events that are not decisions."""
    everyone = [platform['platformId'] for platform in scenario['platforms']]
    group = {platform['platformId']: platform['groupId'] for platform in scenario['platforms']}
    for time, state in ((0, 'Available'), (ms('25:02.5'), 'Unavailable'),
                        (ms('26:02.5'), 'Available')):
        for platform in everyone:
            yield time, 'SatcomEvent', {'platform_id': platform}, {'state': state}
    yield from get_connectivity(everyone, group)
    yield from get_guest_records()
    for time, need, budget, used in (('03:10', 'Pending', 3, None), ('21:05', 'Pending', 2, 'OPP-V1'),
                                     ('22:35', 'Pending', 1, 'OPP-V2'),
                                     ('25:05', 'Exhausted', 0, 'OPP-V3')):
        yield (ms(time), 'BacklogUpdate', {'observer_id': 'UAV-4'},
               {'claimId': 'K4.exists', 'need': need, 'budget': budget,
                **({'opportunityId': used} if used else {})})
    commands = [('23:00', '23:05', 'HOLD', 'GROUP B', ['OP-1', 'OP-2'], 'APPLIED'),
                ('24:00', '24:05', 'SUPPORT', 'OPP-G1', ['OP-1'], 'APPLIED'),
                ('25:30', '26:05', 'RESUME', 'GROUP B', ['OP-1', 'OP-2'], 'APPLIED'),
                ('27:00', '27:05', 'ABORT', 'USV-7', ['OP-1', 'OP-2'], 'APPLIED'),
                ('27:10', '27:15', 'HOLD', 'GROUP A', ['OP-1'], 'REJECTED')]
    for entered, reported, command, target, operators, result in commands:
        payload = {'command': command, 'target': target}
        yield ms(entered), 'OperatorInput', {}, {**payload, 'operatorIds': operators}
        yield ms(reported), 'OperatorOutcome', {}, {**payload, 'result': result}
    for time, task, state in (('24:30', 'T.UAV-8.1', 'Completed'), ('24:30', 'T.UAV-8.2', 'Deferred'),
                              ('26:05', 'T.UAV-8.2', 'Active'), ('27:05', 'T.USV-7.1', 'Aborted')):
        yield (ms(time), 'MissionOutcome', {'platform_id': task.split('.')[1]},
               {'taskId': task, 'state': state})
    for platform in scenario['platforms']:
        yield (get_track(scenario, platform)[-1][1], 'MissionOutcome',
               {'platform_id': platform['platformId']}, {'movement': 'Return', 'state': 'Returned'})


def get_connectivity(everyone, group):
    """Yield the physical links and the connectivity classes (RSD Tables 3.9 and 3.10)."""
    bridges = [('UAV-1', 'UAV-5'), ('UAV-2', 'UAV-9'), ('UAV-7', 'UAV-10')]
    pairs = [(a, b) for i, a in enumerate(everyone) for b in everyone[i + 1:]
             if group[a] == group[b] or (a, b) in bridges]
    isolated = (ms('14:02.5'), ms('14:57.5'), [pair for pair in pairs if 'USV-2' in pair])
    separated = (ms('15:02.5'), ms('17:32.5'), bridges[1:])
    changes = [(0, pairs, 'Open')]
    for start, end, closed in (isolated, separated):
        changes += [(start, closed, 'Closed'), (end, closed, 'Open')]
    for time, links, state in changes:
        for platform, peer in links:
            yield (time, 'ConnectivityLog', {'platform_id': platform},
                   {'view': 'Physical', 'peerId': peer, 'state': state})
    for platform in everyone:
        classes = [(0, 'Connected')]
        if platform == 'USV-2':
            classes += [(isolated[0], 'Alone'), (isolated[1], 'Connected')]
        if group[platform] == 'C':
            classes += [(separated[0], 'Partial'), (separated[1], 'Connected')]
        for time, state in classes:
            yield (time, 'ConnectivityLog', {'platform_id': platform},
                   {'view': 'Logical', 'state': state})


def get_guest_records():
    """Yield the states of the guest requests, recorded by host and guest (RSD Table 4.16).

    The host records its decision when it applies the SUPPORT. The guest learns of it from a later
    bundle; that time is chosen here, like the one at which OPP-G1 becomes Active.
    """
    for time, opportunity, guest, observer, state, reason in (
            ('24:05', 'OPP-G1', 'UAV-3', 'UAV-9', 'Accepted', None),
            ('24:05', 'OPP-G1', 'UAV-3', 'UAV-3', 'Proposed', None),
            ('24:10', 'OPP-G1', 'UAV-3', 'UAV-3', 'Accepted', None),
            (COMMANDED_STARTS['T.OPP-G1'], 'OPP-G1', 'UAV-3', 'UAV-3', 'Active', None),
            ('24:20', 'OPP-G1', 'UAV-3', 'UAV-9', 'Active', None),
            (GUEST_END, 'OPP-G1', 'UAV-3', 'UAV-3', 'Ended', 'ParticipationCompleted'),
            ('26:20', 'OPP-G1', 'UAV-3', 'UAV-9', 'Ended', 'ParticipationCompleted'),
            ('27:05', 'OPP-G2', 'USV-4', 'USV-1', 'Declined', 'PermissionDeclined'),
            ('27:05', 'OPP-G2', 'USV-4', 'USV-4', 'Proposed', None),
            ('27:10', 'OPP-G2', 'USV-4', 'USV-4', 'Declined', 'PermissionDeclined')):
        yield (ms(time), 'GuestOutcome', {'platform_id': guest, 'observer_id': observer},
               {'opportunityId': opportunity, 'state': state,
                **({'reason': reason} if reason else {})})


def get_evaluations():
    """Yield (time, claim, window, sum, status, sources) of UAV-4 (RSD Tables 3.4 and 3.12)."""
    yield ms('01:10'), 'K1.exists', 12, 8832, 'Confirmed', ['UAV-2', 'UAV-3', 'USV-1']
    yield ms('03:10'), 'K4.exists', 36, 2944, 'Pending', ['USV-1']
    yield (ms('05:10'), 'K3.exists', 60, -8832, 'Refuted',
           ['UAV-5', 'UAV-6', 'UAV-7', 'USV-3', 'USV-5'])
    yield ms('25:05'), 'K4.exists', 299, 2944, 'Unknown', ['USV-1']


def make_events(scenario, identity):
    """Return the lines of events.jsonl."""
    events = []
    for platform in scenario['platforms']:
        for time, payload in get_samples(scenario, platform):
            events.append((time, 'PlatformSample', {'platform_id': platform['platformId']},
                           payload, None, []))
    for time, observer, subject, state, findings in get_assessments(scenario):
        events.append((time, 'LocalSecurityAssessment',
                       {'observer_id': observer, 'subject_id': subject},
                       {'state': state}, POLICY, [record(name) for name in findings]))
    roots = {platform['platformId']: f"{platform['profileId']}/{platform['buildClass']}"
             for platform in scenario['platforms']}
    for time, claim, window, value, status, sources in get_evaluations():
        events.append((time, 'ObservationEvaluation', {'observer_id': 'UAV-4'},
                       {'claimId': claim, 'window': window, 'sum': value, 'status': status,
                        'roots': sorted(roots[source] for source in sources)},
                       POLICY, []))
    for time in (*REFUSALS, REFUSALS.stop):
        result = ({'result': 'Refused', 'reason': 'RestrictedZone'} if time in REFUSALS else
                  {'result': 'Accepted'})
        events.append((time, 'SafetyDecision', {'platform_id': 'USV-7'},
                       {'requestId': f'Return.USV-7.{time}', **result}, POLICY, []))
    events += [(*change, None, []) for change in get_changes(scenario)]
    events.append((ms('15:05'), 'HistoryCorrection', {'observer_id': 'UAV-4'},
                   {'correctedSequence': None, 'window': 170, 'previousValue': 8832,
                    'correctedValue': 11776}, None, []))
    events.sort(key=lambda event: event[0])  # stable: equal times keep the order from above
    corrected = next(i for i, event in enumerate(events) if event[3].get('claimId') == 'K1.exists')
    lines = []
    for sequence, (time, kind, identities, payload, policy, references) in enumerate(events):
        if kind == 'HistoryCorrection':
            payload = {**payload, 'correctedSequence': corrected}
        event = {'schema_version': 1, 'run_id': identity, 'sequence': sequence, 'sim_time': time,
                 'event_type': kind, **identities}
        if policy:
            event['policy_version'] = policy
        lines.append(json.dumps({**event, 'reason_refs': references, 'payload': payload}) + '\n')
    return ''.join(lines)


def make_manifest(scenario, identity, events):
    """Return the text of manifest.json."""
    origin = scenario['displayOrigin']
    return json.dumps({
        'schemaVersion': 1, 'runId': identity, 'seed': 1, 'runNumber': 1, 'sessionLabel': LABEL,
        'scriptedOperatorInput': True, 'inputManifestDigest': ZERO, 'operatorTraceDigest': ZERO,
        'eventLogDigest': file_digest(events.encode()), 'commit': '0' * 40,
        'dockerImageDigest': 'sha256:' + '0' * 64,
        'versions': [{'name': 'make_sample_dataset.py', 'version': '1'}],
        'lifeCycleResult': 'Completed', 'timeBoundsMs': {'start': 0, 'end': END_MS},
        'coordinates': {'x': 'East', 'y': 'North', 'unit': 'm'},
        'display': {'datum': 'WGS 84', 'originLatitudeDeg': origin['latitudeDeg'],
                    'originLongitudeDeg': origin['longitudeDeg']},
        'streams': [{'component': 'none', 'firstStream': 0, 'streamCount': 0}],
        'hostMeasurements': {'peakMemoryBytes': 1}}, indent=2) + '\n'


def make_dataset(scenario_bytes):
    """Return the text of each file; the manifest is the last one (RSD-VIS-01c)."""
    scenario = json.loads(scenario_bytes)
    identity = run_id(file_digest(scenario_bytes), ZERO, 1, 1, LABEL)
    events = make_events(scenario, identity)
    return {'scenario.json': scenario_bytes.decode(), 'events.jsonl': events,
            'metrics.json': '{}\n', 'test_results.json': '{}\n',
            'manifest.json': make_manifest(scenario, identity, events)}


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n', maxsplit=1)[0])
    parser.add_argument('--scenario', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    options = parser.parse_args()
    options.out.mkdir(parents=True, exist_ok=False)
    for name, text in make_dataset(options.scenario.read_bytes()).items():
        (options.out / name).write_bytes(text.encode())
    print(f'wrote the sample dataset to {options.out}')


if __name__ == '__main__':
    main()
