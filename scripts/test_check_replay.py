#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of scripts/check_replay.py and of the replay schema (RSD-VIS-02)."""
import copy
import json
import subprocess
import sys
from pathlib import Path

import check_replay as cr

FIXTURES = Path(__file__).resolve().parent.parent / 'module' / 'test' / 'replay'
SCHEMA_TEXT = cr.SCHEMA.read_text(encoding='utf-8')
SCHEMA = cr.load_schema(SCHEMA_TEXT)
CONTENT = (FIXTURES / 'events.jsonl').read_bytes()
EVENTS = [json.loads(line) for line in CONTENT.splitlines()]
LINE = {event['event_type']: number for number, event in reversed([*enumerate(EVENTS, start=1)])}
FIELDS = {'schema_version', 'run_id', 'sequence', 'sim_time', 'event_type', 'platform_id',
          'observer_id', 'subject_id', 'policy_version', 'reason_refs', 'payload'}
CATALOG = {'PlatformSample', 'LocalSecurityAssessment', 'ChannelStateChange',
           'ObservationEvaluation', 'BacklogUpdate', 'MissionOutcome', 'GuestOutcome',
           'ConnectivityLog', 'SatcomEvent', 'OperatorInput', 'OperatorOutcome', 'SafetyDecision',
           'HistoryCorrection', 'Diagnostic'}
DECISIONS = ('LocalSecurityAssessment', 'ChannelStateChange', 'ObservationEvaluation',
             'SafetyDecision')
DICTIONARY = json.loads((Path(__file__).resolve().parent.parent / 'docs' / 'design' /
                         'run-event.schema.json').read_text(encoding='utf-8'))


def is_equal(found, expected):
    if found != expected:
        print(f'  expected {expected}\n  found    {found}')
    return found == expected


def problems(change, **bounds):
    """Return the problems of the sample after a change of its events."""
    events = copy.deepcopy(EVENTS)
    change(events)
    content = ''.join(json.dumps(event) + '\n' for event in events).encode('utf-8')
    return cr.check_events(content, SCHEMA, 'f', **bounds)


def accepted(change, **bounds):
    return is_equal(problems(change, **bounds), [])


def rejected(change, *expected, **bounds):
    """Return true if exactly the expected problems are found."""
    return is_equal(problems(change, **bounds), list(expected))


def without(event_type, field):
    """Return true if an event without a field is rejected at its line."""
    line = LINE[event_type]
    *parents, name = field.split('/')

    def change(events):
        target = events[line - 1]
        for parent in parents:
            target = target[parent]
        del target[name]
    return rejected(change, f'f:{line}: /{field}: field missing')


def reference_rejected(value, problem, with_number=True):
    """Return true if a reference of the ObservationEvaluation is rejected at its line."""
    line = LINE['ObservationEvaluation']

    def change(events):
        events[line - 1]['reason_refs'] = [value]
    number = f'{value} ' if with_number else ''
    return rejected(change, f'f:{line}: /reason_refs/0: {number}{problem}')


def correction(event_type, field):
    """Return the payload of a correction of a field that was absent before."""
    return {'correctedSequence': LINE[event_type], 'window': 170, 'field': field,
            'previousValue': None, 'correctedValue': 1}


def with_value(event_type, field, value, problem=None, at=None):
    """Return true if a value is accepted, or rejected with the given problem at its line.

    The problem is reported at the changed field or at another one.
    """
    line = LINE[event_type]
    *parents, name = field.split('/')

    def change(events):
        target = events[line - 1]
        for parent in parents:
            target = target[parent]
        target[name] = value
    return rejected(change, *([f'f:{line}: /{at or field}: {problem}'] if problem else []))


def raw(content, *expected):
    """Return true if exactly the expected problems are found in the bytes of a file."""
    return is_equal(cr.check_events(content, SCHEMA, 'f'), list(expected))


def replace_line(number, line):
    lines = CONTENT.split(b'\n')
    lines[number - 1] = line
    return b'\n'.join(lines)


def refused(change, reason):
    """Return true if a changed schema is refused with the given reason."""
    schema = json.loads(SCHEMA_TEXT)
    change(schema)
    try:
        cr.load_schema(json.dumps(schema))
    except cr.SchemaError as error:
        return is_equal(str(error), reason)
    return False


def run(*arguments):
    """Return the exit status and the output of the script."""
    done = subprocess.run([sys.executable, cr.__file__, *map(str, arguments)],
                          capture_output=True, text=True, check=False)
    return done.returncode, done.stdout + done.stderr


def fixture_rejected(name, line, problem):
    """Return true if the script rejects a fixture with one problem at a line."""
    path = FIXTURES / name
    return is_equal(run(path), (1, f'{path}:{line}: {problem}\n'
                                   f'check_replay: {path}: 1 problem(s)\n'))


def keyword_checks():
    """Apply each supported keyword to a value that it permits and to one that it does not."""
    cases = [({'type': 'integer'}, 1, True), ({'type': 'integer'}, 1.0, False),
             ({'type': 'number'}, 1, True), ({'type': 'boolean'}, 1, False),
             ({'type': 'null'}, None, True), ({'const': 1}, 1, True), ({'const': 1}, True, False),
             ({'enum': ['a']}, 'a', True), ({'enum': ['a']}, 'b', False),
             ({'pattern': '^a$'}, 'a', True), ({'pattern': '^a$'}, 'a\n', False),
             ({'minimum': 1}, 1, True), ({'minimum': 1}, 0, False),
             ({'maximum': 1}, 1, True), ({'maximum': 1}, 2, False),
             ({'exclusiveMinimum': 1}, 2, True), ({'exclusiveMinimum': 1}, 1, False),
             ({'exclusiveMaximum': 1}, 0, True), ({'exclusiveMaximum': 1}, 1, False),
             ({'minItems': 1}, [0], True), ({'minItems': 1}, [], False),
             ({'maxItems': 1}, [0], True), ({'maxItems': 1}, [0, 1], False),
             ({'uniqueItems': True}, [1, True], True), ({'uniqueItems': True}, [1, 1], False),
             ({'items': {'type': 'string'}}, ['a'], True),
             ({'items': {'type': 'string'}}, ['a', 1], False),
             ({'required': ['a']}, {'a': 1}, True), ({'required': ['a']}, {}, False),
             ({'additionalProperties': False}, {}, True),
             ({'additionalProperties': False}, {'a': 1}, False),
             ({'properties': {'a': {'type': 'string'}}}, {'a': ''}, True),
             ({'properties': {'a': {'type': 'string'}}}, {'a': 1}, False),
             ({'$ref': '#/$defs/id'}, 'UAV-1', True), ({'$ref': '#/$defs/id'}, '', False)]
    wrong = [case for case in cases if (not list(cr.check(case[0], case[1], SCHEMA))) != case[2]]
    return is_equal(wrong, [])


def swap(events, first, second):
    events[first - 1], events[second - 1] = events[second - 1], events[first - 1]


def equal_times():
    return [event['sequence'] for event in EVENTS if event['sim_time'] == 0] == [1, 2, 3]


CASES = [
    ('RSD-VIS-02a the sample dataset is valid', lambda: raw(CONTENT)),
    ('RSD-VIS-02a the schema defines exactly the envelope fields',
     lambda: set(SCHEMA['properties']) == FIELDS),
    *[(f'RSD-VIS-02a RSD-VIS-02d an event without {field} is rejected',
       lambda field=field: without('Diagnostic', field))
      for field in ('schema_version', 'run_id', 'sequence', 'sim_time', 'reason_refs', 'payload')],
    ('RSD-VIS-02a an unknown envelope field is rejected', lambda: with_value(
        'Diagnostic', 'expected', 1, 'field not permitted')),
    ('RSD-VIS-02a another schema version is rejected', lambda: with_value(
        'Diagnostic', 'schema_version', 2, 'value 2 not permitted')),
    ('RSD-VIS-02a RSD-IFC-01c an uppercase RunId is rejected', lambda: with_value(
        'Diagnostic', 'run_id', 'A' * 96,
        f"text '{'A' * 96}' does not match ^[0-9a-f]{{96}}$")),
    ('RSD-VIS-02a RSD-IFC-01c a RunId of 95 characters is rejected', lambda: with_value(
        'Diagnostic', 'run_id', 'a' * 95,
        f"text '{'a' * 95}' does not match ^[0-9a-f]{{96}}$")),
    ('RSD-VIS-02a a payload that is not an object is rejected', lambda: rejected(
        lambda e: e[7].update(payload=[]), *['f:8: /payload: object expected'] * 2)),
    ('RSD-VIS-02a RSD-EVS-13b a decision keeps 20 references', lambda: with_value(
        'ObservationEvaluation', 'reason_refs', [f'{i:096x}' for i in range(20)])),
    ('RSD-EVS-13c a decision refers to an earlier decision event by its sequence',
     lambda: with_value('ObservationEvaluation', 'reason_refs', [2])),
    *[(f'RSD-EVS-13c a reference to {text} is rejected',
       lambda value=value: reference_rejected(value,
                                              'is not the sequence of an earlier decision event'))
      for text, value in (('an event that is no decision', 1), ('the event itself', 6),
                          ('a later decision', 14))],
    ('RSD-EVS-13c a reference that is neither text nor a number is rejected',
     lambda: reference_rejected(None, 'RecordId or sequence number expected', False)),
    ('RSD-EVS-13c RSD-IFC-01c a reference of 95 characters is rejected', lambda: reference_rejected(
        'a' * 95, f"text '{'a' * 95}' does not match ^[0-9a-f]{{96}}$", False)),

    ('RSD-VIS-02b the schema enumerates exactly the event catalog',
     lambda: len(SCHEMA['properties']['event_type']['enum']) == len(CATALOG)
     and set(SCHEMA['properties']['event_type']['enum']) == CATALOG),
    ('RSD-IFC-07c the entries are those of the run event log', lambda: all(
        entry == DICTIONARY['$defs'][name] for name, entry in SCHEMA['$defs'].items())),
    *[(f'RSD-IFC-07c a {name} with an unknown payload field is rejected',
       lambda name=name: with_value(name, 'payload/color', 1, 'field not permitted'))
      for name in sorted(CATALOG)],
    ('RSD-VIS-02b the sample holds every event type of the catalog',
     lambda: {event['event_type'] for event in EVENTS} == CATALOG),
    ('RSD-VIS-02b a run event log type outside the catalog is rejected', lambda: with_value(
        'Diagnostic', 'event_type', 'RecordAdmission', "value 'RecordAdmission' not permitted")),

    ('RSD-VIS-02c RSD-IFC-06b the sample has three events with equal sim_time in sequence order',
     equal_times),
    ('RSD-VIS-02c a gap in the sequence is accepted',
     lambda: accepted(lambda e: e[-1].update(sequence=1000))),
    ('RSD-VIS-02c a repeated sequence is rejected', lambda: rejected(
        lambda e: e[2].update(sequence=2), 'f:3: /sequence: 2 is repeated')),
    ('RSD-VIS-02c a decreasing sequence is rejected at equal sim_time', lambda: rejected(
        lambda e: swap(e, 2, 3), 'f:3: /sequence: 2 follows 3')),
    ('RSD-VIS-02c a decreasing sim_time is rejected', lambda: rejected(
        lambda e: e[4].update(sim_time=189999), 'f:5: /sim_time: 189999 ms follows 190000 ms')),
    ('RSD-VIS-02c a sim_time after the default bound is rejected', lambda: rejected(
        lambda e: e[-1].update(sim_time=1805001),
        f'f:{len(EVENTS)}: /sim_time: 1805001 ms is outside 0 to 1805000 ms')),
    ('RSD-VIS-02c the given bounds are inclusive',
     lambda: accepted(lambda e: None, min_ms=0, max_ms=1805000)),
    ('RSD-VIS-02c a sim_time after a given bound is rejected', lambda: rejected(
        lambda e: None, f'f:{len(EVENTS)}: /sim_time: 1805000 ms is outside 0 to 1804999 ms',
        max_ms=1804999)),
    ('RSD-VIS-02c a sim_time before a given bound is rejected', lambda: rejected(
        lambda e: None, *[f'f:{n}: /sim_time: 0 ms is outside 1 to 1805000 ms' for n in (1, 2, 3)],
        min_ms=1)),
    ('RSD-VIS-02c RSD-EVS-01a a sim_time with a fraction is rejected', lambda: with_value(
        'Diagnostic', 'sim_time', 1200000.0, 'integer expected')),
    ('RSD-VIS-02c a sequence in text form is rejected', lambda: with_value(
        'Diagnostic', 'sequence', '8', 'integer expected')),

    ('RSD-VIS-02d the fixture with an unknown event type is rejected at line 3',
     lambda: fixture_rejected('unknown-type.jsonl', 3,
                              "/event_type: value 'TeleportEvent' not permitted")),
    ('RSD-VIS-02d the fixture without a mandatory field is rejected at line 2',
     lambda: fixture_rejected('missing-field.jsonl', 2, '/policy_version: field missing')),
    ('RSD-VIS-02d an event without event_type is rejected', lambda: without(
        'Diagnostic', 'event_type')),
    ('RSD-VIS-02d an event_type that is not text is rejected', lambda: with_value(
        'Diagnostic', 'event_type', ['Diagnostic'], "value ['Diagnostic'] not permitted")),
    ('RSD-VIS-02d every invalid line is reported', lambda: rejected(
        lambda e: (e[1].update(event_type='X'), e[9].pop('payload')),
        "f:2: /event_type: value 'X' not permitted", 'f:10: /payload: field missing')),
    ('RSD-VIS-02d an empty line is reported and counted', lambda: raw(
        replace_line(2, b'') + b'{}x\n',
        'f:2: /: invalid JSON at byte 0: Expecting value',
        f'f:{len(EVENTS) + 1}: /: invalid JSON at byte 2: Extra data')),
    ('RSD-VIS-02d the byte of a syntax error counts bytes, not characters', lambda: raw(
        replace_line(4, '{"é": x}'.encode('utf-8')),
        'f:4: /: invalid JSON at byte 7: Expecting value')),
    ('RSD-VIS-02d invalid UTF-8 is reported with its byte', lambda: raw(
        replace_line(4, b'{"\xff": 1}'), 'f:4: /: invalid UTF-8 at byte 2')),
    ('RSD-VIS-02d a line separator inside a text does not shift the line numbers', lambda: raw(
        replace_line(14, CONTENT.split(b'\n')[13].replace(
            b'"REQ-1"', '"REQ\u2028\u0085"'.encode('utf-8')))
        + b'[]\n', f'f:{len(EVENTS) + 1}: /: object expected')),
    ('RSD-VIS-02d a truncated last line is rejected', lambda: raw(
        CONTENT + b'{"schema_version": 1',
        f"f:{len(EVENTS) + 1}: /: invalid JSON at byte 20: Expecting ',' delimiter")),
    ('RSD-VIS-02d a repeated field is rejected', lambda: raw(
        replace_line(9, b'{"sequence": 9, "sequence": 9}'), 'f:9: /: repeated field')),
    ('RSD-VIS-02d NaN is rejected', lambda: raw(
        replace_line(9, b'{"sequence": NaN}'), 'f:9: /: NaN is not a JSON value')),
    ('RSD-VIS-02d a file without events is rejected', lambda: raw(
        b'', 'f:1: /: the file holds no event')),
    ('RSD-VIS-02d the script accepts the sample and fails for a missing file',
     lambda: run(FIXTURES / 'events.jsonl')[0] == 0 and run(FIXTURES / 'none.jsonl')[0] == 2),
    ('RSD-VIS-02c the script applies the bounds of the command line',
     lambda: run('--max-ms', 1804999, FIXTURES / 'events.jsonl')[0] == 1
     and run('--min-ms', 1, FIXTURES / 'events.jsonl')[0] == 1),

    *[(f'RSD-VIS-02e an empty {field} is rejected',
       lambda event_type=event_type, field=field: with_value(
           event_type, field, '', "text '' does not match ^[A-Za-z0-9][A-Za-z0-9._-]*$"))
      for event_type, field in (('PlatformSample', 'platform_id'),
                                ('LocalSecurityAssessment', 'observer_id'),
                                ('LocalSecurityAssessment', 'subject_id'))],
    ('RSD-VIS-02e a null platform_id is rejected', lambda: with_value(
        'PlatformSample', 'platform_id', None, 'string expected')),
    ('RSD-VIS-02e a PlatformSample without platform_id is rejected',
     lambda: without('PlatformSample', 'platform_id')),
    ('RSD-VIS-02e an assessment without observer_id is rejected',
     lambda: without('LocalSecurityAssessment', 'observer_id')),
    ('RSD-VIS-02e an assessment without subject_id is rejected',
     lambda: without('LocalSecurityAssessment', 'subject_id')),
    ('RSD-VIS-02e an event without identity fields is accepted',
     lambda: not {'platform_id', 'observer_id', 'subject_id'}
     & set(EVENTS[LINE['OperatorInput'] - 1]) and raw(CONTENT)),

    *[(f'RSD-VIS-02f {name} without policy_version is rejected',
       lambda name=name: without(name, 'policy_version')) for name in DECISIONS],
    ('RSD-VIS-02f an empty policy_version is rejected', lambda: with_value(
        'LocalSecurityAssessment', 'policy_version', '',
        "text '' does not match ^[0-9a-f]{96}$")),

    *[(f'RSD-VIS-02g RSD-VIS-03a a PlatformSample without {field} is rejected',
       lambda field=field: without('PlatformSample', f'payload/{field}'))
      for field in ('headingMdeg', 'xMm', 'yMm', 'heightMm')],
    ('RSD-VIS-02g RSD-IFC-06a a heading with a fraction is rejected', lambda: with_value(
        'PlatformSample', 'payload/headingMdeg', 0.5, 'integer expected')),
    ('RSD-VIS-02g a heading of 359999 thousandths of a degree is accepted', lambda: with_value(
        'PlatformSample', 'payload/headingMdeg', 359999)),
    *[(f'RSD-VIS-02g a heading of {value} thousandths of a degree is rejected',
       lambda value=value: with_value('PlatformSample', 'payload/headingMdeg', value,
                                      f'number {value} outside its limits'))
      for value in (-1, 360000)],
    ('RSD-VIS-03a RSD-IFC-06c a position with a fraction is rejected', lambda: with_value(
        'PlatformSample', 'payload/xMm', 0.5, 'integer expected')),
    *[(f'RSD-VIS-02g RSD-EVS-10d a HistoryCorrection without {field} is rejected',
       lambda field=field: without('HistoryCorrection', f'payload/{field}'))
      for field in ('correctedSequence', 'window', 'field', 'previousValue', 'correctedValue')],
    *[(f'RSD-VIS-02g a HistoryCorrection of {name} is rejected',
       lambda sequence=sequence: with_value(
           'HistoryCorrection', 'payload/correctedSequence', sequence,
           f'{sequence} is not the sequence of an earlier event'))
      for name, sequence in (('itself', LINE['HistoryCorrection']),
                             ('a later event', LINE['HistoryCorrection'] + 1),
                             ('an unknown event', 0))],
    ('RSD-EVS-10d a HistoryCorrection of another observer is rejected', lambda: with_value(
        'HistoryCorrection', 'observer_id', 'UAV-8', '6 is an event of another observer',
        at='payload/correctedSequence')),
    *[(f'RSD-EVS-10d a HistoryCorrection of a field that {name} does not have is rejected',
       lambda name=name, field=field: with_value(
           'HistoryCorrection', 'payload', correction(name, field),
           f'{LINE[name]} is a {name}, which has no field {field}', at='payload/field'))
      for name, field in (('ObservationEvaluation', 'need'), ('BacklogUpdate', 'sum'),
                          ('LocalSecurityAssessment', 'budget'))],
    *[(f'RSD-EVS-10d a HistoryCorrection of {field} of {name} is accepted',
       lambda name=name, field=field: with_value(
           'HistoryCorrection', 'payload', correction(name, field)))
      for name, field in (('ObservationEvaluation', 'roots'), ('BacklogUpdate', 'opportunityId'),
                          ('ChannelStateChange', 'grade'),
                          ('LocalSecurityAssessment', 'endTimeMs'))],
    ('RSD-LSC-04a a SafetyDecision without requestId or result is rejected',
     lambda: without('SafetyDecision', 'payload/requestId')
     and without('SafetyDecision', 'payload/result')),
    ('RSD-LSC-04a an unknown refusal reason is rejected', lambda: with_value(
        'SafetyDecision', 'payload/reason', 'Expired', "value 'Expired' not permitted")),

    ('RSD-VIS-02a every supported schema keyword is applied', keyword_checks),
    ('RSD-VIS-02a a schema with an unsupported keyword is refused', lambda: refused(
        lambda s: s['$defs']['id'].update(minLength=1),
        '/$defs/id/minLength: unsupported keyword or value')),
    ('RSD-VIS-02a a schema with an unsupported value is refused', lambda: refused(
        lambda s: s.update(additionalProperties=True),
        '/additionalProperties: unsupported keyword or value')),
    ('RSD-VIS-02a a schema with an unknown reference is refused', lambda: refused(
        lambda s: s['properties']['payload'].update({'$ref': '#/$defs/none'}),
        '/properties/payload/$ref: unknown reference')),
    ('RSD-VIS-02b a schema without the entry of an event type is refused', lambda: refused(
        lambda s: s['$defs'].pop('Diagnostic'), "no entry for the event types ['Diagnostic']")),
]


def main():
    passed = 0
    for name, check in CASES:
        ok = check()
        passed += ok
        print(f'{"PASS" if ok else "FAIL"} {name}')
    print(f'test_check_replay: {passed}/{len(CASES)} passed')
    return 0 if passed == len(CASES) else 1


if __name__ == '__main__':
    sys.exit(main())
