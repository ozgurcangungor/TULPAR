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

The predicates of oracle.json (RSD-EXP-15) are evaluated from gate G4 on.
"""
import argparse
import hashlib
import json
import sys
from pathlib import Path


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


def digest(path):
    return hashlib.sha384(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('digest', help='print the SHA-384 digest of a file').add_argument(
        'file', type=Path)
    commands.add_parser('fixtures', help='map the experiment types to finding types').add_argument(
        'file', type=Path)
    args = parser.parse_args()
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
