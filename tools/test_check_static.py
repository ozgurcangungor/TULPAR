#!/usr/bin/env python3
# Copyright (c) 2026 TULPAR project team
# SPDX-License-Identifier: GPL-2.0-only
"""Self-test of tools/check_static.py: every rule must catch a planted violation.

RSD-SIM-02a asks for a test that fails when an agent class includes the
ground-truth header. Cases 1 and 2 plant exactly that and expect the checker to
fail; the other cases do the same for the other rules. The clean tree must pass.
"""
import json
import shutil
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
from check_static import Checker, shared_variables  # noqa: E402

RULES = json.loads((HERE / 'deps_rules.json').read_text(encoding='utf-8'))
BOTAN_HEADER = f"{RULES['botan_build']['dir']}/botan_all.h"


def make_tree(dst):
    """Copy what the checker reads: the module, the scripts and the vendored Botan header."""
    shutil.copytree(ROOT / 'module', dst / 'module')
    shutil.copytree(ROOT / 'scripts', dst / 'scripts')
    (dst / BOTAN_HEADER).parent.mkdir(parents=True)
    shutil.copy2(ROOT / BOTAN_HEADER, dst / BOTAN_HEADER)


def run_checker(root, rules=None):
    c = Checker(root, rules or RULES)
    c.check_sources()
    c.check_cmake()
    c.check_routing()
    c.check_crypto()
    return {rule for rule, _, _ in c.violations}


def append(root, rel, text):
    path = Path(root) / rel
    path.write_text(path.read_text(encoding='utf-8') + text, encoding='utf-8')


def extend(root, rel, text):
    """Append to a file, or create it."""
    path = Path(root) / rel
    path.write_text((path.read_text(encoding='utf-8') if path.exists() else '') + text,
                    encoding='utf-8')


def add_mesh_core_source(root, filename, separate_call=False):
    """Add a transport-dependent file with an arbitrary name to the mesh core target."""
    (root / 'module/agent/com' / filename).write_text('#include <ns3/socket.h>\n', encoding='utf-8')
    if separate_call:
        append(root, 'module/CMakeLists.txt',
               f'\ntarget_sources (tulpar_mesh_core PRIVATE ${{TULPAR_DIR}}/agent/com/{filename})\n')
    else:
        source = 'SOURCES ${TULPAR_DIR}/agent/com/tulpar-mesh-core.cc'
        replace(root, 'module/CMakeLists.txt', source,
                source + f'\n          ${{TULPAR_DIR}}/agent/com/{filename}')


def add_harness_source(root, name, target):
    """Compile a new source file of M-SIM into an agent target."""
    (root / 'module/sim' / f'{name}.cc').write_text('int g_harness;\n', encoding='utf-8')
    append(root, 'module/CMakeLists.txt',
           f'\ntarget_sources({target} PRIVATE ${{TULPAR_DIR}}/sim/{name}.cc)\n')


def include_harness_header(root, name, source):
    """Include a new header of M-SIM in an agent source file."""
    (root / 'module/sim' / f'{name}.h').write_text('#pragma once\n', encoding='utf-8')
    append(root, source, f'\n#include "{name}.h"\n')


def replace(root, rel, old, new):
    path = Path(root) / rel
    content = path.read_text(encoding='utf-8')
    assert old in content, (rel, old)
    path.write_text(content.replace(old, new, 1), encoding='utf-8')


EVALUATOR = 'scripts/evaluator/evaluator.py'
LSC_PUSH = '    m_modules.push_back(std::make_unique<LscModule>(m_self, *m_sink));\n'

CASES = [
    ('M-SIM reads the host clock (RSD-EVS-01c)', 'host_time',
     lambda r: append(r, 'module/sim/tulpar-scenario.cc',
                      '\nstatic auto t0 = std::chrono::steady_clock::now();\n')),
    ('M-SIM reads the host clock through an alias (RSD-EVS-01c)', 'host_time',
     lambda r: append(r, 'module/sim/tulpar-scenario.cc',
                      '\nusing Clock = std::chrono::system_clock;\n')),
    ('an example reads the calendar time (RSD-EVS-01c)', 'host_time',
     lambda r: append(r, 'module/examples/tulpar-g0.cc', '\nstatic auto t0 = std::time(nullptr);\n')),
    ('a test reads the ns-3 wall clock (RSD-EVS-01c)', 'host_time',
     lambda r: append(r, 'module/test/tulpar-sim-test-suite.cc',
                      '\nstatic ns3::SystemWallClockMs g_clock;\n')),
    ('an agent opens the oracle (RSD-EXP-17a)', 'oracle',
     lambda r: append(r, 'module/agent/obs/tulpar-obs.cc',
                      '\nstatic std::ifstream truth("oracle.json");\n')),
    ('M-SIM opens the oracle (RSD-EXP-17a)', 'oracle',
     lambda r: append(r, 'module/sim/tulpar-scenario.cc',
                      '\nstatic std::ifstream truth("oracle.json");\n')),
    ('the input manifest code opens a file (RSD-EXP-17a)', 'oracle',
     lambda r: extend(r, 'module/sim/tulpar-run-identity.cc',
                      '\nstatic const char* g_name = "oracle.json";\n'
                      'static std::ifstream g_file(g_name);\n')),
    ('a test that may name the oracle opens it (RSD-EXP-17a)', 'oracle',
     lambda r: extend(r, 'module/test/tulpar-inputs-test-suite.cc',
                      '\nstatic int g_a;\nstatic std::ifstream g_file("oracle.json");\n')),
    ('a script other than the evaluator opens the oracle (RSD-EXP-17a)', 'oracle',
     lambda r: append(r, 'scripts/g0_analyze.py', "\nopen('out/oracle.json')\n")),
    ('an example includes the ground-truth store (RSD-EXP-17a)', 'oracle',
     lambda r: append(r, 'module/examples/tulpar-g0.cc',
                      '\n#include "../sim/tulpar-ground-truth.h"\n')),
    ('the evaluator opens a file for writing (RSD-EXP-17b)', 'evaluator',
     lambda r: append(r, EVALUATOR, "\nopen('scenario.json', 'w')\n")),
    ('the evaluator opens a path for appending (RSD-EXP-17b)', 'evaluator',
     lambda r: append(r, EVALUATOR, "\nPath('scenario.json').open(mode='a')\n")),
    ('the evaluator opens a file in a computed mode (RSD-EXP-17b)', 'evaluator',
     lambda r: append(r, EVALUATOR, "\nopen('scenario.json', sys.argv[1])\n")),
    ('the evaluator opens a file through another name (RSD-EXP-17b)', 'evaluator',
     lambda r: append(r, EVALUATOR, "\nwrite = open\nwrite('scenario.json', 'w')\n")),
    ('the evaluator writes text to a path (RSD-EXP-17b)', 'evaluator',
     lambda r: append(r, EVALUATOR, "\nPath('scenario.json').write_text('')\n")),
    ('the evaluator imports a module that starts processes (RSD-EXP-17b)', 'evaluator',
     lambda r: append(r, EVALUATOR, '\nimport subprocess\n')),
    ('the evaluator is missing (RSD-EXP-17b)', 'evaluator',
     lambda r: (r / EVALUATOR).unlink()),
    ('viewer includes the agent state source (RSD-ARC-01d)', 'viewer',
     lambda r: append(r, 'module/examples/simdis-i01/viewer.cpp',
                      '\n#include "../../agent/evs/tulpar-evs.h"\n')),
    ('viewer includes the simulator position source (RSD-VIS-01b)', 'viewer',
     lambda r: append(r, 'module/examples/simdis-i01/viewer.cpp',
                      '\n#include <ns3/mobility-model.h>\n')),
    ('viewer opens a network connection (RSD-VIS-01b)', 'viewer',
     lambda r: append(r, 'module/examples/simdis-i01/viewer.cpp', '\n#include <WinSock2.h>\n')),
    ('viewer names a network library in a pragma (RSD-VIS-01b)', 'viewer',
     lambda r: append(r, 'module/examples/simdis-i00/main.cpp',
                      '\n#pragma comment(lib, "ws2_32.lib")\n')),
    ('viewer links a network library (RSD-VIS-01b)', 'viewer',
     lambda r: append(r, 'module/examples/simdis-i01/CMakeLists.txt',
                      '\ntarget_link_libraries(tulpar_viewer PRIVATE ws2_32)\n')),
    ('viewer links the simulation library (RSD-VIS-01b)', 'viewer',
     lambda r: append(r, 'module/examples/simdis-i01/CMakeLists.txt',
                      '\ntarget_link_libraries(tulpar_viewer PRIVATE ${libtulpar})\n')),
    ('viewer writes a file (RSD-VIS-08a)', 'viewer',
     lambda r: append(r, 'module/examples/simdis-i01/viewer.cpp',
                      '\nvoid Save() { std::ofstream file("events.jsonl"); }\n')),
    ('viewer deletes a file (RSD-VIS-08a)', 'viewer',
     lambda r: append(r, 'module/examples/simdis-i01/viewer.cpp',
                      '\nvoid Drop() { std::filesystem::remove("events.jsonl"); }\n')),
    ('viewer reads the test results (RSD-VIS-01d)', 'viewer',
     lambda r: append(r, 'module/examples/simdis-i01/viewer.cpp',
                      '\nconst char* results = "test_results.json";\n')),
    ('viewer directory is missing (RSD-VIS-01b)', 'viewer',
     lambda r: shutil.rmtree(r / 'module/examples/simdis-i01')),
    ('agent includes the ground-truth header by name (RSD-SIM-02a)', 'harness',
     lambda r: append(r, 'module/agent/sec/tulpar-sec.cc', '\n#include "tulpar-ground-truth.h"\n')),
    ('agent includes the ground-truth header by relative path (MD9)', 'harness',
     lambda r: append(r, 'module/agent/obs/tulpar-obs.cc', '\n#include "../../sim/tulpar-ground-truth.h"\n')),
    ('agent includes the exported harness header through a redundant path (RSD-SIM-02a)',
     'harness',
     lambda r: append(r, 'module/agent/lsc/tulpar-lsc.cc',
                      '\n#include "ns3/./tulpar-scenario.h"\n')),
    ('agent includes the exported harness header (MD9)', 'harness',
     lambda r: append(r, 'module/agent/mis/tulpar-mis.cc', '\n#include "ns3/tulpar-scenario.h"\n')),
    ('LSC includes an agent module (RSD-LSC-03a, MD19)', 'lsc',
     lambda r: append(r, 'module/agent/lsc/tulpar-lsc.cc', '\n#include "tulpar-cry.h"\n')),
    ('security includes mission (MD5)', 'sec_motion',
     lambda r: append(r, 'module/agent/sec/tulpar-sec.cc', '\n#include "tulpar-mis.h"\n')),
    ('delivery includes the evidence store (RSD-NET-03a)', 'delivery_boundary',
     lambda r: append(r, 'module/agent/del/tulpar-del.cc', '\n#include "tulpar-evs.h"\n')),
    ('delivery target links the evidence store (RSD-NET-03a)', 'delivery_boundary',
     lambda r: append(r, 'module/CMakeLists.txt',
                      '\ntarget_link_libraries(tulpar_del PRIVATE tulpar_evs)\n')),
    ('delivery target links distributed security (RSD-NET-03a)', 'delivery_boundary',
     lambda r: append(r, 'module/CMakeLists.txt',
                      '\ntarget_link_libraries(tulpar_del PRIVATE tulpar_sec)\n')),
    ('agent reads the wall clock (RSD-ARC-03b)', 'wall_clock',
     lambda r: append(r, 'module/agent/com/tulpar-com.cc',
                      '\nstatic auto t0 = std::chrono::system_clock::now();\n')),
    ('agent uses an unseeded random device (RSD-ARC-03b, RSD-EXP-10d)', 'wall_clock',
     lambda r: append(r, 'module/agent/evs/tulpar-evs.cc', '\nstatic std::random_device rd;\n')),
    ('LSC target links M-CRY (RSD-LSC-03a, MD19)', 'lsc',
     lambda r: replace(r, 'module/CMakeLists.txt',
                       'INCLUDE ${TULPAR_DIR}/agent/lsc\n  DEPS tulpar_common',
                       'INCLUDE ${TULPAR_DIR}/agent/lsc\n  DEPS tulpar_common tulpar_cry')),
    ('agent target links the harness library (MD9)', 'harness',
     lambda r: replace(r, 'module/CMakeLists.txt',
                       'INCLUDE ${TULPAR_DIR}/agent/cry\n  DEPS tulpar_common',
                       'INCLUDE ${TULPAR_DIR}/agent/cry\n  DEPS tulpar_common ${libtulpar}')),
    ('agent root links the harness library (RSD-EXP-02e)', 'harness',
     lambda r: append(r, 'module/CMakeLists.txt',
                      '\ntarget_link_libraries(tulpar_agent PRIVATE tulpar)\n')),
    ('agent target compiles the experiment driver (RSD-EXP-02e)', 'harness',
     lambda r: add_harness_source(r, 'tulpar-experiment-driver', 'tulpar_agent')),
    ('M-CRY target compiles the test signer (RSD-EXP-02e)', 'harness',
     lambda r: add_harness_source(r, 'tulpar-test-signer', 'tulpar_cry')),
    ('M-COM target compiles the test endpoint (RSD-EXP-02e)', 'harness',
     lambda r: add_harness_source(r, 'tulpar-test-endpoint', 'tulpar_com')),
    ('agent includes the experiment driver (RSD-EXP-02e)', 'harness',
     lambda r: include_harness_header(r, 'tulpar-experiment-driver',
                                      'module/agent/root/tulpar-agent.cc')),
    ('M-CRY includes the test signer (RSD-EXP-02e)', 'harness',
     lambda r: include_harness_header(r, 'tulpar-test-signer', 'module/agent/cry/tulpar-cry.cc')),
    ('M-COM includes the test endpoint (RSD-EXP-02e)', 'harness',
     lambda r: include_harness_header(r, 'tulpar-test-endpoint',
                                      'module/agent/com/tulpar-com.cc')),
    ('M-DEL target compiles a source of M-SEC (RSD-NET-03a)', 'delivery_boundary',
     lambda r: append(r, 'module/CMakeLists.txt',
                      '\ntarget_sources(tulpar_del PRIVATE ${TULPAR_DIR}/agent/sec/tulpar-sec.cc)\n')),
    ('mesh core includes an ns-3 socket (RSD-NET-01a)', 'mesh_core',
     lambda r: append(r, 'module/agent/com/tulpar-mesh-core.cc', '\n#include "ns3/socket.h"\n')),
    ('mesh core companion source includes a socket (RSD-NET-01a)', 'mesh_core',
     lambda r: add_mesh_core_source(r, 'neighbor-cache.cc')),
    ('mesh core header added with target_sources includes a socket (RSD-NET-01a)', 'mesh_core',
     lambda r: add_mesh_core_source(r, 'route-cache.h', separate_call=True)),
    ('mesh core links its UDP adapter (RSD-NET-01a)', 'mesh_core',
     lambda r: replace(r, 'module/CMakeLists.txt',
                       'INCLUDE ${TULPAR_DIR}/agent/com\n)',
                       'INCLUDE ${TULPAR_DIR}/agent/com\n  DEPS tulpar_com\n)')),
    ('scenario installs the default routing of InternetStackHelper (RSD-COM-01a)', 'routing',
     lambda r: replace(r, 'module/sim/tulpar-scenario.cc',
                       '    internet.SetRoutingHelper(Ipv4StaticRoutingHelper());\n', '')),
    ('scenario fills global routing tables (RSD-COM-01a)', 'routing',
     lambda r: append(r, 'module/sim/tulpar-scenario.cc',
                      '\nstatic void F() { Ipv4GlobalRoutingHelper::PopulateRoutingTables(); }\n')),
    ('agent adds a static route (RSD-COM-01d)', 'routing',
     lambda r: append(r, 'module/agent/com/tulpar-com.cc',
                      '\nstatic void G(Ptr<Ipv4StaticRouting> s) { s->AddHostRouteTo(Ipv4Address(), 1); }\n')),
    ('agent installs OLSR (RSD-COM-01d)', 'routing',
     lambda r: append(r, 'module/agent/com/tulpar-com.cc', '\nstatic void H() { OlsrHelper olsr; }\n')),
    ('agent enables IP forwarding (RSD-COM-01d)', 'routing',
     lambda r: append(r, 'module/agent/com/tulpar-com.cc',
                      '\nstatic void K(Ptr<Ipv4> ip) { ip->SetAttribute("IpForward", BooleanValue(true)); }\n')),
    ('scenario installs AODV (RSD-COM-01a)', 'routing',
     lambda r: append(r, 'module/sim/tulpar-scenario.cc', '\nstatic void J() { AodvHelper aodv; }\n')),
    ('an agent module other than M-CRY includes Botan (RSD-CRY-01e)', 'module',
     lambda r: append(r, 'module/agent/com/tulpar-com.cc', '\n#include "botan_all.h"\n')),
    ('M-COM target links Botan (RSD-CRY-01e)', 'module',
     lambda r: replace(r, 'module/CMakeLists.txt',
                       'DEPS tulpar_common tulpar_cry tulpar_mesh_core',
                       'DEPS tulpar_common tulpar_cry tulpar_botan tulpar_mesh_core')),
    ('M-COM links Botan with target_link_libraries (RSD-CRY-01e)', 'crypto',
     lambda r: append(r, 'module/CMakeLists.txt',
                      '\ntarget_link_libraries(tulpar_com PRIVATE tulpar_botan)\n')),
    ('LSC links M-CRY with target_link_libraries (RSD-LSC-03a, MD19)', 'lsc',
     lambda r: append(r, 'module/CMakeLists.txt',
                      '\ntarget_link_libraries(tulpar_lsc PRIVATE tulpar_cry)\n')),
    ('an agent module includes Botan in angle brackets (RSD-CRY-01e)', 'crypto',
     lambda r: append(r, 'module/agent/com/tulpar-com.cc', '\n#include <botan_all.h>\n')),
    ('the M-CRY module file includes a system Botan header (RSD-CRY-01e)', 'crypto',
     lambda r: append(r, 'module/agent/cry/tulpar-cry.cc', '\n#include <botan/hash.h>\n')),
    ('the build looks for a system Botan (RSD-CRY-01e)', 'crypto',
     lambda r: append(r, 'module/CMakeLists.txt', '\nfind_package(Botan 3 REQUIRED)\n')),
    ('the crypto core does not link Botan (RSD-CRY-01e)', 'crypto',
     lambda r: replace(r, 'module/CMakeLists.txt',
                       'target_link_libraries(tulpar_crypto PRIVATE tulpar_botan)\n', '')),
    ('M-CRY does not link the crypto core (RSD-CRY-01e)', 'crypto',
     lambda r: replace(r, 'module/CMakeLists.txt',
                       'DEPS tulpar_common tulpar_crypto', 'DEPS tulpar_common')),
    ('the vendored Botan is not version 3.13.0 (RSD-CRY-01e)', 'crypto',
     lambda r: replace(r, BOTAN_HEADER,
                       '#define BOTAN_VERSION_MINOR 13', '#define BOTAN_VERSION_MINOR 12')),
    ('the vendored Botan has a self-seeding generator (RSD-SIM-01c)', 'crypto_rng',
     lambda r: append(r, BOTAN_HEADER, '\n#define BOTAN_HAS_SYSTEM_RNG 20141202\n')),
    ('the crypto core reads the clock through Botan (RSD-SIM-01a)', 'wall_clock',
     lambda r: append(r, 'module/agent/cry/tulpar-crypto-random.cc',
                      '\nstatic void H(Botan::RandomNumberGenerator& r, std::span<std::uint8_t> o)\n'
                      '{\n    r.randomize_with_ts_input(o);\n}\n')),
    ('LSC declares a member that disables it (RSD-LSC-03)', 'lsc_disable',
     lambda r: replace(r, 'module/agent/lsc/tulpar-lsc.h', '    void Start() override;\n',
                       '    void Start() override;\n    void Disable();\n')),
    ('root hands mission a callback that stops the LSC (RSD-LSC-03)', 'lsc_disable',
     lambda r: replace(r, 'module/agent/root/tulpar-agent.cc', LSC_PUSH,
                       '    auto lsc = std::make_unique<LscModule>(m_self, *m_sink);\n'
                       '    LscModule* lscHandle = lsc.get();\n'
                       '    std::function<void()> abort = [lscHandle]() { lscHandle->Stop(); };\n'
                       '    m_modules.push_back(std::move(lsc));\n')),
    ('root stops the LSC through the module list in a callback (RSD-LSC-03)', 'lsc_disable',
     lambda r: replace(r, 'module/agent/root/tulpar-agent.cc', LSC_PUSH,
                       LSC_PUSH + '    AgentModule* last = m_modules.back().get();\n'
                       '    std::function<void()> abort = [last]() { last->Stop(); };\n')),
    ('root stops a module outside the agent stop (RSD-LSC-03)', 'lsc_disable',
     lambda r: append(r, 'module/agent/root/tulpar-agent.cc',
                      '\nstatic void Halt(ns3::tulpar::AgentModule& m) { m.Stop(); }\n')),
    ('root calls an LSC member not listed under I14 or I17 (RSD-LSC-03)', 'lsc_disable',
     lambda r: replace(r, 'module/agent/root/tulpar-agent.cc', LSC_PUSH,
                       '    auto lsc = std::make_unique<LscModule>(m_self, *m_sink);\n'
                       '    lsc->Start();\n'
                       '    m_modules.push_back(std::move(lsc));\n')),
    ('mission holds a module handle (RSD-LSC-03)', 'lsc_disable',
     lambda r: append(r, 'module/agent/mis/tulpar-mis.h', '\nvoid Peer(ns3::tulpar::AgentModule* m);\n')),
    ('mission stops the simulation (RSD-LSC-03)', 'lsc_disable',
     lambda r: append(r, 'module/agent/mis/tulpar-mis.cc', '\nstatic void H() { Simulator::Stop(); }\n')),
    ('security holds a handle to the LSC class (RSD-LSC-03)', 'lsc_disable',
     lambda r: append(r, 'module/agent/sec/tulpar-sec.h', '\nclass LscModule;\n')),
    ('agent includes the ground-truth header through a double slash (MD9)', 'harness',
     lambda r: append(r, 'module/agent/obs/tulpar-obs.cc',
                      '\n#include "../..//sim/tulpar-ground-truth.h"\n')),
    ('agent reads the run seed from RngSeedManager (RSD-SIM-01c)', 'wall_clock',
     lambda r: append(r, 'module/agent/evs/tulpar-evs.cc',
                      '\nstatic auto s = ns3::RngSeedManager::GetSeed();\n')),
    ('M-EVS includes Botan through a double slash (RSD-CRY-01e)', 'crypto',
     lambda r: append(r, 'module/agent/evs/tulpar-evs.cc',
                      '\n#include "../../..//third_party/botan-3.13.0/botan_all.h"\n')),
    ('a module has no target of its own (RSD-ARC-01b)', 'targets',
     lambda r: replace(r, 'module/CMakeLists.txt', 'foreach(m del evs obs sec mis)',
                       'foreach(m del evs obs sec)')),
    ('one target combines two modules (RSD-ARC-01b)', 'targets',
     lambda r: append(r, 'module/CMakeLists.txt',
                      '\ntarget_sources(tulpar_obs PRIVATE ${TULPAR_DIR}/agent/sec/tulpar-sec.cc)\n')),
    ('a target is declared outside the checked function (RSD-ARC-01b)', 'targets',
     lambda r: append(r, 'module/CMakeLists.txt',
                      '\nadd_library(both STATIC ${TULPAR_DIR}/agent/sec/tulpar-sec.cc)\n')),
    ('the harness library compiles agent code (RSD-ARC-01c)', 'targets',
     lambda r: replace(r, 'module/CMakeLists.txt', 'SOURCE_FILES ',
                       'SOURCE_FILES agent/sec/tulpar-sec.cc ')),
    ('a module has a global variable (RSD-ARC-01e)', 'shared_state',
     lambda r: append(r, 'module/agent/obs/tulpar-obs.cc', '\nint g_count = 0;\n')),
    ('a module function has a static variable (RSD-ARC-01e)', 'shared_state',
     lambda r: append(r, 'module/agent/mis/tulpar-mis.cc',
                      '\nint Next()\n{\n    static int n = 0;\n    return ++n;\n}\n')),
    ('an agent looks up the other nodes (RSD-ARC-01e)', 'shared_state',
     lambda r: append(r, 'module/agent/root/tulpar-agent.cc',
                      '\nauto Other()\n{\n    return ns3::NodeList::GetNode(1);\n}\n')),
    ('a module includes an ns-3 header (RSD-ARC-02a)', 'ns3_boundary',
     lambda r: append(r, 'module/agent/sec/tulpar-sec.cc', '\n#include "ns3/simulator.h"\n')),
    ('a module target links an ns-3 library (RSD-ARC-02a)', 'ns3_boundary',
     lambda r: append(r, 'module/CMakeLists.txt',
                      '\ntarget_link_libraries(tulpar_sec PUBLIC ${libnetwork})\n')),
    ('the pending list keeps a file that no longer uses ns-3 (RSD-ARC-02a)', 'ns3_boundary',
     lambda r: replace(r, 'module/agent/com/tulpar-hello-header.h', '#include "ns3/header.h"', '')),
    ('a module names the class of another module (RSD-ARC-02b)', 'wiring',
     lambda r: append(r, 'module/agent/obs/tulpar-obs.h', '\nclass SecModule;\n')),
    ('the event sink offers a read operation (RSD-ARC-03c)', 'event_sink',
     lambda r: replace(r, 'module/common/tulpar-event-sink.h',
                       '    virtual void Record(const Event& event) = 0;',
                       '    virtual void Record(const Event& event) = 0;\n'
                       '    virtual const Event& Last() const = 0;')),
    ('the event sink returns data through a parameter (RSD-ARC-03c)', 'event_sink',
     lambda r: replace(r, 'module/common/tulpar-event-sink.h', 'Record(const Event& event)',
                       'Record(Event& event)')),
]

# Code for RSD-ARC-01e and the number of shared variables that it holds.
SHARED_STATE = [
    ('int g_a = 0;', 1), ('namespace ns3 { namespace { std::map<int, std::string> g_map; } }', 1),
    ('std::vector<int> g_list{1, 2};', 1), ('const char* g_name = "";', 1),
    ('Foo g_foo(3);', 1), ('extern int g_b;', 1), ('inline int g_c{4};', 1),
    ('class A { static int s_count; };', 1), ('class A { inline static int s_count = 0; };', 1),
    ('void F() { static thread_local int n = 0; }', 1), ('void F() { static Foo f(3); }', 1),
    ('void F() { thread_local Foo f; }', 1),
    ('std::function<void(int)> g_call;', 1), ('Foo g_foo(bar, baz);', 1), ('struct A { int a; } g_a;', 1),
    ('enum class E { A } g_e = E::A;', 1), ('const std::unique_ptr<int> g_p = Make();', 1),
    ('std::function<int(int)> Make(int a);', 0), ('void F(double, uint32_t);', 0), ('int F(size_t n);', 0),
    ('const std::unique_ptr<const int> A = Make();', 0), ('struct A { int a; }; int F() { return 0; }', 0),
    ('constexpr int A = 1;', 0), ('const std::string A = "";', 0), ('const char* const A = "";', 0),
    ('static constexpr std::array<int, 2> A{1, 2};', 0), ('class A { int m_a{0}; static int Get(); };', 0),
    ('int F(int a); int G() { int n = 0; return n; }', 0), ('enum class E { A, B };', 0),
    ('A& A::operator=(A&& a) noexcept = default;', 0), ('bool operator==(const A& a, const A& b) { return 1; }', 0),
    ('struct A { int a = 0; }; using B = A;', 0), ('A::A() : m_a{1}, m_b{2} {}', 0),
    ('NS_LOG_COMPONENT_DEFINE(""); int F() { return 0; }', 0), ('template <typename T> T F(T t) { return t; }', 0),
    ('void F() { int x = static_cast<int>(2.0); }', 0),
]


def plant_listed_interface(root):
    """Wire a waypoint member that the rules list under I14 (TULPAR-488 defines the real one)."""
    replace(root, 'module/agent/lsc/tulpar-lsc.h', '    void Start() override;\n',
            '    void Start() override;\n    void ProposeWaypoint(int waypoint);\n')
    replace(root, 'module/agent/root/tulpar-agent.cc', LSC_PUSH,
            '    auto lsc = std::make_unique<LscModule>(m_self, *m_sink);\n'
            '    LscModule* lscHandle = lsc.get();\n'
            '    std::function<void(int)> waypoints = [lscHandle](int w) { lscHandle->ProposeWaypoint(w); };\n'
            '    m_modules.push_back(std::move(lsc));\n')


def violations(root):
    checker = Checker(root, RULES)
    checker.check_sources()
    checker.check_cmake()
    return checker.violations


def dependency_direction(tmp):
    """RSD-ARC-02e: yield (title, passed) for a permitted and a reversed direction, and a shared type."""
    use = '\n#include "{0}"\n'
    case = Path(tmp) / 'permitted'
    make_tree(case)
    append(case, 'module/agent/evs/tulpar-evs.cc', use.format('tulpar-cry.h'))
    yield 'RSD-ARC-02e a permitted direction passes', not violations(case)
    case = Path(tmp) / 'reversed'
    make_tree(case)
    append(case, 'module/agent/cry/tulpar-cry.cc', use.format('tulpar-evs.h'))
    append(case, 'module/CMakeLists.txt', '\ntarget_link_libraries(tulpar_cry PUBLIC tulpar_evs)\n')
    found = [(rule, where.split(':')[0], message) for rule, where, message in violations(case)]
    yield 'RSD-ARC-02e a reversed include is reported with its source, target and rule', \
        ('module', 'module/agent/cry/tulpar-cry.cc', 'cry includes tulpar-evs.h from evs') in found
    yield 'RSD-ARC-02e a reversed link is reported with its source, target and rule', \
        ('module', 'module/CMakeLists.txt', 'tulpar_cry links tulpar_evs') in found
    case = Path(tmp) / 'shared'
    make_tree(case)
    (case / 'module/common/tulpar-shared-value.h').write_text(
        '#pragma once\nstruct SharedValue\n{\n    int value{0};\n};\n', encoding='utf-8')
    for part in RULES['agent_modules']:
        if part != 'description':
            append(case, f'module/agent/{part}/tulpar-{part}.h', use.format('tulpar-shared-value.h'))
    yield 'RSD-ARC-02e a shared value type causes no report', not violations(case)


def boundary_checks():
    """Checks of RSD-ARC-01e and RSD-ARC-02e that look at more than the violated rule."""
    wrong = [code for code, count in SHARED_STATE if len(list(shared_variables(code))) != count]
    with tempfile.TemporaryDirectory() as tmp:
        results = list(dependency_direction(tmp))
    results.append((f'RSD-ARC-01e shared variables are told from other code {wrong}', not wrong))
    for title, ok in results:
        print(('PASS' if ok else 'FAIL') + f' {title}')
    failures = sum(not ok for _, ok in results)
    print(f'boundary checks: {len(results) - failures}/{len(results)} passed')
    return 1 if failures else 0


def main():
    failures = 0
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp) / 'clean'
        make_tree(base)
        found = run_checker(base)
        print(('PASS' if not found else 'FAIL') + f' clean tree has no violation {sorted(found)}')
        failures += bool(found)
        for i, (title, rule, plant) in enumerate(CASES, 1):
            case = Path(tmp) / f'case{i}'
            make_tree(case)
            plant(case)
            found = run_checker(case)
            ok = rule in found
            failures += not ok
            print(('PASS' if ok else 'FAIL') + f' {title}: expected [{rule}], got {sorted(found)}')
        case = Path(tmp) / 'listed'
        make_tree(case)
        plant_listed_interface(case)
        rules = json.loads(json.dumps(RULES))
        rules['lsc_reach']['interfaces']['I14'] = ['ProposeWaypoint']
        found = run_checker(case, rules)
        failures += bool(found)
        print(('PASS' if not found else 'FAIL') + f' a member listed under I14 reaches the LSC (RSD-LSC-03): '
              f'expected no violation, got {sorted(found)}')
        case = Path(tmp) / 'olsr'
        make_tree(case)
        replace(case, 'module/sim/tulpar-scenario.cc', '    internet.SetRoutingHelper(Ipv4StaticRoutingHelper());\n',
                '    OlsrHelper olsr;\n    internet.SetRoutingHelper(olsr);\n')
        replace(case, 'module/sim/tulpar-scenario.cc', '"IpForward", BooleanValue(false)', '"IpForward", BooleanValue(true)')
        found = run_checker(case)
        failures += bool(found)
        print(('PASS' if not found else 'FAIL') + f' the scenario installs OLSR and enables forwarding (RSD-COM-01a): '
              f'expected no violation, got {sorted(found)}')
    total = len(CASES) + 3
    print(f'test_check_static: {total - failures}/{total} passed')
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main() | boundary_checks())
