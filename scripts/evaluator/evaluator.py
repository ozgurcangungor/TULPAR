#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Independent evaluator of TULPAR runs, outside M-SIM and the agents.

The evaluator is the only program that opens oracle.json (RSD-EXP-17a). It reads files and prints
its result; it writes no file, starts no process and opens no connection (RSD-EXP-17b).
tools/check_static.py enforces both.

  evaluator.py digest FILE   SHA-384 digest of the exact bytes of a file (RSD-EXP-16e), for the
                             input manifest, so that no other program opens oracle.json
  evaluator.py fixtures FILE the finding type through which each experiment type of a
                             harness.json is evaluated (RSD-EXP-01b)
  evaluator.py run ORACLE LOG
                             the content of test_results.json: a verdict for every predicate of
                             oracle.json on the run event log eventlog.jsonl (RSD-EXP-15b)

Exit status of run: 0 if the verdict is PASS, 2 if it is FAIL or INCONCLUSIVE. Every command ends
with 1 if a file cannot be used.
"""
import argparse
import hashlib
import json
import sys
from pathlib import Path

import predicates

# Finding type of each experiment type (RSD-EXP-01b). S6 is evaluated with its recovery; S7 leaves
# delivery and connectivity records only.
EVALUATED_THROUGH = {'S1': 'F1', 'S2': 'F2', 'S3': 'F3', 'S4': 'F3', 'S5': 'F3', 'S6': 'F2',
                     'S7': 'Delivery'}


def map_fixtures(harness):
    """Return {experiment type: finding type} for the fixture catalog of a harness file.

    The catalog must agree with RSD-EXP-01b, and every signed fixture must belong to a type of the
    catalog that signed fixtures represent; otherwise a ValueError names the entry.
    """
    result, signed = {}, set()
    for entry in harness['experimentTypes']:
        name, through = entry['experimentType'], entry['evaluatedThrough']
        if name in result:
            raise ValueError(f'{name} is listed twice')
        if EVALUATED_THROUGH.get(name) != through:
            raise ValueError(f'{name} is not evaluated through {through}')
        result[name] = through
        if entry['representedBy'] == 'SignedFixtures':
            signed.add(name)
    for fixture in harness['signedFixtures']:
        if fixture['experimentType'] not in signed:
            raise ValueError(f"signed fixture of {fixture['experimentType']}, which has none")
    return result


def sha384(content):
    return hashlib.sha384(content).hexdigest()


def digest(path):
    return sha384(path.read_bytes())


def run(oracle_path, log_path):
    """Return the results of a run with the digests of the two files they come from."""
    oracle_bytes, log_bytes = oracle_path.read_bytes(), log_path.read_bytes()
    try:
        oracle = predicates.load_oracle(oracle_bytes)
    except ValueError as error:
        raise ValueError(f'{oracle_path}: {error}') from error
    try:
        results = predicates.judge_run(oracle, log_bytes)
    except ValueError as error:
        raise ValueError(f'{log_path}: {error}') from error
    return {'schemaVersion': 1, 'oracleDigest': sha384(oracle_bytes),
            'eventLogDigest': sha384(log_bytes), **results}


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('digest', help='print the SHA-384 digest of a file').add_argument(
        'file', type=Path)
    commands.add_parser('fixtures', help='map the experiment types to finding types').add_argument(
        'file', type=Path)
    command = commands.add_parser('run', help='evaluate the predicates on a run event log')
    command.add_argument('oracle', type=Path)
    command.add_argument('log', type=Path)
    args = parser.parse_args()
    if args.command == 'run':
        try:
            results = run(args.oracle, args.log)
        except OSError as error:
            parser.exit(1, f'{error.filename}: {error.strerror}\n')
        except ValueError as error:
            parser.exit(1, f'{error}\n')
        print(json.dumps(results, indent=2))
        return 0 if results['verdict'] == predicates.PASS else 2
    try:
        if args.command == 'digest':
            print(digest(args.file))
        else:
            for name, through in map_fixtures(json.loads(args.file.read_bytes())).items():
                print(name, through)
    except OSError as error:
        parser.exit(1, f'{args.file}: {error.strerror}\n')
    except KeyError as error:
        parser.exit(1, f'{args.file}: field {error} missing\n')
    except ValueError as error:
        parser.exit(1, f'{args.file}: {error}\n')
    return 0


if __name__ == '__main__':
    sys.exit(main())
