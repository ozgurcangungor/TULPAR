#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Generates tulpar-cry-test-vectors.h, the test vectors of the M-CRY crypto tests (RSD-CRY-01).

Published vectors come from two pinned sources, checked out with only the files listed below:

  NIST ACVP-Server, https://github.com/usnistgov/ACVP-Server, commit ACVP_COMMIT,
    gen-val/json-files/{ML-KEM-keyGen-FIPS203,ML-KEM-encapDecap-FIPS203,ML-DSA-keyGen-FIPS204,
    SHA2-384-1.0}/internalProjection.json
  Project Wycheproof, https://github.com/C2SP/wycheproof, commit WYCHEPROOF_COMMIT,
    testvectors_v1/{mlkem_1024_test,mldsa_87_sign_seed_test,mldsa_87_verify_test,
    hkdf_sha384_test}.json

Supporting values (names kSup...), which no source publishes, are computed here with Python's
hashlib and hmac modules. The tests that use them are supporting tests, not acceptance checks.

Usage:
  python3 -I tulpar-cry-test-vectors.py --wycheproof DIR --acvp DIR > tulpar-cry-test-vectors.h
  clang-format -i tulpar-cry-test-vectors.h
"""
import argparse
import hashlib
import hmac
import json
import subprocess
import sys
from pathlib import Path

ACVP_COMMIT = '975de31eb83d87039ec88934fdc47d8c312b892d'
WYCHEPROOF_COMMIT = '65ca494727a52944c204441c860b039e6786b99b'
CHUNK = 64

# Inputs of the supporting values. The tests build the same inputs.
LONG_KEY = bytes([0xaa]) * 10000
LONG_KEY_DATA = b'Test Using Larger Than Block-Size Key - Hash Key First'
LONG_SALT_IKM = bytes([0x0b]) * 22
LONG_SALT = bytes([0xaa]) * 10000
LONG_SALT_INFO = b'TULPAR'
DRBG_SEED = bytes([0x11]) * 48


def fail(message):
    sys.exit(f'tulpar-cry-test-vectors.py: {message}')


def check_checkout(clone, expected):
    """The checkout is at the pinned commit and has no local changes."""
    git = ['git', '-C', str(clone)]
    actual = subprocess.run(git + ['rev-parse', 'HEAD'],
                            capture_output=True, text=True, check=True).stdout.strip()
    if actual != expected:
        fail(f'{clone} is at {actual}, expected {expected}')
    changed = subprocess.run(git + ['status', '--porcelain', '--untracked-files=no'],
                             capture_output=True, text=True, check=True).stdout
    if changed:
        fail(f'{clone} has local changes:\n{changed}')


def load(path):
    return json.loads(Path(path).read_text(encoding='utf-8'))


def find(data, tc_id):
    """Return (group, test) of the test case with the given tcId."""
    for group in data['testGroups']:
        for test in group['tests']:
            if test['tcId'] == tc_id:
                return group, test
    fail(f'tcId {tc_id} not found')


def require(condition, message):
    if not condition:
        fail(message)


def hkdf_sha384(ikm, salt, info, length):
    """HKDF-SHA-384 (RFC 5869); hmac hashes a key longer than the block first (RFC 2104)."""
    prk = hmac.new(salt or bytes(48), ikm, hashlib.sha384).digest()
    okm, block = b'', b''
    for i in range((length + 47) // 48):
        block = hmac.new(prk, block + info + bytes([i + 1]), hashlib.sha384).digest()
        okm += block
    return okm[:length]


def hmac_drbg_sha384(seed, length):
    """First output of HMAC_DRBG with SHA-384 (NIST SP 800-90A), instantiated with the seed as its
    seed material and no nonce or personalization string, as Botan's initialize_with does."""
    def mac(key, data):
        return hmac.new(key, data, hashlib.sha384).digest()

    def update(key, value, data):
        key = mac(key, value + b'\x00' + data)
        value = mac(key, value)
        if data:
            key = mac(key, value + b'\x01' + data)
            value = mac(key, value)
        return key, value

    key, value = update(bytes(48), bytes([1]) * 48, seed)
    out = b''
    while len(out) < length:
        value = mac(key, value)
        out += value
    return out[:length]


def collect(wycheproof, acvp):
    """Return a list of (name, comment, hex, size) in output order. The size is the length in
    bytes, ('less', n) for fewer than n bytes, or None when the vector has no fixed length."""
    out = []
    acvp_files = Path(acvp) / 'gen-val' / 'json-files'
    acvp_tag = f'ACVP-Server {ACVP_COMMIT[:12]}'

    sha = load(acvp_files / 'SHA2-384-1.0' / 'internalProjection.json')
    group, test = find(sha, 134)
    require(group['testType'] == 'AFT' and test['len'] == 0 and test['msg'] == '',
            'SHA2-384 tcId 134 is not the empty message')
    out += [('kAcvpSha384EmptyMd', f'{acvp_tag}, SHA2-384-1.0 tcId 134: digest of the empty message',
             test['md'], 48)]

    keygen = load(acvp_files / 'ML-KEM-keyGen-FIPS203' / 'internalProjection.json')
    group, test = find(keygen, 51)
    require(group['parameterSet'] == 'ML-KEM-1024', 'ML-KEM keyGen tcId 51 is not ML-KEM-1024')
    where = f'{acvp_tag}, ML-KEM-keyGen-FIPS203 tcId 51'
    out += [('kAcvpMlKemKeyGenD', f'{where}: d', test['d'], 32),
            ('kAcvpMlKemKeyGenZ', f'{where}: z', test['z'], 32),
            ('kAcvpMlKemKeyGenEk', f'{where}: ek', test['ek'], 1568)]

    encap = load(acvp_files / 'ML-KEM-encapDecap-FIPS203' / 'internalProjection.json')
    group, test = find(encap, 51)
    require(group['parameterSet'] == 'ML-KEM-1024' and group['function'] == 'encapsulation',
            'ML-KEM encapDecap tcId 51 is not an ML-KEM-1024 encapsulation')
    where = f'{acvp_tag}, ML-KEM-encapDecap-FIPS203 tcId 51'
    out += [('kAcvpMlKemEncapEk', f'{where}: ek', test['ek'], 1568),
            ('kAcvpMlKemEncapM', f'{where}: m', test['m'], 32),
            ('kAcvpMlKemEncapC', f'{where}: c', test['c'], 1568),
            ('kAcvpMlKemEncapK', f'{where}: k', test['k'], 32)]
    group, test = find(encap, 159)
    require(group['parameterSet'] == 'ML-KEM-1024' and group['function'] == 'encapsulationKeyCheck'
            and test['testPassed'] is False, 'ML-KEM encapDecap tcId 159 is not a failing key check')
    out += [('kAcvpMlKemBadEk',
             f'{acvp_tag}, ML-KEM-encapDecap-FIPS203 tcId 159: ek that fails the modulus check',
             test['ek'], 1568)]

    dsa = load(acvp_files / 'ML-DSA-keyGen-FIPS204' / 'internalProjection.json')
    group, test = find(dsa, 51)
    require(group['parameterSet'] == 'ML-DSA-87', 'ML-DSA keyGen tcId 51 is not ML-DSA-87')
    where = f'{acvp_tag}, ML-DSA-keyGen-FIPS204 tcId 51'
    out += [('kAcvpMlDsaKeyGenSeed', f'{where}: seed', test['seed'], 32),
            ('kAcvpMlDsaKeyGenPk', f'{where}: pk', test['pk'], 2592)]

    wp_files = Path(wycheproof) / 'testvectors_v1'
    wp_tag = f'Wycheproof {WYCHEPROOF_COMMIT[:12]}'

    kem = load(wp_files / 'mlkem_1024_test.json')
    for name, tc_id in (('Valid', 2), ('Reject', 194)):
        group, test = find(kem, tc_id)
        require(group['parameterSet'] == 'ML-KEM-1024' and test['result'] == 'valid',
                f'mlkem_1024_test tcId {tc_id} is not a valid ML-KEM-1024 case')
        where = f'{wp_tag}, mlkem_1024_test.json tcId {tc_id}'
        out += [(f'kWpMlKem{name}Seed', f'{where}: seed d || z', test['seed'], 64),
                (f'kWpMlKem{name}Ek', f'{where}: ek', test['ek'], 1568),
                (f'kWpMlKem{name}C', f'{where}: c', test['c'], 1568),
                (f'kWpMlKem{name}K', f'{where}: K', test['K'], 32)]

    sign = load(wp_files / 'mldsa_87_sign_seed_test.json')
    verify = load(wp_files / 'mldsa_87_verify_test.json')
    sign_group, sign_test = find(sign, 1)
    require(sign_group is sign['testGroups'][0], 'sign tcId 1 is not in testGroups[0]')
    require('ctx' not in sign_test and sign_test['result'] == 'valid',
            'sign tcId 1 is not a valid signature with the empty context')
    where = f'{wp_tag}, mldsa_87_sign_seed_test.json'
    out += [('kWpMlDsaSeed', f'{where} testGroups[0]: privateSeed', sign_group['privateSeed'], 32),
            ('kWpMlDsaPk', f'{where} testGroups[0]: publicKey', sign_group['publicKey'], 2592),
            ('kWpMlDsaMsg', f'{where} tcId 1: msg', sign_test['msg'], None),
            ('kWpMlDsaSig', f'{where} tcId 1: deterministic sig', sign_test['sig'], 4627)]
    for name, tc_id, size in (('Short', 6, ('less', 4627)), ('Flipped', 8, 4627)):
        group, test = find(verify, tc_id)
        require(group['publicKey'] == sign_group['publicKey'], f'verify tcId {tc_id} uses another key')
        require(test['msg'] == sign_test['msg'] and test['result'] == 'invalid',
                f'verify tcId {tc_id} is not an invalid signature over the sign tcId 1 message')
        out += [(f'kWpMlDsa{name}Sig',
                 f'{wp_tag}, mldsa_87_verify_test.json tcId {tc_id}: {test["comment"]}',
                 test['sig'], size)]

    hkdf = load(wp_files / 'hkdf_sha384_test.json')
    group, test = find(hkdf, 70)
    require(test['result'] == 'valid' and test['size'] == 48, 'hkdf tcId 70 is not a valid 48-byte case')
    where = f'{wp_tag}, hkdf_sha384_test.json tcId 70'
    out += [('kWpHkdfIkm', f'{where}: ikm', test['ikm'], None),
            ('kWpHkdfSalt', f'{where}: salt', test['salt'], None),
            ('kWpHkdfInfo', f'{where}: info', test['info'], None),
            ('kWpHkdfOkm', f'{where}: okm (48 bytes)', test['okm'], 48)]
    group, test = find(hkdf, 52)
    require(test['result'] == 'valid' and test['salt'] == '' and test['size'] == 64,
            'hkdf tcId 52 is not a valid 64-byte case with an empty salt')
    where = f'{wp_tag}, hkdf_sha384_test.json tcId 52 (empty salt)'
    out += [('kWpHkdfEmptySaltIkm', f'{where}: ikm', test['ikm'], 32),
            ('kWpHkdfEmptySaltInfo', f'{where}: info', test['info'], 20),
            ('kWpHkdfEmptySaltOkm', f'{where}: okm (64 bytes)', test['okm'], 64)]

    tag = hmac.new(LONG_KEY, LONG_KEY_DATA, hashlib.sha384).hexdigest()
    okm = hkdf_sha384(LONG_SALT_IKM, LONG_SALT, LONG_SALT_INFO, 48).hex()
    drbg = hmac_drbg_sha384(DRBG_SEED, 64).hex()
    out += [('kSupHmacLongKeyTag',
             'Supporting value: HMAC-SHA-384 with a key of 10000 bytes 0xaa over '
             '"Test Using Larger Than Block-Size Key - Hash Key First"', tag, 48),
            ('kSupHkdfLongSaltOkm',
             'Supporting value: HKDF-SHA-384 of 22 bytes 0x0b with a salt of 10000 bytes 0xaa and '
             'the info "TULPAR", 48 bytes', okm, 48),
            ('kSupDrbgFirst64',
             'Supporting value: first 64 bytes of HMAC_DRBG with SHA-384 (NIST SP 800-90A) whose '
             'seed material is 48 bytes 0x11', drbg, 64)]
    return out


def render(entries):
    lines = [
        '/*',
        ' * Copyright (c) 2026 TULPAR project team',
        ' *',
        ' * SPDX-License-Identifier: GPL-2.0-only',
        ' */',
        '',
        '// Generated by module/test/tulpar-cry-test-vectors.py; do not edit by hand.',
        '//',
        '// Published vectors:',
        '//   NIST ACVP-Server, https://github.com/usnistgov/ACVP-Server,',
        f'//     commit {ACVP_COMMIT}',
        '//     (software of NIST employees, not subject to copyright in the United States)',
        '//   Project Wycheproof, https://github.com/C2SP/wycheproof,',
        f'//     commit {WYCHEPROOF_COMMIT} (Apache License 2.0)',
        '// Supporting values (kSup...): computed by the generator with Python\'s hashlib and hmac.',
        '',
        '#ifndef TULPAR_CRY_TEST_VECTORS_H',
        '#define TULPAR_CRY_TEST_VECTORS_H',
        '',
        '#include <string_view>',
        '',
        'namespace ns3',
        '{',
        'namespace tulpar',
        '{',
        '/**',
        ' * @ingroup tulpar-tests',
        ' * Test vectors of the M-CRY crypto tests (RSD-CRY-01), as hexadecimal strings.',
        ' */',
        'namespace vectors',
        '{',
    ]
    for name, comment, value, size in entries:
        value = value.lower()  # ACVP writes upper-case hexadecimal, Wycheproof lower-case
        require(len(value) % 2 == 0 and all(c in '0123456789abcdef' for c in value),
                f'{name} is not hexadecimal')
        require(comment.isascii(), f'the comment of {name} is not ASCII')
        lines.append('')
        lines.append(f'/// {comment}')
        chunks = [value[i:i + CHUNK] for i in range(0, len(value), CHUNK)] or ['']
        lines.append(f'constexpr std::string_view {name} =')
        lines += [f'    "{chunk}"' for chunk in chunks[:-1]]
        lines.append(f'    "{chunks[-1]}";')
        if isinstance(size, int):
            require(len(value) == 2 * size, f'{name} has {len(value) // 2} bytes, expected {size}')
            lines.append(f'static_assert({name}.size() == 2 * {size});')
        elif size is not None:
            require(len(value) < 2 * size[1], f'{name} is not shorter than {size[1]} bytes')
            lines.append(f'static_assert({name}.size() < 2 * {size[1]});')
    lines += [
        '',
        '} // namespace vectors',
        '} // namespace tulpar',
        '} // namespace ns3',
        '',
        '#endif // TULPAR_CRY_TEST_VECTORS_H',
    ]
    return '\n'.join(lines) + '\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--wycheproof', required=True, help='checkout of C2SP/wycheproof')
    parser.add_argument('--acvp', required=True, help='checkout of usnistgov/ACVP-Server')
    args = parser.parse_args()
    check_checkout(args.wycheproof, WYCHEPROOF_COMMIT)
    check_checkout(args.acvp, ACVP_COMMIT)
    sys.stdout.write(render(collect(args.wycheproof, args.acvp)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
