#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of the sample dataset against the schemas of the producer (RSD-VIS-02a)."""
import json
import sys
from pathlib import Path

import check_demonstration as cd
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


def test_links_are_those_of_rsd_tables_3_9_and_3_10():
    counts = []
    for time in (0, 870000, 960000, 1805000):
        links = {(e['platform_id'], e['payload']['peerId']): e['payload']['state'] for e in EVENTS
                 if e['event_type'] == 'ConnectivityLog' and e['payload']['view'] == 'Physical' and
                 e['sim_time'] <= time}
        counts.append(list(links.values()).count('Open'))
    return counts == [54, 49, 52, 54]


def test_RSD_FUS_05a_sums_and_counts_are_those_of_rsd_table_3_12():
    names = ('status', 'sum', 'positiveRoots', 'negativeRoots', 'positiveModalities',
             'negativeModalities')
    found = [e['payload'] for e in EVENTS
             if e['event_type'] == 'ObservationEvaluation' and e['sim_time']]
    return ([(p['claimId'], *(p[name] for name in names)) for p in found] ==
            [('K1.exists', 'Confirmed', 8832, 3, 0, 3, 0), ('K4.exists', 'Reported', 2944, 1, 0, 1, 0),
             ('K5.exists', 'Corroborated', 5888, 2, 0, 2, 0), ('K3.exists', 'Refuted', -8832, 1, 4, 1, 3),
             ('K1.exists', 'Confirmed', 11776, 4, 0, 3, 0), ('K5.exists', 'Unknown', 2944, 1, 0, 1, 0),
             ('K7.exists', 'Corroborated', 5888, 2, 0, 2, 0),
             ('K4.exists', 'Unknown', 2944, 1, 0, 1, 0)] and
            all(p['sum'] == p['positiveSum'] + p['negativeSum'] ==
                sum(root['contribution'] for root in p['roots']) and
                len({root['root'] for root in p['roots']}) == len(p['roots']) for p in found))


def test_RSD_VIS_04b_every_initial_state_is_written_once():
    counts, keys = {}, []
    for event in EVENTS:
        if event['sim_time'] == 0 and event['event_type'] != 'PlatformSample':
            kind, p = event['event_type'], event['payload']
            counts[kind] = counts.get(kind, 0) + 1
            keys.append((kind, event.get('platform_id'), event.get('observer_id'),
                         event.get('subject_id'), p.get('view'), p.get('peerId'), p.get('claimId'),
                         p.get('taskId')))
            if 'window' in p:
                return False
    links = counts.pop('ConnectivityLog') - 19
    return (len(set(keys)) == len(keys) and links > 0 and
            counts == {'SatcomEvent': 19, 'MissionOutcome': 22, 'LocalSecurityAssessment': 19 * 18,
                       'ChannelStateChange': 19 * 18, 'ObservationEvaluation': 19 * 10})


def test_RSD_EVS_10d_corrections_are_those_of_rsd_table_3_12():
    found = {}
    for event in EVENTS:
        if event['event_type'] == 'HistoryCorrection':
            p, of = event['payload'], EVENTS[event['payload']['correctedSequence']]
            if (of['event_type'], of['observer_id']) != ('ObservationEvaluation', 'UAV-4'):
                return False
            if of['payload'][p['field']] != p['previousValue']:
                return False
            found.setdefault((of['payload']['claimId'], of['sim_time'], p['window']), {})[
                p['field']] = p['correctedValue']
    k1, k7 = found.pop(('K1.exists', 70000, 170)), found.pop(('K7.exists', 0, 192))
    k5 = found.pop(('K5.exists', 250000, 48))
    return (not found and len(k1.pop('roots')) == 4 and len(k7.pop('roots')) == 2 and
            len(k5.pop('roots')) == 1 and
            k5 == {'status': 'Unknown', 'sum': 2944, 'positiveSum': 2944, 'positiveRoots': 1,
                   'positiveModalities': 1} and
            k1 == {'sum': 11776, 'positiveSum': 11776, 'positiveRoots': 4} and
            k7 == {'status': 'Corroborated', 'sum': 5888, 'positiveSum': 5888, 'positiveRoots': 2,
                   'positiveModalities': 2})


def test_RSD_EXP_04b_the_channel_of_uav6_recovers_through_flagged():
    found = {}
    for e in EVENTS:
        if e['event_type'] == 'ChannelStateChange' and e['sim_time']:
            found.setdefault(e['observer_id'], []).append(
                (e['sim_time'], e['payload']['channelId'], e['payload']['window'],
                 e['payload']['state']))
    steps = [(310000, 'UAV-6.EO', 60, 'Flagged'), (315000, 'UAV-6.EO', 61, 'Limited'),
             (410000, 'UAV-6.EO', 80, 'Flagged'), (425000, 'UAV-6.EO', 83, 'Normal')]
    return found == dict.fromkeys(('UAV-5', 'UAV-7', 'UAV-8', 'USV-3', 'USV-4', 'USV-5'), steps)


def test_RSD_KEY_09c_test_identities_stand_only_in_the_separate_view():
    found = [(e['sim_time'], e['observer_id'], e['subject_id'], e['payload']['state'])
             for e in EVENTS if e['payload'].get('view') == 'TestSubject']
    return (found == [(1175000, 'UAV-4', 'TEST-S4', 'Quarantined'),
                      (1295000, 'UAV-4', 'TEST-S5', 'Quarantined')] and
            sum(e.get('subject_id', '').startswith('TEST-') for e in EVENTS) == 2)


def test_RSD_EXP_20a_only_the_replay_check_results_are_missing():
    missing = {item: parts for item, parts in cd.check(json.loads(cd.CHECKLIST.read_bytes()),
                                                       EVENTS, set(FILES)) if parts}
    return missing == {'Observer switch and replay checks': [
        'the results of the replay checks R-01 to R-08 (no event is defined yet)']}


def test_commands_have_the_three_layers_of_rsd_table_3_11():
    found = {}
    for event in EVENTS:
        if event['event_type'] == 'OperatorOutcome':
            p = event['payload']
            found.setdefault((p['commandId'], event['platform_id']), []).append(
                (event['sim_time'], event['observer_id'], p['layer'], p['result']))
    numbers = [sum(command == f'OP-1.{i}' for command, _ in found) for i in range(1, 6)]
    return (numbers == [7, 2, 7, 1, 2] and  # a HOLD has seven result rows (RSD-HTL-02c)
            all([row[2] for row in rows if row[3] != 'Queued'] ==
                ['Delivery', 'Acceptance', 'Application'] and rows[-1][1] == platform
                for (_, platform), rows in found.items()) and
            found['OP-1.3', 'UAV-8'] == [
                (1530000, 'SUP-EP', 'Delivery', 'Queued'), (1562500, 'SUP-EP', 'Delivery', 'Submitted'),
                (1563500, 'UAV-8', 'Acceptance', 'Admitted'),
                (1565000, 'UAV-8', 'Application', 'APPLIED')])


def test_RSD_IFC_06a_fields_stand_in_the_order_of_the_schema():
    schema = json.loads(cr.SCHEMA.read_text(encoding='utf-8'))

    def ordered(value, fields):
        return list(value) == [name for name in fields if name in value]
    return all(ordered(e, schema['properties']) and ordered(
        e['payload'], schema['$defs'][e['event_type']]['properties']['payload']['properties'])
               for e in EVENTS)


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
