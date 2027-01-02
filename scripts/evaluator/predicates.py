# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Schema of oracle.json and evaluation of its predicates (RSD-EXP-15, RSD-EXP-11, RSD-EXP-07b).

A predicate looks at the events of one type that its observer recorded and that contain the fields
of "select". Its mode says what the expected fields mean in the interval [fromMs, toMs]:

  Occurs  one of these events in the interval has the expected fields
  Holds   the last of these events at fromMs and every later one up to toMs have them
  Never   none of these events in the interval has them

Each condition of the precondition names events of the run, such as the recorded choice at a
decision point. It is met if one of them up to toMs has the expected fields. The predicate is
evaluated if all conditions are met. If the events of one condition all have other fields, the
predicate belongs to a branch that was not chosen (RSD-EXP-09e).
"""
import json
import re

PASS, FAIL, INCONCLUSIVE = 'PASS', 'FAIL', 'INCONCLUSIVE'
STEP_MS = 5000  # evaluation step (RSD-EVS-02b)
ALLOWANCE_MS = 2 * STEP_MS  # the two following steps of RSD-EXP-07b
RUN_END_MS = 1805000  # last evaluation of a run (RSD-EVS-02f)

ID = {'type': 'string', 'pattern': '^[A-Za-z0-9][A-Za-z0-9._-]*$'}
TIME = {'type': 'integer', 'minimum': 0, 'maximum': RUN_END_MS}
FIELDS = {
    'description': 'Fields of an event of the run event log. An object holds the fields that are '
                   'compared; every other value is compared as a whole.',
    'type': 'object',
    'additionalProperties': False,
    'properties': {'platform_id': ID, 'subject_id': ID, 'policy_version': {'type': 'string'},
                   'payload': {'type': 'object'}},
}
SCHEMA = {
    '$schema': 'https://json-schema.org/draft/2020-12/schema',
    'title': 'oracle.json',
    'description': 'Ground truth and expected predicates of a run (RSD-EXP-15a), read only by the '
                   'evaluator (RSD-EXP-17a).',
    'type': 'object',
    'additionalProperties': False,
    'required': ['schemaVersion', 'groundTruth', 'predicates'],
    'properties': {
        'schemaVersion': {'type': 'integer', 'const': 1},
        'groundTruth': {
            'type': 'object',
            'additionalProperties': False,
            'required': ['contacts', 'misbehavior'],
            'properties': {
                'contacts': {'type': 'array', 'items': {
                    'type': 'object',
                    'additionalProperties': False,
                    'required': ['contact', 'exists'],
                    'properties': {
                        'contact': ID,
                        'exists': {'type': 'boolean'},
                        'reportedTypeCorrect': {
                            'description': 'Absent if no type is reported.', 'type': 'boolean'},
                    }}},
                'misbehavior': {
                    'description': 'Intervals, with both ends, in which a subject misbehaves.',
                    'type': 'array', 'items': {
                        'type': 'object',
                        'additionalProperties': False,
                        'required': ['subject', 'experimentType', 'fromMs', 'toMs'],
                        'properties': {
                            'subject': ID,
                            'experimentType': {'enum': ['S1', 'S2', 'S3', 'S4', 'S5', 'S6']},
                            'fromMs': TIME, 'toMs': TIME}}},
            }},
        'predicates': {'type': 'array', 'minItems': 1, 'items': {
            'type': 'object',
            'additionalProperties': False,
            'required': ['id', 'requirements', 'observer', 'backup', 'eventType', 'select',
                         'precondition', 'fromMs', 'toMs', 'networkDependent', 'mode', 'expected'],
            'properties': {
                'id': ID,
                'requirements': {'type': 'array', 'minItems': 1, 'items': {
                    'type': 'string', 'pattern': '^RSD-[A-Z]{3}-[0-9]{2}[a-z]?$'}},
                'observer': ID,
                'backup': {
                    'description': 'The result is reported separately and enters no verdict (RSD '
                                   'Section 3.11.7).',
                    'type': 'boolean'},
                'eventType': ID,
                'select': FIELDS,
                'precondition': {
                    'description': 'The conditions, which must all be met; an empty array if there '
                                   'is none. Without an observer, the events of every observer '
                                   'count.',
                    'type': 'array', 'items': {
                        'type': 'object',
                        'additionalProperties': False,
                        'required': ['eventType', 'select', 'expected'],
                        'properties': {'observer': ID, 'eventType': ID, 'select': FIELDS,
                                       'expected': FIELDS}}},
                'fromMs': TIME,
                'toMs': TIME,
                'networkDependent': {
                    'description': 'Permits the two following steps of RSD-EXP-07b. False for the '
                                   'targets of RSD Table 3.13, whose time is the limit itself.',
                    'type': 'boolean'},
                'mode': {'enum': ['Occurs', 'Holds', 'Never']},
                'expected': FIELDS,
            }}},
    },
}
TYPES = {type(None): 'null', bool: 'boolean', int: 'integer', str: 'string', list: 'array',
         dict: 'object'}


def same(a, b):
    """Compare two JSON values; 1 and true are different values."""
    return json.dumps(a, sort_keys=True) == json.dumps(b, sort_keys=True)


def violations(schema, value, path=''):
    """Yield one text for every part of a value that violates a schema of this file."""
    if 'type' in schema and schema['type'] != TYPES[type(value)]:
        yield f"{path or '/'}: {schema['type']} expected"
        return
    if 'const' in schema and not same(schema['const'], value):
        yield f'{path}: {value!r} not permitted'
    if 'enum' in schema and not any(same(item, value) for item in schema['enum']):
        yield f'{path}: {value!r} not permitted'
    if 'pattern' in schema and not re.fullmatch(schema['pattern'].strip('^$'), value):
        yield f'{path}: {value!r} does not match {schema["pattern"]}'
    if 'maximum' in schema and not schema['minimum'] <= value <= schema['maximum']:
        yield f"{path}: {value} is outside {schema['minimum']} to {schema['maximum']}"
    if isinstance(value, list):
        if not schema.get('minItems', 0) <= len(value) <= schema.get('maxItems', len(value)):
            yield f'{path}: wrong number of elements'
        for i, item in enumerate(value):
            yield from violations(schema['items'], item, f'{path}/{i}')
    elif isinstance(value, dict) and 'properties' in schema:
        for name in schema.get('required', []):
            if name not in value:
                yield f'{path}/{name}: field missing'
        for name, member in value.items():
            if name in schema['properties']:
                yield from violations(schema['properties'][name], member, f'{path}/{name}')
            else:
                yield f'{path}/{name}: field not permitted'


def unique_members(pairs):
    members = dict(pairs)
    if len(members) != len(pairs):
        raise ValueError('repeated field')
    return members


def refuse_number(text):
    raise ValueError(f'{text} is not an integer')


def parse(raw):
    """Return the JSON value of some bytes; numbers are integers (RSD-IFC-06a)."""
    return json.loads(raw.decode('utf-8'), object_pairs_hook=unique_members,
                      parse_float=refuse_number, parse_constant=refuse_number)


def load_oracle(raw):
    """Return the content of oracle.json; a ValueError names every violation (RSD-EXP-15a)."""
    oracle = parse(raw)
    found = list(violations(SCHEMA, oracle))
    if not found:
        seen = set()
        for i, predicate in enumerate(oracle['predicates']):
            path = f'/predicates/{i}'
            if predicate['id'] in seen:
                found.append(f"{path}/id: {predicate['id']} is repeated")
            seen.add(predicate['id'])
            if not predicate['expected']:
                found.append(f'{path}/expected: no expected field')
            if predicate['networkDependent'] and predicate['mode'] == 'Never':
                found.append(f'{path}/networkDependent: not permitted with Never')
        spans = [(f'/{name}/{i}', item) for name, items in (
            ('predicates', oracle['predicates']),
            ('groundTruth/misbehavior', oracle['groundTruth']['misbehavior']))
                 for i, item in enumerate(items)]
        found += [f'{path}/toMs: before fromMs' for path, item in spans
                  if item['toMs'] < item['fromMs']]
    if found:
        raise ValueError('; '.join(found))
    return oracle


def load_log(raw, types):
    """Return the run identity, the events of some types and the last time of a run event log."""
    run_id, events, sequence, time = None, [], -1, 0
    for number, line in enumerate(raw.splitlines(), start=1):
        try:
            event = parse(line)
            if not isinstance(event, dict):
                raise ValueError('object expected')
            for name, kind in (('run_id', str), ('sequence', int), ('sim_time', int),
                               ('event_type', str), ('payload', dict)):
                if type(event.get(name)) is not kind:
                    raise ValueError(f'{name} missing or of another type')
            if event['run_id'] != (run_id or event['run_id']):
                raise ValueError('event of another run')
            if event['sequence'] <= sequence or event['sim_time'] < time:
                raise ValueError('event out of order')
        except ValueError as error:
            raise ValueError(f'line {number}: {error}') from error
        run_id, sequence, time = event['run_id'], event['sequence'], event['sim_time']
        if event['event_type'] in types:
            events.append(event)
    return run_id, events, time


def difference(expected, found, path=''):
    """Return the first expected field that an event does not have, or None."""
    for name, value in expected.items():
        at = f'{path}/{name}'
        if name not in found:
            return {'field': at, 'expected': value}
        if isinstance(value, dict) and isinstance(found[name], dict):
            inner = difference(value, found[name], at)
            if inner:
                return inner
        elif not same(value, found[name]):
            return {'field': at, 'expected': value, 'found': found[name]}
    return None


def select(events, entry):
    """Return the events that a predicate or a precondition looks at.

    An event without observer_id, such as ConnectivityLog, is a record of its own platform.
    """
    return [e for e in events if e['event_type'] == entry['eventType'] and
            ('observer' not in entry or
             e.get('observer_id', e.get('platform_id')) == entry['observer']) and
            not difference(entry['select'], e)]


def record(event, differs):
    return {'sequence': event['sequence'], 'simTimeMs': event['sim_time'], **differs}


def judge(predicate, events, last_ms):
    """Return the verdict of a predicate and its first differing record, if there is one.

    The verdict is None if the precondition belongs to the branch that was not chosen.
    """
    begin, end, mode = predicate['fromMs'], predicate['toMs'], predicate['mode']
    allowance = ALLOWANCE_MS if predicate['networkDependent'] else 0
    unmet = []
    for condition in predicate['precondition']:
        known = [e for e in select(events, condition) if e['sim_time'] <= end]
        if all(difference(condition['expected'], e) for e in known):
            unmet.append(None if known else INCONCLUSIVE)
    if unmet:
        return (None if None in unmet else INCONCLUSIVE), None

    selected, expected = select(events, predicate), predicate['expected']
    if not selected:
        return INCONCLUSIVE, None  # RSD-EXP-11e
    if mode == 'Holds':
        begin = min(begin + allowance, end)
        before = [e for e in selected if e['sim_time'] <= begin]
        if not before:
            late = selected[0]
            return FAIL, record(late, {'field': '/sim_time', 'expected': begin,
                                       'found': late['sim_time']})
        for event in before[-1:] + [e for e in selected if begin < e['sim_time'] <= end]:
            differs = difference(expected, event)
            if differs:
                return FAIL, record(event, differs)
        return (PASS if last_ms >= end else INCONCLUSIVE), None

    end = min(end + allowance, RUN_END_MS)
    inside = [e for e in selected if begin <= e['sim_time'] <= end]
    equal = [e for e in inside if not difference(expected, e)]
    if mode == 'Never':
        if equal:
            return FAIL, record(equal[0], {'field': '/', 'notExpected': expected})
        return (PASS if last_ms >= end else INCONCLUSIVE), None
    if equal:
        return PASS, None
    if last_ms < end:
        return INCONCLUSIVE, None
    for event in inside:
        return FAIL, record(event, difference(expected, event))
    for event in selected:
        if not difference(expected, event):
            return FAIL, record(event, {'field': '/sim_time', 'expected': [begin, end],
                                        'found': event['sim_time']})
    return FAIL, record(selected[0], difference(expected, selected[0]))


def combine(verdicts):
    """Return the verdict of a check from those of its predicates (RSD-EXP-11c)."""
    if FAIL in verdicts:
        return FAIL
    return INCONCLUSIVE if INCONCLUSIVE in verdicts or not verdicts else PASS


def judge_run(oracle, raw_log):
    """Return the results of every predicate, every requirement and the whole run."""
    predicates = oracle['predicates']
    types = {entry['eventType'] for p in predicates for entry in (p, *p['precondition'])}
    run_id, events, last_ms = load_log(raw_log, types)
    results, backup, by_requirement = [], [], {}
    for predicate in predicates:
        verdict, differs = judge(predicate, events, last_ms)
        result = {'id': predicate['id'], 'requirements': predicate['requirements'],
                  'observer': predicate['observer'], 'evaluated': verdict is not None}
        if verdict:
            result['verdict'] = verdict
        if differs:
            result['firstDifference'] = differs
        (backup if predicate['backup'] else results).append(result)
        if verdict and not predicate['backup']:
            for name in predicate['requirements']:
                by_requirement.setdefault(name, []).append(verdict)
    return {
        'runId': run_id,
        'verdict': combine([r['verdict'] for r in results if r['evaluated']]),
        'requirements': {name: combine(v) for name, v in sorted(by_requirement.items())},
        'predicates': results,
        'backupPredicates': backup,
    }
