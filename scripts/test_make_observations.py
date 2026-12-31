#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of scripts/make_observations.py (RSD-EXP-14, RSD-EXP-02a)."""
import copy
import json
import sys
from collections import Counter
from pathlib import Path

import make_observations as mo

INPUTS = Path(__file__).resolve().parent.parent / 'module' / 'sim' / 'inputs' / 'reference'
SCENARIO = json.loads((INPUTS / 'scenario.json').read_text(encoding='utf-8'))
RECIPE = json.loads((INPUTS / 'observations.recipe.json').read_text(encoding='utf-8'))
ROWS = [json.loads(line) for line in mo.render(SCENARIO, RECIPE).splitlines()]


def rejected(change, reason):
    """Return true if the changed recipe is rejected with the given reason."""
    recipe = copy.deepcopy(RECIPE)
    change(recipe)
    try:
        mo.render(SCENARIO, recipe)
    except mo.RecipeError as error:
        if reason in str(error):
            return True
        print(f'  other reason: {error}')
    return False


def timed(recipe, claim, platform):
    """Return the first timed entry of a claim that names a platform."""
    return next(e for e in recipe['timed'] if e['claimId'] == claim and platform in e['platformIds'])


def one_minute():
    recipe = {'schemaVersion': 1, 'scenarioId': 'minute', 'single': [], 'opportunities': [],
              'timed': [{'claimId': c, 'platformIds': ['UAV-2', 'UAV-10'], 'outcome': o,
                         'from': '01:00', 'to': '02:00'}
                        for c, o in (('K1.type', 'T'), ('K1.exists', 'D'))]}
    scenario = dict(SCENARIO, scenarioId='minute', verificationOpportunities=[])
    rows = mo.generate(scenario, recipe)
    times = sorted({row['eventTimeMs'] for row in rows})
    order = [(row['platformId'], row['claimId']) for row in rows[:4]]
    return (set(Counter((r['platformId'], r['claimId']) for r in rows).values()) == {12}
            and len(rows) == 48 and times == list(range(60000, 120000, 5000))
            and order == [('UAV-10', 'K1.exists'), ('UAV-10', 'K1.type'),
                          ('UAV-2', 'K1.exists'), ('UAV-2', 'K1.type')])


def ordered():
    keys = [(r['eventTimeMs'], r['platformId'], r['claimId']) for r in ROWS]
    return keys == sorted(set(keys)) and len({r['observationId'] for r in ROWS}) == len(ROWS)


def after_decisions():
    late = [r for r in ROWS if r['eventTimeMs'] >= 23 * 60000]
    return len(late) == 12 and {(r['platformId'], r['claimId'], r['modeledOutcome'])
                                for r in late} == {('UAV-1', 'K4.exists', 'U')}


def s1_fixture():
    """UAV-6 contradicts K2 and K3 in the windows 60 to 77 and agrees on K2 from window 78."""
    found = {(r['claimId'], r['modeledOutcome'], r['eventTimeMs'] // 5000)
             for r in ROWS if r['platformId'] == 'UAV-6'}
    expected = {(c, o, w) for c, o in (('K2.exists', 'N'), ('K3.exists', 'D'), ('K3.type', 'U'))
                for w in range(60, 78)} | {('K2.exists', 'D', w) for w in range(78, 96)}
    return found == expected


def small_scenario():
    """Four platforms observe one contact once per window for one minute."""
    folder = INPUTS.parent / 'small'
    scenario, recipe = (json.loads((folder / name).read_text(encoding='utf-8'))
                        for name in ('scenario.json', 'observations.recipe.json'))
    content = mo.render(scenario, recipe)
    return (content.count(b'\n') == 48 and
            content == (folder / 'observations.jsonl').read_bytes())


CASES = [
    ('RSD-EXP-14b a one-minute interval gives 12 observations per source and claim', one_minute),
    ('RSD-EXP-14b rows are ordered by time, source and claim', ordered),
    ('RSD-EXP-14c K3 with three negative roots is rejected', lambda: rejected(
        lambda r: timed(r, 'K3.exists', 'USV-3')['platformIds'].remove('USV-3'),
        'K3.exists at 300000 ms has 1 positive and 3 negative roots')),
    ('RSD-EXP-14c two platforms of one root do not count twice', lambda: rejected(
        lambda r: timed(r, 'K6.exists', 'UAV-1')['platformIds'].append('UAV-2'),
        'K6.exists at 330000 ms has 2 positive')),
    ('RSD-EXP-14c an existence claim with the outcome T is rejected', lambda: rejected(
        lambda r: r['timed'][0].update(outcome='T'), "outcome 'T' is not permitted")),
    ('RSD-EXP-14c a type claim with the outcome D is rejected', lambda: rejected(
        lambda r: r['timed'][1].update(outcome='D'), "outcome 'D' is not permitted")),
    ('RSD-EXP-14c an unknown platform is rejected', lambda: rejected(
        lambda r: r['timed'][0]['platformIds'].append('UAV-20'), "unknown platform 'UAV-20'")),
    ('RSD-EXP-14c an unknown claim is rejected', lambda: rejected(
        lambda r: r['single'][0].update(claimId='K9.exists'), "unknown claim 'K9.exists'")),
    ('RSD-EXP-14c two outcomes of one source in one window are rejected', lambda: rejected(
        lambda r: r['timed'].append(dict(r['timed'][0], outcome='N')), 'two outcomes of UAV-2')),
    ('RSD-EXP-14c a time inside a window is rejected', lambda: rejected(
        lambda r: r['timed'][0].update({'from': '01:01'}), 'not the start of a window')),
    ('RSD-EXP-14c an observation after the mission is rejected', lambda: rejected(
        lambda r: r['single'][1].update(at='30:00'), 'after the end of the mission')),
    ('RSD-EXP-14c an unused opportunity is rejected', lambda: rejected(
        lambda r: r['opportunities'].pop(), 'every verification opportunity once')),
    ('RSD-EXP-14c an unknown field is rejected', lambda: rejected(
        lambda r: r['timed'][0].update(expected='Confirmed'), 'exactly the fields')),
    ('RSD-EXP-14d two generations are identical and the reference recipe gives 850 rows',
     lambda: mo.render(SCENARIO, RECIPE) == mo.render(SCENARIO, RECIPE) and len(ROWS) == 850),
    ('RSD-EXP-14d the committed observations.jsonl is the generated file',
     lambda: (INPUTS / 'observations.jsonl').read_bytes() == mo.render(SCENARIO, RECIPE)),
    ('RSD-EXP-14b RSD-EXP-14d the small recipe gives its committed file with 48 rows',
     small_scenario),
    ('RSD-EXP-14e the only input after 23:00 is the OPP-V3 observation of UAV-1', after_decisions),
    ('RSD-EXP-14e an observation of UAV-9 after 23:00 is rejected', lambda: rejected(
        lambda r: r['single'].append({'claimId': 'K5.exists', 'platformIds': ['UAV-9'],
                                      'outcome': 'D', 'at': '23:00'}), 'RSD-EXP-14e')),
    ('RSD-EXP-02a S1 is represented by the observations of UAV-6', s1_fixture),
]


def main():
    passed = 0
    for name, check in CASES:
        ok = check()
        passed += ok
        print(f'{"PASS" if ok else "FAIL"} {name}')
    print(f'test_make_observations: {passed}/{len(CASES)} passed')
    return 0 if passed == len(CASES) else 1


if __name__ == '__main__':
    sys.exit(main())
