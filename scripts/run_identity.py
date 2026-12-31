#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""RunId of a run, computed independently of the C++ code of M-SIM (RSD-EXP-16c).

The RunId is the SHA-384 digest of the canonical encoding of the scenario digest, the policy
digest, the seed (uint32), the run number (uint64) and the session label (text). Integers are
big-endian; a digest and the label carry a uint32 length (RSD-IFC-03a to RSD-IFC-03c).

Usage: scripts/run_identity.py --scenario FILE --policy FILE [--seed N] [--run N] [--label TEXT]
"""
import argparse
import hashlib
import re
import struct
from pathlib import Path


def file_digest(content):
    """Return the digest of the exact bytes of a file (RSD-EXP-16e)."""
    return hashlib.sha384(content).hexdigest()


def run_id(scenario_digest, policy_digest, seed, run, label):
    """Return the RunId in 96 lowercase hexadecimal characters."""
    encoding = b''
    for digest in (scenario_digest, policy_digest):
        if not re.fullmatch('[0-9a-f]{96}', digest):
            raise ValueError(f'invalid digest {digest!r}')
        encoding += struct.pack('>I', 48) + bytes.fromhex(digest)
    text = label.encode('utf-8')
    encoding += struct.pack('>IQ', seed, run) + struct.pack('>I', len(text)) + text
    return hashlib.sha384(encoding).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n', 1)[0])
    parser.add_argument('--scenario', type=Path, required=True)
    parser.add_argument('--policy', type=Path, required=True)
    parser.add_argument('--seed', type=int, default=1)
    parser.add_argument('--run', type=int, default=1)
    parser.add_argument('--label', default='')
    args = parser.parse_args()
    print(run_id(file_digest(args.scenario.read_bytes()), file_digest(args.policy.read_bytes()),
                 args.seed, args.run, args.label))


if __name__ == '__main__':
    main()
