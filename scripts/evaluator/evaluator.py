#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Independent evaluator of TULPAR runs, outside M-SIM and the agents.

The evaluator is the only program that opens oracle.json (RSD-EXP-17a). It reads files and prints
its result; it writes no file, starts no process and opens no connection (RSD-EXP-17b).
tools/check_static.py enforces both.

  evaluator.py digest FILE   SHA-384 digest of the exact bytes of a file (RSD-EXP-16e), for the
                             input manifest, so that no other program opens oracle.json

The predicates of oracle.json (RSD-EXP-15) are evaluated from gate G4 on.
"""
import argparse
import hashlib
import sys
from pathlib import Path


def digest(path):
    return hashlib.sha384(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('digest', help='print the SHA-384 digest of a file').add_argument(
        'file', type=Path)
    args = parser.parse_args()
    try:
        print(digest(args.file))
    except OSError as error:
        parser.exit(1, f'{args.file}: {error.strerror}\n')
    return 0


if __name__ == '__main__':
    sys.exit(main())
