#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Check the events.jsonl file of a replay dataset (RSD-VIS-02).

Every line is checked against the replay schema and against the schema entry of its event type.
Then the order of the sequence numbers and times, the time bounds and the references between the
events are checked. A HistoryCorrection names an earlier event of its observer that can have the
corrected field (docs/design/run-event-log.md, Section 4). The schema keywords are those of
module/sim/tulpar-json-schema.cc; a schema with another keyword is refused.

Usage: scripts/check_replay.py [--schema FILE] [--min-ms N] [--max-ms N] EVENTS
Exit status 0: the file is valid. 1: every problem is printed with its file and line.
2: a file cannot be read or the schema is refused.
"""
import argparse
import json
import re
import sys
from pathlib import Path

SCHEMA = (Path(__file__).resolve().parent.parent / 'module' / 'sim' / 'inputs' / 'schema' /
          'replay-event.schema.json')
MIN_MS, MAX_MS = 0, 1805000  # time bounds of the manifest (RSD-EXP-16b)
DEFS = '#/$defs/'
TYPES = {type(None): 'null', bool: 'boolean', int: 'integer', float: 'number', str: 'string',
         list: 'array', dict: 'object'}


def is_number(value):
    return type(value) in (int, float)


def is_text(value):
    return isinstance(value, str)


def is_pattern(value):
    try:
        return is_text(value) and bool(re.compile(value))
    except re.error:
        return False


# Supported keywords and the check of their value; the keywords with inner schemas come later.
KEYWORDS = {
    **dict.fromkeys(('$schema', '$id', 'title', 'description'), is_text),
    **dict.fromkeys(('minimum', 'maximum', 'exclusiveMinimum', 'exclusiveMaximum', 'minItems',
                     'maxItems'), is_number),
    'const': lambda value: True,
    'enum': lambda value: isinstance(value, list),
    'uniqueItems': lambda value: isinstance(value, bool),
    'additionalProperties': lambda value: value is False,
    'type': lambda value: is_text(value) and value in TYPES.values(),
    'required': lambda value: isinstance(value, list) and all(map(is_text, value)),
    'pattern': is_pattern,
}


class SchemaError(ValueError):
    """The schema cannot be used."""


def check_keywords(schema, root, path=''):
    """Refuse a schema with an unsupported keyword or value."""
    if not isinstance(schema, dict):
        raise SchemaError(f'{path}: a schema must be an object')
    for name, value in schema.items():
        at = f'{path}/{name}'
        if name == 'items':
            check_keywords(value, root, at)
        elif name in ('properties', '$defs') and isinstance(value, dict):
            for part, inner in value.items():
                check_keywords(inner, root, f'{at}/{part}')
        elif name == '$ref':
            if not (is_text(value) and value.startswith(DEFS) and
                    value[len(DEFS):] in root.get('$defs', {})):
                raise SchemaError(f'{at}: unknown reference')
        elif name not in KEYWORDS or not KEYWORDS[name](value):
            raise SchemaError(f'{at}: unsupported keyword or value')


def load_schema(text):
    """Return the replay schema if every event type of its catalog has an entry."""
    schema = json.loads(text)
    check_keywords(schema, schema)
    try:
        missing = set(schema['properties']['event_type']['enum']) - set(schema['$defs'])
    except (KeyError, TypeError) as error:
        raise SchemaError('the schema has no event catalog') from error
    if missing:
        raise SchemaError(f'no entry for the event types {sorted(missing)}')
    return schema


def same(a, b):
    """Compare two JSON values; 1, 1.0 and true are different values."""
    return json.dumps(a, sort_keys=True) == json.dumps(b, sort_keys=True)


def matches(pattern, text):
    """Search a pattern; unlike in Python, a final $ does not match before a line break."""
    if pattern.endswith('$') and not pattern.endswith('\\$'):
        pattern = pattern[:-1] + r'\Z'
    return re.search(pattern, text) is not None


def check(schema, value, root, path=''):
    """Yield (path, problem) for every part of a value that violates the schema."""
    if '$ref' in schema:
        yield from check(root['$defs'][schema['$ref'][len(DEFS):]], value, root, path)
    expected, actual = schema.get('type'), TYPES[type(value)]
    if expected and expected != actual and (expected, actual) != ('number', 'integer'):
        yield path, f'{expected} expected'
        return
    if 'const' in schema and not same(schema['const'], value):
        yield path, f'value {ascii(value)} not permitted'
    if 'enum' in schema and not any(same(item, value) for item in schema['enum']):
        yield path, f'value {ascii(value)} not permitted'
    if is_text(value) and 'pattern' in schema and not matches(schema['pattern'], value):
        yield path, f"text {ascii(value)} does not match {schema['pattern']}"
    if is_number(value):
        if (value < schema.get('minimum', value) or value > schema.get('maximum', value) or
                ('exclusiveMinimum' in schema and value <= schema['exclusiveMinimum']) or
                ('exclusiveMaximum' in schema and value >= schema['exclusiveMaximum'])):
            yield path, f'number {value} outside its limits'
    elif isinstance(value, list):
        size = len(value)
        if not schema.get('minItems', size) <= size <= schema.get('maxItems', size):
            yield path, 'wrong number of elements'
        for i, item in enumerate(value):
            if schema.get('uniqueItems') and any(same(item, other) for other in value[:i]):
                yield f'{path}/{i}', 'repeated element'
            yield from check(schema.get('items', {}), item, root, f'{path}/{i}')
    elif isinstance(value, dict):
        for name in schema.get('required', []):
            if name not in value:
                yield f'{path}/{name}', 'field missing'
        properties = schema.get('properties', {})
        for name, member in value.items():
            if name in properties:
                yield from check(properties[name], member, root, f'{path}/{name}')
            elif 'additionalProperties' in schema:
                yield f'{path}/{name}', 'field not permitted'


def unique_members(pairs):
    members = dict(pairs)
    if len(members) != len(pairs):
        raise ValueError('repeated field')
    return members


def refuse_constant(name):
    raise ValueError(f'{name} is not a JSON value')


def parse(raw):
    """Return the JSON value of the bytes of one line."""
    try:
        text = raw.decode('utf-8')
        return json.loads(text, object_pairs_hook=unique_members, parse_constant=refuse_constant)
    except UnicodeDecodeError as error:
        raise ValueError(f'invalid UTF-8 at byte {error.start}') from error
    except json.JSONDecodeError as error:
        offset = len(text[:error.pos].encode('utf-8'))
        raise ValueError(f'invalid JSON at byte {offset}: {error.msg}') from error
    except RecursionError as error:
        raise ValueError('too many nested values') from error


def check_correction(event, earlier, schema):
    """Yield (path, problem) if a HistoryCorrection names no event that it can correct.

    `earlier` holds the type and the observer of each earlier event by its sequence number.
    """
    payload = event['payload']
    corrected, field = payload.get('correctedSequence'), payload.get('field')
    if type(corrected) is not int:
        return
    if corrected not in earlier:
        yield '/payload/correctedSequence', f'{corrected} is not the sequence of an earlier event'
        return
    event_type, observer = earlier[corrected]
    if observer != event.get('observer_id'):
        yield '/payload/correctedSequence', f'{corrected} is an event of another observer'
    entry = schema['$defs'].get(event_type, {}) if is_text(event_type) else {}
    content = entry.get('properties', {}).get('payload', {}).get('properties', {})
    episode = content.get('episode', {}).get('properties', {})
    if is_text(field) and field not in content and field not in episode:
        yield '/payload/field', f'{corrected} is a {event_type}, which has no field {field}'


def check_events(content, schema, name='events.jsonl', min_ms=MIN_MS, max_ms=MAX_MS):
    """Return one text for every problem in the bytes of an events.jsonl file, in file order."""
    problems = []
    lines = content.split(b'\n')
    if not lines[-1]:
        lines.pop()
    if not lines:
        problems.append(f'{name}:1: /: the file holds no event')
    seen, decisions, last_sequence, last_time = {}, set(), -1, 0
    for number, raw in enumerate(lines, start=1):
        try:
            event = parse(raw)
        except ValueError as error:
            problems.append(f'{name}:{number}: /: {error}')
            continue
        found = list(check(schema, event, schema))
        event = event if isinstance(event, dict) else {}
        event_type, payload = event.get('event_type'), event.get('payload')
        if event_type in schema['properties']['event_type']['enum']:
            found += check(schema['$defs'][event_type], event, schema)

        sequence, time = event.get('sequence'), event.get('sim_time')
        if type(time) is int:
            if not min_ms <= time <= max_ms:
                found.append(('/sim_time', f'{time} ms is outside {min_ms} to {max_ms} ms'))
            if time < last_time:
                found.append(('/sim_time', f'{time} ms follows {last_time} ms'))
            last_time = max(last_time, time)
        if event_type == 'HistoryCorrection' and isinstance(payload, dict):
            found += check_correction(event, seen, schema)
        references = event.get('reason_refs')
        for i, reference in enumerate(references if isinstance(references, list) else []):
            if type(reference) is int:
                if reference not in decisions:
                    found.append((f'/reason_refs/{i}',
                                  f'{reference} is not the sequence of an earlier decision event'))
            elif not is_text(reference):
                found.append((f'/reason_refs/{i}', 'RecordId or sequence number expected'))
        if type(sequence) is int:
            if is_text(event_type) and 'policy_version' in schema['$defs'].get(
                    event_type, {}).get('required', []):
                decisions.add(sequence)
            if sequence in seen:
                found.append(('/sequence', f'{sequence} is repeated'))
            elif sequence < last_sequence:
                found.append(('/sequence', f'{sequence} follows {last_sequence}'))
            seen.setdefault(sequence, (event_type, event.get('observer_id')))
            last_sequence = max(last_sequence, sequence)
        problems += [f"{name}:{number}: {path or '/'}: {problem}" for path, problem in found]
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n', 1)[0])
    parser.add_argument('events', type=Path)
    parser.add_argument('--schema', type=Path, default=SCHEMA)
    parser.add_argument('--min-ms', type=int, default=MIN_MS, help='first permitted sim_time')
    parser.add_argument('--max-ms', type=int, default=MAX_MS, help='last permitted sim_time')
    args = parser.parse_args()
    try:
        schema = load_schema(args.schema.read_text(encoding='utf-8'))
    except (OSError, ValueError) as error:
        parser.exit(2, f'{args.schema}: {error}\n')
    try:
        content = args.events.read_bytes()
    except OSError as error:
        parser.exit(2, f'{args.events}: {error}\n')
    problems = check_events(content, schema, args.events, args.min_ms, args.max_ms)
    for problem in problems:
        print(problem)
    print(f"check_replay: {args.events}: {len(problems)} problem(s)")
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
