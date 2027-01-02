#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Write a sample replay dataset for the viewer (RSD Section 7.2, gate G2).

The dataset is made up. No simulation ran: the platforms move in straight lines between the
waypoints of the scenario, and the other events are copied from the timelines that RSD Section 3.11
expects of the reference run. It shows that a dataset can be loaded and displayed and is no evidence
about the system. In the manifest, the session label is SAMPLE and the digests of the commit, of the
image and of the inputs are zero.

The fields of the events are those of docs/design/run-event-log.md.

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
ZERO = '0' * 96
WEIGHT = 2944  # contribution of one report (RSD-FUS-02a)
# Start of the tasks that wait for a command (RSD Table 3.11); the session set-up of OPP-G1 ends at
# a time chosen here. OPP-G2 is declined, so its task never starts.
COMMANDED_STARTS = {'T.UAV-8.2': '26:05', 'T.OPP-G1': '24:15', 'T.OPP-G2': None}
K1_SOURCES = ['UAV-2', 'UAV-3', 'USV-1']  # before the late record of USV-2
# Steps at which UAV-4 admits the late record of USV-2, and the records and the proof against UAV-11
# after the merge at 17:32.5; both are chosen here.
LATE_K1, MERGED = '15:05', '17:40'
GUEST_END = '26:15'  # 120 s after the start of OPP-G1
REFUSALS = range(1625000, 1680000, 5000)  # steps at which Z1 blocks the Return of USV-7
# Commands of RSD Table 3.11: point, CommandId, command, target, operators, recipients, and the
# times of the input, the first send, the application and the expiry. The CommandIds are made up.
GROUP_B = ('UAV-5', 'UAV-6', 'UAV-7', 'UAV-8', 'USV-3', 'USV-4', 'USV-5')
BOTH = ('OP-1', 'OP-2')
COMMANDS = (
    ('DP1', 'OP-1.1', 'HOLD', 'GROUP B', BOTH, GROUP_B, '23:00', '23:00', '23:05', '33:00'),
    ('DP2', 'OP-1.2', 'SUPPORT', 'OPP-G1', ('OP-1',), ('UAV-9', 'UAV-3'), '24:00', '24:00', '24:05',
     '26:00'),
    ('DP3', 'OP-1.3', 'RESUME', 'GROUP B', BOTH, GROUP_B, '25:30', '26:02.5', '26:05', '27:30'),
    ('DP4', 'OP-1.4', 'ABORT', 'USV-7', BOTH, ('USV-7',), '27:00', '27:00', '27:05', '29:00'),
    ('DP4', 'OP-1.5', 'SUPPORT', 'OPP-G2', ('OP-1',), ('USV-1', 'USV-4'), '27:00', '27:00', '27:05',
     '29:00'))
REQUESTS = {entry[3]: entry[1] for entry in COMMANDS if entry[2] == 'SUPPORT'}  # RSD-MSN-08c


def ms(text):
    """Return the logical time of mm:ss or mm:ss.s in milliseconds."""
    minutes, seconds = text.split(':')
    return int(minutes) * 60000 + round(float(seconds) * 1000)


def window_at(text):
    """Return the window that is evaluated at a time, 10 s after its start (RSD Table 3.8)."""
    return ms(text) // 5000 - 2


def record(name):
    """Return a made-up RecordId."""
    return hashlib.sha384(f'{LABEL} {name}'.encode()).hexdigest()


POLICY = record('policy')  # a made-up PolicyId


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
    for group, time in (('C', '15:40'), ('A', MERGED), ('B', MERGED)):
        for observer in members[group]:
            if observer != 'UAV-11':
                yield ms(time), observer, 'UAV-11', 'Quarantined', ['P.UAV-11.186']
    # Experiments S4 and S5: identities outside the roster, in the separate view of UAV-4.
    yield ms('19:35'), 'UAV-4', 'TEST-S4', 'Quarantined', ['P.TEST-S4.233']
    yield ms('21:35'), 'UAV-4', 'TEST-S5', 'Quarantined', ['P.TEST-S5.257']


def get_channel_changes(scenario):
    """Yield (time, observer, payload, records) of UAV-6's channel in group B (RSD Table 3.6, S1)."""
    for platform in scenario['platforms']:
        observer = platform['platformId']
        if platform['groupId'] == 'B' and observer != 'UAV-6':
            for time, state, grade in (('05:10', 'Flagged', 'G2'), ('05:15', 'Limited', 'G2'),
                                       ('06:50', 'Flagged', None), ('07:05', 'Normal', None)):
                window = window_at(time)
                records = [f'{claim} UAV-6 {window}' for claim in ('K2.exists', 'K3.exists')]
                yield (ms(time), observer,
                       {'channelId': 'UAV-6.EO', 'state': state, 'window': window,
                        **({'grade': grade} if grade else {})}, records if grade else [])


def get_initial_states(scenario):
    """Yield (time, type, identities, payload, policy) of the tasks, channels and claims at t = 0."""
    platforms = {platform['platformId']: platform for platform in scenario['platforms']}
    for task in scenario['tasks']:
        name = task['platformId']
        yield (0, 'MissionOutcome', {'platform_id': name, 'observer_id': name},
               {'taskId': task['taskId'], 'state': 'NotStarted'}, None)
    for observer in platforms:
        for subject, platform in platforms.items():
            if subject != observer:
                channel = f"{subject}.{platform['profileId'].split('-')[0]}"
                yield (0, 'ChannelStateChange', {'observer_id': observer, 'subject_id': subject},
                       {'channelId': channel, 'state': 'Normal'}, POLICY)
        for claim in scenario['claims']:
            yield (0, 'ObservationEvaluation', {'observer_id': observer},
                   make_evaluation(platforms, claim['claimId'], None, 'Reported', [], []), POLICY)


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
               {'claimId': 'K4.exists', 'episodeId': 1, 'need': need, 'budget': budget,
                **({'opportunityId': used} if used else {})})
    yield from get_commands()
    for time, task, state, previous, reason, command in (
            ('24:30', 'T.UAV-8.1', 'Completed', 'Active', 'WaypointsCompleted', None),
            ('24:30', 'T.UAV-8.2', 'Deferred', 'NotStarted', 'HoldActive', None),
            ('26:05', 'T.UAV-8.2', 'Active', 'Deferred', 'StartConditionsMet', None),
            ('27:05', 'T.USV-7.1', 'Aborted', 'Active', 'Aborted', 'OP-1.4')):
        platform = task.split('.')[1]
        yield (ms(time), 'MissionOutcome', {'platform_id': platform, 'observer_id': platform},
               {'taskId': task, 'state': state, 'previousState': previous, 'reason': reason,
                **({'commandId': command} if command else {})})
    for platform in scenario['platforms']:
        name = platform['platformId']
        yield (get_track(scenario, platform)[-1][1], 'MissionOutcome',
               {'platform_id': name, 'observer_id': name}, {'movement': 'Return', 'state': 'Returned'})


def get_commands():
    """Yield the inputs of the operators and the results in the three layers (RSD Table 3.11).

    Each recipient accepts a command 1 s after its first send; that time is chosen here. The SATCOM
    outage keeps the RESUME queued until 26:02.5.
    """
    for point, name, command, target, operators, recipients, *times in COMMANDS:
        entered, sent, applied, expires = map(ms, times)
        content = {'commandId': name, 'command': command, 'target': target}
        yield (entered, 'OperatorInput', {},
               {'point': point, 'choice': 'Command', 'scripted': True, **content,
                'operatorIds': list(operators), 'expiresMs': expires,
                **({'holdCommandId': 'OP-1.1'} if command == 'RESUME' else {})})
        queued = [(entered, 'SUP-EP', 'Delivery', 'Queued')] if sent > entered else []
        for recipient in recipients:
            for time, observer, layer, result in (
                    *queued, (sent, 'SUP-EP', 'Delivery', 'Submitted'),
                    (sent + 1000, recipient, 'Acceptance', 'Admitted'),
                    (applied, recipient, 'Application', 'APPLIED')):
                yield (time, 'OperatorOutcome', {'platform_id': recipient, 'observer_id': observer},
                       {**content, 'layer': layer, 'result': result})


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
               {'requestId': REQUESTS[opportunity], 'opportunityId': opportunity, 'state': state,
                **({'reason': reason} if reason else {})})


def get_evaluations():
    """Yield (time, claim, window, status, sources for, sources against) of UAV-4.

    The values are those of RSD Tables 3.4 and 3.12. Each source is the only one of its root. The
    late records change the current result at the times of their corrections.
    """
    for time, claim, status, positive, negative in (
            ('01:10', 'K1.exists', 'Confirmed', K1_SOURCES, []),
            ('03:10', 'K4.exists', 'Reported', ['USV-1'], []),
            ('04:10', 'K5.exists', 'Corroborated', ['UAV-9', 'UAV-11'], []),
            ('05:10', 'K3.exists', 'Refuted', ['UAV-6'], ['UAV-5', 'UAV-7', 'USV-3', 'USV-5']),
            (LATE_K1, 'K1.exists', 'Confirmed', [*K1_SOURCES, 'USV-2'], []),
            (MERGED, 'K5.exists', 'Unknown', ['UAV-9'], []),
            (MERGED, 'K7.exists', 'Corroborated', ['UAV-12', 'USV-6'], []),
            ('25:05', 'K4.exists', 'Unknown', ['USV-1'], [])):
        yield ms(time), claim, window_at(time), status, positive, negative


def make_evaluation(platforms, claim, window, status, positive, negative):
    """Return the payload of an ObservationEvaluation with its sums and counts (RSD-FUS-05a)."""
    def modalities(sources):
        return {platforms[source]['profileId'].split('-')[0] for source in sources}

    roots = [{'root': f"{platforms[source]['profileId']}/{platforms[source]['buildClass']}",
              'modality': platforms[source]['profileId'].split('-')[0], 'contribution': contribution,
              'recordIds': [record(f'{claim} {source}')]}
             for sources, contribution in ((positive, WEIGHT), (negative, -WEIGHT))
             for source in sources]
    return {'claimId': claim, **({} if window is None else {'window': window}), 'status': status,
            'sum': WEIGHT * (len(positive) - len(negative)), 'positiveSum': WEIGHT * len(positive),
            'negativeSum': -WEIGHT * len(negative), 'positiveRoots': len(positive),
            'negativeRoots': len(negative), 'positiveModalities': len(modalities(positive)),
            'negativeModalities': len(modalities(negative)),
            'roots': sorted(roots, key=lambda root: root['root'])}


def get_corrections(platforms):
    """Yield (time, type, identities, payload, policy, references) of the late records of UAV-4.

    K1 changes when the record of USV-2 arrives and K7 after the merge; K5 loses the records of
    UAV-11 through the proof against it (RSD Table 3.12). One window is shown for each.
    """
    for time, claim, window, before, after, reasons in (
            (LATE_K1, 'K1.exists', 170, ('Confirmed', K1_SOURCES, []),
             ('Confirmed', [*K1_SOURCES, 'USV-2'], []), ['K1.exists USV-2']),
            (MERGED, 'K5.exists', 48, ('Corroborated', ['UAV-9', 'UAV-11'], []),
             ('Unknown', ['UAV-9'], []), ['P.UAV-11.186']),
            (MERGED, 'K7.exists', 192, ('Reported', [], []),
             ('Corroborated', ['UAV-12', 'USV-6'], []), ['K7.exists UAV-12', 'K7.exists USV-6'])):
        previous = make_evaluation(platforms, claim, window, *before)
        corrected = make_evaluation(platforms, claim, window, *after)
        references = [record(name) for name in reasons]
        for field, value in corrected.items():
            if value != previous[field]:
                yield (ms(time), 'HistoryCorrection', {'observer_id': 'UAV-4'},
                       {'correctedSequence': claim, 'window': window, 'field': field,
                        'previousValue': previous[field], 'correctedValue': value}, None, references)


def make_events(scenario, identity):
    """Return the lines of events.jsonl."""
    platforms = {platform['platformId']: platform for platform in scenario['platforms']}
    events = []
    for platform in scenario['platforms']:
        for time, payload in get_samples(scenario, platform):
            events.append((time, 'PlatformSample', {'platform_id': platform['platformId']},
                           payload, None, []))
    for time, observer, subject, state, findings in get_assessments(scenario):
        events.append((time, 'LocalSecurityAssessment',
                       {'observer_id': observer, 'subject_id': subject},
                       {'state': state, **({} if subject in platforms else {'view': 'TestSubject'})},
                       POLICY, [record(name) for name in findings]))
    for time, observer, payload, records in get_channel_changes(scenario):
        events.append((time, 'ChannelStateChange', {'observer_id': observer, 'subject_id': 'UAV-6'},
                       payload, POLICY, [record(name) for name in records]))
    events += [(*state, []) for state in get_initial_states(scenario)]
    for time, *evaluation in get_evaluations():
        payload = make_evaluation(platforms, *evaluation)
        events.append((time, 'ObservationEvaluation', {'observer_id': 'UAV-4'}, payload, POLICY,
                       [name for root in payload['roots'] for name in root['recordIds']]))
    for time in (*REFUSALS, REFUSALS.stop):
        result = ({'result': 'Refused', 'reason': 'RestrictedZone'} if time in REFUSALS else
                  {'result': 'Accepted'})
        events.append((time, 'SafetyDecision', {'platform_id': 'USV-7', 'observer_id': 'USV-7'},
                       {'requestId': f'Return.USV-7.{time}', **result}, POLICY, []))
    events += [(*change, None, []) for change in get_changes(scenario)]
    events += get_corrections(platforms)
    events.sort(key=lambda event: event[0])  # stable: equal times keep the order from above
    lines = []
    results = {}  # window and sequence number of the results of each claim at UAV-4
    for sequence, (time, kind, identities, payload, policy, references) in enumerate(events):
        if kind == 'ObservationEvaluation' and identities['observer_id'] == 'UAV-4':
            results.setdefault(payload['claimId'], []).append((payload.get('window', -1), sequence))
        if kind == 'HistoryCorrection':  # of the last result that was in force in the window
            payload = {**payload, 'correctedSequence': max(
                result for result in results[payload['correctedSequence']]
                if result[0] <= payload['window'])[1]}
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
