#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Static checks of the TULPAR agent code (gate G0 and every pull request).

Checks, with the requirement each one serves:
  harness     MD9 / RSD-ARC-02d  no agent file includes a harness or ground-truth header
  module      RSD-ARC-02a        a module includes only its own, common and M-CRY headers
  delivery_boundary MD1          no direct M-DEL dependency on M-EVS or M-SEC
  lsc         MD19 / RSD-ARC-02c the LSC includes and links no other agent module
  wall_clock  RSD-ARC-03b        no wall-clock or unseeded random call in agent code
  cmake       all of the above   the static targets link only what the rules allow
  routing     RSD-COM-01a/01d    every InternetStackHelper gets an explicit routing helper; only M-SIM may
                                 install the ns-3 OLSR model and enable forwarding; no other routing helper
                                 or route call appears, and agent code uses none of them
  crypto      RSD-KEY-01a        Botan 3.13.0 is built from third_party and linked into the simulation only
                                 through the M-CRY crypto core, the only code that includes it
  crypto_rng  RSD-KEY-07a        the vendored Botan has no generator that seeds itself
  viewer      RSD-ARC-01d        the viewer includes project code only from its own display tree
              RSD-VIS-01b        the viewer links no simulation library and opens no network connection
  host_time   RSD-EVS-01c        host time is read only in the measurement code of M-SIM
  oracle      RSD-EXP-17a        only M-SIM includes the ground-truth store; only the evaluator opens the oracle
  evaluator   RSD-EXP-17b        the evaluator reads files only
  lsc_disable RSD-LSC-03         other modules reach the LSC only through I14 and I17 (RSD Table 4.25):
                                 only the root holds the LSC; it calls only the LSC members listed for these
                                 interfaces and stops the LSC only with the whole agent; no other module
                                 holds a module handle or stops the simulation
  targets     RSD-ARC-01b/01c    every agent module is a static library target of its own; the harness
                                 library compiles no agent code
  shared_state RSD-ARC-01e       agent code has no mutable global or static state and looks up no other agent
  ns3_boundary RSD-ARC-02a       agent modules reach ns-3 only through SimNetworkAdapter; the files still
                                 pending are printed as OPEN
  wiring      RSD-ARC-02b        no agent module names the class of another module
  event_sink  RSD-ARC-03c        the event sink offers write operations only

The cmake rule reads the DEPS of tulpar_static_target and every later target_link_libraries call.
Exit status 0 when no rule is violated, 1 otherwise. Rules: tools/deps_rules.json.
"""
import argparse
import ast
import fnmatch
import json
import posixpath
import re
import sys
from pathlib import Path

INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)
SOURCE_SUFFIXES = {'.h', '.hpp', '.cc', '.cpp'}
IDENT = r'[A-Za-z_]\w*'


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
        self.pending = []  # code that still waits for SimNetworkAdapter (RSD-ARC-02a)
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

    def check_viewer(self):
        """RSD-ARC-01d, RSD-VIS-01b, RSD-VIS-01d, RSD-VIS-08a, RSD-VIS-08b: the viewer only reads datasets."""
        rule = self.rules['viewer']
        module = (self.root / rule['project_root']).resolve()
        for directory in rule['dirs']:
            viewer = (self.root / directory).resolve()
            if not viewer.is_dir():
                self.fail('viewer', directory, 'viewer directory is missing')
            for path in sorted(viewer.rglob('*')):
                if path.name == 'CMakeLists.txt' or path.suffix == '.cmake':
                    self.check_viewer_links(path, rule)
                if path.suffix in SOURCE_SUFFIXES:
                    self.check_viewer_source(path, viewer, module, rule)

    def check_viewer_source(self, path, viewer, module, rule):
        code = strip_comments(path.read_text(encoding='utf-8'))

        def fail(match, message):
            line = code.count('\n', 0, match.start()) + 1
            self.fail('viewer', f'{path.relative_to(self.root)}:{line}', message)

        for match in INCLUDE.finditer(code):
            _, name = match.groups()
            header = Path(name)
            candidate = (path.parent / header).resolve()
            outside_viewer = candidate.is_relative_to(module) and not candidate.is_relative_to(viewer)
            if any(part in header.parts for part in rule['forbidden_path_parts']) \
                    or header.name in self.headers or outside_viewer:
                fail(match, f'viewer includes {name}')
            if re.search(rule['network_headers'], posixpath.normpath(name), re.I):
                fail(match, f'viewer includes the network header {name}')
        for match in re.finditer(r'\bpragma\s+comment\s*\(\s*lib\b', code):
            fail(match, 'viewer names a library in a pragma')
        for match in re.finditer(rule['file_writers'], code):
            fail(match, f'viewer can write a file with {match.group(0).strip()}')
        for name in rule['unread_files']:
            for match in re.finditer(re.escape(name), code):
                fail(match, f'viewer names {name}')

    def check_viewer_links(self, path, rule):
        """RSD-VIS-01b: no simulation library and no network library is linked."""
        text = strip_cmake_comments(path.read_text(encoding='utf-8'))
        calls = [(pos, body.split()[1:]) for pos, body in cmake_calls(text, 'target_link_libraries')]
        calls += [(pos, body.split()) for pos, body in cmake_calls(text, 'link_libraries')]
        for pos, tokens in calls:
            for token in tokens:
                if token not in LINK_KEYWORDS and token not in rule['may_link']:
                    line = text.count('\n', 0, pos) + 1
                    self.fail('viewer', f'{path.relative_to(self.root)}:{line}', f'viewer links {token}')

    def check_host_time(self):
        """RSD-EVS-01c: scan every simulation source outside the measurement code."""
        rule = self.rules['host_time']
        skipped = [(self.root / p).resolve() for p in rule['exclude'] + rule['measurement']]
        for base in rule['scan']:
            for path in sorted((self.root / base).rglob('*')):
                full = path.resolve()
                if path.suffix not in SOURCE_SUFFIXES or any(
                        s == full or s in full.parents for s in skipped):
                    continue
                code = strip_strings(strip_comments(path.read_text(encoding='utf-8')))
                for pattern in rule['patterns']:
                    for m in re.finditer(pattern, code):
                        line = code.count('\n', 0, m.start()) + 1
                        self.fail('host_time', f'{path.relative_to(self.root)}:{line}',
                                  f'matches {pattern!r}')

    def check_oracle(self):
        """RSD-EXP-17a, MD9: include scan for the ground-truth store and name scan for the oracle."""
        rule = self.rules['oracle']
        exempt = [(self.root / p).resolve() for p in rule['exempt']]
        may_name = [(self.root / p).resolve() for p in rule['may_name']]
        store = (self.root / rule['store_dir']).resolve()
        for base in rule['scan']:
            for path in sorted((self.root / base).rglob('*')):
                full = path.resolve()
                if not path.is_file() or any(e == full or e in full.parents for e in exempt) \
                        or '__pycache__' in path.parts:
                    continue
                text = path.read_text(encoding='utf-8', errors='replace')
                source = path.suffix in SOURCE_SUFFIXES
                code = strip_comments(text) if source else re.sub(r'(?m)^\s*#.*$', '', text)
                where = path.relative_to(self.root)
                for m in re.finditer(rule['pattern'], code, re.I):
                    if full in may_name:
                        # The whole file in M-SIM, elsewhere the statement around the name
                        begin = 0 if store in full.parents else code.rfind(';', 0, m.start()) + 1
                        end = len(code) if begin == 0 else code.find(';', m.start())
                        if not source or not re.search(rule['open_pattern'], code[begin:end]):
                            continue
                    self.fail('oracle', f'{where}:{code.count(chr(10), 0, m.start()) + 1}',
                              'names the oracle outside the evaluator')
                if source and store not in full.parents:
                    for m in INCLUDE.finditer(code):
                        if posixpath.basename(m.group(2)) == rule['store_header']:
                            self.fail('oracle', f'{where}:{code.count(chr(10), 0, m.start()) + 1}',
                                      f'includes {m.group(2)} outside M-SIM')

    def check_evaluator(self):
        """RSD-EXP-17b: the evaluator imports no module that writes and opens files to read only."""
        rule = self.rules['evaluator']
        base = self.root / rule['dir']
        files = [p for p in sorted(base.rglob('*')) if p.is_file() and '__pycache__' not in p.parts]
        sources = [p for p in files if p.suffix == '.py']
        if not sources:
            self.fail('evaluator', rule['dir'], 'the evaluator is missing')
        own = {p.stem for p in sources}
        for path in files:
            where = path.relative_to(self.root)
            if path.suffix != '.py':
                self.fail('evaluator', str(where), 'the evaluator holds Python code only')
                continue
            nodes = list(ast.walk(ast.parse(path.read_text(encoding='utf-8'))))
            called = {id(node.func) for node in nodes if isinstance(node, ast.Call)}
            for node in nodes:
                message = self.evaluator_violation(node, rule, own)
                if 'open' in (getattr(node, 'id', None), getattr(node, 'attr', None)) and id(node) not in called:
                    message = 'uses open without calling it'
                if message:
                    self.fail('evaluator', f'{where}:{node.lineno}', message)

    @staticmethod
    def evaluator_violation(node, rule, own):
        """Return what the syntax node does against RSD-EXP-17b, or None."""
        if isinstance(node, (ast.Import, ast.ImportFrom)):
            names = [a.name for a in node.names] if isinstance(node, ast.Import) else [node.module or '']
            bad = [n for n in names if n.split('.')[0] not in rule['imports'] and n not in own]
            if bad:
                return f'imports {bad[0]}'
            aliases = [a.name for a in node.names if a.name in ('open', *rule['forbidden_names'])]
            return f'imports the name {aliases[0]}' if aliases else None
        name = {ast.Name: 'id', ast.Attribute: 'attr'}.get(type(node))
        if name and getattr(node, name) in rule['forbidden_names']:
            return f'uses {getattr(node, name)}'
        if not isinstance(node, ast.Call):
            return None
        function = getattr(node.func, 'id', None) or getattr(node.func, 'attr', None)
        if function != 'open':
            return None
        position = 1 if isinstance(node.func, ast.Name) else 0
        if any(isinstance(a, ast.Starred) for a in node.args) or any(k.arg is None for k in node.keywords):
            return 'opens a file with arguments that cannot be checked'
        modes = node.args[position:position + 1] + [k.value for k in node.keywords if k.arg == 'mode']
        if any(not isinstance(m, ast.Constant) or m.value not in rule['read_modes'] for m in modes):
            return 'opens a file in a mode other than reading'
        return None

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
        self.check_targets()
        self.check_shared_state()
        self.check_ns3_boundary()
        self.check_wiring()
        self.check_event_sink()
        count = 0
        for part, base in self.parts.items():
            for path in sorted(base.rglob('*')):
                if path.suffix in SOURCE_SUFFIXES:
                    self.check_file(path, part)
                    count += 1
        self.check_viewer()
        self.check_host_time()
        self.check_oracle()
        self.check_evaluator()
        return count

    def check_cmake(self):
        cmake = self.root / 'module' / 'CMakeLists.txt'
        text = strip_cmake_comments(cmake.read_text(encoding='utf-8'))
        targets = self.rules['cmake_targets']
        built = static_targets(text)
        declared = {name: target['DEPS'] for name, target in built.items()}
        for n in sorted(set(targets) - set(declared)):
            self.fail('cmake', 'module/CMakeLists.txt', f'target {n} not found')
        for name, deps in declared.items():
            part = targets.get(name)
            if part is None:
                self.fail('cmake', 'module/CMakeLists.txt', f'unknown static target {name}')
                continue
            allowed = set(self.rules['may_include'][part])
            for source in built[name]['SOURCES']:
                source_part = self.part_of(cmake.parent / source.replace('${TULPAR_DIR}/', ''))
                if source_part not in (part, None):
                    self.fail(self.rule_for(part, source_part), 'module/CMakeLists.txt',
                              f'{name} compiles {source} of another part')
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
        """RSD-COM-01a and RSD-COM-01d: M-SIM installs OLSR; agent code installs no routing of its own."""
        base = self.root / 'module'
        harness = self.rules['routing_harness']
        harness_dir = self.root / harness['dir']
        for path in sorted(base.rglob('*')):
            if path.suffix not in SOURCE_SUFFIXES:
                continue
            rel = path.relative_to(self.root)
            code = strip_comments(path.read_text(encoding='utf-8', errors='replace'))
            in_harness = harness_dir in path.parents
            for pattern in self.rules['routing_patterns']:
                for m in re.finditer(pattern, code):
                    if in_harness and any(re.match(a, code[m.start():]) for a in harness['allowed']):
                        continue
                    self.fail('routing', f'{rel}:{code.count(chr(10), 0, m.start()) + 1}', f'matches {pattern!r}')
            for m in re.finditer(r'\bInternetStackHelper\s+(\w+)\s*;', code):
                var, line = m.group(1), code.count('\n', 0, m.start()) + 1
                install = re.search(r'\b' + var + r'\s*\.\s*Install\s*\(', code[m.end():])
                static = re.search(r'\b' + var + r'\s*\.\s*SetRoutingHelper\s*\(',
                                   code[m.end():])
                if install and not (static and static.start() < install.start()):
                    self.fail('routing', f'{rel}:{line}',
                              f'{var} is installed without an explicit SetRoutingHelper first')

    def modules(self):
        """Return {part: (target, class)} of the eight agent modules."""
        return {k: v for k, v in self.rules['agent_modules'].items() if k != 'description'}

    def agent_sources(self, parts):
        """Yield (part, path, code) of every source file of the parts, without comments and strings."""
        for part in parts:
            for path in sorted(self.parts[part].rglob('*')):
                if path.suffix in SOURCE_SUFFIXES:
                    text = path.read_text(encoding='utf-8', errors='replace')
                    yield part, path, strip_strings(strip_comments(text))

    def fail_at(self, rule, path, code, pos, message):
        line = code.count('\n', 0, pos) + 1
        self.fail(rule, f'{path.relative_to(self.root)}:{line}', message)

    def read_cmake(self):
        path = self.root / 'module' / 'CMakeLists.txt'
        return strip_cmake_comments(path.read_text(encoding='utf-8'))

    def check_targets(self):
        """RSD-ARC-01b, RSD-ARC-01c: one static library for each module, and a harness of its own."""
        where, text = 'module/CMakeLists.txt', self.read_cmake()
        targets = static_targets(text)
        known, base = self.rules['cmake_targets'], self.root / 'module'

        def part_of(source):
            return self.part_of(base / source.replace('${TULPAR_DIR}/', ''))

        for part, (name, _) in self.modules().items():
            if name not in targets:
                self.fail('targets', where, f'module {part} has no static library {name}')
            elif part not in {part_of(s) for s in targets[name]['SOURCES']}:
                self.fail('targets', where, f'{name} compiles no source of {part}')
        for name, target in targets.items():
            parts = {part_of(s) for s in target['SOURCES']} - {None}
            if len(parts) > 1:
                self.fail('targets', where, f'{name} combines the parts {", ".join(sorted(parts))}')
        for _, body in cmake_calls(text, 'add_library'):
            name = body.split()[0]
            if name != '${name}':
                self.fail('targets', where, f'{name} is not declared with tulpar_static_target')
        harness = [body.split() for func in ('build_lib', 'target_sources')
                   for _, body in cmake_calls(text, func)]
        for tokens in harness:
            if tokens and tokens[0] in known:
                continue  # an agent target, checked above
            for token in tokens:
                if Path(token).suffix in SOURCE_SUFFIXES and part_of(token) in self.rules['agent_parts']:
                    self.fail('targets', where, f'{token} is compiled outside the agent targets')

    def check_shared_state(self):
        """RSD-ARC-01e: no variable of agent code is shared by two agents."""
        rule = self.rules['shared_state']
        for _, path, code in self.agent_sources(self.rules['agent_parts']):
            code = blank_preprocessor(code)
            for pos, text in shared_variables(code):
                if not any(re.search(p, text) for p in rule['allowed']):
                    self.fail_at('shared_state', path, code, pos, f'mutable shared variable: {text[:60]}')
            for pattern in rule['lookups']:
                for m in re.finditer(pattern, code):
                    self.fail_at('shared_state', path, code, m.start(), f'looks up objects with {m.group(0)}')

    def check_ns3_boundary(self):
        """RSD-ARC-02a, RSD-COM-01f: ns-3 headers and libraries in the agent modules."""
        rule = self.rules['ns3_boundary']
        pending, used = set(rule['pending_files']), set()
        for part in self.modules():
            for path in sorted(self.parts[part].rglob('*')):
                if path.suffix not in SOURCE_SUFFIXES:
                    continue
                rel = path.relative_to(self.root).as_posix()
                code = strip_comments(path.read_text(encoding='utf-8', errors='replace'))
                for m in INCLUDE.finditer(code):
                    if 'ns3' not in posixpath.normpath(m.group(2)).split('/')[:-1]:
                        continue
                    used.add(rel)
                    if rel not in pending:
                        self.fail_at('ns3_boundary', path, code, m.start(), f'{part} includes {m.group(2)}')
        open_targets, linked = set(rule['pending_targets']), set()
        for name, target in static_targets(self.read_cmake()).items():
            if self.rules['cmake_targets'].get(name) not in self.modules():
                continue
            for dep in target['DEPS']:
                if re.search(rule['link_pattern'], dep):
                    linked.add(name)
                    if name not in open_targets:
                        self.fail('ns3_boundary', 'module/CMakeLists.txt', f'{name} links {dep}')
        for item in sorted((pending - used) | (open_targets - linked)):
            self.fail('ns3_boundary', 'tools/deps_rules.json',
                      f'{item} no longer uses ns-3; remove it from the pending list')
        self.pending = sorted(pending & used) + sorted(open_targets & linked)

    def check_wiring(self):
        """RSD-ARC-02b: a module that does not know another module's class cannot call it."""
        classes = {cls: part for part, (_, cls) in self.modules().items()}
        pattern = re.compile(r'\b(' + '|'.join(classes) + r')\b')
        for part, path, code in self.agent_sources(['common', *self.modules()]):
            for m in pattern.finditer(code):
                if classes[m.group(1)] != part:
                    self.fail_at('wiring', path, code, m.start(),
                                 f'{part} names {m.group(1)} of {classes[m.group(1)]}')

    def check_event_sink(self):
        """RSD-ARC-03c: every member of the sink interface only takes data."""
        rule = self.rules['event_sink']
        path, cls = self.root / rule['header'], rule['class']
        code = strip_comments(path.read_text(encoding='utf-8')) if path.is_file() else ''
        head = re.search(r'\bclass\s+' + cls + r'\b[^;{]*\{', code)
        if not head:
            self.fail('event_sink', rule['header'], f'the class {cls} is missing')
            return
        if ':' in head.group(0):
            self.fail_at('event_sink', path, code, head.start(), f'{cls} inherits members')
        names = '|'.join(rule['write_functions'])
        parameter = r'(?:const\s+[\w:]+\s*&|[\w:]+)\s*\w*'
        write = re.compile(rf'virtual\s+void\s+(?:{names})\s*\(\s*{parameter}(?:\s*,\s*{parameter})*\s*\)'
                           r'\s*=\s*0')
        destructor = re.compile(rf'virtual\s+~{cls}\s*\(\s*\)\s*=\s*default')
        pos = head.end()
        for member in code[pos:match_brace(code, head.end() - 1) - 1].split(';'):
            text = re.sub(r'\b(public|protected|private)\s*:', '', member).strip()
            if text and not write.fullmatch(text) and not destructor.fullmatch(text):
                start = pos + len(member) - len(member.lstrip())
                self.fail_at('event_sink', path, code, start,
                             f'{cls} declares something other than a write: {" ".join(text.split())[:60]}')
            pos += len(member) + 1

    def check_lsc_disable(self):
        """RSD-LSC-03: other modules reach the LSC only through I14 and I17 (RSD Table 4.25).

        Rules in tools/deps_rules.json, section lsc_reach:
          1. The LSC class declares in its public section only the members listed under I14 and I17,
             code_members and lifecycle_members.
          2. Only holder_parts (the agent root and the LSC itself) name the LSC class.
          3. In the root, a handle to the LSC is used only to call the members listed under I14,
             I17 and code_members, to be captured by a lambda, to give a raw LSC pointer, or
             to be moved into module_list.
          4. In the root, module_list is used only inside lifecycle_functions, outside every lambda,
             and only to add, iterate and clear the modules; a stop call appears only inside
             stop_functions, outside every lambda.
          5. No other agent module names the module base class except to derive from it, and none
             stops the simulation or an application.
        """
        reach = self.rules['lsc_reach']
        cls = reach['class']
        interface_members = {m for names in reach['interfaces'].values() for m in names}
        callable_members = interface_members | set(reach['code_members'])
        public_members = callable_members | set(reach['lifecycle_members'])

        def sources(part):
            for path in sorted(self.parts[part].rglob('*')):
                if path.suffix in SOURCE_SUFFIXES:
                    code = strip_strings(strip_comments(path.read_text(encoding='utf-8', errors='replace')))
                    yield path, code

        def fail(path, code, pos, message):
            self.fail('lsc_disable', f'{path.relative_to(self.root)}:{code.count(chr(10), 0, pos) + 1}',
                      f'RSD-LSC-03: {message}')

        # 1. Public members of the LSC class.
        for path, code in sources('lsc'):
            for m in re.finditer(r'\b(?:class|struct)\s+' + cls + r'\b[^;{]*\{', code):
                body_end = match_brace(code, m.end() - 1)
                access = 'private' if code[m.start():m.start() + 5] == 'class' else 'public'
                cuts = [(a.start(), a.end(), a.group(1))
                        for a in re.finditer(r'\b(public|protected|private)\s*:', code[:body_end])
                        if a.start() >= m.end()] + [(body_end, body_end, None)]
                seg_start = m.end()
                for cut_start, cut_end, next_access in cuts:
                    if access == 'public':
                        for d in re.finditer(r'(~?' + IDENT + r')\s*\(', code[seg_start:cut_start]):
                            name = d.group(1)
                            prefix = code[seg_start:seg_start + d.start()].rstrip()
                            if name in (cls, '~' + cls) or name in public_members:
                                continue
                            if prefix.endswith(('::', '.', '->', '=', 'using', 'operator')):
                                continue
                            fail(path, code, seg_start + d.start(),
                                 f'the LSC offers {name}(), which is not listed under I14 or I17')
                    access, seg_start = next_access, cut_end

        # 2. Only the holders name the LSC class.
        for part in self.parts:
            if part in reach['holder_parts']:
                continue
            for path, code in sources(part):
                for m in re.finditer(r'\b' + cls + r'\b', code):
                    fail(path, code, m.start(), f'{part} names the LSC class {cls}')

        # 5. Other modules hold no module handle and stop nothing.
        base = reach['module_base']
        for part in self.rules['agent_parts']:
            if part in ('common', 'root'):
                continue
            for path, code in sources(part):
                allowed = {t.start() + u.start() for p in reach['module_base_uses'] for u in re.finditer(p, code)
                           for t in re.finditer(r'\b' + base + r'\b', u.group(0))}
                for m in re.finditer(r'\b' + base + r'\b', code):
                    if m.start() not in allowed:
                        fail(path, code, m.start(), f'{part} holds a handle of type {base}')
                for pattern in reach['module_stop_calls']:
                    for m in re.finditer(pattern, code):
                        fail(path, code, m.start(), f'{part} calls {m.group(0).rstrip("( ")!r}')

        # 3 and 4. The root wiring.
        module_list = reach['module_list']
        stop_calls = re.compile(reach['root_stop_calls'], re.M)
        for path, code in sources('root'):
            lambdas = lambda_spans(code)
            functions = function_spans(code)
            heads = {start for _, start, _ in functions}

            def inside(pos, names):
                if any(a <= pos < b for a, b in lambdas):
                    return False
                return any(name in names and a <= pos < b for name, a, b in functions)

            handles = set()
            for m in re.finditer(r'\b' + cls + r'\b\s*>?\s*[*&]*\s*(?:const\s*)?[*&]*\s*(' + IDENT + r')\s*[=;({,)]',
                                 code):
                handles.add(m.group(1))
            for m in re.finditer(r'\b(?:auto|const\s+auto)\s*[*&]*\s*(' + IDENT + r')\s*=\s*[^;]*\b' + cls + r'\b',
                                 code):
                handles.add(m.group(1))
            for h in sorted(handles):
                for m in re.finditer(r'(?<![\w.>:])' + h + r'\b', code):
                    after = code[m.end():]
                    before = code[:m.start()].rstrip()
                    call = re.match(r'\s*(?:->|\.)\s*(' + IDENT + r')\s*\(', after)
                    if call:
                        if call.group(1) == 'get' and re.search(
                                r'\b' + cls + r'\s*\*\s*' + IDENT + r'\s*=$', before):
                            continue
                        if call.group(1) not in callable_members:
                            fail(path, code, m.start(), f'the root calls {h}->{call.group(1)}(), which is not '
                                 'listed under I14 or I17')
                        continue
                    if re.search(r'\b' + cls + r'\b\s*>?\s*[*&]*\s*(?:const\s*)?[*&]*$', before) or \
                            re.search(r'\b(?:auto|const\s+auto)\s*[*&]*$', before):
                        continue
                    capture = before.rfind('[')
                    if capture >= 0 and not re.search(r'[\]();{}]', before[capture:]) and re.match(r'\s*[\],=]', after):
                        continue  # captured by a lambda, whose calls are checked above
                    if re.search(r'\bstd::move\s*\($', before) and re.search(
                            r'\b' + module_list + r'\s*\.\s*push_back\s*\(\s*std::move\s*\($', before):
                        continue
                    fail(path, code, m.start(), f'the LSC handle {h} leaves the root wiring')
            for m in re.finditer(r'\b' + module_list + r'\b', code):
                after = code[m.end():]
                if path.suffix == '.h' and re.match(r'\s*;', after) and code[:m.start()].rstrip().endswith('>'):
                    continue
                if inside(m.start(), reach['lifecycle_functions']) and any(
                        re.match(p, after) for p in reach['module_list_uses']):
                    continue
                fail(path, code, m.start(), f'the root uses {module_list} outside the module lifecycle')
            for m in stop_calls.finditer(code):
                name = re.search(IDENT + r'(?=\s*\($)', m.group(0)).group(0)
                if any(h <= m.start() < h + 128 and not re.search(r'[{};]', code[h:m.end()]) for h in heads):
                    continue  # the head of a function definition, not a call
                if path.suffix == '.h' and re.match(r'\s*\)\s*(?:const\s*)?(?:override|final)?\s*;', code[m.end():]):
                    continue
                if inside(m.start(), reach['stop_functions']):
                    continue
                fail(path, code, m.start(), f'the root calls {name}() outside the agent stop')


def match_brace(text, open_pos):
    """Return the position just after the brace that closes the one at open_pos."""
    depth = 0
    for i in range(open_pos, len(text)):
        depth += {'{': 1, '}': -1}.get(text[i], 0)
        if depth == 0:
            return i + 1
    return len(text)


def blank_preprocessor(code):
    """Blank the preprocessor lines, continuation lines included, and keep every position."""
    return re.sub(r'(?m)^[ \t]*#(?:[^\n]*\\\n)*[^\n]*', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), code)


def is_constant(declaration):
    """True if a declared variable can never change: constexpr, or const on the variable itself.

    A constant smart pointer counts only if the object behind it is constant too."""
    if re.search(r'\bconstexpr\b', declaration):
        return True
    if re.search(r'\b(?:unique_ptr|shared_ptr|Ptr)\s*<(?!\s*const\b)', declaration):
        return False
    return bool(re.search(r'\bconst\b', declaration[declaration.rfind('*') + 1:]))


def shared_variables(code):
    """Yield (position, declaration) of every variable that outlives an object and can change.

    Found are static and thread_local variables, in classes and functions too, and variables at
    namespace scope. The code is free of comments, strings and preprocessor lines.
    """
    bodies = [(code.index('{', head), end) for _, head, end in function_spans(code)]
    for m in re.finditer(r'\b(?:static|thread_local)\b(?!_)', code):
        if re.search(r'\b(?:static|thread_local)\s+(?:inline\s+)?$', code[:m.start()]):
            continue  # the second word of "static thread_local"
        text = re.match(r'[^;{}=(]*', code[m.start():]).group(0)
        in_function = any(a < m.start() < b for a, b in bodies)
        if code[m.start() + len(text):][:1] == '(' and not in_function:
            continue  # a function
        if not is_constant(text):
            yield m.start(), ' '.join(text.split())

    # Namespace scope: everything outside braces, except the braces of a namespace.
    pos, start, statements = 0, 0, []
    while pos < len(code):
        char = code[pos]
        if char == '{':
            if re.fullmatch(r'\s*(?:inline\s+)?(?:namespace\b[\w:\s]*|extern\s*""\s*)', code[start:pos]):
                start = pos + 1
            else:
                end = match_brace(code, pos)
                statements.append((start, code[start:pos]))
                start, pos = end, end - 1
        elif char == ';':
            statements.append((start, code[start:pos]))
            start = pos + 1
        elif char == '}':
            start = pos + 1
        pos += 1
    skipped = (r'(?:using|typedef|template|class|struct|enum|union|friend|static_assert|static|thread_local|'
               r'concept|operator)\b')
    after_type = False  # the statement before ended with the braces of a type
    # An argument that is a literal or a variable name; names of types are in CamelCase here.
    value = (r'["\d]|(?!(?:const|unsigned|signed|int|bool|char|short|long|float|double|auto|void|size_t|\w+_t)\b)'
             r'[a-z]\w*$')
    for begin, text in statements:
        named = after_type and re.match(r'\s*([*&]*\s*\w+)\s*(?:\[[^\]]*\]\s*)?(?:=.*)?$', text, re.S)
        if named:  # struct A { ... } name;
            yield begin + named.start(1), named.group(1)
        after_type = bool(re.match(r'\s*(?:struct|class|union|enum)\b', text))
        if named:
            continue
        head = re.sub(r'^(?:\s|\[\[.*?\]\]|[A-Z][A-Z0-9_]+\s*\([^()]*\))*', '', text, flags=re.S)
        declared = head.split('=')[0]
        if not declared.strip() or re.match(skipped, declared) or is_constant(declared) \
                or re.search(r'\boperator\b', text):
            continue
        plain = declared
        while '<' in plain and plain != (plain := re.sub(r'<[^<>]*>', '', plain)):
            pass  # a parenthesis inside template arguments starts no parameter list
        call = re.search(r'\(([^()]*)', plain)
        if call and not all(re.match(value, a.strip()) for a in call.group(1).split(',')):
            continue  # a function
        if re.match(r'(?:extern\s+|inline\s+)*[\w:]+(?:\s*<.*>)?(?:\s*[*&]+\s*|\s+)\w+', declared, re.S):
            yield begin + len(text) - len(head), ' '.join(declared.split())


def lambda_spans(code):
    """Spans of the lambda bodies in code: [captures](parameters) specifiers { body }."""
    spans = []
    for m in re.finditer(r'\[[^\[\]]*\]\s*(?:\([^()]*(?:\([^()]*\)[^()]*)*\))?\s*(?:mutable\s*)?'
                         r'(?:noexcept\s*)?(?:->\s*[\w:<>,\s*&]+?)?\s*\{', code):
        spans.append((m.start(), match_brace(code, m.end() - 1)))
    return spans


def function_spans(code):
    """(name, head start, body end) of every out-of-line or inline function definition."""
    spans = []
    for m in re.finditer(r'(?:\b\w+::)?(\w+)\s*\(([^;{}()]*(?:\([^;{}()]*\)[^;{}()]*)*)\)\s*'
                         r'(?:const\s*)?(?:noexcept\s*)?(?:override\s*)?(?:final\s*)?(?::[^;{]*)?\{', code):
        if m.group(1) in ('if', 'for', 'while', 'switch', 'catch'):
            continue
        spans.append((m.group(1), m.start(), match_brace(code, m.end() - 1)))
    return spans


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
    for item in c.pending:
        print(f'OPEN [ns3_boundary] RSD-ARC-02a is not verified yet: {item} uses ns-3 without SimNetworkAdapter')
    if c.violations:
        for rule, where, message in c.violations:
            print(f'FAIL [{rule}] {rule_ids.get(rule, rule)} :: {where}: {message}')
        print(f'check_static: {len(c.violations)} violation(s)')
        return 1
    for rule, text in rule_ids.items():
        state = 'OPEN' if rule == 'ns3_boundary' and c.pending else 'PASS'
        print(f'{state} [{rule}] {text}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
