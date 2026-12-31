# TULPAR

TULPAR is a simulation study of a distributed collective of unmanned aerial vehicles (UAVs) and unmanned surface vehicles (USVs). The vehicles share synthetic observations of a maritime area, assess one another locally and carry out a fixed mission under recorded human supervision. The study runs in the ns-3 network simulator, and a viewer based on the SIMDIS SDK replays the completed run offline.

Graduation project, Department of Computer Engineering, Yaşar University, 2026–2027. Advisor: Prof. Dr. Ahmet Hasan Koltuksuz.

## The problem

A team of vehicles depends on wireless links that appear and disappear, and on members that report what they observe. A member whose software is compromised still signs with its own valid key: cryptography shows who sent a message and that it arrived intact, but not that its content is true.

TULPAR asks whether independent agents can reach justified conclusions about the area and about each other without a central authority. Every agent evaluates the information it has received in the same deterministic way, but keeps its own view, because in a partitioned network the agents do not hold the same information at the same time. Operators affect mission permissions only, never security states or local safety.

## Scope

- One reference configuration: 12 UAVs and 7 USVs in three fixed groups, in a 30-minute run evaluated in 5 s steps.
- Seven controlled experiment types of faulty or malicious behavior (S1 to S7), a network partition, a supervision link outage and a recorded human session with the commands HOLD, RESUME, ABORT and SUPPORT.
- Simulation only: no physical vehicle, sensor, radio or satellite. Cryptography uses real algorithms through Botan.
- The viewer shows a completed run near Marmara Island. The placement is a display choice, and the viewer has no live connection to the simulation.

The requirements are specified in the [Requirements Specification Document (RSD)](docs/rsd/TULPAR_RSD.md): requirement groups decomposed into atomic requirements, each with a verification method and an acceptance criterion. The RSD is a living document; its copy on `main` is the only valid version. Section 6.5 lists what is excluded.

## Architecture

Each of the 19 platforms runs the same agent. The agent consists of eight modules:

| Module | Responsibility |
|---|---|
| M-COM Communication | UDP messages over the ns-3 Wi-Fi ad hoc network with OLSR routing; the read-only copy of the OLSR tables and the connectivity classes |
| M-DEL Delivery | Bounded delivery: message states, acknowledgments, retries, queues and expiry |
| M-CRY Cryptography | Provisioned identities, pairwise sessions, signatures with signing roles, and deterministic random input |
| M-EVS Evidence store | Immutable signed records, window bundles, digests, reconciliation and late records |
| M-OBS Observation fusion | Fusion of synthetic observations by independence root, claim statuses and the verification backlog |
| M-SEC Security assessment | Findings F1 to F3, channel and platform states, permissions, recovery and quarantine |
| M-MIS Mission | The fixed mission plan, guest participation, operator commands and the Return phase |
| M-LSC Local safety controller | Accepts or refuses each movement segment against the area, the land square and the timed zones |

The simulation harness (M-SIM) loads the scenario, schedules the inputs, owns the network and mobility models and writes the event log. An evaluator outside M-SIM compares the event log of the run with the oracle. No agent can read the ground truth or the oracle.

Each module is a separate static build target, so a module can use only what its target links. `tools/check_static.py` checks the include and link graph against RSD Table 4.25 and the architectural invariants: for example, security reaches mission only through the permission view, the local safety controller links nothing but the shared types, and no agent code reaches the ground truth.

## Team

| Member | Area |
|---|---|
| Cemre Karabulut | Communication and delivery |
| Özgür Can Güngör | Cryptography and the evidence store |
| Berkan Mursal | Observation fusion and distributed security |
| Berra Senem Mıynat | Mission management and operator commands |
| Çağlar Mesci | Local safety controller; simulation infrastructure, SIMDIS viewer, operator console and evaluator |

Folder ownership and the working rules are in `CLAUDE.md`.

## Roadmap

The work is built in stages, each closed by an integration gate (RSD Section 5.4). Jira holds the current status of every work package.

| Gate | Target | Content |
|---|---|---|
| G0 | 15 January 2027 | Environment: toolchain, build targets, static checks, deterministic log format and CI |
| G1 | 29 January 2027 | Schemas, record encoding, provisioning and a small scenario through the evaluation cycle |
| G2 | 26 February 2027 | Network, delivery, reconciliation and SATCOM model; a sample dataset in the viewer |
| G3 | 19 March 2027 | Independent module tests |
| G4 | 26 March 2027 | Policy, reference scenario and oracle fixed; formal verification |
| G5 | 16 April 2027 | Integration: the reference run and its predicates |
| G6 | 30 April 2027 | Demonstration: the recorded human session and its replay |
| Final report | 30 April 2027 | |

## Getting started

Requirements: Ubuntu 24.04 (or the image in `docker/`), GCC 13, CMake 3.28 or later, Ninja, Python 3 and git.

```bash
scripts/bootstrap.sh     # clone ns-3.49, link module/ into contrib/tulpar, configure
scripts/build.sh         # build the tulpar library, the tulpar-g0 scenario and the test runner
scripts/g0_checks.sh     # gate G0 checks; logs, hashes and a summary in out/g0/
```

Run a scenario by hand:

```bash
cd external/ns-3
./ns3 run "tulpar-g0 --seed=11 --run=1 --duration=60 --eventLog=/tmp/events.log"
```

## Repository layout

| Path | Content |
|---|---|
| `module/` | The ns-3 module `tulpar` |
| `module/agent/<m>/` | One directory and static target per agent module; `root/` wires them together |
| `module/common/` | Shared types and the write-only event sink |
| `module/sim/` | Simulation harness: scenario controller, ground-truth store and event log |
| `module/examples/`, `module/test/` | Scenarios and the ns-3 test suites |
| `tools/` | Static dependency and wall-clock checks |
| `scripts/` | Bootstrap, build and gate checks |
| `docs/rsd/` | The RSD and the mapping of the earlier requirement identifiers |
| `docs/design/`, `docs/g0/`, `docs/backlog/` | Design documents, the G0 report and the historical Jira backlog map; where they differ from the RSD, the RSD governs |

## How we work

- **Jira.** All work is tracked in the Jira project `TULPAR`. The open work packages carry the label `work-package`, and each one lists its RSD requirements and acceptance criteria. The labels of closed issues are explained in [`CLAUDE.md`](CLAUDE.md).
- **Branches.** One short-lived branch per Jira issue, created from `main` and named `TULPAR-<n>-<short-name>`. Every commit message starts with the issue key, for example `TULPAR-123: Add beacon jitter`.
- **Pull requests.** Changes reach `main` only through pull requests, and a pull request is merged only when CI passes: static checks, code style, build, ns-3 test suites and gate checks.
- **Evidence.** A requirement is marked verified only with a run id, a seed and a commit. Numbers that no run produced never appear in results.
- **Claude Code** follows the same rules; see [`CLAUDE.md`](CLAUDE.md).

## License

GPL-2.0-only, the license of ns-3 (see [`LICENSE`](LICENSE)).
