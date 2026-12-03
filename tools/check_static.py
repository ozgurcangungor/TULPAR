#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Static checks of the TULPAR agent code (gate G0 and every pull request).

Checks, with the requirement each one serves:
  harness     MD9 / RSD-SIM-02a  no agent file includes a harness or ground-truth header
  module      RSD Table 4.25     a module includes only its own, common and M-CRY headers
  delivery_boundary RSD-NET-03a no direct M-DEL dependency on M-EVS or M-SEC
  lsc         MD19               the LSC includes and links no other agent module
  wall_clock  RSD-SIM-01a        no wall-clock or unseeded random call in agent code
  cmake       all of the above   the static targets link only what the rules allow
  routing     RSD-NET-01a        no ns-3 routing protocol is installed: every InternetStackHelper gets static
                                 routing with no route added, and no routing helper or route call appears
  crypto      RSD-CRY-01e        Botan 3.13.0 is built from third_party and linked into the simulation only
                                 through the M-CRY crypto core, the only code that includes it
  crypto_rng  RSD-SIM-01c        the vendored Botan has no generator that seeds itself
  viewer      RSD-SIM-03a        the viewer includes project code only from its own display tree
  lsc_disable RSD-SAF-01b        no interface from M-SEC or M-MIS can disable the LSC: the LSC declares no
                                 disabling member, and no agent code outside the LSC names the LSC class
                                 or a call that disables, suspends or bypasses it

The cmake rule reads the DEPS of tulpar_static_target and every later target_link_libraries call.
Exit status 0 when no rule is violated, 1 otherwise. Rules: tools/deps_rules.json.
"""
import argparse
import fnmatch
import json
import posixpath
import re
import sys
from pathlib import Path

INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)
SOURCE_SUFFIXES = {'.h', '.hpp', '.cc', '.cpp'}
LSC_DISABLE_VERB = r'(?:Disable|Deactivate|Suspend|Pause|Bypass|Inhibit|Override|Mute|Kill|Shutdown|SwitchOff|TurnOff|SetEnabled|SetActive)'
LSC_NAME = r'(?:Lsc|LSC|LocalSafety)'
LSC_DISABLE_MEMBER = re.compile(r'\b' + LSC_DISABLE_VERB + r'\w*\s*\(')
LSC_DISABLE_CALL = re.compile(r'\b\w*' + LSC_DISABLE_VERB + r'\w*' + LSC_NAME + r'\w*|\b\w*' + LSC_NAME + r'\w*'
                              + LSC_DISABLE_VERB + r'\w*|\b(?:Lsc|LSC)_?(?:Off|Disabled?)\b')
LSC_CLASS = re.compile(r'\bLscModule\b')


def strip_comments(text):
    # A string literal is kept whole, so "a//b" in an include path is not taken for a comment.
    text = re.sub(r'"(?:\\.|[^"\\\n])*"|/\*.*?\*/',
                  lambda m: m.group(0) if m.group(0).startswith('"') else '\n' * m.group(0).count('\n'),
                  text, flags=re.S)
    return re.sub(r'"(?:\\.|[^"\\\n])*"|//[^\n]*',
                  lambda m: m.group(0) if m.group(0).startswith('"') else '', text)


def strip_strings(text):
    return re.sub(r'"(?:\\.|[^"\\\n])*"', '""', text)


class Checker:
    def __init__(self, root, rules):
        self.root = Path(root).resolve()
        self.rules = rules
        self.parts = {name: (self.root / rel).resolve() for name, rel in rules['parts'].items()}
        self.violations = []
        self.headers = {}
        for name, path in self.parts.items():
            for h in sorted(path.rglob('*.h')):
                self.headers.setdefault(h.name, []).append(name)

    def part_of(self, path):
        path = Path(path).resolve()
        for name, base in self.parts.items():
            if base == path or base in path.parents:
                return name
        return None

    def fail(self, rule, where, message):
        self.violations.append((rule, where, message))

    def rule_for(self, src_part, dst_part):
        if dst_part in ('sim',):
            return 'harness'
        if src_part == 'lsc':
            return 'lsc'
        if src_part == 'sec' and dst_part == 'mis':
            return 'sec_motion'
        if src_part == 'del' and dst_part in ('evs', 'sec'):
            return 'delivery_boundary'
        return 'module'

    def check_file(self, path, part):
        text = path.read_text(encoding='utf-8', errors='replace')
        rel = path.relative_to(self.root)
        allowed = set(self.rules['may_include'][part])
        is_agent = part in self.rules['agent_parts']
        code = strip_comments(text)
        for m in INCLUDE.finditer(code):
            delim, name = m.group(1), m.group(2)
            line = code.count('\n', 0, m.start()) + 1
            where = f'{rel}:{line}'
            normalized_name = posixpath.normpath(name)
            if normalized_name.startswith('ns3/'):
                if is_agent and normalized_name in self.rules['harness_ns3_headers']:
                    self.fail('harness', where, f'includes harness header {name}')
                continue
            targets = []
            if delim == '"':
                candidate = (path.parent / name).resolve()
                if candidate.exists():
                    targets = [self.part_of(candidate)]
                elif Path(name).name in self.headers and '/' not in name:
                    targets = self.headers[Path(name).name]
            elif Path(name).name in self.headers and name.startswith('tulpar'):
                targets = self.headers[Path(name).name]
            for dst in targets:
                if dst is None or dst in allowed:
                    continue
                self.fail(self.rule_for(part, dst), where, f'{part} includes {name} from {dst}')
        if is_agent:
            flat = strip_strings(code)
            for pattern in self.rules['wall_clock_patterns']:
                for m in re.finditer(pattern, flat):
                    line = flat.count('\n', 0, m.start()) + 1
                    self.fail('wall_clock', f'{rel}:{line}', f'matches {pattern!r}')

    def check_bridge(self):
        """RSD-SIM-03c/d: bridge schema headers depend on the standard library only."""
        bridge = self.root / self.rules['bridge']['dir']
        for path in sorted(bridge.rglob('*')):
            if path.suffix not in SOURCE_SUFFIXES:
                continue
            code = strip_comments(path.read_text(encoding='utf-8'))
            for match in INCLUDE.finditer(code):
                delimiter, name = match.groups()
                if delimiter != '<' or '/' in name or name in self.headers:
                    line = code.count('\n', 0, match.start()) + 1
                    self.fail('bridge', f'{path.relative_to(self.root)}:{line}',
                              f'bridge includes {name}')

    def check_viewer(self):
        """RSD-SIM-03a: keep agent and simulator interfaces out of the display-only viewer."""
        rule = self.rules['viewer']
        module = (self.root / rule['project_root']).resolve()
        viewer = (self.root / rule['dir']).resolve()
        excluded = [(self.root / d).resolve() for d in rule['exclude_dirs']]
        for path in sorted(viewer.rglob('*')):
            if path.suffix not in SOURCE_SUFFIXES or any(d in path.resolve().parents for d in excluded):
                continue
            code = strip_comments(path.read_text(encoding='utf-8'))
            for match in INCLUDE.finditer(code):
                _, name = match.groups()
                header = Path(name)
                candidate = (path.parent / header).resolve()
                outside_viewer = candidate.is_relative_to(module) and not candidate.is_relative_to(viewer)
                if any(part in header.parts for part in rule['forbidden_path_parts']) \
                        or header.name in self.headers or outside_viewer:
                    line = code.count('\n', 0, match.start()) + 1
                    self.fail('viewer', f'{path.relative_to(self.root)}:{line}',
                              f'RSD-SIM-03a: viewer includes {name}')

    def check_mesh_core_sources(self):
        """RSD-NET-01a: scan every source and private header of the mesh core target."""
        cmake = self.root / 'module' / 'CMakeLists.txt'
        target = static_targets(strip_cmake_comments(cmake.read_text(encoding='utf-8'))).get(
            'tulpar_mesh_core')
        if target is None:
            return  # check_cmake reports the missing target.

        def module_path(token):
            token = token.replace('${TULPAR_DIR}', cmake.parent.as_posix())
            return (cmake.parent / token).resolve()

        members = {module_path(token) for token in target['SOURCES']}
        include_dirs = [module_path(token) for token in target['INCLUDE']]
        for path in sorted(members):
            if not path.is_relative_to(self.root) or not path.is_file():
                self.fail('mesh_core', 'module/CMakeLists.txt', f'cannot scan mesh core source {path}')
                continue
            code = strip_comments(path.read_text(encoding='utf-8', errors='replace'))
            for match in INCLUDE.finditer(code):
                delim, name = match.groups()
                if delim == '<' and '/' not in name and name not in self.headers:
                    continue
                local = next((candidate for directory in [path.parent, *include_dirs]
                              if (candidate := (directory / name).resolve()).is_file()), None)
                if delim == '"' and local in members:
                    continue
                line = code.count('\n', 0, match.start()) + 1
                self.fail('mesh_core', f'{path.relative_to(self.root)}:{line}',
                          f'mesh core includes {name} outside its declared sources')

    def check_sources(self):
        self.check_lsc_disable()
        self.check_mesh_core_sources()
        count = 0
        for part, base in self.parts.items():
            for path in sorted(base.rglob('*')):
                if path.suffix in SOURCE_SUFFIXES:
                    self.check_file(path, part)
                    count += 1
        self.check_bridge()
        self.check_viewer()
        return count

    def check_cmake(self):
        cmake = self.root / 'module' / 'CMakeLists.txt'
        text = strip_cmake_comments(cmake.read_text(encoding='utf-8'))
        targets = self.rules['cmake_targets']
        declared = {name: target['DEPS'] for name, target in static_targets(text).items()}
        for n in sorted(set(targets) - set(declared)):
            self.fail('cmake', 'module/CMakeLists.txt', f'target {n} not found')
        for name, deps in declared.items():
            part = targets.get(name)
            if part is None:
                self.fail('cmake', 'module/CMakeLists.txt', f'unknown static target {name}')
                continue
            allowed = set(self.rules['may_include'][part])
            for d in deps:
                if d in ('tulpar', '${libtulpar}'):
                    self.fail('harness', 'module/CMakeLists.txt', f'{name} links the harness library')
                elif d in targets and targets[d] not in allowed:
                    self.fail(self.rule_for(part, targets[d]), 'module/CMakeLists.txt', f'{name} links {d}')
        if declared.get('tulpar_mesh_core'):
            self.fail('mesh_core', 'module/CMakeLists.txt', 'tulpar_mesh_core links another target')
        return declared

    def check_crypto(self):
        """RSD-CRY-01e and RSD-SIM-01c: how the vendored Botan is built, linked and included."""
        spec = self.rules['botan_build']
        cmake_rel = 'module/CMakeLists.txt'
        header_rel = f"{spec['dir']}/botan_all.h"
        header = self.root / header_rel
        if not header.is_file():
            self.fail('crypto', header_rel, 'the vendored Botan header is missing')
        else:
            text = header.read_text(encoding='utf-8', errors='replace')
            version = []
            for part in ('MAJOR', 'MINOR', 'PATCH'):
                m = re.search(r'^\s*#\s*define\s+BOTAN_VERSION_' + part + r'\s+(\d+)', text, re.M)
                version.append(int(m.group(1)) if m else None)
            if version != spec['version']:
                self.fail('crypto', header_rel, f'Botan version {version}, expected {spec["version"]}')
            for macro in spec['forbidden_macros']:
                for m in re.finditer(r'^\s*#\s*define\s+(' + macro + r')\b', text, re.M):
                    self.fail('crypto_rng', f'{header_rel}:{text.count(chr(10), 0, m.start()) + 1}',
                              f'defines {m.group(1)}')

        cmake = strip_cmake_comments((self.root / cmake_rel).read_text(encoding='utf-8'))
        targets = static_targets(cmake)
        variables = {m.group(1): m.group(2)
                     for m in re.finditer(r'\bset\(\s*(\w+)\s+([^\s)]+)\s*\)', cmake)}
        sources = [s.replace('${TULPAR_BOTAN_DIR}', variables.get('TULPAR_BOTAN_DIR', ''))
                   for s in targets.get(spec['target'], {}).get('SOURCES', [])]
        if not any(s.endswith(f"{spec['dir']}/botan_all.cpp") for s in sources):
            self.fail('crypto', cmake_rel, f"{spec['target']} does not build {spec['dir']}/botan_all.cpp")
        linked = spec['target']
        for name in spec['chain']:
            if linked not in targets.get(name, {}).get('DEPS', []):
                self.fail('crypto', cmake_rel, f'{name} does not link {linked}')
            linked = name
        if not any(tokens[:1] == [spec['library']] and linked in tokens[1:]
                   for tokens in (body.split() for _, body in cmake_calls(cmake, 'target_link_libraries'))):
            self.fail('crypto', cmake_rel, f"the library {spec['library']} does not link {linked}")

        botan = re.compile(r'(?i)botan')
        for name, target in targets.items():
            for dep in target['DEPS']:
                if botan.search(dep) and not (name == spec['chain'][0] and dep == spec['target']):
                    self.fail('crypto', cmake_rel, f'{name} links {dep}')
        for func in ('build_lib', 'target_link_libraries'):
            for _, body in cmake_calls(cmake, func):
                tokens = body.split()
                if tokens and tokens[0] not in targets:
                    for tok in tokens[1:]:
                        if botan.search(tok):
                            self.fail('crypto', cmake_rel, f'{tokens[0]} links {tok}')
        for m in re.finditer(r'(?i)\b(find_package|find_library|pkg_check_modules|pkg_search_module)'
                             r'\s*\([^)]*botan', cmake):
            self.fail('crypto', cmake_rel, f'looks for a system Botan with {m.group(1)}')

        include = re.compile(spec['include_pattern'])
        for path in sorted((self.root / 'module').rglob('*')):
            if path.suffix not in SOURCE_SUFFIXES:
                continue
            rel = path.relative_to(self.root).as_posix()
            if any(fnmatch.fnmatch(rel, pattern) for pattern in spec['includers']):
                continue
            code = strip_comments(path.read_text(encoding='utf-8', errors='replace'))
            for m in INCLUDE.finditer(code):
                if include.search(m.group(2)):
                    self.fail('crypto', f'{rel}:{code.count(chr(10), 0, m.start()) + 1}',
                              f'includes {m.group(2)}')


    def check_routing(self):
        """RSD-NET-01a: routing between nodes belongs to the overlay; IPv4 keeps only local delivery."""
        base = self.root / 'module'
        for path in sorted(base.rglob('*')):
            if path.suffix not in SOURCE_SUFFIXES:
                continue
            rel = path.relative_to(self.root)
            code = strip_comments(path.read_text(encoding='utf-8', errors='replace'))
            for pattern in self.rules['routing_patterns']:
                for m in re.finditer(pattern, code):
                    self.fail('routing', f'{rel}:{code.count(chr(10), 0, m.start()) + 1}', f'matches {pattern!r}')
            for m in re.finditer(r'\bInternetStackHelper\s+(\w+)\s*;', code):
                var, line = m.group(1), code.count('\n', 0, m.start()) + 1
                install = re.search(r'\b' + var + r'\s*\.\s*Install\s*\(', code[m.end():])
                static = re.search(r'\b' + var + r'\s*\.\s*SetRoutingHelper\s*\(\s*Ipv4StaticRoutingHelper\s*\(',
                                   code[m.end():])
                if install and not (static and static.start() < install.start()):
                    self.fail('routing', f'{rel}:{line}',
                              f'{var} is installed without SetRoutingHelper(Ipv4StaticRoutingHelper()) first')

    def check_lsc_disable(self):
        """RSD-SAF-01b: no interface from M-SEC or M-MIS can disable the LSC.

        The LSC offers no member that disables, suspends or bypasses it. Security, mission and
        the shared interface types never name the LSC class, so they hold no handle to it, and no
        agent code outside the LSC declares or calls an operation that disables the LSC. The agent
        root creates the LSC and stops it only with the whole agent (StopApplication).
        """
        def scan(part, pattern, what):
            for path in sorted(self.parts[part].rglob('*')):
                if path.suffix not in SOURCE_SUFFIXES:
                    continue
                code = strip_strings(strip_comments(path.read_text(encoding='utf-8', errors='replace')))
                for m in pattern.finditer(code):
                    self.fail('lsc_disable', f'{path.relative_to(self.root)}:{code.count(chr(10), 0, m.start()) + 1}',
                              f'RSD-SAF-01b: {what} {m.group(0).rstrip("( ")!r}')
        for path in sorted(self.parts['lsc'].glob('*.h')):
            code = strip_strings(strip_comments(path.read_text(encoding='utf-8', errors='replace')))
            for m in LSC_DISABLE_MEMBER.finditer(code):
                self.fail('lsc_disable', f'{path.relative_to(self.root)}:{code.count(chr(10), 0, m.start()) + 1}',
                          f'RSD-SAF-01b: the LSC declares the disabling member {m.group(0).rstrip("( ")!r}')
        for part in ('sec', 'mis', 'common'):
            scan(part, LSC_CLASS, f'{part} names the LSC class')
        for part in ('sec', 'mis', 'common', 'root'):
            scan(part, LSC_DISABLE_CALL, f'{part} names an operation that disables the LSC')


def cmake_calls(text, func):
    """Yield (position, body) of every call of a CMake function, with balanced parentheses."""
    call = re.compile(r'\b' + re.escape(func) + r'\s*\(', re.I)
    i = 0
    while True:
        match = call.search(text, i)
        if match is None:
            return
        k, depth = match.end(), 1
        while depth and k < len(text):
            depth += {'(': 1, ')': -1}.get(text[k], 0)
            k += 1
        yield match.start(), text[match.end():k - 1]
        i = k


def strip_cmake_comments(text):
    return re.sub(r'#[^\n]*', '', text)


LINK_KEYWORDS = {'PRIVATE', 'PUBLIC', 'INTERFACE', 'LINK_PRIVATE', 'LINK_PUBLIC', 'LINK_INTERFACE_LIBRARIES'}


def static_targets(text):
    """Return {name: {'SOURCES': [...], 'INCLUDE': [...], 'DEPS': [...]}} of every tulpar_static_target
    call, with the targets of a foreach(m ...) loop expanded. Later target_sources and
    target_link_libraries calls extend SOURCES and DEPS, respectively."""
    declared = {}
    for pos, body in cmake_calls(text, 'tulpar_static_target'):
        tokens = body.split()
        name, sections, section = tokens[0], {'SOURCES': [], 'INCLUDE': [], 'DEPS': []}, None
        for tok in tokens[1:]:
            if tok in sections:
                section = tok
            elif section:
                sections[section].append(tok)
        names = [name]
        if '${m}' in name:
            loops = list(re.finditer(r'foreach\(\s*m\s+([^)]*)\)', text[:pos]))
            names = [name.replace('${m}', x) for x in loops[-1].group(1).split()] if loops else []
        for n in names:
            suffix = n.split('_', 1)[1] if '_' in n else n
            declared[n] = {key: [v.replace('${m}', suffix) for v in values]
                           for key, values in sections.items()}
    for _, body in cmake_calls(text, 'target_sources'):
        tokens = body.split()
        if tokens and tokens[0] in declared:
            declared[tokens[0]]['SOURCES'] += [t for t in tokens[1:] if t not in LINK_KEYWORDS]
    for _, body in cmake_calls(text, 'target_link_libraries'):
        tokens = body.split()
        if tokens and tokens[0] in declared:
            declared[tokens[0]]['DEPS'] += [t for t in tokens[1:] if t not in LINK_KEYWORDS]
    return declared


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--root', default=Path(__file__).resolve().parent.parent)
    ap.add_argument('--rules', default=None)
    args = ap.parse_args()
    root = Path(args.root).resolve()
    rules = json.loads(Path(args.rules or root / 'tools' / 'deps_rules.json').read_text(encoding='utf-8'))
    rule_ids = rules['rule_ids']
    c = Checker(root, rules)
    n = c.check_sources()
    declared = c.check_cmake()
    c.check_routing()
    c.check_crypto()
    print(f'check_static: {n} source files, {len(declared)} static targets')
    if c.violations:
        for rule, where, message in c.violations:
            print(f'FAIL [{rule}] {rule_ids.get(rule, rule)} :: {where}: {message}')
        print(f'check_static: {len(c.violations)} violation(s)')
        return 1
    for rule, text in rule_ids.items():
        print(f'PASS [{rule}] {text}')
    print('PASS [lsc_disable] RSD-SAF-01b: no interface from M-SEC or M-MIS can disable the LSC')
    return 0


if __name__ == '__main__':
    sys.exit(main())
