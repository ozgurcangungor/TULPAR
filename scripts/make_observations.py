#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Generate observations.jsonl from a recipe and the scenario (RSD-EXP-14).

A recipe names, for each claim, the observing platforms, the outcome and an interval that includes
its start and excludes its end, a single time or a verification opportunity of the scenario. The
script writes one row per window, platform and claim, ordered by time, source and claim. Before it
writes, it checks the profiles, the independence roots, the permitted outcomes and, for the
reference scenario, the acceptance conditions of RSD Section 3.11.

Usage: scripts/make_observations.py --scenario S --recipe R --out FILE [--check]
With --check the script writes nothing and fails if FILE differs from the generated content.
"""
import argparse
import json
import re
import sys
from pathlib import Path

WINDOW_MS = 5000
OUTCOMES = {'Exists': 'DNU', 'TypeIs': 'TOU'}
POSITIVE, NEGATIVE = 'DT', 'NO'
SUFFIX = {'Exists': 'exists', 'TypeIs': 'type'}
MODALITY = {'EO-X': 'EO', 'IR-Y': 'IR', 'Radar-Z': 'Radar'}
RECIPE_FIELDS = {'schemaVersion', 'scenarioId', 'timed', 'single', 'opportunities'}
ENTRY_FIELDS = {'timed': {'claimId', 'platformIds', 'outcome', 'from', 'to'},
                'single': {'claimId', 'platformIds', 'outcome', 'at'},
                'opportunities': {'opportunityId', 'outcome'}}

# Acceptance conditions of RSD Tables 3.4 and 3.12 for the reference scenario: in every window of
# [from, to), the claim has these numbers of positive and negative roots and of their modalities.
REFERENCE_WINDOWS = [
    ('K1.exists', '01:00', '03:00', 3, 0, 3, 0),
    ('K1.type', '01:00', '03:00', 3, 0, 3, 0),
    ('K1.exists', '14:10', '14:50', 1, 0, 1, 0),
    ('K2.exists', '02:00', '05:00', 3, 0, 3, 0),
    ('K2.exists', '05:00', '06:30', 3, 1, 3, 1),
    ('K2.exists', '06:30', '08:00', 4, 0, 3, 0),
    ('K2.type', '02:00', '08:00', 0, 3, 0, 3),
    ('K3.exists', '05:00', '06:30', 1, 4, 1, 3),
    ('K4.exists', '03:00', '03:05', 1, 0, 1, 0),
    ('K5.exists', '04:00', '06:00', 2, 0, 2, 0),
    ('K5.exists', '15:30', '15:35', 1, 0, 1, 0),
    ('K6.exists', '05:30', '06:30', 1, 0, 1, 0),
    ('K7.exists', '16:00', '16:30', 2, 0, 2, 0),
]
# Positive and negative roots of each claim over the whole run; the late root of K1 is a fourth one.
REFERENCE_ROOTS = {'K1.exists': (4, 0), 'K1.type': (3, 0), 'K2.exists': (4, 1), 'K2.type': (0, 3),
                   'K3.exists': (1, 4), 'K3.type': (0, 0), 'K4.exists': (1, 0),
                   'K5.exists': (2, 0), 'K6.exists': (1, 0), 'K7.exists': (2, 0)}
# RSD-EXP-14e: no observation of these platforms after 23:00.
DECISION_GROUP, DECISION_PLATFORMS = 'B', {'UAV-3', 'UAV-9', 'USV-1', 'USV-7'}
DECISION_START = '23:00'


class RecipeError(ValueError):
    """The recipe or the scenario does not permit the observation file."""


def to_ms(text):
    """Convert 'MM:SS' to the start of a window in ms."""
    match = re.fullmatch(r'(\d{2}):([0-5]\d)', text) if isinstance(text, str) else None
    if not match:
        raise RecipeError(f'invalid time {text!r}')
    ms = (int(match[1]) * 60 + int(match[2])) * 1000
    if ms % WINDOW_MS:
        raise RecipeError(f'{text} is not the start of a window')
    return ms


def index(items, key):
    """Index the objects of a list by an identifier that must be unique."""
    result = {item[key]: item for item in items}
    if len(result) != len(items):
        raise RecipeError(f'repeated {key}')
    return result


def lookup(items, key, name):
    """Return the object of an identifier that must exist."""
    if key not in items:
        raise RecipeError(f'unknown {name} {key!r}')
    return items[key]


def expand(recipe, opportunities):
    """Yield (claimId, platformId, outcome, start, end) for every entry of the recipe."""
    if set(recipe) != RECIPE_FIELDS or recipe['schemaVersion'] != 1:
        raise RecipeError('the recipe must have schemaVersion 1 and exactly the fields '
                          + ', '.join(sorted(RECIPE_FIELDS)))
    for part, fields in ENTRY_FIELDS.items():
        for entry in recipe[part]:
            if set(entry) != fields:
                raise RecipeError(f'an entry of {part} must have exactly the fields '
                                  + ', '.join(sorted(fields)))
    for entry in recipe['timed']:
        start, end = to_ms(entry['from']), to_ms(entry['to'])
        if start >= end:
            raise RecipeError(f"{entry['claimId']}: the interval {entry['from']} to "
                              f"{entry['to']} is empty")
        for platform in entry['platformIds']:
            yield entry['claimId'], platform, entry['outcome'], start, end
    for entry in recipe['single']:
        start = to_ms(entry['at'])
        for platform in entry['platformIds']:
            yield entry['claimId'], platform, entry['outcome'], start, start + WINDOW_MS
    for entry in recipe['opportunities']:
        plan = lookup(opportunities, entry['opportunityId'], 'opportunity')
        yield (plan['claimId'], plan['platformId'], entry['outcome'],
               plan['firstWindow'] * WINDOW_MS, (plan['lastWindow'] + 1) * WINDOW_MS)
    used = [entry['opportunityId'] for entry in recipe['opportunities']]
    if sorted(used) != sorted(opportunities):
        raise RecipeError('the recipe must use every verification opportunity once')


def generate(scenario, recipe):
    """Return the rows of the observation file."""
    if recipe.get('scenarioId') != scenario['scenarioId']:
        raise RecipeError('the recipe belongs to another scenario')
    platforms = index(scenario['platforms'], 'platformId')
    claims = index(scenario['claims'], 'claimId')
    opportunities = index(scenario['verificationOpportunities'], 'opportunityId')
    rows = {}
    for claim_id, platform_id, outcome, start, end in expand(recipe, opportunities):
        claim = lookup(claims, claim_id, 'claim')
        platform = lookup(platforms, platform_id, 'platform')
        profile = platform['profileId']
        if profile not in MODALITY:
            raise RecipeError(f'unknown profile {profile!r}')
        if len(outcome) != 1 or outcome not in OUTCOMES[claim['kind']]:
            raise RecipeError(f'{claim_id}: outcome {outcome!r} is not permitted')
        if end > scenario['missionEndMs']:
            raise RecipeError(f'{claim_id}: observation after the end of the mission')
        for time in range(start, end, WINDOW_MS):
            key = (time, platform_id, claim_id)
            if key in rows:
                raise RecipeError(f'{claim_id}: two outcomes of {platform_id} at {time} ms')
            contact = claim['contactId']
            rows[key] = {
                'observationId':
                    f"{contact}.{time // WINDOW_MS}.{platform_id}.{SUFFIX[claim['kind']]}",
                'eventTimeMs': time,
                'platformId': platform_id,
                'claimId': claim_id,
                'contactId': contact,
                'profileId': profile,
                'channelId': f'{platform_id}.{MODALITY[profile]}',
                'modeledOutcome': outcome,
            }
    return [rows[key] for key in sorted(rows)]


def count_roots(rows, platforms):
    """Return the positive and negative roots and their modalities (RSD-FUS-03a, RSD-FUS-05a)."""
    roots = [{(row['profileId'], platforms[row['platformId']]['buildClass'])
              for row in rows if row['modeledOutcome'] in outcomes}
             for outcomes in (POSITIVE, NEGATIVE)]
    return tuple(map(len, roots)) + tuple(len({profile for profile, _ in part}) for part in roots)


def check_reference(scenario, rows):
    """Check the acceptance conditions of RSD Section 3.11."""
    platforms = index(scenario['platforms'], 'platformId')
    by_claim = {}
    for row in rows:
        by_claim.setdefault(row['claimId'], {}).setdefault(row['eventTimeMs'], []).append(row)
    for claim, start, end, *expected in REFERENCE_WINDOWS:
        for time in range(to_ms(start), to_ms(end), WINDOW_MS):
            found = count_roots(by_claim.get(claim, {}).get(time, []), platforms)
            if found != tuple(expected):
                raise RecipeError(
                    f'{claim} at {time} ms has {found[0]} positive and {found[1]} negative roots '
                    f'with {found[2]} and {found[3]} modalities, expected {expected}')
    for claim, expected in REFERENCE_ROOTS.items():
        every = [row for part in by_claim.get(claim, {}).values() for row in part]
        if not every or count_roots(every, platforms)[:2] != expected:
            raise RecipeError(f'{claim} does not have {expected[0]} positive and {expected[1]} '
                              'negative roots over the run')
    for row in rows:
        platform = platforms[row['platformId']]
        if row['eventTimeMs'] >= to_ms(DECISION_START) and (
                platform['groupId'] == DECISION_GROUP or
                row['platformId'] in DECISION_PLATFORMS):
            raise RecipeError(f"{row['observationId']}: the platform depends on the recorded "
                              'decisions after 23:00 (RSD-EXP-14e)')


def render(scenario, recipe):
    """Return the checked content of observations.jsonl."""
    rows = generate(scenario, recipe)
    if scenario['scenarioId'] == 'reference':
        check_reference(scenario, rows)
    return ''.join(json.dumps(row) + '\n' for row in rows).encode('utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n', 1)[0])
    parser.add_argument('--scenario', type=Path, required=True)
    parser.add_argument('--recipe', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--check', action='store_true', help='compare FILE and write nothing')
    args = parser.parse_args()
    try:
        content = render(json.loads(args.scenario.read_text(encoding='utf-8')),
                         json.loads(args.recipe.read_text(encoding='utf-8')))
    except RecipeError as error:
        print(f'make_observations: {error}', file=sys.stderr)
        return 1
    rows = content.count(b'\n')
    if args.check:
        same = args.out.is_file() and args.out.read_bytes() == content
        print(f'{args.out}: {rows} rows, {"up to date" if same else "DIFFERENT"}')
        return 0 if same else 1
    args.out.write_bytes(content)
    print(f'{args.out}: {rows} rows')
    return 0


if __name__ == '__main__':
    sys.exit(main())
