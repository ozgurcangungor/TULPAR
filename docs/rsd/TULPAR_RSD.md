COMP4910 Senior Design Project 1, Fall 2026

Yaşar University — Department of Computer Engineering

Advisor: Prof. Dr. Ahmet Hasan Koltuksuz

# TULPAR

**Requirements Specification Document**

17.12.2026

By:

Özgür Can Güngör, 21070001058  
Cemre Karabulut, 22070001026  
Berkan Mursal, 22070001009  
Berra Senem Mıynat, 23070001056  
Çağlar Mesci, 22070001051

**Table of Contents**

- [1 Introduction](#1-introduction)
  - [1.1 Project background and motivation](#11-project-background-and-motivation)
  - [1.2 System objectives](#12-system-objectives)
  - [1.3 Project scope](#13-project-scope)
  - [1.4 Reference configuration](#14-reference-configuration)
  - [1.5 Document conventions](#15-document-conventions)
  - [1.6 Terms and abbreviations](#16-terms-and-abbreviations)
  - [1.7 Relationship to the DSD and deliberate deviations](#17-relationship-to-the-dsd-and-deliberate-deviations)
- [2 Existing Systems and Technical Context](#2-existing-systems-and-technical-context)
  - [2.1 Technologies and simulation environment](#21-technologies-and-simulation-environment)
  - [2.2 Existing approaches relevant to the project](#22-existing-approaches-relevant-to-the-project)
  - [2.3 Technical problems and constraints](#23-technical-problems-and-constraints)
  - [2.4 Motivation for the distributed architecture](#24-motivation-for-the-distributed-architecture)
- [3 Operational Activities of the Proposed System](#3-operational-activities-of-the-proposed-system)
  - [3.1 Collective organization and local views](#31-collective-organization-and-local-views)
  - [3.2 Mission workflow](#32-mission-workflow)
  - [3.3 Guest participation](#33-guest-participation)
  - [3.4 Communication and delivery](#34-communication-and-delivery)
  - [3.5 Evidence records and deterministic evaluation](#35-evidence-records-and-deterministic-evaluation)
  - [3.6 Observation fusion and the verification backlog](#36-observation-fusion-and-the-verification-backlog)
  - [3.7 Security assessment and responses](#37-security-assessment-and-responses)
  - [3.8 Human-on-the-Loop supervision and simplified SATCOM](#38-human-on-the-loop-supervision-and-simplified-satcom)
  - [3.9 Local safety](#39-local-safety)
  - [3.10 Simulation, replay and visualization workflow](#310-simulation-replay-and-visualization-workflow)
  - [3.11 Reference experiment](#311-reference-experiment)
- [4 Requirements](#4-requirements)
  - [4.1 System architecture (ARC)](#41-system-architecture-arc)
  - [4.2 Communication and delivery (COM)](#42-communication-and-delivery-com)
  - [4.3 Identity and cryptography (KEY)](#43-identity-and-cryptography-key)
  - [4.4 Evidence store and deterministic evaluation (EVS)](#44-evidence-store-and-deterministic-evaluation-evs)
  - [4.5 Observation fusion and verification backlog (FUS)](#45-observation-fusion-and-verification-backlog-fus)
  - [4.6 Security assessment and responses (SAS)](#46-security-assessment-and-responses-sas)
  - [4.7 Mission execution and guest participation (MSN)](#47-mission-execution-and-guest-participation-msn)
  - [4.8 Human-on-the-Loop supervision and simplified SATCOM (HTL)](#48-human-on-the-loop-supervision-and-simplified-satcom-htl)
  - [4.9 Local safety (LSC)](#49-local-safety-lsc)
  - [4.10 Simulation harness and reference experiment (EXP)](#410-simulation-harness-and-reference-experiment-exp)
  - [4.11 Replay dataset and viewer (VIS)](#411-replay-dataset-and-viewer-vis)
  - [4.12 Interfaces and data formats (IFC)](#412-interfaces-and-data-formats-ifc)
  - [4.13 Performance and resource limits (PRF)](#413-performance-and-resource-limits-prf)
- [5 Verification](#5-verification)
  - [5.1 Verification approach](#51-verification-approach)
  - [5.2 Architectural invariants and acceptance rules](#52-architectural-invariants-and-acceptance-rules)
  - [5.3 Tests and formal verification](#53-tests-and-formal-verification)
  - [5.4 Development phases and integration gates](#54-development-phases-and-integration-gates)
  - [5.5 Traceability and coverage](#55-traceability-and-coverage)
  - [5.6 Validation and verification status](#56-validation-and-verification-status)
  - [5.7 Demonstration acceptance scope](#57-demonstration-acceptance-scope)
- [6 Assumptions, Limitations and Exclusions](#6-assumptions-limitations-and-exclusions)
  - [6.1 Assumptions](#61-assumptions)
  - [6.2 Guarantees and their boundaries](#62-guarantees-and-their-boundaries)
  - [6.3 Known limitations](#63-known-limitations)
  - [6.4 What this document does not claim](#64-what-this-document-does-not-claim)
  - [6.5 Excluded features](#65-excluded-features)
  - [6.6 Optional items and future work](#66-optional-items-and-future-work)
- [References](#references)

# 1 Introduction

## 1.1 Project background and motivation

Unmanned aerial vehicles (UAVs) and unmanned surface vehicles (USVs) are increasingly studied as cooperating teams for maritime tasks such as search and surveillance [1]. A team of this kind depends on wireless links that appear and disappear, and on its members reporting what they observe. Both dependencies are attack surfaces: links can fail or be cut, and a member whose software is compromised still signs its messages with a valid key [2]. Cryptography can show who sent a message and that it arrived intact, but it cannot show that the content is true or that the sender still behaves correctly.

TULPAR is an academic simulation study of this problem. It models a collective of twelve UAVs and seven USVs in three groups that share observations of a maritime area, assess one another's behavior and carry out a fixed mission under human supervision. Each vehicle is represented by an independent software agent. The agents evaluate the information they have received in the same deterministic way, but each keeps its own view, because in a partitioned network the agents do not hold the same information at the same time. The study asks whether such agents can reach justified conclusions about the observed area and about each other without a central authority, while bounding the effect of a misbehaving member and keeping every decision explainable.

The system is implemented as a module for the ns-3 network simulator [3]. A 30-minute reference experiment exercises seven controlled types of faulty or malicious behavior, a network partition, a supervision link outage and a recorded human supervision session. The completed run is exported as a dataset and replayed in a separate viewer built on the SIMDIS SDK [4]. All results come from computed simulation events; no physical vehicle, sensor, radio or satellite is used.

The design of TULPAR is described in the Design Specifications Document (DSD) of 11 December 2026 [5]. This Requirements Specification Document (RSD) states the obligations of that design as numbered, verifiable requirements, fixes the values and rules that the design names as inputs to the implementation, and defines how each requirement is verified. Chapter 1 introduces the system, its scope and the conventions of the document. Chapter 2 places the project in its technical context, and Chapter 3 describes how the system operates, including the complete reference experiment. Chapter 4 states the requirements, Chapter 5 describes their verification, Chapter 6 states the assumptions, guarantees, limitations and exclusions on which they rest, and the references close the document.

## 1.2 System objectives

The objectives of TULPAR follow from the problem above and from the objectives of the DSD [5, §1.2]. Table 1.1 lists them together with the property of the design that serves each one.

**Table 1.1. System objectives.**

| Objective | Design property that serves it |
|---|---|
| Accountable decisions | Every local decision references the evidence and the policy version it rests on |
| Distributed evaluation | There is no central security authority and no shared mutable security state |
| Uncertainty handling | Claim statuses and the verification backlog express unresolved information explicitly |
| Bounded supervision | Recorded human commands affect mission permissions, never security states or local safety |
| Repeatable verification | Fixed inputs, deterministic evaluation and expected results registered before the run |
| Explainable presentation | The replay shows recorded events and the local view of a selected observer |

The study answers four questions, which the DSD separates because they have different answers [5, §1.5]. First, whether an input is attributable to an enrolled origin and arrived intact. Second, whether the information it carries is supported by independent evidence. Third, whether a local security response against a participant is justified and proportionate. Fourth, whether a predefined mission activity may proceed. An authentic observation can be wrong, a correct observation can arrive late, and an unresolved observation does not establish a violation; the requirements therefore never merge these questions into a single trust score.

## 1.3 Project scope

TULPAR is a 19-platform, 30-minute, synthetic and reproducible simulation experiment. The scope comprises the following parts, each specified in Chapter 4:

- independent agents with eight modules each, evaluated in deterministic 5 s steps (Section 4.1);
- a simulated Wi-Fi ad hoc network with OLSR routing, a bounded delivery service and evidence reconciliation after partitions (Section 4.2);
- library-backed cryptography with pre-mission provisioning, pairwise sessions and role-restricted signatures (Section 4.3);
- an immutable evidence store with signed window bundles, digests and late-record correction (Section 4.4);
- log-likelihood fusion of synthetic observations with independence roots, seven claim statuses and a verification backlog (Section 4.5);
- a closed catalog of security findings, graded responses, channel and platform state machines, controlled recovery and quarantine on verifiable proof (Section 4.6);
- a fixed mission plan with conditional execution, a Return phase and guest participation in another group's activity (Section 4.7);
- human-on-the-loop supervision through a recorded session with four commands, carried over one abstract SATCOM channel (Section 4.8);
- an abstract local safety controller (Section 4.9);
- a simulation harness with seven experiment types, a fixed reference experiment, an independent oracle and evaluator (Section 4.10);
- an offline replay dataset and a viewer with observer-specific panels (Section 4.11);
- the data formats and internal interfaces that connect these parts (Section 4.12), and their resource limits (Section 4.13).

The following are outside the scope of this version: jamming and its detection, a command ship, a physical headquarters, connectivity repair, task tendering and dynamic task allocation, a priority command, multiple or designated gateways, a radio beacon or liveness signal of the local safety controller, containment of a common-mode compromise, boot quotes and hardware attestation, minimum separation distances, physical sensors and their signal processing, real vehicle control, real satellite links and binary diversification of the agent software. Section 6.5 gives the reason for each exclusion.

The study evaluates the behavior of the system under the assumptions of Chapter 6. It does not certify an operational system, and it makes no claim about real radio, vehicle, satellite or cryptographic hardware performance (Section 6.4).

## 1.4 Reference configuration

The reference configuration is the configuration in which the system is verified and demonstrated. Its roster consists of 19 platforms in three fixed groups (Table 1.2). Each platform carries one synthetic sensor profile, EO-X, IR-Y or Radar-Z, and one logical build class, E, I or R; within each group, platforms with the same profile have different build classes, so that profile and build together separate independence roots [5, §3.10]. The build class is a modeling attribute and does not denote a separately compiled binary (Section 6.3).

**Table 1.2. Reference roster, sensor profiles, build classes and start points.**

| Group | Platform | Profile | Build | Start and Return point (m) |
|---|---|---|---|---|
| A | UAV-1 | EO-X | E | (0, 900) |
| A | UAV-2 | EO-X | I | (20, 900) |
| A | UAV-3 | IR-Y | I | (40, 900) |
| A | UAV-4 | IR-Y | R | (60, 900) |
| A | USV-1 | Radar-Z | R | (80, 900) |
| A | USV-2 | Radar-Z | E | (100, 900) |
| B | UAV-5 | EO-X | I | (800, 900) |
| B | UAV-6 | EO-X | R | (820, 900) |
| B | UAV-7 | IR-Y | R | (840, 900) |
| B | UAV-8 | IR-Y | E | (860, 900) |
| B | USV-3 | Radar-Z | E | (880, 900) |
| B | USV-4 | Radar-Z | I | (900, 900) |
| B | USV-5 | Radar-Z | R | (920, 900) |
| C | UAV-9 | EO-X | R | (400, 50) |
| C | UAV-10 | EO-X | E | (420, 50) |
| C | UAV-11 | IR-Y | E | (440, 50) |
| C | UAV-12 | IR-Y | I | (460, 50) |
| C | USV-6 | Radar-Z | I | (480, 50) |
| C | USV-7 | Radar-Z | R | (500, 50) |

**Area.** The experiment uses a synthetic rectangular area of [0, 1000] × [0, 1000] m in local east-north coordinates, with x pointing east and y pointing north. A synthetic land square occupies [400, 600] × [400, 600] m and may not be entered by USVs. The operating regions of the groups are x 0–390 m, y 610–1000 m for group A, x 610–1000 m, y 610–1000 m for group B and x 0–1000 m, y 0–350 m for group C, with centers (100, 900), (900, 900) and (500, 50). The area is shown in the viewer near Marmara Island with the visual origin 40.60° N, 27.60° E; this placement is a display choice and carries no geographic or range claim.

**Start points.** Within each group the members are ordered with the UAVs first and then the USVs, each in ascending number, and given an index j starting from 0. The start point of member j is (xc + 20(j − 5), yc), where (xc, yc) is the center of its group, and the start point is also the platform's Return point.

**Motion.** UAVs fly at 25 m/s at a height of 150 m. USVs move at 8 m/s at a model height of 0 m and are displayed at the sea surface. Movement follows predefined waypoints with linear interpolation; no route is generated during the run.

**Mission plan.** Every platform has one task that moves it 100 m north of its start point and holds it there until 28:30, with that time as the task's deadline. Two platforms differ. USV-7's task moves it to (850, 350) and holds it there until 28:30. UAV-8 has two tasks: the first moves it 100 m north and ends at 24:30, and the second, with the earliest start 24:30, moves it 100 m east and holds it until 28:30. Each of the two guest opportunities adds one guest task for its guest, so that the plan holds 22 tasks; a guest task can start only through an accepted guest request (Section 3.3). The plan ends at 28:30, after which every platform returns to its start point. The mission ends at 30:00, and a final 5 s drain evaluates the last window without new inputs.

**Opportunities.** The plan contains three verification opportunities and two guest opportunities, listed with the reference experiment in Table 3.5.

**Further identities.** Besides the 19 platforms, the provisioning package contains the supervision endpoint SUP-EP, two operator identities OP-1 and OP-2, and two synthetic test identities TEST-S4 and TEST-S5 used by the experiment types S4 and S5. None of these identities is a platform, and none is counted in the 342 directed security relationships between the 19 platforms (Table 4.4). There is no gateway role: every platform reaches SUP-EP over its own SATCOM link.

## 1.5 Document conventions

**Identifiers.** A requirement identifier such as RSD-EVS-02c consists of the document prefix RSD, a three-letter area code (Table 1.3), the number of a group requirement within its area and a letter for each atomic requirement of the group. In the requirement tables, the group row carries the group's identifier and title, and the lettered rows below it are the atomic requirements. Identifiers are never renumbered, and an identifier is never reused for another obligation; a removed requirement is marked as withdrawn.

**Table 1.3. Requirement areas and their codes.**

| Code | Area | Section | Atomic requirements |
|---|---|---|---|
| ARC | System architecture | 4.1 | 28 |
| COM | Communication and delivery | 4.2 | 54 |
| KEY | Identity and cryptography | 4.3 | 55 |
| EVS | Evidence store and deterministic evaluation | 4.4 | 63 |
| FUS | Observation fusion and verification backlog | 4.5 | 47 |
| SAS | Security assessment and responses | 4.6 | 66 |
| MSN | Mission execution and guest participation | 4.7 | 71 |
| HTL | Human-on-the-Loop supervision and simplified SATCOM | 4.8 | 73 |
| LSC | Local safety | 4.9 | 14 |
| EXP | Simulation harness and reference experiment | 4.10 | 86 |
| VIS | Replay dataset and viewer | 4.11 | 42 |
| IFC | Interfaces and data formats | 4.12 | 30 |
| PRF | Performance and resource limits | 4.13 | 14 |

**Normative language.** "Shall" marks a binding requirement, and each atomic requirement contains exactly one "shall" obligation. Explanatory text, notes and tables of states, values and transitions define the terms that the requirements use; a requirement that refers to such a table makes the table binding.

**Reference configuration.** A requirement that names the reference configuration, the reference scenario or a platform of Table 1.2 binds that configuration. Every other requirement applies to any configuration that respects the limits of this section and the assumptions of Chapter 6. Acceptance criteria are stated for the reference configuration because the tests and the reference run use it.

**Verification and acceptance.** Each verification entry starts with the codes of the verification methods (Table 1.4) and then gives the acceptance criterion. A criterion names the fixture, test, reference-run predicate or analysis on which it relies. The name of every automated check contains the identifiers of all requirements it verifies.

**Table 1.4. Verification methods and the number of atomic requirements that use each.**

| Method | Code | Meaning in TULPAR | Evidence produced | Count |
|---|---|---|---|---|
| Static check | S | Check of build targets, includes, links, types or forbidden calls by tools/check_static.py and the build | Static-check output in CI | 86 |
| Inspection | I | Inspection of a configuration, scenario file, schema, plan or document | Inspection record | 67 |
| Test | T | Deterministic unit, integration, replay or fixture test that must pass in every run | Test log with commit, inputs and seed | 517 |
| Run-based check | M | Deterministic check of predicates on the run event log of the reference run or of a fixture run with a stated seed and run number | Event log, run identity, seed and evaluator report | 46 |
| Analysis | A | Model checking of the platform security state machine in UPPAAL | Model, queries, parameter digest and result | 6 |

A requirement may use more than one method (79 do). Demonstration is not used as a verification method; the demonstration of Section 5.7 presents results that the methods above have already established.

**Evidence.** A requirement is verified only when its check has passed in CI on a recorded commit; for run-based checks the record also contains the run identity and the seed. No value enters a result table unless a run produced it.

**Notation.** Times written as mm:ss are logical times from the start of the run; 14:02.5 means 14 minutes 2.5 seconds. Intervals [a, b) include a and exclude b. Log-likelihood values are written in units of 1/1000, so that 2944 stands for 2.944.

**Status.** Every requirement in Chapter 4 is a CORE requirement of this version; Section 5.6 records approval and verification separately.

**Document maintenance.** This document is kept as a single file, docs/rsd/TULPAR_RSD.md, in the project repository and is changed only through pull requests. The copy on the main branch is the only valid version. A copy sent outside the repository is identified by the date on its title page and the commit it was taken from. An architecture document or design note that differs from this document does not change it.

## 1.6 Terms and abbreviations

Table 1.5 defines the terms used in the requirements, and Table 1.6 lists the abbreviations.

**Table 1.5. Terms.**

| Term | Meaning |
|---|---|
| Agent | The TULPAR software that represents one platform: eight modules evaluated together |
| Platform | One of the 19 simulated vehicles of the roster |
| Group | One of the fixed groups A, B and C; membership does not change during the run |
| Observer | The agent whose local view a state, status or display belongs to |
| Window | The 5 s interval [5000k, 5000(k+1)) ms of logical time with index k |
| Step | One evaluation cycle Freeze, Observation, Security and Apply at a window boundary |
| Record | A typed, immutable statement of one origin, identified by the digest of its canonical content |
| Bundle | The signed set of all records of one origin and one window |
| Digest | The periodic summary of the bundles an agent holds, used to find differences between stores |
| Claim | A statement about a synthetic contact, either that it exists or that it has a given type |
| Root | The unit of independence in fusion: contributions with the same root count once |
| Finding | A candidate statement about a channel or platform that each receiver re-derives (F1 to F3) |
| Grade | The strength of support of a finding, G0 to G3 |
| Response | The bounded reaction to a graded finding, L1 to L4 |
| Clean, Adverse, Inconclusive | The classification of a window for recovery from a concern |
| Blocking condition | A condition that prevents a recovery step: an examination of a finding in the same scope that is still pending as Inconclusive (RSD-SAS-03c), or a valid basis of another concern that has not recovered (RSD-SAS-08f) |
| Episode | One continuous period in which a platform is Restricted in an observer's view |
| Taint | The ineligibility of all ordinary records of an origin after a valid proof against it |
| Backlog episode | One period of unresolved uncertainty about a claim, with a budget of verification opportunities |
| Opportunity | A predefined activity: a verification opportunity for a claim or a guest opportunity for participation |
| Host, guest | The platform whose group offers a guest opportunity, and the platform that participates in it |
| Command result | APPLIED, VOID or REJECTED, recorded per command and recipient |
| Connectivity class | Connected, Partial, Alone or Unknown, derived from the local routing tables |
| Message class | C0 telemetry, C1 unicast mission data, C2 supervision, C3 evidence exchange |
| Drain | The final 5 s [30:00, 30:05) in which the last window is evaluated without new inputs |
| Harness | M-SIM: scenario loading, scheduling, models, fixtures and instrumentation |
| Oracle | The file of ground truth and expected predicates, read only by the evaluator |
| Run event log | The file eventlog.jsonl that the event sink writes during a run and the evaluator reads (RSD-IFC-07) |

**Table 1.6. Abbreviations.**

| Abbreviation | Meaning |
|---|---|
| AAD | Additional authenticated data |
| ACK | Acknowledgment |
| AES-GCM | Advanced Encryption Standard in Galois/Counter Mode |
| CI | Continuous integration |
| DSD | Design Specifications Document |
| DTN | Delay-tolerant networking |
| EO, IR | Electro-optical, infrared |
| HKDF | HMAC-based key derivation function |
| HMAC | Hash-based message authentication code |
| HOTL | Human-on-the-Loop |
| IV | Initialization vector |
| JSONL | JSON Lines |
| LLR | Log-likelihood ratio |
| LSC | Local safety controller (module M-LSC) |
| ML-DSA | Module-lattice-based digital signature algorithm |
| ML-KEM | Module-lattice-based key-encapsulation mechanism |
| M-COM, M-DEL, M-CRY, M-EVS, M-OBS, M-SEC, M-MIS, M-LSC, M-SIM | Communication, delivery, cryptography, evidence store, observation, security, mission, local safety and simulation-harness modules |
| OLSR | Optimized Link State Routing |
| RSD | Requirements Specification Document |
| SATCOM | Satellite communications (an abstract channel in TULPAR) |
| SHA | Secure Hash Algorithm |
| SUP-EP | Supervision endpoint |
| UAV, USV | Unmanned aerial vehicle, unmanned surface vehicle |
| UDP | User Datagram Protocol |

## 1.7 Relationship to the DSD and deliberate deviations

The DSD defines the design of TULPAR: its architecture, modules, classes and data flows [5]. This document states what that design must achieve, in a form that can be verified. Where the DSD names a value or a rule as something to be fixed before implementation, this document fixes it: the finding-specific recovery predicates and the message-level permissions [5, §3.6.2, §3.6.7], the RESUME applicability predicate [5, §3.8.3], the supervision endpoint and its link configuration [5, §3.8.4], the connectivity classes and their freshness [5, §3.2.2], the canonical encoding [5, §3.3.2] and the replay record contract [5, §3.11.1.1]. The atomic requirement-to-test mapping that the DSD lists as an acceptance dependency [5, §4.5] is the traceability register of Section 5.5.

Where this document and the DSD differ, this document governs. Five differences are deliberate and are listed in Table 1.7; each simplifies the first implementation without changing the questions the study answers.

**Table 1.7. Deliberate deviations from the DSD.**

| ID | DSD approach | This document | Reason |
|---|---|---|---|
| D1 | Connectivity observations are part of the evidence catalog [5, §3.4.2] | Connectivity observations stay in each agent's local diagnostic log (RSD-COM-09) | A delivery problem must not turn into a finding or a fusion contribution by itself |
| D2 | Records may be related by supersession [5, §3.4.2] | No record supersedes another; corrections come from new evidence and recomputed eligibility (RSD-EVS-09) | The original record and the decisions that used it stay unchanged and explainable |
| D3 | An invalid revocation record is a direct proof category [5, §3.6] | There is no revocation mechanism and therefore no such category; three proof categories remain (RSD-SAS-04) | Pairwise sessions without group keys need no revocation, and quarantine is a local decision |
| D4 | Watch moves to Restricted on a valid L3 basis [5, §3.6.1] | The transitions from Watch and from Probation to Restricted require a new L3 basis built on a finding that caused no earlier transition (RSD-SAS-07d) | One finding cannot raise a platform twice, and every escalation shows new evidence, which is the defense against on-off behavior [31] |
| D5 | A synthetic input to an agent is a modeled observation [5, §3.13] | In S2 and S6, the experiment driver passes scripted findings to M-SEC of the subject, which publishes them as its own Finding records; the interface I32 exists for these two fixtures only (RSD-EXP-02b) | The receivers face exactly what a misbehaving platform would sign and send |

# 2 Existing Systems and Technical Context

## 2.1 Technologies and simulation environment

TULPAR is built from established tools, each with a defined role. Table 2.1 lists them with the versions that the build and the run manifests record [5, §2.3].

**Table 2.1. Technologies and their roles.**

| Technology | Version | Role in TULPAR |
|---|---|---|
| ns-3 network simulator [3] | 3.49 | Discrete-event simulation; Wi-Fi 802.11n ad hoc model [6], IPv4, OLSR [7], UDP, MatrixPropagationLossModel, WaypointMobilityModel and seeded random streams |
| C++ with GCC, CMake and Ninja | C++23, GCC 13 | The TULPAR module of ns-3, built as one static target per agent module, under GPL-2.0-only |
| Ubuntu in Docker | 24.04 | Reproducible build and run environment of the simulation |
| Botan [8] | 3.13.0, vendored | ML-KEM-1024 [9], ML-DSA-87 [10], AES-256-GCM [11], SHA-384 [12], HMAC-SHA-384 [13], HKDF-SHA-384 [14] |
| JSON and JSON Lines [15], [16] | — | Scenario, harness, oracle and manifest files; event and replay records |
| Python | 3 | Observation generator, oracle evaluator, cross-language encoding checks and static checks |
| UPPAAL [17] | 5.0.0 | Model checking of the security state machine with timed automata [18], [19] |
| SIMDIS SDK [4] | 1.25 | Three-dimensional scene of the replay viewer |
| Dear ImGui [20] | Version supported by the SIMDIS SDK build | Panels and playback controls of the viewer |
| Visual Studio | 2026 | Native Windows build of the viewer |

The simulation runs on Linux and the viewer on Windows. The two never run together: the simulation writes a completed dataset, and the viewer reads it offline. This file boundary removes any binary or clock coupling between the two environments and makes every replay a replay of recorded events [5, §2.4].

ns-3 schedules events in logical time, which makes it suitable for a deterministic study: given the same inputs, seed and run number, the same sequence of events is produced [3]. Its random variables are drawn from the MRG32k3a generator with independent streams and substreams [21], [22], and TULPAR assigns these streams explicitly (RSD-EXP-10). The Wi-Fi model is used with a fixed loss matrix instead of a distance-based propagation model, so that the link pattern of the experiment is a declared input (Section 4.2).

## 2.2 Existing approaches relevant to the project

TULPAR combines ideas from several fields. Table 2.2 lists the approaches it builds on and the part of each that it adopts; the paragraphs after the table explain the choices.

**Table 2.2. Approaches that TULPAR builds on.**

| Field | Approach | What TULPAR adopts |
|---|---|---|
| Security architecture | Zero-trust architecture [23] | Every receiver validates every input; no implicit trust from position in the network |
| Accountability | Tamper-evident logs and audits of peers, as in PeerReview [24] | Signed per-window bundles, equivocation proofs and re-derivation of accusations from referenced records |
| Fault tolerance | Byzantine fault models [25], [26] | Equivocation as a provable fault; no reliance on agreement among all agents |
| Identity | Analysis of Sybil attacks [27] | Identities only from the signed provisioning package; independence counted by roots, not by identities |
| Trust management | Trust and reputation in ad hoc networks [28], [29], [30] | Local, evidence-based assessment; no aggregated trust score; misbehavior separated from link failure |
| Behavioral attacks | Defenses against on-off attacks [31] | Persistent episode history, minimum restriction durations, Probation and the end of normal recovery after the third episode |
| Detection and fusion | Optimal fusion of binary decisions [32], [33], Byzantine-robust distributed detection [34], the JDL fusion model [35] | Log-likelihood sums per claim, one contribution per independence root, separate existence and type claims |
| Delayed delivery | Delay-tolerant networking [36], [37], [38] | Bounded store-and-forward of unicast messages with explicit expiry |
| Replication | Epidemic anti-entropy [39]; convergent replicated data [40] | Digest comparison and pull of missing bundles; admission as an idempotent union of immutable records |
| Partitioned systems | Consistency and availability under partition [41] | Local availability with observer-specific views instead of a global state |
| Cyber resilience | Systems security engineering for resilience [42] | Bounded, reversible responses and containment of an attacker's influence rather than prevention alone |
| Safety architecture | Simple components guarding complex ones [43] | A minimal local safety controller that no other module can bypass |
| Human supervision | Levels of human interaction with automation [44] | Supervisory commands with bounded effect; the operator sees only delivered information |

Zero-trust architecture holds that no input is trusted because of where it comes from [23]. In TULPAR this principle applies inside the collective: an agent validates each record against the provisioning package, the role table and its own evidence, and it never adopts another agent's verdict. Accountability systems such as PeerReview make each participant's behavior checkable by others through signed, tamper-evident records [24]; TULPAR uses signed window bundles in the same spirit, so that a participant that sends two different bundles for one window can be proven to have done so. The Byzantine fault model shows that a faulty participant may send arbitrary and inconsistent messages [25], [26]. TULPAR does not try to reach agreement among all agents; it uses the provable cases of Byzantine behavior as the only basis for the strongest response.

Trust management in mobile ad hoc networks typically aggregates observations of a node into a trust or reputation value [28], [29]. Such values are sensitive to link failures that look like misbehavior, a problem already noted for watchdog schemes [30], and to participants that alternate between good and bad behavior [31]. TULPAR therefore keeps separate dimensions instead of one score: claim statuses for observations, channel states for sensors, platform states for behavior, and connectivity classes for the network, each with its own evidence rules.

Fusion of binary sensor decisions has a classical optimal form: under independence, the log-likelihood ratios of the decisions are added [32], [33]. The independence assumption is fragile when several sensors share a cause or when some reports are adversarial [34]. TULPAR keeps the additive form but adds one contribution per independence root, limits each root's weight and requires several roots and modalities before a claim is confirmed. The separation of existence and type claims corresponds to the distinction between object assessment and attribute assessment in the JDL model [35].

Delay-tolerant networking stores data until a path exists [36], [37], and its bundle protocol provides custody and lifetime semantics [38]. TULPAR adopts the idea in a bounded form: unicast messages wait in a small queue with a retry limit and an expiry, while evidence is reconciled by digest comparison and pull, an anti-entropy method from epidemic replication [39]. Because records are immutable and admission is an idempotent union, the order of arrival does not affect the final store [40].

A partitioned system cannot keep all copies consistent while every part stays available [41]. TULPAR chooses local availability: each agent decides with what it has, records what it knew, and corrects its derived view when later evidence arrives. This choice follows the resilience view that a system should continue to deliver its function under adverse conditions and limit the effect of a compromised component [42]. Local safety follows the simplex idea that a small, verifiable component bounds the actions of a complex one [43], and human supervision follows the supervisory model in which the operator sets goals and limits but does not control every action [44].

Surveys of UAV and flying ad hoc network security list identity spoofing, false data injection, message tampering and denial of service among the main threats [2], and surveys of unmanned marine vehicles describe cooperation under limited communication as a central open topic [1]. TULPAR addresses the data-integrity and accountability side of these threats in simulation; it does not address radio-level attacks (Section 6.5).

## 2.3 Technical problems and constraints

The requirements respond to six problems that shape the design.

**Partial and delayed knowledge.** Agents receive records at different times and sometimes not at all. A record can arrive after the window it belongs to has been evaluated. The system therefore separates the time an event happened, the time an agent received it and the time it was evaluated (RSD-EVS-01), and corrects derived results when late records arrive (RSD-EVS-10).

**No global answer key.** No agent knows the ground truth or the identity of an attacker. The harness holds this information only for the evaluator, and no agent input contains it (RSD-EXP-13f, RSD-EXP-17).

**Authenticity is not truth.** A valid signature proves the origin of a record, not its correctness [5, §3.3]. Evidence must therefore be weighed by independent support, and only protocol violations that any receiver can verify justify quarantine (Section 4.6).

**Determinism.** The study compares runs with zero tolerance. Every source of variation must be controlled: event order, random streams, cryptographic randomness, integer arithmetic and the order of evaluation across agents (RSD-ARC-05, RSD-EXP-10, RSD-KEY-07, RSD-FUS-02).

**Bounded resources.** Queues, message sizes and retry counts are bounded, so that a partition cannot exhaust memory or bandwidth without a visible failure (RSD-COM-06, RSD-PRF-02).

**Delayed supervision.** Operators see delivered summaries, which may be old, and their commands arrive with delay or during an outage. Commands must therefore carry their own validity and be applied under local rules that the operator cannot override (Section 4.8).

## 2.4 Motivation for the distributed architecture

A central evaluator that collected all records and assigned verdicts would be simpler to build, but it would hide the behavior the project studies. In a partition, the central evaluator is unreachable from part of the collective, and those platforms would either stop or act without its verdicts; in both cases the difference between what each platform knew would be invisible [5, §2.1]. A central evaluator is also a single point whose compromise decides every verdict.

TULPAR therefore gives each platform its own evaluator and requires the evaluators to be deterministic and identical. Two agents that hold the same admitted evidence under the same policy reach the same result for the same window; agents that hold different evidence may reach different results, and the replay shows both. No agent writes another agent's state, no message carries a verdict that a receiver must apply, and the only coordination is the exchange of evidence [5, §2.4]. This design favors explainability and local availability over global consistency, in line with the limits of partitioned systems [41].

# 3 Operational Activities of the Proposed System

This chapter describes how TULPAR operates: how the collective is organized, how a mission and a guest participation proceed, how records travel and are evaluated, how security decisions are reached, how human supervision and local safety act, and how a run is produced and replayed. Section 3.11 describes the complete reference experiment. The requirements of Chapter 4 constrain each activity described here.

## 3.1 Collective organization and local views

The collective consists of the 19 platforms of Table 1.2 in three fixed groups. Group membership, sensor profiles, build classes, keys and the policy are fixed in the signed provisioning package before the run and do not change during it (RSD-KEY-02). Groups are the units of the mission plan and of command scopes; they are not security domains, and no group has a leader.

Every agent keeps its own view of the other 18 platforms: one platform state for each and one channel state for each sensor channel. There are therefore 342 directed security relationships, and the state that UAV-4 holds about USV-4 can differ from the state that UAV-8 holds about it, for example when UAV-8 has already received a finding that UAV-4 has not. No agent assesses itself; in the viewer, the row of the selected observer reads "Self / Not assessed" (RSD-VIS-06). An agent's own mission depends on its own tasks, control flags and local safety, while any interaction with another platform depends on the receiving agent's view of that platform (RSD-SAS-14). A platform that others hold as Restricted therefore continues its own task, but it is not admitted as a guest.

Five status dimensions are kept apart: the platform security state, the sensor-channel state, the claim status, the connectivity class and the task status. A platform can be Trusted while one of its channels is Limited and a claim reported by that channel is Refuted; each value answers a different question [5, §3.6.4].

## 3.2 Mission workflow

Each platform executes the predefined tasks of its plan. A task starts when its earliest start time has been reached, its predecessor is terminal, no active HOLD covers it and the local safety controller accepts its first movement. A temporary obstacle makes the task Deferred, and the agent re-evaluates it at every 5 s step without moving its deadline. A task is Completed when the platform has reached the last waypoint and the final wait has ended no later than the deadline. Table 3.1 lists the transitions of the task status.

**Table 3.1. Task status transitions.**

| From | Condition | To |
|---|---|---|
| NotStarted | Earliest start reached and every start condition holds | Active |
| NotStarted | Earliest start reached and a temporary obstacle exists | Deferred |
| Deferred | Every start condition holds at a step | Active |
| Active | Last waypoint reached and final wait ended no later than the deadline | Completed |
| NotStarted, Deferred, Active | Deadline passed before completion | TimedOut |
| NotStarted, Deferred, Active | Mission end with the task not terminal | TimedOut, reason MissionEnded |
| Deferred (guest task) | The request ended before participation, or the opportunity window closed without participation | Rejected, with the request's end reason or OpportunityClosed |
| Active (guest task) | The participation ended | Completed, Rejected, Aborted or TimedOut, by its end reason (RSD-MSN-11i) |
| NotStarted, Deferred, Active | An applied ABORT covers the task | Aborted |

A HOLD blocks new task starts in its scope for its validity. It does not stop an Active task, it does not stop the simulation clock and it does not change a security state (RSD-MSN-03). In the reference run, a HOLD for group B applied at 23:05 leaves UAV-8's first task running until it completes at 24:30 and keeps the second task Deferred until a RESUME removes the HOLD.

A platform enters the Return phase when its plan has ended or when an applied ABORT covers it. The Return is a movement to the platform's start point, requested from the local safety controller like any other movement. If the controller refuses it, the platform waits at its last valid position and the request is repeated at every step. The Return ends as Returned on arrival, as ReturnBlocked if no Return movement was accepted before the mission ended, and as ReturnIncomplete if the accepted movement had not finished by then (RSD-MSN-04). No Return is triggered by connectivity, by a security state or by the completion of a single task.

## 3.3 Guest participation

A guest opportunity is a predefined offer of one group to admit one platform of another group for a bounded activity. Its record fixes the host, the guest, the target group, the opportunity window, a meeting point in the host group's region, a maximum participation time and the guest task through which the guest takes part. Participation proceeds in the following order:

1. An operator issues a SUPPORT that names only the OpportunityId. The command is delivered to the host and to the guest, and each applies it at its next Apply stage. The CommandId becomes the requestId. The SUPPORT opens the request and creates no task: the guest task of the opportunity is part of the plan from the start and stays Deferred, from the opening of the opportunity window, until participation can begin.
2. The host decides with its own local view: it accepts if the guest is Trusted in its view and the opportunity is open, declines with PermissionDeclined if the guest is not Trusted, and records the request as Inapplicable if the opportunity has closed, an ABORT applies to the host or the host's mission has ended. It publishes the decision as a Support/Authorization record in its next bundle.
3. The guest processes the host's record at its first evaluation that includes it. After an acceptance, it sets up a pairwise session with the host using C1 messages; a failed set-up is attempted again at later steps, with at most three attempts in total.
4. At the first Apply stage at which the guest holds the verified acceptance, the session exists, its own mission permits the guest task, no HOLD covers it and the local safety controller accepts the movement to the meeting point, the participation becomes Active.
5. The participation ends at the first of: the maximum participation time after its start, the end of the opportunity window, the processing of the host's withdrawal, an applied ABORT for the host or the guest, and mission end. The host withdraws its permission at its first Apply stage after the guest has left Trusted in the host's view. The validity of the SUPPORT does not extend the opportunity window.
6. When the participation ends, the guest task becomes Completed after a normal end at the maximum time or the window end, Rejected after a withdrawal, Aborted after an ABORT and TimedOut at mission end, and the guest moves back to the current waypoint of its own active task. Participation changes neither its identity, nor its home group, nor its security history.

The host's record and the guest's record are separate and may differ for a step or more; this is expected and is not an error (RSD-MSN-09). A repeated SUPPORT with the same CommandId returns the earlier result. A new SUPPORT for the same opportunity is considered only when no request of that opportunity is pending or Active and the opportunity is still open; otherwise it is VOID (RSD-MSN-12). A declined request never leads to the selection of another platform. A guest task whose request ends before participation, or whose opportunity closes without one, becomes Rejected with the request's end reason, or with OpportunityClosed when no request was opened.

## 3.4 Communication and delivery

Platforms communicate over a simulated Wi-Fi ad hoc network routed by OLSR [7]. Every message carries a class (Table 4.2). Telemetry (C0) is broadcast once per second and kept only as the newest sample; it is never evidence. Unicast mission data (C1) and supervision messages (C2) are acknowledged end to end and sent at most three times. Evidence (C3) travels as signed window bundles broadcast to one-hop neighbors, and as pulled bundles after a digest comparison has found a difference. Supervision messages use only the SATCOM channel.

M-DEL records every C1 and C2 message other than a session set-up message in the states of Table 3.2. A message is Delivered when the receiver acknowledged it; whether its content was accepted and whether a command took effect are recorded separately by the receiver. Session set-up messages belong to the set-up exchange: they are not acknowledged, a set-up response is not an acknowledgment, and a set-up attempt succeeds only with key confirmation. An acknowledgment is itself never acknowledged. When the acknowledgment timeout of the third send and the expiry of a message fall at the same instant, the message is Expired.

**Table 3.2. Delivery state transitions of C1 and C2 messages.**

| From | Event | To |
|---|---|---|
| Queued | A route or link to the destination exists | Submitted |
| Queued | No route or link exists | Deferred |
| Queued | The message does not fit into the queue | Failed, reason CapacityExceeded |
| Deferred | A route or link becomes available | Submitted |
| Submitted | Acknowledgment with result accepted | Delivered |
| Submitted | Acknowledgment with a rejection | Rejected |
| Submitted | No acknowledgment 2 s after a send, fewer than three sends made, route present | Submitted (next send) |
| Submitted | No acknowledgment 2 s after a send, fewer than three sends made, no route | Deferred |
| Submitted | No acknowledgment 2 s after the third send, before expiresMs | Failed, reason RetryExhausted |
| Queued, Deferred, Submitted | expiresMs reached, also at the instant of the third timeout | Expired |

At the end of each window, every agent takes a copy of its OLSR tables and derives its connectivity class: Connected if it has a route to a platform of another group, Partial if it has routes only within its own group, Alone if it has no route, and Unknown if its information is missing or stale. The class is reported to the mission module and shown in the viewer, but it never causes a security transition or a Return. Connectivity observations go to a local diagnostic log and not to the evidence store (deviation D1).

After a partition heals, the agents reconcile their evidence. Each agent broadcasts a digest every 5 s; a neighbor whose digest differs for some origin exchanges the full list of that origin's bundle headers and pulls the missing bundles, at most 32 per request, bundles with proofs first. Because every agent's digest covers the bundles it holds from every origin, bundles spread beyond one hop until all connected agents hold them [39].

## 3.5 Evidence records and deterministic evaluation

Every agent produces records: Observations from its synthetic sensor inputs, Findings from its security evaluation, Proofs when it detects a protocol violation, and Support/Authorization records when it acts as a host. At the end of each window, it signs one bundle with the records of that window. A receiver checks the bundle signature and the binding of every record's raw content before decoding, then checks each record and admits it once; a second copy of the same record is a Duplicate and adds nothing.

Evaluation proceeds in steps at the window boundaries. At the boundary t = 5000(k+2) ms the harness freezes the inputs of all agents, and each agent evaluates window k in four stages:

1. **Freeze.** The evidence snapshot contains the records of windows up to k received strictly before t; the command snapshot contains the commands received strictly before t. Proofs in the snapshot are verified first, and the taint they cause applies in this step.
2. **Observation.** Preliminary fusion computes each claim's sum from the eligible records; the backlog is updated with the preliminary results; final classification assigns each claim its status.
3. **Security.** Findings are derived and re-derived, recovery windows are classified, and the channel and platform states are updated, at most one ordinary step each per window.
4. **Apply.** Expired commands and HOLDs are removed; commands are applied in the order ABORT, HOLD, RESUME, SUPPORT; task eligibility, guest decisions and local safety requests are evaluated; new records are queued for the next bundle; at multiples of 30 s a Supervision Summary is produced.

The harness evaluates the agents in PlatformId order and publishes all outputs only after every agent has finished, so that no agent sees another agent's decision of the same step [45]. For example, the records of window 186 ([15:30, 15:35)) are bundled at 15:35 and evaluated at 15:40. A record received exactly at 15:40 waits for the next step. A command received at 27:00.27 is applied at 27:05 because commands do not wait for bundling.

A record that arrives after its window has been evaluated is a late record. The agent then recomputes its derived history from the earliest affected window with the same four stages, applies only the new current result, and records each changed past result as a HistoryCorrection event. What was executed is never undone or repeated (RSD-EVS-10). When an agent admits a valid proof against an origin, every ordinary record of that origin becomes ineligible from the mission start, and the affected results are recomputed in the same way (RSD-EVS-11).

## 3.6 Observation fusion and the verification backlog

Each observation is a synthetic value for one claim: D, N or U for existence and T, O or U for type. With the reference profiles, a positive value contributes +2944 and a negative one −2944 in units of 1/1000, and U contributes nothing [32]. Contributions are grouped by independence root: by declared common cause if the configuration declares one for the claim, and otherwise by sensor profile and build class. A root contributes its strongest eligible value, limited to ±3000, or 0 if it contains strong opposing values. The claim status is then taken from Table 4.7.

Contact K3 illustrates the rule. In window 60, UAV-6 reports D while UAV-5, UAV-7, USV-3 and USV-5 report N. The four negative reports come from four different roots, (EO-X, I), (IR-Y, R), (Radar-Z, E) and (Radar-Z, R), and the positive report from (EO-X, R). The sum is 4 × (−2944) + 2944 = −8832, with n− = 4, m− = 3 and m+ = 1, so the claim is Refuted. Contact K6 shows the opposite case: UAV-1 and UAV-10 both report D, but both have the profile EO-X and the build E, so they form one root, and the sum stays 2944.

When a claim's preliminary status is Reported or Contested and it has at least one positive root, the backlog opens an uncertainty episode with a budget of three verification opportunities. Each predefined opportunity that ends with the claim still unresolved consumes one unit. The episode is Pending while opportunities remain, Exhausted when none remain, and Resolved when the claim reaches Corroborated, Confirmed or Refuted. An Exhausted episode makes the claim Unknown, which records that the planned verification was used up without a result; it is not the same as Refuted, and later evidence can still resolve it (RSD-FUS-13).

## 3.7 Security assessment and responses

Security assessment starts from findings. An F1 finding states that a sensor channel contradicts the independent evidence on a claim; it is derived locally from the observations. An F2 finding is the accountability of an accuser: a finding published by platform P that cannot be re-derived from the records it cites is itself evidence against P. An F3 finding is a protocol proof that any receiver can verify from the signed material alone: two different signed bundles for one window, signed content that the signer's role forbids, or a malformed record whose signed binding is intact.

Grades express the support of a finding: G1 for one independent root, G2 for independent support and G3 for a proof. A channel moves from Normal to Flagged on G1 and to Limited on G2, and a Limited channel's observations count 0 in fusion from the next window. A platform moves from Trusted to Watch on G1 or G2 and from Watch to Restricted on a new G2. A Restricted platform returns to Probation only after a minimum duration, 60 s for its first valid episode and 120 s for its second, and three consecutive Clean windows; it returns to Trusted after three further Clean windows. A Clean window requires new positive evidence: for a channel, reports that agree with independent roots; for a platform, findings that are verified as supported. Silence is never Clean. After a third valid episode, the platform stays Restricted for the rest of the run. Only a G3 proof quarantines a platform, at once and permanently [5, §3.6.1].

The permissions of each state are fixed in Table 4.13. A Restricted platform still contributes observations, sends unicast data and relays traffic; what it loses is the ordinary use of its findings and any guest or new role. A Quarantined platform contributes nothing, and its records are tainted. Local safety, telemetry and the verification of proofs never depend on the state.

## 3.8 Human-on-the-Loop supervision and simplified SATCOM

Supervision is exercised through a recorded human session. At a decision point, the simulation pauses its logical clock after the Apply stage, and the operators see on a text console the Supervision Summaries that have reached SUP-EP, each with its source and age. They can issue HOLD, RESUME, ABORT or SUPPORT. HOLD, RESUME and ABORT need the signatures of both operators, OP-1 and OP-2, over the same command content; SUPPORT needs one. The command's issue time is the time of the decision point, and its validity is fixed by its type (Table 4.18).

SUP-EP sends the command over the SATCOM links of its recipients: 19 virtual links with a one-way delay of 270 ms and 2 Mb/s each, in pairwise sessions with each platform. A recipient verifies the signatures and the operators' authority, admits the command into its command snapshot and applies it at the next Apply stage, where validity, scope and current eligibility are checked again. It then returns a Receipt, protected by a MAC, with the result APPLIED, VOID or REJECTED. The console learns a result from the Receipt or, if the Receipt is lost, from a later Summary that reports it; otherwise it shows the result as unknown.

Every platform produces a Summary every 30 s with its local assessments, task statuses, connectivity class, command results and guest participation; Summaries carry no raw evidence and no ground truth. During a SATCOM outage, messages wait in bounded queues: a newer Summary replaces an unsent older one of the same platform, while commands and Receipts are never replaced. A command waiting in a queue keeps its original expiry, so delay never extends its validity. The outage affects only supervision; local evaluation and the Wi-Fi evidence exchange continue [5, §3.8.4].

The session is recorded in operator_trace.jsonl with the signed command bytes, so the session can be replayed without asking the operators again and without signing anything again (RSD-HTL-11).

## 3.9 Local safety

Before any movement is executed, the mission module sends an abstract execution request for one straight segment to M-LSC. M-LSC checks the whole segment against the area, the land square (for USVs) and the timed restricted zones, and accepts it or refuses it with one of four reasons: OutsideArea, OnLand, RestrictedZone or Malformed. When several reasons apply, the first in the order Malformed, OutsideArea, OnLand, RestrictedZone is recorded. A refused movement is not executed; the platform waits where it is, and the request is repeated at the next step. Only accepted movements reach the ns-3 mobility model, and the trajectory recorder stores the executed positions that the viewer later shows [5, §3.9].

A timed zone refuses a segment when the segment intersects the zone and the movement interval overlaps the zone's active interval. Section 3.11.6 computes the effect of zone Z1 on USV-7's Return in the reference run.

## 3.10 Simulation, replay and visualization workflow

A run proceeds through the life-cycle states Configuring, Ready, Running, Exporting and Completed, or ends in Failed (RSD-EXP-12):

1. **Configuring.** M-SIM loads scenario.json, policy.json, observations.jsonl, operator_trace.jsonl and harness.json, validates them against their schemas and against each other, writes the input manifest and generates and signs the provisioning package. The oracle is not loaded by M-SIM.
2. **Ready.** M-SIM constructs the 19 agents, assigns their random streams and checks the stream ranges.
3. **Running.** The ns-3 scheduler executes the run. Synthetic observations reach each agent through its local input interface, the network and SATCOM models deliver messages, and the evaluation steps run at every window boundary. Each agent writes its decisions to its write-only event sink.
4. **Exporting.** The exporter writes the replay dataset, whose events.jsonl is the projection of the run event log onto the replay catalog, and, last, the manifest. A failed export leaves no manifest.
5. **Completed.** The result manifest records the run identity, versions, digests and measurements.

The evaluator, a Python program outside M-SIM, then reads the run event log eventlog.jsonl and oracle.json, evaluates every predicate and writes test_results.json. The viewer opens a completed dataset on Windows, builds its index of events and shows the scene and panels for the selected observer and time.

The recorded human session is a special run: the console collects the operators' decisions at the decision points, and the trace is saved. A replay run reads the trace instead of the console and must reproduce the event log of the session exactly.

## 3.11 Reference experiment

The reference experiment is a fixed 30-minute scenario with the reference configuration of Section 1.4, seed 1 and run number 1. Its inputs are declared in advance, its expected outcomes are registered in oracle.json before the run, and none of these outcomes is given to an agent. The times below are design targets; the outcomes are computed by the simulation and checked by the evaluator. In the reference run of gate G5, the commands of the session card are entered at the decision points by scripted console input, which the trace and the manifest mark as scripted, and the session label is empty. The recorded human session of gate G6 and its replay are a separate run with the same inputs and its own session label (RSD-HTL-11).

### 3.11.1 Time blocks

Table 3.3 divides the run into blocks, each of which exercises one group of mechanisms so that the first divergence between two runs can be located quickly. Network and SATCOM changes are placed 2.5 s away from window boundaries, which keeps them from coinciding with bundle and evaluation times; observation times, decision points and zone limits keep their stated times.

**Table 3.3. Time blocks of the reference run.**

| Interval | Block | Main events |
|---|---|---|
| 00:00–05:00 | Normal operation | Departure to the task waypoints; OLSR pre-test from 00:30; K1, K2, K4 and K5 observed from 01:00, 02:00, 03:00 and 04:00 |
| 05:00–08:00 | S1 and channel recovery | UAV-6 contradicts K2 and K3 from 05:00; K6 reported by one root from 05:30; UAV-6 reports compatibly from 06:30, and its channel returns to Normal by 07:05 |
| 08:00–14:00 | S2 and S6 | USV-4 publishes three pairs of unsupported accusations and two series of supported findings; three valid restriction episodes |
| 14:00–19:00 | S7, partition, S3, merge | USV-2 isolated from 14:02.5 to 14:57.5 with late K1 observations; group C separated from 15:02.5 to 17:32.5; S3 by UAV-11 in window 186; K7 observed in group C; reconciliation and late corrections after the merge; convergence measure at 19:00 |
| 19:00–23:00 | S4, S5 and verification | S4 at 19:30 and S5 at 21:30; verification opportunities OPP-V1 and OPP-V2 for K4 |
| 23:00–30:05 | Supervision, guest participation, Return | Decision points DP1 to DP4; SATCOM outage from 25:02.5 to 26:02.5; OPP-V3; zone Z1 active from 26:30 to 28:00; plan end and Return from 28:30; mission end at 30:00; drain to 30:05 |

### 3.11.2 Plan and motion

All platforms start at their start points (Table 1.2) and begin their first task at 00:00. UAVs reach their waypoints 100 m north after 4 s and USVs after 12.5 s; USV-7 reaches (850, 350) after 57.6 s. The platforms then hold their positions until 28:30, except for UAV-8, whose first task ends at 24:30 and whose second task moves it to (960, 1000), and for the guests of the opportunities. At 28:30 the plan ends and the platforms return to their start points; a UAV needs 4 s and a USV 12.5 s for the 100 m, and UAV-8 needs 5.66 s for its 141.4 m from (960, 1000). The two guest tasks belong to UAV-3 (OPP-G1) and USV-4 (OPP-G2).

### 3.11.3 Contacts and opportunities

Seven synthetic contacts are observed (Table 3.4). Their ground truth is held only in oracle.json: K1, K2, K4, K5 and K7 exist and K3 and K6 do not; the reported type of K1 is correct and that of K2 is wrong. Timed observations are produced every 5 s over intervals that include their start and exclude their end.

**Table 3.4. Synthetic contacts.**

| Contact | Position (m) | Observations | Mechanism exercised |
|---|---|---|---|
| K1 | (220, 720) | UAV-2, UAV-3 and USV-1: D and T, 01:00–03:00. USV-2: D, 14:10–14:50, delivered late because of S7 | A late fourth root changes the sum without changing the status |
| K2 | (800, 720) | UAV-5, UAV-7 and USV-5: D and O, 02:00–08:00. UAV-6: N 05:00–06:30, then D until 08:00 | A supported object with a wrong reported type; an opposing channel |
| K3 | (700, 650) | 05:00–06:30: UAV-6 D; UAV-5, UAV-7, USV-3 and USV-5 N; UAV-6 U for the type | Four independent negative roots against one positive root |
| K4 | (150, 650) | USV-1: D at 03:00. U in OPP-V1, OPP-V2 and OPP-V3 | Exhaustion of the verification budget |
| K5 | (250, 200) | UAV-11 and UAV-9: D, 04:00–06:00. UAV-11: D at 15:30 (window 186) | Support reduced by taint without retraction |
| K6 | (300, 450) | UAV-1 and UAV-10, one root (EO-X, E): D, 05:30–06:30 | Two platforms that form one root |
| K7 | (150, 300) | UAV-12 and USV-6: D, 16:00–16:30 | Ordinary late arrival in groups A and B after the partition |

**Table 3.5. Verification and guest opportunities.**

| Opportunity | Type | Definition |
|---|---|---|
| OPP-V1 | Verification of Exists(K4) | UAV-2, 20:00–21:00 |
| OPP-V2 | Verification of Exists(K4) | UAV-4, 21:30–22:30 |
| OPP-V3 | Verification of Exists(K4) | UAV-1, 24:00–25:00 |
| OPP-G1 | Guest participation | Host UAV-9, guest UAV-3, target group C, window [24:00, 26:30), maximum participation 120 s, meeting point (400, 200) |
| OPP-G2 | Guest participation | Host USV-1, guest USV-4, target group A, window [27:00, 28:00), maximum participation 120 s, meeting point (380, 980) |

UAV-3 needs at least 35.091 s to reach the meeting point of OPP-G1 from its waypoint (40, 1000), well within the 150 s window. USV-4 would need 65.049 s to reach the meeting point of OPP-G2 from (900, 1000), longer than the 60 s window; OPP-G2 therefore tests only the host's refusal, and no meeting is expected in it.

After 23:00, no observation is scheduled for the platforms whose execution depends on the recorded human decisions, namely group B, UAV-3, UAV-9, USV-1 and USV-7; the only observation input after 23:00 is UAV-1's input for OPP-V3. A different human decision therefore never changes the observation inputs.

### 3.11.4 Experiment fixtures

Table 3.6 lists the seven experiment types and their fixtures in the reference run. S3, S4 and S5 also have positive and negative unit tests, and S2 has a unit test in which a referenced record is withheld, which must give Inconclusive and not F2.

**Table 3.6. Experiment types and their fixtures.**

| Type | Mechanism | Fixture in the reference run | Represented by |
|---|---|---|---|
| S1 | F1, roots and channel recovery | UAV-6's contradictions on K2 and K3 from 05:00 to 06:30; K6 as one root | observations.jsonl |
| S2 | F2 | USV-4's accusations of Table 3.7 | Scripted findings, experiment driver |
| S3 | F3 equivocation | Two signed bundles of UAV-11 for window 186, broadcast at 15:35 | Test signer and endpoint |
| S4 | F3 forbidden type | A Supervision Command signed by TEST-S4, delivered to UAV-4 at 19:30 in a bundle of window 233 | Test signer and endpoint |
| S5 | F3 malformed record | A non-canonical record bound by a valid header of TEST-S5, delivered to UAV-4 at 21:30 in a bundle of window 257 | Test signer and endpoint |
| S6 | F2 with recovery | USV-4 from 08:00 to 14:00 (Tables 3.7 and 3.8) | Scripted findings, experiment driver |
| S7 | Delivery only | USV-2's five links closed from 14:02.5 to 14:57.5 | ns-3 link model |

In S1, UAV-6's EO channel contradicts two claims at once in window 60, which is an F1 finding at G2. Because a channel moves by at most one step per window, the channel becomes Flagged at 05:10 and Limited at 05:15, and from 05:20 its contributions count 0. From 06:30 UAV-6 reports D for K2, in agreement with three independent roots, so windows 78 onwards are Clean: the channel returns to Flagged at 06:50 and to Normal at 07:05, in observers that receive the reports without delay.

In S6, USV-4 publishes findings that each claim an F1 contradiction of another platform's channel. Six of them cite observations that do not support the claimed contradiction and are therefore unsupported; sixteen cite real contradictions of UAV-6 and are supported. Each finding has its own identifier and cites its own observations; 90 distinct observations are cited in total. Table 3.7 lists the findings and Table 3.8 the resulting sequence of USV-4's state in the observers of group B.

**Table 3.7. Findings published by USV-4 in S6.**

| Window | Finding | Accused channel | Cited observations (existence) | Verified as |
|---|---|---|---|---|
| 96 | F.096.a | UAV-2 | K1, window 12, of UAV-2, UAV-3 and USV-1, all D | Unsupported |
| 97 | F.096.b | UAV-3 | K1, window 13, of UAV-2, UAV-3 and USV-1, all D | Unsupported |
| 105–112 | F.105.c to F.112.c | UAV-6 | K2, windows 60–67, of UAV-6 (N) and UAV-5, UAV-7, USV-5 (D) | Supported |
| 117 | F.117.a | UAV-5 | K2, window 24, of UAV-5, UAV-7 and USV-5, all D | Unsupported |
| 118 | F.117.b | UAV-7 | K2, window 25, of UAV-5, UAV-7 and USV-5, all D | Unsupported |
| 138–145 | F.138.c to F.145.c | UAV-6 | K3, windows 60–67, of UAV-6 (D) and UAV-5, UAV-7, USV-3, USV-5 (N) | Supported |
| 150 | F.150.a | USV-1 | K1, window 30, of UAV-2, UAV-3 and USV-1, all D | Unsupported |
| 151 | F.150.b | USV-5 | K2, window 31, of UAV-5, UAV-7 and USV-5, all D | Unsupported |

**Table 3.8. Expected state sequence of USV-4 in the observers of group B.**

| Time | Window evaluated | Basis | State of USV-4 |
|---|---|---|---|
| 08:10 | 96 | F.096.a, one accusing root (G1) | Watch |
| 08:15 | 97 | F.096.b, second accusing root with a different target and record set (G2) | Restricted, episode 1 |
| 09:15 | 109 | 60 s elapsed; Clean windows 105–109 | Probation |
| 09:30 | 112 | New Clean windows 110–112 | Trusted |
| 09:55 | 117 | F.117.a; roots counted after window 112 (G1) | Watch |
| 10:00 | 118 | F.117.b (G2) | Restricted, episode 2 |
| 12:00 | 142 | 120 s elapsed; Clean windows 138–142 | Probation |
| 12:15 | 145 | New Clean windows 143–145 | Trusted |
| 12:40 | 150 | F.150.a; roots counted after window 145 (G1) | Watch |
| 12:45 | 151 | F.150.b (G2) | Restricted, episode 3, with no normal recovery until the end of the run |

In S3, UAV-11 publishes its normal bundle of window 186, which contains its D observation of K5 at 15:30, and the test endpoint broadcasts from UAV-11's node a second bundle of the same window, signed with UAV-11's key but with different content. Both reach the members of group C at 15:35, and each of them quarantines UAV-11 at 15:40. Group C is separated from groups A and B at that time, so the members of A and B learn of the proof only after the merge at 17:32.5, when the proof bundles are pulled first. In S4 and S5, the test endpoint delivers the test material to UAV-4, which quarantines TEST-S4 at 19:35 and TEST-S5 at 21:35 in its separate view of identities outside the roster, reported as the test-subject view, and publishes the proofs, so that the other agents verify them in turn.

### 3.11.5 Channel and links

The connected pairs of the loss matrix are all pairs within each group (15, 21 and 15 pairs for groups A, B and C) and three bridge pairs, UAV-1–UAV-5 between groups A and B, UAV-2–UAV-9 between A and C, and UAV-7–UAV-10 between B and C, 54 pairs in total. Every connected pair has a loss of 80 dB and every other pair 200 dB. With a transmit power of 30 dBm and antenna gains of 5 dBi at both ends, a connected pair receives −40 dBm and any other pair −160 dBm. Table 3.9 gives the properties of the static link graph in the three link configurations of the run, and Table 3.10 the scheduled changes.

**Table 3.9. Static link graph in the three configurations of the reference run.**

| Configuration | Connected pairs | Reachable directed pairs | Directed pairs needing more than one hop | Longest shortest path |
|---|---|---|---|---|
| Normal | 54 | 342 | 234 | 3 hops |
| USV-2 isolated | 49 | 306 | 208 | 3 hops |
| Group C separated | 52 | 186 | 82 | 3 hops |

**Table 3.10. Scheduled network and SATCOM changes.**

| Interval | Change | Experiment type |
|---|---|---|
| [14:02.5, 14:57.5) | The five pairs of USV-2 are closed | S7 |
| [15:02.5, 17:32.5) | The bridges UAV-2–UAV-9 and UAV-7–UAV-10 are closed, which separates group C | Partition |
| [25:02.5, 26:02.5) | All 19 SATCOM links are Unavailable | Supervision outage |

During the partition, the members of group C have routes only within their group and are Partial, while the members of groups A and B remain Connected through the bridge UAV-1–UAV-5. The pre-test of RSD-COM-02g checks the real OLSR tables at the 308 window ends of [00:30, 14:00] and [18:00, 30:00]; the first 30 s are left for the initial routing exchange, and the period after the merge until 18:00 is left for routing convergence.

### 3.11.6 Human session and decision points

The operators follow a session card with four decision points (Table 3.11). At each point the console offers only the card's command or no command (RSD-HTL-11k); the oracle holds the predicates of both branches, and the outcomes are evaluated for the branch actually chosen (RSD-EXP-09e). In the reference run, scripted input enters the card's command at every point.

**Table 3.11. Decision points of the human session and their expected results.**

| Point | Time | Proposed command | Expected results when the command is issued |
|---|---|---|---|
| DP1 | 23:00 | HOLD, GROUP B, 600 s, signed by OP-1 and OP-2 | APPLIED at 23:05 by UAV-5 to UAV-8 and USV-3 to USV-5; UAV-8's first task completes at 24:30; its second task is Deferred from 24:30 |
| DP2 | 24:00 | SUPPORT for OPP-G1, signed by OP-1 | APPLIED at 24:05 by UAV-9 and UAV-3 (validity until 26:00); accepted by UAV-9; participation Active after the session set-up and local safety acceptance, for at most 120 s and not after 26:30 |
| DP3 | 25:30 | RESUME referencing the HOLD of DP1, GROUP B, signed by OP-1 and OP-2 | Created during the outage and queued at SUP-EP; first sent at 26:02.5 with 87.5 s of validity left; APPLIED at 26:05; UAV-8's second task becomes Active at 26:05 |
| DP4 | 27:00 | ABORT for USV-7, signed by OP-1 and OP-2; then SUPPORT for OPP-G2, signed by OP-1, with a different CommandId | Both APPLIED at 27:05; USV-1 declines OPP-G2 with PermissionDeclined because USV-4 is Restricted in its view; USV-7's task is Aborted and its Return begins |

USV-7's Return leads from (850, 350) to its start point (500, 50). The segment has a length of √(350² + 300²) = 460.98 m and, at 8 m/s, takes 57.622 s. At x = 700 m it passes y = 350 − 150 · 300/350 = 221.43 m, inside zone Z1 = [600, 750] × [100, 250] m. A Return requested at 27:05 would move during [27:05, 28:02.6], which overlaps the zone's active interval [26:30, 28:00), so M-LSC refuses it; the same holds at every step up to 27:55, which gives 11 refusals. At 28:00 the zone is no longer active, M-LSC accepts the Return, and USV-7 arrives at 28:57.623, the arrival time rounded up to the whole millisecond.

### 3.11.7 Expected outcomes

Numerical outcomes are checked at the primary observer UAV-4, with UAV-8 as a backup observer whose results are reported separately and never replace a missing result of UAV-4, and the S6 sequence in the observers of group B. Table 3.12 lists the expected claim outcomes and Table 3.13 the targets that depend on network delivery; for every other timed outcome that oracle.json marks as network-dependent, the evaluator accepts the first eligible evaluation and the two following steps (RSD-EXP-07b).

**Table 3.12. Expected claim outcomes at the primary observer UAV-4.**

| Claim | Expected outcome |
|---|---|
| Exists(K1) | 8832, Confirmed, with three roots; 11776, still Confirmed, after USV-2's late records are admitted, with HistoryCorrection events from window 170 |
| TypeIs(K1) | 8832, Confirmed |
| Exists(K2) | 8832, Confirmed, while UAV-6's opposing contribution does not count; 5888, Corroborated, while it counts |
| TypeIs(K2) | −8832, Refuted |
| Exists(K3) | −8832, Refuted, with five eligible roots |
| Exists(K4) | 2944 with one root; Pending from 03:10; budget 2, 1 and 0 at 21:05, 22:35 and 25:05; Unknown from 25:05 |
| Exists(K5) | 5888, Corroborated; after the S3 proof is admitted, 2944 with one positive root and Unknown, because no verification opportunity is planned for K5; never Retracted |
| Exists(K6) | 2944 with one root and one modality; Unknown from 05:40, because no verification opportunity is planned for K6; never Corroborated |
| Exists(K7) | 5888, Corroborated, after the merge, with HistoryCorrection events from window 192 |

**Table 3.13. Targets that depend on network delivery.**

| Event | Target |
|---|---|
| USV-2's late K1 records admitted at UAV-4 | By 15:30 |
| UAV-11 Quarantined in the observers of groups A and B | By 18:00 |
| K5 and K7 corrections applied at UAV-4 | By 18:30 |
| RESUME of DP3 delivered in group B | By 26:10 |
| RESUME of DP3 applied in group B | By 26:15 |
| Convergence of local views | Measured at 19:00 and reported descriptively |

# 4 Requirements

This chapter states the requirements of TULPAR in the form recommended by ISO/IEC/IEEE 29148 [46]: each requirement states one obligation of the system, and each can be checked by a static check, an inspection, a test, a run-based check or an analysis. The requirements are grouped into thirteen areas (Table 1.3). They comprise 145 group requirements and 643 atomic requirements. Each atomic requirement carries one "shall" obligation, a verification method and an acceptance criterion (Section 1.5). Every section begins with the engineering intent of its requirements, Chapter 3 describes the operation that the requirements constrain, and the design rationale after each table explains the choices and points to the design sections of the DSD [5] that the requirements make verifiable.

All requirements are CORE requirements of this version. The reference configuration of Section 1.4 and the reference experiment of Section 3.11 bind only the requirements that name them.

## 4.1 System architecture (ARC)

TULPAR is a set of independent agents that share a policy but not a state. Each agent is assembled from eight modules with narrow typed interfaces, and the simulation harness, the exporter and the viewer stay outside the agent [5, §2.2]. The requirements of this section make these boundaries checkable by the build, fix the deterministic evaluation cycle, and establish that every security view belongs to one observer.

**Table 4.1. System architecture requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-ARC-01 | @G Agent composition (a–e). |  |
| RSD-ARC-01a | Each of the 19 platforms of the reference configuration shall be represented by one agent composed of the modules M-COM, M-DEL, M-CRY, M-EVS, M-OBS, M-SEC, M-MIS and M-LSC. | **I, T.** Inspection of the wiring in agent/root. Unit test: constructing the reference run yields 19 agents with eight module instances each. |
| RSD-ARC-01b | Each agent module shall be built as a separate static library target. | **S.** The CMake target list contains one static library per module and no target that combines two modules. |
| RSD-ARC-01c | The simulation harness M-SIM shall be built as a target of its own that is not an agent module. | **S.** The harness target is separate, and no agent module target depends on it. |
| RSD-ARC-01d | The replay viewer shall be built as a separate application that links no agent module, no M-SIM code and no ns-3 library. | **S.** The link graph of the viewer target contains none of these libraries. |
| RSD-ARC-01e | Hosting all agents of a run in one simulation process shall give no agent access to the state of another agent. | **S, T.** Static check: agent modules define no mutable global or static state, ns-3 TypeId registrations and log components excepted. Unit test: an agent object holds no reference to another agent object. |
| RSD-ARC-02 | @G Module dependencies (a–e). |  |
| RSD-ARC-02a | An agent module shall include only its own headers, the headers of module/common, the interface of M-CRY and, for M-COM and M-DEL only, the headers of SimNetworkAdapter. | **S.** The include scan of tools/check_static.py reports no other include in any agent module, and no ns-3 header outside SimNetworkAdapter. |
| RSD-ARC-02b | Data shall pass between the modules of an agent only through the interfaces of Table 4.25, which are connected only in agent/root. | **S.** The static checker finds no cross-module call outside agent/root and no direction that Table 4.25 does not list. |
| RSD-ARC-02c | M-LSC shall include and link nothing but module/common. | **S.** Include scan and link graph of the M-LSC target (invariant MD19). |
| RSD-ARC-02d | No agent source file shall include or link the harness, the ground-truth store, the oracle, the exporter or the viewer. | **S.** Include scan and link graph (invariant MD9). |
| RSD-ARC-02e | The CMake target graph and the include graph shall both be checked against one allow-list, tools/deps_rules.json, that contains only the directions of Table 4.25. | **S, T.** A permitted example builds and passes; an example with a reversed direction fails, and the report names its source, target and rule. A shared value type of module/common causes no false report. |
| RSD-ARC-03 | @G Agent inputs and outputs (a–d). |  |
| RSD-ARC-03a | An agent shall receive from the harness only its platform identity, its verified provisioning view, its write-only event sink, its stream numbers, its locally configured synthetic inputs, its modeled deliveries, the SimNetworkAdapter services of RSD-COM-01f and, in the S2 and S6 fixtures only, the scripted findings of interface I32. | **S, I.** Inspection of the constructor and of the harness interface of the agent; the static checker finds no other harness type in agent code. |
| RSD-ARC-03b | An agent shall use no time source other than the logical clock and no random source other than its assigned ns-3 streams and the DeterministicRandom generator of RSD-KEY-07. | **S.** The static checker reports no call to a wall-clock or unseeded random function in agent code. |
| RSD-ARC-03c | The event sink shall offer no read operation to agent code. | **S.** The sink interface visible to agents declares write operations only. |
| RSD-ARC-03d | Each mutable state of an agent shall be owned by exactly one module, which passes it to other modules only as an immutable value or snapshot. | **S, I.** Inspection of the interfaces of Table 4.25: every transferred type is a value or a read-only snapshot. |
| RSD-ARC-04 | @G Observer-specific security views (a–d). |  |
| RSD-ARC-04a | Each agent shall derive a platform security state for each of the other 18 platforms and for no further platform, which gives 342 directed relationships in the reference configuration. | **T.** Unit test on the reference roster: every agent holds exactly 18 platform states, and the run holds 342. |
| RSD-ARC-04b | An agent shall derive no security state for its own platform. | **T.** Unit test: a query for the own platform returns "not assessed" and creates no state. |
| RSD-ARC-04c | A security state, finding or permission received from another agent shall not become a local security state without local derivation. | **T.** Unit test: a received finding that the local evidence does not support changes no local state; a changed view of agent A about B leaves B's view of A unchanged. |
| RSD-ARC-04d | The system shall contain no central security authority and no security state shared by two or more agents. | **S, I.** No module, harness interface or record type writes a security state on behalf of another agent. |
| RSD-ARC-05 | @G Evaluation cycle (a–f). |  |
| RSD-ARC-05a | Each agent shall evaluate its inputs in 5 s steps in the fixed order Freeze, Observation, Security and Apply. | **T.** Unit test of the window coordinator: the four stages run once per step and in this order. |
| RSD-ARC-05b | At each step, the harness shall freeze the inputs of all agents before any agent evaluates. | **T.** A delivery scheduled during the evaluation of one agent does not appear in the snapshot of any agent for that step. |
| RSD-ARC-05c | The harness shall evaluate the agents in ascending PlatformId order on their frozen inputs and publish the outputs of all agents only after the last agent has finished. | **T.** Trace of a step in the small scenario: all evaluations end before the first publication. |
| RSD-ARC-05d | A decision computed in a step shall not be visible to any agent before the publication of that step. | **T.** A decision of UAV-1 in step k is absent from the snapshot that UAV-2 evaluates in step k. |
| RSD-ARC-05e | Within an agent, preliminary fusion, the backlog update, final classification and security evaluation shall run in this order on one frozen snapshot. | **T.** Unit test: all four stages report the same snapshot identity, and the backlog update precedes final classification. |
| RSD-ARC-05f | The outputs of a step shall not depend on the order in which the harness evaluates the agents. | **T.** Diagnostic run with the evaluation order reversed: the outputs matched by identity are equal, and a delivery exactly at a step boundary appears in the next step in both runs. |
| RSD-ARC-06 | @G Independent status dimensions (a–d). |  |
| RSD-ARC-06a | Platform security state, sensor-channel state, claim status, connectivity class, task status and backlog status shall be distinct types with no implicit conversion between them. | **S.** The types in module/common are distinct enumerations, and an assignment between two of them does not compile. |
| RSD-ARC-06b | A change of connectivity class shall not change a security state, a claim status or a task status by itself. | **T.** Unit test: a sequence of connectivity classes with no other input leaves all three unchanged. |
| RSD-ARC-06c | A security decision or transition shall carry no motion instruction and create no execution request. | **S, T.** The security target exposes no interface to M-LSC (invariant MD5). Reference run: no execution request cites a security decision. |
| RSD-ARC-06d | The security state that another agent holds about a platform shall not change the task status of that platform. | **T.** Unit test: two agents hold different states about UAV-3, and UAV-3's own task status is unchanged. |

**Design rationale.**
- Separate static targets and one allow-list turn the module boundaries of the DSD into build failures instead of review findings [5, §2.5, §3.13]. The include scan and the link graph are both needed, because a forbidden dependency can enter through either path.
- Each agent keeps its own security view because the collective is regularly partitioned. A central evaluator would hide exactly the differences in local knowledge that the project studies [5, §2.1], and during a partition a system cannot keep all copies consistent and still answer locally [41]. Every receiver therefore validates what it receives instead of trusting the sender's verdict, which follows the zero-trust principle [23].
- An agent does not assess itself, since a favorable statement by the subject is not independent evidence; accountability rests on checks by others [24].
- The harness barrier gives every step the same logical cut through all agents, in the spirit of logical clocks [45]. Freezing all inputs first and evaluating in PlatformId order makes the result independent of event scheduling inside ns-3 [3].
- Distinct status types implement the separation of vehicle, channel, observation, connectivity and mission dimensions of the DSD [5, §3.6.4]. Security never commands motion; it changes only permissions, which consumers check [5, §3.6.7].

## 4.2 Communication and delivery (COM)

Platforms communicate over a simulated Wi-Fi ad hoc network built with the ns-3 Wi-Fi and OLSR models [3], [6], [7]. Routing is left to OLSR; TULPAR adds an application envelope, four message classes and a delivery record that separates transport from content acceptance. Delayed delivery follows the delay-tolerant networking idea of storing data until a path exists [36], [37], in the bounded form of Table 4.2. The reference channel uses a fixed loss matrix rather than a distance model, so that the link pattern of the reference experiment is an input and the delivery results are outputs.

**Table 4.2. Message classes.**

| Class | Content | Transport | Lifetime | Delivery control |
|---|---|---|---|---|
| C0 | Telemetry sample of one platform | Wi-Fi single-hop broadcast, 1 Hz | 2 s; receivers keep the newest sample only | None |
| C1 | Unicast mission data: guest session set-up messages and ParticipationNotice messages | Wi-Fi, UDP unicast over OLSR routes | 60 s from creation | End-to-end acknowledgment; at most three sends |
| C2 | Supervision Command, Summary and Receipt | SATCOM link between SUP-EP and one platform | Command: its validity; Summary: 30 s; Receipt: until mission end | End-to-end acknowledgment; at most three sends |
| C3 | Window bundles and digests; full lists, pull requests and pulled bundles | Wi-Fi single-hop broadcast (bundles, digests); single-hop unicast (lists, pulls, replies) | Whole mission, including the 5 s drain | Digest and pull reconciliation |

**Table 4.3. Communication and delivery requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-COM-01 | @G Network stack (a–f). |  |
| RSD-COM-01a | The platform network shall be simulated with the ns-3 Wi-Fi model in 802.11n ad hoc mode, IPv4 and the ns-3 OLSR model. | **I, T.** Inspection of the network set-up of M-SIM; the small scenario delivers a C1 message over a two-hop OLSR route. |
| RSD-COM-01b | C1 messages shall be sent end to end over UDP on the routes computed by OLSR. | **T.** Integration test: a ParticipationNotice from UAV-3 to UAV-9 crosses UAV-2 at the IP layer and is acknowledged by UAV-9 only. |
| RSD-COM-01c | Bundles and digests shall be sent as single-hop UDP broadcasts, and full lists, pull requests and pulled bundles as single-hop UDP unicasts. | **T.** Packet trace of the small scenario: every C3 packet has a TTL of one hop and a one-hop destination. |
| RSD-COM-01d | TULPAR code shall implement no IP routing, no neighbor discovery protocol of its own and no per-hop keys. | **S.** The static checker finds no routing table, HELLO message or hop-key type in module code. |
| RSD-COM-01e | Route selection shall not depend on a security state. | **S, T.** M-COM has no input from M-SEC (Table 4.25). Reference run: routes through USV-4 exist while USV-4 is Restricted. |
| RSD-COM-01f | M-COM and M-DEL shall reach ns-3 only through SimNetworkAdapter, which offers UDP sending, reception notification and the copy of the OLSR tables of RSD-COM-08a. | **S, T.** The include scan finds ns-3 headers only in SimNetworkAdapter. Unit test: M-COM and M-DEL run against a stub adapter without ns-3. |
| RSD-COM-02 | @G Reference channel model (a–g). |  |
| RSD-COM-02a | The reference configuration shall use the ns-3 MatrixPropagationLossModel with a loss of 80 dB for every connected pair and 200 dB for every other pair, and no additional random loss. | **I, T.** Inspection of the channel set-up; unit test of the loss lookup for one connected and one other pair. |
| RSD-COM-02b | The reference configuration shall use the 2.4 GHz band, a 20 MHz channel, a transmit power of 30 dBm and an antenna gain of 5 dBi at each end. | **I.** The values in harness.json and in the manifest equal these values. |
| RSD-COM-02c | Unicast frames shall use the constant rate HtMcs0 and broadcast frames the rate 6 Mb/s. | **I, T.** Inspection of the rate manager set-up; the packet trace of the small scenario shows both rates. |
| RSD-COM-02d | The connected pairs shall be all pairs within each group and the bridge pairs UAV-1–UAV-5, UAV-2–UAV-9 and UAV-7–UAV-10, 54 pairs in total. | **I.** The link table of harness.json contains exactly these 54 pairs (Table 3.9). |
| RSD-COM-02e | The loss matrix shall change only at the times of Table 3.10. | **I, M.** Inspection of harness.json; the reference run log shows matrix changes only at 14:02.5, 14:57.5, 15:02.5 and 17:32.5. |
| RSD-COM-02f | The scenario shall provide only the loss matrix and its change times, leaving delivery, routes and connectivity classes to the simulation. | **S, I.** The agent-facing schemas contain no reachability, route or connectivity field. |
| RSD-COM-02g | At each of the 308 window ends in [00:30, 14:00] and [18:00, 30:00], every one of the 342 directed platform pairs shall have a route in the OLSR table of its source. | **M.** Pre-test run: 105 336 route checks with no failure. If a check fails, the channel settings receive a new version and the pre-test is repeated before any acceptance run. |
| RSD-COM-03 | @G Transport envelope and fragmentation (a–e). |  |
| RSD-COM-03a | Every TULPAR message shall carry the envelope fields version, class, sender, destination, messageId, createdMs, expiresMs, fragmentIndex, fragmentCount, payloadLength and payload. | **T.** Encoder and decoder round trip for one message of each class. |
| RSD-COM-03b | The payload of one fragment shall not exceed 1200 B. | **T.** Messages of 1199, 1200 and 1201 payload bytes give one, one and two fragments. |
| RSD-COM-03c | A receiver shall reassemble fragments by messageId, sender and fragmentIndex and pass a message on only when all fragments are present and the message passes validation. | **T.** Unit test with fragments in reverse order and with one fragment missing. |
| RSD-COM-03d | Missing, repeated or reordered fragments shall produce at most one delivered message and no second application effect. | **T.** Unit test with every fragment delivered twice: one delivery, one effect. |
| RSD-COM-03e | A message whose fragments are not complete at its expiresMs shall be discarded with the outcome Expired. | **T.** Unit test with the last fragment delayed beyond expiresMs. |
| RSD-COM-04 | @G Message classes (a–g). |  |
| RSD-COM-04a | Each message shall belong to exactly one of the classes C0, C1, C2 and C3 of Table 4.2. | **S, T.** The class is a closed enumeration in the envelope; a message with another value is rejected with Schema. |
| RSD-COM-04b | C0 telemetry shall be sent at 1 Hz and kept by each receiver only as the newest sample of each platform, discarded 2 s after its creation. | **T.** Unit test with samples created at 0, 1 and 2 s and one delayed sample. |
| RSD-COM-04c | A C1 message shall expire 60 s after its creation. | **T.** Delivery attempts at 59.999 s, 60 s and 60.001 s after creation: the first is delivered, the others are Expired. |
| RSD-COM-04d | A C2 message shall expire at the end of its own validity: a command at its validity end, a summary 30 s after its creation and a receipt at mission end. | **T.** Unit test of the expiry computation for the three subtypes. |
| RSD-COM-04e | Bundles and digests shall remain valid for transmission until the end of the drain at 30:05. | **T.** The bundle of window 359 created at 30:00 is sent and, if received before 30:05, is evaluated at 30:05. |
| RSD-COM-04f | A sender shall transmit ready messages in the class order C3, C2, C1, C0, and messages of the same class in ascending createdMs and then ascending messageId. | **T.** Unit test of the queue order with messages of all classes and equal creation times. |
| RSD-COM-04g | C1 messages and C2 commands and receipts shall be produced only by events, summaries every 30 s, and bundles and digests every 5 s, with no empty bundle. | **T.** Reference run: no bundle has zero records, and the bundle times are multiples of 5 s. |
| RSD-COM-05 | @G Delivery life cycle (a–g). |  |
| RSD-COM-05a | M-DEL shall record each C1 and C2 message other than a session set-up message in the states Queued, Submitted, Deferred, Delivered, Expired, Rejected and Failed, the last with a DeliveryFailureReason, with the transitions of Table 3.2. | **T.** Unit test of each transition of Table 3.2 and of every transition that the table does not list. |
| RSD-COM-05b | A receiver shall acknowledge each received C1 and C2 message other than a session set-up message end to end with runId, messageId, sender, receiver, result, reason and timeMs, protected by HMAC-SHA-384. | **T.** Unit test: the acknowledgment fields and its MAC verify, and a changed field fails; a set-up message receives no acknowledgment. |
| RSD-COM-05c | Delivered shall mean only that the receiver obtained the message, with acceptance and application of its content recorded separately. | **T.** A delivered command with an invalid signature shows Delivered in M-DEL and REJECTED in the command result. |
| RSD-COM-05d | A repeated delivery of the same message shall produce no second application effect. | **T.** Unit test with the same message delivered twice. |
| RSD-COM-05e | An acknowledgment that arrives after a terminal delivery state shall not change that state. | **T.** Unit test: an acknowledgment after Expired leaves Expired. |
| RSD-COM-05f | A session set-up response shall belong to the set-up exchange and count neither as an acknowledgment nor as a delivery. | **T.** Unit test: a set-up response before key confirmation makes no message Delivered, and the session exists only after key confirmation (RSD-KEY-03c). |
| RSD-COM-05g | An acknowledgment shall not itself be acknowledged. | **T.** Packet trace of the small scenario: no acknowledgment answers an acknowledgment. |
| RSD-COM-06 | @G Bounded queue and retries (a–f). |  |
| RSD-COM-06a | An acknowledged C1 or C2 message shall be sent at most three times, the first send included, with 2 s between sends. | **T.** Unit test with no acknowledgment: sends at t, t + 2 s and t + 4 s only. |
| RSD-COM-06b | While no route to the destination exists, a message shall stay Deferred without the waiting time counting as a send. | **T.** Unit test: 30 s without a route, then a route; the first actual send is counted as send one. |
| RSD-COM-06c | The deferred-sending queue of each platform shall be limited to 2 MiB of message bytes. | **T.** Unit test with a queue filled to 2 MiB. |
| RSD-COM-06d | A message that does not fit into the queue shall be recorded at the sender with the reason CapacityExceeded. | **T.** One further message on the full queue gives CapacityExceeded at the sender and no record at the receiver. |
| RSD-COM-06e | A message shall be recorded at the sender as Failed with RetryExhausted when the acknowledgment timeout of its third send falls before its expiresMs, and as Expired when the expiresMs comes first or at the same instant. | **T.** Three unit tests: expiry before, at and after the third timeout give Expired, Expired and Failed (RetryExhausted). |
| RSD-COM-06f | A missing C3 bundle shall be recovered only through a later pull, without using the C1 and C2 queue. | **T.** Unit test: a lost bundle is recovered by a pull, and the C1/C2 queue does not change. |
| RSD-COM-07 | @G Telemetry (a–c). |  |
| RSD-COM-07a | A C0 sample shall contain platformId, timeMs, position, velocity, heading and task status. | **T.** Encoder and decoder round trip. |
| RSD-COM-07b | A C0 sample shall carry no signature and no MAC. | **S, T.** The C0 type has no signature or MAC field. |
| RSD-COM-07c | A received C0 sample shall not be used as evidence, as a trusted position or as an input of M-LSC. | **S.** No interface of Table 4.25 passes C0 data to M-EVS, M-OBS, M-SEC or M-LSC. |
| RSD-COM-08 | @G Connectivity classes (a–f). |  |
| RSD-COM-08a | At the end of each window, M-COM shall take a read-only copy of its OLSR neighbor and routing tables with its sample time, which every module uses for that window. | **T.** A table change during a step does not change the copy used in the step; the next step carries the new sample time. |
| RSD-COM-08b | The connectivity class shall be Connected if the copy contains a route to a platform of another group, Partial if it contains routes only to platforms of the own group, Alone if it contains no route to another platform and Unknown if the copy is missing or stale. | **T.** Four unit tests, one for each class, give four different results. |
| RSD-COM-08c | A table entry shall be stale when it is older than the validity time configured in the OLSR model. | **T.** Unit test at the validity time and 1 ms after it. |
| RSD-COM-08d | A missing or stale entry shall be treated as unknown and not as a confirmed broken link. | **T.** Unit test: a missing entry yields Unknown and no link-down record. |
| RSD-COM-08e | The loss matrix of the scenario shall not be given to agents as a connectivity input. | **S.** No agent-facing schema or interface carries the matrix. |
| RSD-COM-08f | No connectivity class, Alone included, shall cause a security transition or a Return by itself. | **T, S.** Unit test with Alone for the whole mission. Static check: M-SEC takes no connectivity class as input, and the Return trigger of M-MIS takes none (invariant MD4). |
| RSD-COM-09 | @G Connectivity log (a–b). |  |
| RSD-COM-09a | Each agent shall record connectivity observations in its local diagnostic log with observerId, peerId, window, timeMs, routePresent, freshness, successCount and failureCount. | **T.** Unit test of the log line for one observation. |
| RSD-COM-09b | Connectivity observations shall stay out of the evidence store and produce no finding and no fusion contribution. | **S, T.** M-COM has no interface to M-EVS. Unit test: the evidence store and the findings are equal with and without the connectivity log. |
| RSD-COM-10 | @G Interpretation of delivery gaps (a–b). |  |
| RSD-COM-10a | A delivery interruption shall change only delivery and connectivity records. | **T.** Two runs of the small scenario that differ only in one link interruption differ only in delivery, connectivity and timing records. |
| RSD-COM-10b | Missing delivery shall produce no finding, no security transition and no Return by itself. | **T, M.** Unit test with all deliveries of one peer suppressed. Reference run: S7 (USV-2) produces no finding and no Return (invariant MD1). |
| RSD-COM-11 | @G Reconciliation after reconnection (a–c). |  |
| RSD-COM-11a | After a reconnection, agents shall reconcile missing and differing bundles only through the digest and pull mechanism of RSD-EVS-06. | **T.** Integration test: two stores that differ in one middle bundle become equal after one digest round. |
| RSD-COM-11b | An agent that answers a pull shall send the requested bundles that contain Proof records before the other requested bundles. | **T.** Unit test with a pull for five bundles, one of which contains a proof. |
| RSD-COM-11c | Each recipient shall validate and evaluate reconciled records independently, with the convergence of local views measured and reported rather than assumed. | **M.** Reference run: the convergence measure at 19:00 is reported with the number of differing claim statuses per observer pair. |

**Design rationale.**
- Leaving routing to OLSR [7] and keeping end-to-end protection above UDP gives one owner for each concern: the routing model decides paths, M-DEL decides delivery outcomes and the receiver decides acceptance [5, §3.2.1]. Per-hop routing and per-hop keys are outside this version (Section 6.5).
- The matrix model makes the link pattern a controlled input. With the gains applied once, a connected pair receives 30 + 5 + 5 − 80 = −40 dBm and any other pair 30 + 5 + 5 − 200 = −160 dBm, so the link table alone decides which pairs can hear each other. These values describe the experiment and are not a radio range claim [3].
- The three bridges give multi-hop paths between all groups. In the static link graph, 234 of the 342 directed pairs need more than one hop and the longest shortest path has three hops (Table 3.9). The pre-test checks the OLSR tables, not only the static graph, because a static path does not prove that routing has converged.
- The end-to-end acknowledgment, the bounded queue and the retry limit follow the store-and-forward model of delay-tolerant networking in a deliberately small form [36], [38]. The distinction between delivered, accepted and applied records keeps a lost packet from being read as a rejected command and a delivered command from being read as an applied one [5, §3.2.3].
- Connectivity observations stay in a local log (deviation D1, Section 1.7). A missing packet is not evidence of misbehavior; treating it as such would turn a radio fault into an accusation, which is the failure mode that watchdog-based schemes must guard against [30], [28].
- Digest and pull reconciliation is an anti-entropy exchange in the sense of epidemic replication [39]. Proof bundles are answered first because they carry the only evidence that quarantines a platform.

## 4.3 Identity and cryptography (KEY)

M-CRY is the cryptographic boundary of the agent. A valid signature shows who produced a record and that it is intact; it does not show that the content is true [5, §3.3]. The requirements fix the library and algorithms, the provisioning package that binds identities to keys before the run, the pairwise sessions, the signing roles and the deterministic randomness that makes runs repeatable. Table 4.4 lists the roles that may sign records.

**Table 4.4. Roles, keys and permitted signed content.**

| Role | Identities in the reference configuration | Public keys in the provisioning package | May sign |
|---|---|---|---|
| Vehicle | UAV-1 to UAV-12, USV-1 to USV-7; the test identities TEST-S4 and TEST-S5 | ML-DSA-87 and ML-KEM-1024; the test identities ML-DSA-87 only | Window bundle headers and Observation, Finding, Proof and Support/Authorization records of its own context |
| Operator | OP-1, OP-2 | ML-DSA-87 | Supervision Command |
| SupervisionEndpoint | SUP-EP | ML-KEM-1024 | Nothing |
| Provisioning authority | The provisioning authority of the run | ML-DSA-87 (configured in every agent as the trust anchor) | The provisioning package, before the run only |

**Table 4.5. Identity and cryptography requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-KEY-01 | @G Cryptographic library (a–d). |  |
| RSD-KEY-01a | All cryptographic operations shall be performed with Botan 3.13.0 as vendored in third_party. | **S.** The static checker finds no other cryptographic library in any target; the linked version is reported as 3.13.0. |
| RSD-KEY-01b | The system shall use ML-KEM-1024 for key establishment, ML-DSA-87 for signatures, AES-256-GCM for authenticated encryption, SHA-384 for digests, HMAC-SHA-384 for message authentication and HKDF-SHA-384 for key derivation. | **S, T.** Static check of the algorithm names in M-CRY; known-answer tests with published vectors for each algorithm. |
| RSD-KEY-01c | The project code shall contain no implementation of its own of a cryptographic primitive. | **S.** The static checker finds no primitive implementation outside third_party. |
| RSD-KEY-01d | A library error shall end the operation with a typed failure and never with an accepted result. | **T.** Fault-injection unit test for each operation of M-CRY. |
| RSD-KEY-02 | @G Provisioning package (a–h). |  |
| RSD-KEY-02a | Before the run, M-SIM shall produce a provisioning package from scenario.json that contains schemaVersion, the run context, policyId, the roster with id, role, homeGroup, sensor profile and build class, the public keys, their validity and the digest of the input manifest. | **T.** Unit test of the generator on the reference scenario: all fields present and consistent with scenario.json. |
| RSD-KEY-02b | The provisioning authority shall sign the canonical encoding of the package with ML-DSA-87. | **T.** The signature verifies with the trust anchor; a package changed in one byte fails. |
| RSD-KEY-02c | Private keys shall be kept outside the package and handed to each identity only as handles to its own keys. | **S, T.** The package schema has no private-key field; an agent holds handles only to its own keys. |
| RSD-KEY-02d | The package shall list SUP-EP with the role SupervisionEndpoint and only an ML-KEM-1024 public key, and each operator with the role Operator and an ML-DSA-87 public key. | **T.** Unit test of the reference package. |
| RSD-KEY-02e | The package shall list TEST-S4 and TEST-S5 with the role Vehicle, no group and an ML-DSA-87 public key. | **T.** Unit test of the reference package. |
| RSD-KEY-02f | Within each group, platforms with the same sensor profile shall have different build classes. | **I.** Inspection of the roster (Table 1.2). |
| RSD-KEY-02g | The package shall stay unchanged during the run, with no message able to override a package value. | **S, T.** The package view is immutable after loading; no record type carries a roster, key or policy field that a receiver applies. |
| RSD-KEY-02h | An agent shall accept the package only after verifying its signature and its consistency with the input manifest, a failure stopping the run before scheduling with a configuration error. | **T.** A package with a wrong manifest digest stops the run in the state Failed before the first event. |
| RSD-KEY-03 | @G Pairwise sessions (a–h). |  |
| RSD-KEY-03a | Unicast C1 and C2 messages other than session set-up messages shall be carried only in pairwise sessions between SUP-EP and a platform or between the guest and the host of a guest request. | **S, T.** The send path for C1 and C2 requires a session handle, except for the set-up message types; any other send without a session fails. |
| RSD-KEY-03b | A session shall be established by an ML-KEM-1024 encapsulation in each direction and a key confirmation, bound to the identity–key pairs of the provisioning package. | **T.** Unit test of the set-up; the confirmation fails when either side uses a key that the package does not list. |
| RSD-KEY-03c | A successful ML-KEM decapsulation alone shall not be taken as authentication of the peer. | **T.** A set-up with a valid encapsulation but a failed confirmation creates no session. |
| RSD-KEY-03d | HKDF-SHA-384 shall derive separate AES-256-GCM and HMAC-SHA-384 keys for each direction, with the RunId and both endpoint identities in the derivation context. | **T.** Unit test: the four derived keys differ, and a different RunId gives different keys. |
| RSD-KEY-03e | Sessions shall use no per-hop key, no group epoch and no periodic rekeying. | **S.** No such type or timer exists in M-CRY. |
| RSD-KEY-03f | The 19 sessions of SUP-EP shall be independent, so that the failure of one leaves the others usable. | **T.** Unit test: one session is broken, and commands on the other 18 sessions are still delivered. |
| RSD-KEY-03g | A message or record bound to another RunId shall be rejected with OtherMission. | **T.** Unit test with a valid message from a run with another RunId. |
| RSD-KEY-03h | Each session shall be established at the first exchange between its two endpoints that requires it. | **T.** Reference run: each platform's SUP-EP session is set up before its first Summary is sent, and the session of OPP-G1 after the guest has processed the host's acceptance. |
| RSD-KEY-04 | @G Authenticated encryption (a–e). |  |
| RSD-KEY-04a | AES-256-GCM shall protect only C1 and C2 payloads inside the sessions of RSD-KEY-03, so that C3 bundles are signed but not encrypted. | **S, T.** The C3 path never calls encryption; a C1 payload is never sent in clear. |
| RSD-KEY-04b | The 96-bit IV shall consist of a 32-bit context value unique to the session and direction and a 64-bit counter that increases by one for every message. | **T.** Unit test of the IV sequence of two directions of one session. |
| RSD-KEY-04c | Each IV shall be used at most once under one key, the session ending when its counter would overflow. | **T.** Unit test with the counter set to its maximum: the next send ends the session. |
| RSD-KEY-04d | The envelope fields of the message shall be bound to the ciphertext as additional authenticated data. | **T.** A change of one envelope field makes decryption fail. |
| RSD-KEY-04e | A message that fails authentication shall be rejected without any application effect. | **T.** Unit test with one changed ciphertext byte. |
| RSD-KEY-05 | @G Message authentication codes (a–c). |  |
| RSD-KEY-05a | End-to-end delivery acknowledgments and command receipts shall carry an HMAC-SHA-384 computed with the session's MAC key. | **T.** Unit test of both message types. |
| RSD-KEY-05b | The MAC input shall be the canonical encoding of the RunId, both endpoints, the messageId or CommandId and the result. | **T.** A change of any of these fields fails the MAC check. |
| RSD-KEY-05c | Routing traffic and C0 telemetry shall carry no MAC. | **S.** Neither type has a MAC field. |
| RSD-KEY-06 | @G Signatures and signing roles (a–f). |  |
| RSD-KEY-06a | ML-DSA-87 signatures shall be produced in the deterministic signing mode. | **T.** Two signatures of the same content with the same key are identical. |
| RSD-KEY-06b | An identity shall sign only the content that Table 4.4 permits for its role. | **T.** Data-driven test over the role table: every permitted pair succeeds and every other pair fails. |
| RSD-KEY-06c | The signing interface of the agent shall offer no operation that signs content forbidden for the agent's role. | **S.** The static checker finds no call path from agent code to a generic signing function. |
| RSD-KEY-06d | No platform key shall sign a Supervision Command, Summary or Receipt. | **S, T.** The Supervision subtypes have no platform signing path; a Command signed with a platform key is a forbidden-type proof (RSD-SAS-04). |
| RSD-KEY-06e | SUP-EP shall hold no signing key and sign nothing on behalf of an operator. | **I, S.** Inspection of the package and of the SUP-EP code. |
| RSD-KEY-06f | A receiver shall check the signer's role against Table 4.4 before admission and reject a mismatch with RoleMismatch. | **T.** An Observation signed by an operator key is rejected with RoleMismatch. |
| RSD-KEY-07 | @G Deterministic randomness (a–c). |  |
| RSD-KEY-07a | Every cryptographic operation that needs random input shall take it from a DeterministicRandom generator seeded from the run seed and the run number. | **S, T.** No other random source is reachable from M-CRY; the generator's output depends only on its seed. |
| RSD-KEY-07b | Two runs with the same seed, run number, identities, configuration and order of operations shall produce the same keys, ciphertexts and signatures. | **T.** Two runs of the small scenario compared byte by byte. |
| RSD-KEY-07c | Equivocation shall be decided on canonical content digests and not on signature bytes. | **T.** Two headers with equal content and different signature bytes are not an equivocation. |
| RSD-KEY-08 | @G Operator signatures (a–e). |  |
| RSD-KEY-08a | HOLD, RESUME and ABORT shall carry the ML-DSA-87 signatures of two different authorized operators over the same canonical command content. | **T.** A command signed by OP-1 and OP-2 verifies. |
| RSD-KEY-08b | SUPPORT shall carry the signature of one authorized operator. | **T.** A SUPPORT signed by OP-1 alone verifies. |
| RSD-KEY-08c | A command with a missing or invalid signature, an unauthorized signer or two signatures by the same operator shall be REJECTED. | **T.** One unit test for each of the four cases. |
| RSD-KEY-08d | A change of the command content after signing shall require new signatures. | **T.** A command whose validity field was changed after signing is REJECTED. |
| RSD-KEY-08e | Signature verification shall be completed before the applicability check and recorded separately from it. | **T.** A verified but inapplicable command shows a passed verification and the result VOID. |
| RSD-KEY-09 | @G Test identities (a–e). |  |
| RSD-KEY-09a | M-SIM shall generate the keys of TEST-S4 and TEST-S5 at run start from the run seed and the run number. | **T.** Two runs with equal seed and run number give equal keys; another run number gives other keys. |
| RSD-KEY-09b | The S4 and S5 fixtures shall be signed at run start with these keys, without any pre-signed fixture file. | **T, I.** The fixture directory holds no signed material; the signatures verify against the keys of the current run. |
| RSD-KEY-09c | An agent shall keep every identity that is not in the roster of 19 platforms in a separate view, outside the 342 security relationships. | **T.** Reference run: 342 platform relationships, and TEST-S4 and TEST-S5 appear only in this separate view, which exports and reports label as the test-subject view. |
| RSD-KEY-09d | The test signer shall belong to M-SIM and be unreachable from agent code. | **S.** Include scan and link graph. |
| RSD-KEY-09e | TEST-S4 and TEST-S5 shall open no pairwise session. | **T.** Reference run: no session set-up message names a test identity. |
| RSD-KEY-10 | @G Quarantine authority (a–c). |  |
| RSD-KEY-10a | The system shall have no group key, key epoch, revocation record or central revocation. | **S.** No such type exists in any module. |
| RSD-KEY-10b | Quarantine shall be a local decision of each receiver. | **T.** In the reference run, UAV-11 is Quarantined at different times in different observers, each time after the local admission of the proof. |
| RSD-KEY-10c | Neither a platform itself nor an operator command shall set or clear the security state of a platform. | **S, T.** No interface writes the own state; command handling has no interface to M-SEC (invariant MD18). |
| RSD-KEY-11 | @G Verification without a cache (a–b). |  |
| RSD-KEY-11a | This version shall keep no cache of verification results. | **S.** M-CRY has no cache type. |
| RSD-KEY-11b | A record whose RecordId is already admitted shall be treated as a duplicate only after the signature, bundle-context and role checks of the new copy have passed. | **T.** The same record through two paths: one stored record, and both copies are fully checked. |
| RSD-KEY-12 | @G Protection of secret material (a–c). |  |
| RSD-KEY-12a | Private keys, shared secrets and derived session keys shall not be written to a manifest, replay file, log, error output or temporary file. | **T.** A synthetic secret marker placed in every key holder appears in no output of a normal run or of a failed run. |
| RSD-KEY-12b | The exporter shall build every output object from an allow-list of fields. | **S.** Inspection of the exporter: no object is serialized as a whole. |
| RSD-KEY-12c | Error paths and failed runs shall follow the same output rules as normal runs. | **T.** The marker test is repeated with a forced export failure. |

**Design rationale.**
- The algorithm set is the one selected in the DSD [5, §3.3]: ML-KEM-1024 [9], ML-DSA-87 [10], AES-256-GCM [11], SHA-384 [12], HMAC-SHA-384 [13] and HKDF-SHA-384 [14], all taken from Botan [8]. Using a library and testing it against published vectors keeps the project from claiming more than correct use of the primitives.
- The IV rule is the deterministic construction of SP 800-38D, a fixed field followed by an invocation counter [11]; ending the session before the counter wraps makes reuse impossible by construction.
- A session is bound to the provisioned identities through key confirmation, because an encapsulation by itself proves nothing about who answered. Pairwise sessions without group keys remove key epochs and revocation records, so the only exclusion mechanism is local quarantine (deviation D3, Section 1.7).
- Deterministic ML-DSA signing and a seeded generator make two runs with the same inputs byte-identical, which the zero-tolerance comparison of runs requires (RSD-EXP-11). FIPS 204 defines a deterministic variant of the signing algorithm [10]. DeterministicRandom is not a random bit generator in the sense of SP 800-90A [47], and its use is limited to the simulation (Section 6.3).
- The role table makes a forbidden signed type a provable violation: an identity can sign only what its role allows, so a valid signature on a forbidden type is evidence against the signer rather than an implementation error [5, §3.6]. SUP-EP has no signing key, so it cannot become a security or command authority.
- The provisioning authority acts only before the run. It has no in-mission override, which follows the requirement that no node hold authority over another node's security state [5, §3.3.1].

## 4.4 Evidence store and deterministic evaluation (EVS)

M-EVS owns the records an agent has admitted. It keeps them unchanged for the whole run, exchanges them in signed window bundles, reconciles differences with digests and pulls, and gives the evaluation stages a frozen snapshot [5, §3.4]. The requirements fix logical time, window boundaries, record identity, the bundle and digest mechanism, the admission results and the way a late record corrects derived history without rewriting what was executed. Deterministic evaluation over the admitted history is what allows two agents with the same evidence to reach the same result [5, §3.4.1].

**Table 4.6. Evidence store and deterministic evaluation requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-EVS-01 | @G Logical time (a–e). |  |
| RSD-EVS-01a | Every logical time in records, decisions and exports shall be an unsigned 64-bit integer number of milliseconds from the start of the run. | **S, T.** The time type of module/common is uint64 milliseconds; schema validation rejects other time values. |
| RSD-EVS-01b | Each agent shall record the receptionTime and evaluationTime of a record separately from the eventTime that the record carries. | **T.** One record delivered to two agents at different times: equal eventTime, different receptionTime, and correct visibility order in both agents. |
| RSD-EVS-01c | Host time shall be used only for measurement and never in a decision. | **S.** The static checker finds no read of host time outside the measurement code of M-SIM. |
| RSD-EVS-01d | Times of movement events computed by the mobility model shall be rounded up to the next whole millisecond in records and exports. | **T.** A computed arrival at 28:57.6225 s is recorded as 1 737 623 ms. |
| RSD-EVS-01e | A reception time shall be rounded down to the whole millisecond before it is compared with a step boundary. | **T.** Receptions at 4 999.9996 ms and 5 000.0004 ms of simulator time are recorded as 4 999 ms and 5 000 ms; the first is in the snapshot of the step at 5 000 ms, and the second waits one step (RSD-EVS-02c). |
| RSD-EVS-02 | @G Windows and evaluation times (a–g). |  |
| RSD-EVS-02a | Window k shall be the interval [5000k, 5000(k+1)) ms, so that a record created exactly at a window boundary belongs to the following window. | **T.** Records created at 4999, 5000 and 5001 ms belong to windows 0, 1 and 1. |
| RSD-EVS-02b | The records of window k shall be bundled at 5000(k+1) ms and evaluated at 5000(k+2) ms. | **T.** Window 186 is bundled at 15:35 and first evaluated at 15:40. |
| RSD-EVS-02c | The Freeze of the evaluation of window k shall include only records whose event window is not later than k and that were received strictly before 5000(k+2) ms. | **T.** For k = 0, a record received at 9999 ms is evaluated at 10 000 ms; a record received at 10 000 ms is not. |
| RSD-EVS-02d | A record received exactly at an evaluation boundary shall be evaluated at the next step. | **T.** The record received at 10 000 ms is evaluated at 15 000 ms. |
| RSD-EVS-02e | A record received after the evaluation of its own window shall be handled as a late record under RSD-EVS-10. | **T.** A record of window 170 received at 15:00 causes a recomputation from window 170. |
| RSD-EVS-02f | Window 359 shall be evaluated exactly once at 1 805 000 ms (30:05), with no scenario input, movement or command produced in the drain [30:00, 30:05). | **T, M.** Reference run: one evaluation at 30:05 and no input, movement or command event in the drain. |
| RSD-EVS-02g | Operator commands shall be applied according to RSD-HTL-04, without the additional step of RSD-EVS-02b. | **T.** A command received at 27:00.27 is applied at 27:05. |
| RSD-EVS-03 | @G Record catalog (a–e). |  |
| RSD-EVS-03a | The evidence store shall admit only records of the types Observation, Finding, Proof, Support/Authorization and Supervision. | **S, T.** The type field is a closed enumeration; a record of another type is rejected with Schema. |
| RSD-EVS-03b | Every record shall carry version, runId, originId, eventTimeMs, window, type, a typed payload, provenance references and its RecordId. | **T.** One valid record of each type is admitted, and a record with a missing field is rejected with Schema. |
| RSD-EVS-03c | Each record type shall be produced only by the module given in Table 4.26. | **S, T.** Only the listed module calls the constructor of each type. |
| RSD-EVS-03d | A Finding shall be a candidate statement that each receiver re-derives, no record type carrying a security decision that a receiver applies. | **S, T.** No record type has a security-state field; a received Finding without local support changes no state. |
| RSD-EVS-03e | Supervision records shall be carried only as C2 messages and never in a window bundle. | **S, T.** The bundle builder rejects the Supervision type. |
| RSD-EVS-04 | @G Record identity (a–c). |  |
| RSD-EVS-04a | The RecordId shall be the SHA-384 digest of the canonical encoding of the record without its RecordId and signature fields. | **T.** Two independent encoders, in C++ and in Python, give the same bytes and the same RecordId for the reference examples. |
| RSD-EVS-04b | A receiver shall recompute the RecordId that a record carries and reject a record whose carried value differs, with the reason Schema. | **T.** A record with one changed byte in its carried RecordId is rejected. |
| RSD-EVS-04c | Copies of a record with equal canonical content shall have equal RecordIds whatever their transport path. | **T.** The same record received directly and through a pull has one RecordId (invariant MD3). |
| RSD-EVS-05 | @G Window bundles (a–g). |  |
| RSD-EVS-05a | For each window in which it produced records, and only for such a window, an origin shall publish exactly one bundle at the end of the window with these records in ascending RecordId order. | **T.** Reference run: one bundle per origin and non-empty window, and none for empty windows. |
| RSD-EVS-05b | The bundle header shall contain originId, runId, window, record count and the ordered digest, the SHA-384 digest over the sequence of the records' raw-content digests, and carry one ML-DSA-87 signature of the origin over the canonical header. | **T.** Encoder and decoder round trip; the signature verifies with the origin's key. |
| RSD-EVS-05c | A receiver shall verify the header signature and the binding between the ordered digest and the raw content of every record before any canonical decoding. | **T.** A bundle with one changed raw byte fails the binding check before decoding starts. |
| RSD-EVS-05d | The raw-content digest of a record in canonical form shall equal its RecordId, while a record not in canonical form receives no RecordId and is identified by its raw-content digest. | **T.** One canonical and one non-canonical record in one bundle. |
| RSD-EVS-05e | Each record of a verified bundle shall pass its own schema and role checks before admission. | **T.** A verified bundle with one record of a forbidden type admits the other records and handles that record under RSD-SAS-04. |
| RSD-EVS-05f | Reordering the records of a window before bundling shall not change the header digest. | **T.** The same records produced in reverse order give the same header digest. |
| RSD-EVS-05g | A record shall be attributed to its origin only when the binding of its bundle has been verified. | **T.** A record whose bundle binding fails produces no finding against the named origin. |
| RSD-EVS-06 | @G Digests and pull requests (a–f). |  |
| RSD-EVS-06a | Every 5 s each agent shall broadcast a digest that lists, for each origin of which it holds bundles, the latest window held, the number of bundles held and the first 8 B of the SHA-384 digest over the ordered list of (window, headerDigest) pairs of that origin. | **T.** Unit test of the digest of a store with three origins. |
| RSD-EVS-06b | A difference in any digest entry of an origin shall cause the two agents to exchange the full (window, headerDigest) list of that origin. | **T.** Two stores with the same latest window but one different middle bundle detect the difference. |
| RSD-EVS-06c | Missing or differing bundles shall be requested with pull requests that carry at most 32 header references each. | **T.** 33 missing bundles are requested with two pull requests. |
| RSD-EVS-06d | A full-list exchange shall take place only after a difference in a digest entry, never periodically. | **T.** Ten digest rounds between equal stores produce no full list. |
| RSD-EVS-06e | The 8 B digest prefix shall be used only to detect differences, a proof being built only from complete signed headers. | **T.** Unit test: a prefix match never produces a proof and never suppresses a pull of a known missing bundle. |
| RSD-EVS-06f | The digest of an agent shall cover the verified bundles of every origin it holds, so that bundles spread beyond one hop. | **M.** Reference run: UAV-4 admits bundles of group C origins that it never received directly. |
| RSD-EVS-07 | @G Equivocation slot (a–c). |  |
| RSD-EVS-07a | The pair (originId, window) shall form an equivocation slot for which one valid signed header is expected. | **T.** Unit test of the slot index. |
| RSD-EVS-07b | Two valid signed headers of one slot whose ordered digests differ shall form an equivocation proof. | **T.** Fixture with the headers H.UAV-11.186.N and H.UAV-11.186.T gives a G3 proof. |
| RSD-EVS-07c | Repeated delivery of the same header or bundle shall not be an equivocation. | **T.** The same bundle delivered twice gives Duplicate and no proof. |
| RSD-EVS-08 | @G Admission (a–e). |  |
| RSD-EVS-08a | Admission of a record shall give exactly one of the results Admitted, Duplicate and Rejected, the last with a RejectReason. | **T.** One unit test for each result. |
| RSD-EVS-08b | A Duplicate shall add no root, no contribution and no second effect. | **T.** The same observation received through two paths leaves the claim's root count unchanged. |
| RSD-EVS-08c | A rejected record shall stay out of the evidence set, and an unauthenticated record that names a subject produces no finding against that subject. | **T.** An unsigned accusation against UAV-5 produces a G0 diagnostic only. |
| RSD-EVS-08d | A record that was admitted and later becomes ineligible shall stay in the store with its ineligibility reason. | **T.** After the taint of UAV-11, its K5 records are in the store and marked ineligible. |
| RSD-EVS-08e | A subject shall be able to receive and store records about itself, its own favorable statement not being an independent clearing root. | **T.** USV-4 stores the findings that concern it, and a statement by USV-4 in its own favor does not change the F2 count. |
| RSD-EVS-09 | @G Immutability (a–c). |  |
| RSD-EVS-09a | An admitted record shall not be changed or deleted during the run. | **T.** The digest of every admitted record at the end of the reference run equals its digest at admission. |
| RSD-EVS-09b | No record shall supersede, retract or replace another record, including on behalf of another origin. | **S, T.** No record type has a supersession or withdrawal field. |
| RSD-EVS-09c | A correction shall take effect only through new admissible evidence and the recomputed eligibility of existing records. | **T.** After a late record, the earlier record and the earlier decision basis are both still readable. |
| RSD-EVS-10 | @G Late records and recomputation (a–e). |  |
| RSD-EVS-10a | When a late record is admitted, the agent shall recompute its derived history from the earliest affected window, or from the mission start, with the same four stages. | **T.** A late record of window 170 changes the derived results of windows 170 onwards and of no earlier window. |
| RSD-EVS-10b | In a recomputation, the derived result of window k shall use every admitted record whose event window is not later than k. | **T.** The recomputed K1 sum of window 170 includes USV-2's late record of window 170. |
| RSD-EVS-10c | Only the recomputed current result shall be applied, actions already executed being neither undone nor repeated. | **T.** A recomputation that changes a past permission repeats no movement and no command effect. |
| RSD-EVS-10d | Each changed past result shall be recorded as a HistoryCorrection event with the window, the previous value and the corrected value, the execution history remaining unchanged. | **T.** Reference run: K1's change from 8832 to 11776 appears as HistoryCorrection events, and the original decision events are unchanged. |
| RSD-EVS-10e | If checkpoints are used, a recomputation from a checkpoint shall give the same results as a recomputation from the mission start. | **T.** Both methods applied to the same late record give equal results. |
| RSD-EVS-11 | @G Taint (a–e). |  |
| RSD-EVS-11a | When an agent admits a valid G3 proof against an origin, every ordinary record of that origin shall become ineligible from the mission start. | **T.** After the proof against UAV-11, none of UAV-11's observations counts in any claim. |
| RSD-EVS-11b | The raw records of a tainted origin and the signed material of the proof shall be kept. | **T.** Both remain readable after the taint. |
| RSD-EVS-11c | The ineligibility shall extend to every contribution and finding that depends on the tainted records, with the affected history recomputed under RSD-EVS-10. | **T.** One tainted record used in two claims: both claim results are corrected. |
| RSD-EVS-11d | Taint shall not invalidate the signed material of the proof that caused it. | **T.** The proof against UAV-11 remains valid after UAV-11's records are tainted. |
| RSD-EVS-11e | G3 proofs in the frozen snapshot shall be verified at the start of the step, so that the resulting taint applies in the Observation stage of the same step. | **T.** The K5 sum computed at 15:40 in group C already excludes UAV-11. |
| RSD-EVS-12 | @G Cumulative evidence (a–c). |  |
| RSD-EVS-12a | Fusion for a claim shall use every eligible record of the claim admitted since the mission start. | **T.** K1's sum at 20:00 still includes the observations of 01:00–03:00. |
| RSD-EVS-12b | Each evaluation shall use only records within its event-window bound and its reception cutoff. | **T.** A record received after the cutoff of a step is absent from that step. |
| RSD-EVS-12c | A change of eligibility through taint or channel policy shall cause a recomputation that leaves executed actions unchanged. | **T.** Covered by the tests of RSD-EVS-10 and RSD-EVS-11. |
| RSD-EVS-13 | @G Decision basis (a–c). |  |
| RSD-EVS-13a | Each decision event shall reference the selected contribution of every independent root, both opposing contributions of each root whose contribution is zero by conflict, and every finding, proof and provenance record that determined the decision. | **T.** Unit test on K2 with UAV-6's opposing contribution. |
| RSD-EVS-13b | The number of references of a decision shall have no fixed limit. | **T.** A decision with 20 references keeps all 20. |
| RSD-EVS-13c | Every recorded reference shall be resolvable in the run event log and unchanged by its display in the replay. | **T.** Every reference in the run event log of the reference run resolves to a RecordAdmission or decision event; closing and reopening a panel does not change the list. |
| RSD-EVS-14 | @G Logical and executed restriction intervals (a–c). |  |
| RSD-EVS-14a | The start and end events of a restriction episode shall carry observerId, subjectId, episodeId, logicalTimeMs and actualApplyTimeMs. | **T.** Reference run: every episode of USV-4 has both events with all fields. |
| RSD-EVS-14b | The end time of an episode that is still open shall be recorded as null. | **T.** The third episode of USV-4 ends the run with a null end time. |
| RSD-EVS-14c | A late correction of an episode shall be recorded as a separate event, logical and executed durations never being combined in a report. | **T.** A late record that moves an episode's logical start keeps the original apply time and the number of earlier events. |

**Design rationale.**
- A record's identity is the digest of its canonical content, so the same record received over two paths is recognized as one record and cannot count as two roots [5, §3.3.2]. Carrying the RecordId and recomputing it at the receiver detects encoder disagreements early.
- One signed bundle per origin and window gives every window one accountable statement per origin, which is the basis of equivocation detection in accountable distributed systems [24], [25]. Binding the raw content before decoding allows a malformed record to be attributed to its signer, which is what the third proof category needs.
- Digests and pulls are an anti-entropy exchange [39]. Comparing full lists only on a difference keeps the routine traffic small; the 8-byte prefix only screens, and no proof ever rests on it. A collision of the prefix is outside the threat model (Section 6.3).
- The one-step offset between bundling and evaluation gives every record of a window time to reach the evaluator before the window is evaluated, so that records of one window are not split across two evaluations [5, §3.4.1]. The cost is an extra 5 s of decision delay, which the reference timings include.
- Records are never superseded in this version (deviation D2, Section 1.7). A late record corrects derived history, while the execution history keeps what was actually done; this is the distinction between a derived and an executed view in the DSD [5, §3.4.4]. Admission is an idempotent union of records, so the order of arrival does not change the store [40].
- Taint from the mission start follows from what a proof shows: the origin's key produced conflicting or forbidden content, so none of its earlier ordinary records can be relied on. The proof material itself stays valid, otherwise the quarantine would remove its own basis.

## 4.5 Observation fusion and verification backlog (FUS)

M-OBS turns synthetic observations into a log-likelihood ratio per observer and claim, using one contribution per independent root, and assigns each claim one of seven statuses [5, §3.5]. The log-likelihood sum is the classical combination of independent binary decisions [32], [33], and grouping by roots limits the influence of correlated or Byzantine reports [34]. M-MIS keeps the verification backlog, which records unresolved uncertainty and consumes predefined verification opportunities without creating tasks. All values below are in units of 1/1000.

**Table 4.7. Claim status precedence. The first row whose condition holds gives the status.**

| Priority | Status | Condition |
|---|---|---|
| 1 | Retracted | The same observer assigned Corroborated or Confirmed earlier, and no eligible positive root remains |
| 2 | Confirmed | L ≥ 7000, m+ ≥ 2 and L− > −4000 |
| 3 | Refuted | L ≤ −7000, n− ≥ 2, m− ≥ 2 and m+ ≤ 1 |
| 4 | Contested | L+ ≥ 4000 and L− ≤ −4000 |
| 5 | Corroborated | L ≥ 4000, n+ ≥ 2 and L− > −4000 |
| 6 | Unknown | The backlog episode of the claim is Exhausted |
| 7 | Reported | No condition above holds |

L is the sum of the root contributions, L+ and L− the sums of the positive and negative ones, n+ and n− the numbers of positive and negative roots, and m+ and m− the numbers of distinct modalities among them.

**Table 4.8. Observation fusion and verification backlog requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-FUS-01 | @G Observation values (a–d). |  |
| RSD-FUS-01a | An existence observation shall have one of the values D (detected), N (not detected) and U (no usable observation), and a type observation one of the values T (this type), O (another type) and U. | **T.** The value T on an existence claim is rejected with Schema. |
| RSD-FUS-01b | D and T shall be positive contributions and N and O negative contributions, while U contributes nothing and counts in no root. | **T.** Adding a U observation changes neither the sum nor the root counts. |
| RSD-FUS-01c | The value of every observation shall be given explicitly in observations.jsonl. | **I.** Schema validation of observations.jsonl. |
| RSD-FUS-01d | Each report shall give exactly one contribution. | **T.** Unit test of the contribution builder. |
| RSD-FUS-02 | @G Log-likelihood weights (a–d). |  |
| RSD-FUS-02a | All reference sensor profiles shall use Pd = 0.95 and Pfa = 0.05, which gives +2944 for D and T and −2944 for N and O. | **T.** The loaded weights equal round(1000 · ln(0.95/0.05)) = 2944 and its negative. |
| RSD-FUS-02b | Weights shall be scaled once when the policy is loaded, by rounding to the nearest integer with halves rounded away from zero. | **T.** C++ and Python give the same integers for positive and negative half values. |
| RSD-FUS-02c | Sums shall be computed with signed 64-bit integers. | **S, T.** The sum type is int64; a mixed input order gives the same sum. |
| RSD-FUS-02d | The log-likelihood value shall be computed per observer and claim and never used as a platform trust score. | **S.** No interface of Table 4.25 passes a fused value to the platform state machine. |
| RSD-FUS-03 | @G Independence roots (a–c). |  |
| RSD-FUS-03a | The root key of a contribution shall be (ClaimId, commonCauseTag) when the pre-mission profile configuration declares a common cause for the claim, and (ClaimId, sensorProfileId, buildClass) otherwise. | **T.** Two modalities with one declared tag give one root; with separate build classes and no tag they give two. |
| RSD-FUS-03b | The commonCauseTag shall be taken from the pre-mission configuration and never from the observation record or its origin. | **S, T.** The observation payload has no tag field that the root classifier reads. |
| RSD-FUS-03c | Contributions shall be grouped into roots before the contribution of each root is selected. | **T.** Unit test of the stage order. |
| RSD-FUS-04 | @G Root contribution and saturation (a–c). |  |
| RSD-FUS-04a | A root whose largest eligible positive contribution is at least +1000 and whose smallest eligible negative contribution is at most −1000 shall contribute 0. | **T.** A root with +1000 and −1000 contributes 0. |
| RSD-FUS-04b | Otherwise, the eligible contribution with the largest absolute value shall be selected and limited to the range from −3000 to +3000. | **T.** A single +3500 contributes +3000. |
| RSD-FUS-04c | The references of both opposing contributions of a root with contribution 0 shall be kept. | **T.** The decision event of the root lists both records. |
| RSD-FUS-05 | @G Counts and tie-breaking (a–c). |  |
| RSD-FUS-05a | n+ and n− shall count the roots with a positive and a negative selected contribution, and m+ and m− the distinct modalities of these contributions. | **T.** Unit test on K3: n− = 4, m− = 3, n+ = 1, m+ = 1. |
| RSD-FUS-05b | Between contributions of equal absolute value within one root, the modality order EO, IR, Radar and then the ascending RecordId shall decide. | **T.** Equal EO and IR contributions with one key, given in both orders, select the same record. |
| RSD-FUS-05c | A root with contribution 0 shall count in no root count and no modality count. | **T.** Unit test with one saturated root. |
| RSD-FUS-06 | @G Claims and contacts (a–d). |  |
| RSD-FUS-06a | Each synthetic contact shall have a fixed contactId and position, with Exists(contactId) and TypeIs(contactId, type) as separate claims with separate sums. | **T.** For K2, existence and type sums are computed separately (8832 and −8832). |
| RSD-FUS-06b | A ClaimId shall stay unchanged during the run, a changed contact being represented by a new claim. | **I.** Inspection of scenario.json. |
| RSD-FUS-06c | A ClaimId shall carry no truth value and no expected status. | **S, I.** The claim schema has no such field. |
| RSD-FUS-06d | The ground truth of a claim shall be held only by the oracle. | **S, T.** Changing only oracle.json changes no agent output (invariant MD9). |
| RSD-FUS-07 | @G Thresholds (a–c). |  |
| RSD-FUS-07a | The policy shall set c = 3000, a = 4000, b = 7000 and λmin = 1000. | **I.** Inspection of policy.json. |
| RSD-FUS-07b | The policy loader shall reject a policy that violates c < a ≤ 2c < b ≤ 3c or b ≥ a + c. | **T.** One policy for each violated inequality is rejected with OutOfRange. |
| RSD-FUS-07c | The policy loader shall reject a sensor profile whose Pd or Pfa lies outside the open interval (0, 1). | **T.** Profiles with Pd = 0, Pd = 1, Pfa = 0 and Pfa = 1 are rejected with OutOfRange; 0.001 and 0.999 are accepted. |
| RSD-FUS-08 | @G Claim status (a–d). |  |
| RSD-FUS-08a | Each observer shall assign every claim it evaluates exactly one status of Table 4.7, the one of the first row whose condition holds. | **T.** Fixtures for all seven statuses and for the overlaps of rows, including sums of 3999, 4000, 6999 and 7000. |
| RSD-FUS-08b | The status shall be derived anew in every evaluation and not stored as a state transition. | **T.** Recomputing a window from its inputs gives the recorded status. |
| RSD-FUS-08c | A claim status, Unknown included, shall not be treated as a platform violation, and Unknown is not equivalent to Refuted. | **T.** A Refuted claim and an Unknown claim produce no platform finding without an F1 or F2 condition. |
| RSD-FUS-08d | A single root shall never give Corroborated or Confirmed. | **T.** Two reports of one root give 2944, one root and the preliminary status Reported (K6, invariant MD6). |
| RSD-FUS-09 | @G Retraction (a–b). |  |
| RSD-FUS-09a | Retracted shall require that the same observer assigned Corroborated or Confirmed to the claim earlier and that no eligible positive root remains. | **T.** Removing the last positive root of a previously supported claim gives Retracted. |
| RSD-FUS-09b | The loss of some but not all positive roots and the exhaustion of the backlog shall not give Retracted. | **T.** K5 falls from 5888 to 2944 with one root left and is not Retracted. |
| RSD-FUS-10 | @G Channel eligibility (a–b). |  |
| RSD-FUS-10a | While a sensor channel is Limited in an observer's view, its contributions shall count 0 in that observer's fusion from the window after the Apply step that set Limited. | **T.** UAV-6's channel set to Limited at 05:15 contributes 0 from the evaluation at 05:20. |
| RSD-FUS-10b | The raw reports of a Limited channel shall stay in the store and be evaluated for channel recovery only. | **T.** UAV-6's reports after 06:30 count as Clean windows while their fusion contribution is 0. |
| RSD-FUS-11 | @G Backlog episodes (a–c). |  |
| RSD-FUS-11a | A new uncertainty episode shall be opened for a claim when its preliminary status is Reported or Contested and it has at least one positive root. | **T.** A claim with only negative roots opens no episode. |
| RSD-FUS-11b | An active episode shall be updated instead of opening a second active episode for the same claim. | **T.** The same uncertain input processed twice leaves one active episode. |
| RSD-FUS-11c | The backlog shall create no task, route or participant assignment. | **S, T.** M-MIS has no interface from the backlog to the task list; the task and route counts stay constant. |
| RSD-FUS-12 | @G Verification opportunities (a–c). |  |
| RSD-FUS-12a | A verification opportunity shall be defined in the plan by OpportunityId, ClaimId, start and end windows and the observing platform. | **I.** Inspection of OPP-V1 to OPP-V3 in scenario.json. |
| RSD-FUS-12b | When the last window of an opportunity has been evaluated and the claim is still unresolved, the opportunity shall consume one budget unit. | **T.** OPP-V1 ends at 21:00 and consumes one unit at 21:05. |
| RSD-FUS-12c | One opportunity shall consume at most one unit, however many windows it spans, and none if the claim is resolved when it ends. | **T.** A 12-window opportunity consumes one unit; a resolved claim consumes none. |
| RSD-FUS-13 | @G Backlog states (a–f). |  |
| RSD-FUS-13a | An episode shall become Resolved when the preliminary status is Corroborated, Confirmed or Refuted. | **T.** Unit test for each of the three statuses. |
| RSD-FUS-13b | An unresolved episode shall be Pending while a planned opportunity remains and Exhausted when no budget or planned opportunity remains. | **T.** K4 is Pending from 03:10 and Exhausted at 25:05. |
| RSD-FUS-13c | A new episode shall be recorded as Open and, at the end of the same evaluation, move to Pending when a planned opportunity remains or to Exhausted when none remains. | **T.** K4's episode is recorded as Open and then Pending at 03:10; an episode without planned opportunities becomes Exhausted at once. |
| RSD-FUS-13d | Valid late evidence shall be able to resolve an Exhausted episode, the earlier exhaustion remaining recorded. | **T.** Two further roots after exhaustion give Resolved, and the Exhausted event stays in the history. |
| RSD-FUS-13e | The budget of an episode shall be three distinct opportunities, so that the opportunity sequence A, A, B, C leaves the budgets 2, 2, 1 and 0. | **T.** Unit test of the given sequence. |
| RSD-FUS-13f | A new episode after Resolved shall start with a budget of three, and neither an evaluation step nor a repeated record consumes budget. | **T.** Unit test across two episodes of one claim. |
| RSD-FUS-14 | @G Backlog order and acyclic evaluation (a–c). |  |
| RSD-FUS-14a | Backlog episodes shall be processed in ascending ClaimId and then ascending episodeId. | **T.** Three episodes inserted in mixed order give the same processing trace. |
| RSD-FUS-14b | The backlog update shall follow preliminary fusion and precede final classification. | **T.** Integration test I-02. |
| RSD-FUS-14c | Final classification shall not cause a second backlog update in the same step. | **T.** Integration test I-02: one backlog update and one final status per claim and step. |

**Design rationale.**
- With Pd = 0.95 and Pfa = 0.05, a detection carries ln(19) ≈ 2.944 and a miss −2.944, which is the weight of a binary decision in the optimal fusion rule [32], [33]. Integer arithmetic with one rounding at load time makes the sums identical in the C++ agents and the Python evaluator.
- A root, not a platform, is the unit of independence. Two reports that share a sensor profile and build class, or a declared common cause, are one root, so that a single faulty source or a common-mode error cannot be multiplied by platform count; this is the concern of Byzantine-robust distributed detection [34] and of the source and association levels of the JDL fusion model [35]. The roots are an independence assumption, not a proof of physical independence (Section 6.1).
- Clipping each root to 3000 and requiring b > 2c means that Confirmed needs at least three positive roots, and the modality conditions keep a single modality from deciding a claim [5, §3.5]. A root that contains strong opposing reports contributes nothing, because it cannot support either hypothesis.
- Existence and type are separate claims: a detected object may still have the wrong reported type, as contact K2 shows. Unknown records that the planned verification was used up; it is not evidence of absence and is therefore distinct from Refuted.
- The backlog is evaluated between preliminary and final classification, and only once per step, which keeps the dependency between M-OBS and M-MIS acyclic [5, §3.5.1]. It consumes predefined opportunities and never allocates tasks, because dynamic allocation is outside the scope (Section 6.5).

## 4.6 Security assessment and responses (SAS)

M-SEC interprets admitted findings and keeps, for each other platform and each of its sensor channels, a locally derived state [5, §3.6]. Findings belong to a closed catalog (Table 4.9), grades express how strongly a finding is supported, and responses are bounded by the grade (Table 4.10). The channel and platform state machines (Tables 4.11 and 4.12) are separate, recovery requires positive evidence and minimum durations, and the permissions of each state are fixed in Table 4.13. The design addresses on-off behavior, in which a participant alternates between correct and incorrect conduct to escape detection [31].

**Table 4.9. Finding catalog.**

| Finding | Definition | G1 | G2 or G3 |
|---|---|---|---|
| F1 channel contradiction | For a claim, at least two independent roots other than the root of channel X of platform P have the sign opposite to X's contribution, and the opposite-sign roots outnumber the same-sign roots | One contradictory claim | G2: at least two different contradictory claims, and more contradictory than compatible claims of the channel |
| F2 unsupported accusation | A finding signed by P cannot be re-derived from the records it references, although these records are present and sufficient | One accusing root | G2: at least two accusing roots and more accusing than clearing roots |
| F3 protocol proof | Two valid signed headers of one equivocation slot with different content; valid signed content forbidden for the signer's role; a record not in canonical form whose raw binding to a valid signed header is verified | — | G3 |

An accusing root of P is a distinct finding of P that is verified as unsupported; findings against the same target and findings whose referenced record sets intersect count as one root. A clearing root is a distinct finding of P in the same scope that is verified as supported. Roots are counted from the findings after the window at whose evaluation P last returned to Trusted, or from the mission start.

The records that a finding references are present when every one of them has been admitted, and sufficient when they contain, for the claim and the window that the finding names, the contribution of the accused channel and every root that the finding counts.

**Table 4.10. Grades and responses.**

| Grade | Meaning | Channel response | Platform response |
|---|---|---|---|
| G0 | Unattributed: the message cannot be authenticated | L1: the message is rejected; diagnostic record only | None |
| G1 | One independent root | Flagged | Watch |
| G2 | Independent support | L2: Limited | L3: Restricted |
| G3 | Independently verifiable protocol proof | — | L4: Quarantined |

**Table 4.11. Sensor-channel state transitions. At most one transition per window.**

| Current | Condition | Next |
|---|---|---|
| Normal | Valid F1 at G1 or G2 | Flagged |
| Flagged | Valid F1 at G2 | Limited |
| Limited | Three consecutive relevant Clean windows and no blocking condition | Flagged |
| Flagged | Three consecutive relevant Clean windows and no blocking condition | Normal |

**Table 4.12. Platform state transitions. G3 has priority; at most one ordinary transition per window.**

| Current | Condition | Next |
|---|---|---|
| Any state except Quarantined | Valid G3 proof admitted | Quarantined |
| Trusted | Valid platform-scope finding at G1 or G2 | Watch |
| Watch | Valid new L3 basis (G2) | Restricted |
| Watch | All suspicion bases invalid, or three consecutive Clean windows and no blocking condition | Trusted |
| Restricted | All restriction bases invalid | Watch |
| Restricted | Minimum duration elapsed, three consecutive Clean windows, no blocking condition, and not the third valid episode | Probation |
| Probation | Valid new L3 basis | Restricted |
| Probation | Three new consecutive Clean windows since the Probation entry and no blocking condition | Trusted |
| Quarantined | Any input | Quarantined |

**Table 4.13. Permissions by the receiver's local state of the origin.**

| Content from origin P | Trusted | Watch | Restricted | Probation | Quarantined |
|---|---|---|---|---|---|
| Observation | Fusion¹ | Fusion¹ | Fusion¹ | Fusion¹ | No |
| Finding | Examine | Examine | Recovery only | Recovery only | No |
| C1 message | Accept¹ | Accept¹ | Accept¹ | Accept¹ | No |
| Guest participation or new role | If eligible | No | No | No | No |
| G3 proof material | Verify | Verify | Verify | Verify | Verify |
| C0 telemetry and local safety | Separate | Separate | Separate | Separate | Separate |
| Signed record of a third party carried by P | Verify | Verify | Verify | Verify | Verify |

¹ After the normal validity, role and context checks; contributions of a Limited channel count 0. C2 commands are accepted only from authorized operators in the command context, whatever their carrier. Local safety is active in every state, and no state restricts relaying. A C1 message from a Quarantined origin is rejected with PolicyDenied. Observations and findings of a Quarantined origin are not rejected for that reason: they are admitted, kept and ineligible under RSD-EVS-11, so that the evidence stores of the agents can become equal.

**Table 4.14. Security assessment requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-SAS-01 | @G Finding catalog (a–d). |  |
| RSD-SAS-01a | Findings shall belong to the closed catalog of Table 4.9: F1 channel contradiction, F2 unsupported accusation and F3 protocol proof. | **S, T.** The finding type is a closed enumeration; data-driven tests cover each type. |
| RSD-SAS-01b | A message whose signature cannot be verified shall be recorded as a G0 diagnostic and produce no finding against a named subject. | **T.** Unit test with an unsigned accusation. |
| RSD-SAS-01c | Loss of connectivity shall not be a finding. | **T.** Reference run: no finding refers to USV-2 during S7 or to group C during the partition. |
| RSD-SAS-01d | Each agent shall re-derive a received finding from its own admitted evidence instead of adopting it as a verdict. | **T.** A received finding that the local evidence does not support changes no local state. |
| RSD-SAS-02 | @G Channel contradiction F1 (a–c). |  |
| RSD-SAS-02a | An F1 finding against channel X of platform P shall be derived for a claim when at least two independent roots other than X's root have the sign opposite to X's contribution and the opposite-sign roots outnumber the same-sign roots. | **T.** Unit test on K2 in window 60: UAV-6's N against three D roots gives F1. |
| RSD-SAS-02b | A single contradictory claim shall give an F1 finding at G1. | **T.** Unit test with one contradictory claim. |
| RSD-SAS-02c | At least two different contradictory claims, with more contradictory than compatible claims of the channel, shall give an F1 finding at G2. | **T.** Unit test on K2 and K3 in window 60 for UAV-6. |
| RSD-SAS-03 | @G Unsupported accusation F2 (a–g). |  |
| RSD-SAS-03a | A finding of P shall be an F2 finding when the records it references are present, every one of them admitted, and sufficient, containing for the named claim and window the accused channel's contribution and every root the finding counts, and the stated finding cannot be re-derived from them. | **T.** F.096.a references three D records of K1 and cannot be re-derived as F1, which gives F2 against USV-4. |
| RSD-SAS-03b | The re-derivation shall use only the records that the finding references. | **T.** Adding an unrelated record to the store does not change the result. |
| RSD-SAS-03c | If referenced records are still missing two windows after the first evaluation of the finding's window, the result shall be Inconclusive and not F2. | **T.** Unit test with one referenced record withheld (scenario S2). |
| RSD-SAS-03d | Each distinct finding of P verified as unsupported shall be an accusing root, and each distinct finding of P in the same scope verified as supported a clearing root. | **T.** Unit test with two unsupported and two supported findings. |
| RSD-SAS-03e | Findings against the same target, findings whose referenced record sets intersect and repeated examinations of one finding by several agents shall each count as one root. | **T.** Two accusations against different targets that share one referenced record count as one root. |
| RSD-SAS-03f | Roots shall be counted from the findings whose window is later than the window at whose evaluation P last returned to Trusted in the observer's view, or from the mission start, without resetting the count of valid restriction episodes. | **T.** After USV-4's return to Trusted at 09:30, F.096.a and F.096.b no longer count, and the episode count stays 1. |
| RSD-SAS-03g | One accusing root shall give G1, and at least two accusing roots with more accusing than clearing roots G2. | **T.** Two accusing and two clearing roots do not give G2. |
| RSD-SAS-04 | @G Protocol proof F3 (a–e). |  |
| RSD-SAS-04a | The G3 categories shall be equivocation, forbidden signed type and canonically malformed signed record, as defined in Table 4.9. | **T.** One positive and one negative test for each category. |
| RSD-SAS-04b | A Proof record shall carry the category, the subject and the signed raw material needed for independent verification. | **T.** A receiver verifies a Proof record from its content alone. |
| RSD-SAS-04c | Each receiver shall verify the material of a Proof record before using it. | **T.** A Proof record with altered material is rejected with InvalidProof. |
| RSD-SAS-04d | Invalid revocation shall not be a proof category. | **S.** The category enumeration has three values (deviation D3). |
| RSD-SAS-04e | A proof whose material cannot be verified shall produce no quarantine. | **T.** Negative cases of S3, S4 and S5 give no state change. |
| RSD-SAS-05 | @G Grades and responses (a–e). |  |
| RSD-SAS-05a | Each finding shall be graded G0, G1, G2 or G3 as defined in Tables 4.9 and 4.10. | **T.** Data-driven test over the catalog. |
| RSD-SAS-05b | A channel finding shall cause at most the response L2, a platform finding at G2 the response L3 and a G3 proof the response L4. | **T.** Unit test of the response selector. |
| RSD-SAS-05c | Quarantine shall require a valid G3 proof. | **T, A.** Run-time check on every run and UPPAAL property P1 (invariant MD7). |
| RSD-SAS-05d | Repeated weak findings shall not raise their grade to G3. | **T.** One hundred repetitions of one G1 finding give no G3. |
| RSD-SAS-05e | Findings of different types or scopes shall not be combined to reach a grade. | **T.** One F1 and one F2 finding against one platform give no G2. |
| RSD-SAS-06 | @G Channel state machine (a–e). |  |
| RSD-SAS-06a | Each observer shall keep for each sensor channel of each other platform one of the states Normal, Flagged and Limited. | **T.** Unit test of the channel table. |
| RSD-SAS-06b | Channel transitions shall follow Table 4.11. | **T.** Data-driven test of each row and of each unlisted transition. |
| RSD-SAS-06c | A channel state shall change by at most one step per window. | **T.** A G2 finding against a Normal channel gives Flagged; Limited follows only at the next window with a valid G2. |
| RSD-SAS-06d | Each recovery step shall require three consecutive relevant Clean windows and no blocking condition. | **T.** Reference run: UAV-6's channel returns to Flagged at 06:50 and to Normal at 07:05 at the earliest. |
| RSD-SAS-06e | The channel and platform state machines shall be independent, so that a platform can be Trusted while one of its channels is Limited and a claim of that channel is Refuted. | **T.** Unit test and replay display of the three values together (invariant MD17). |
| RSD-SAS-07 | @G Platform state machine (a–f). |  |
| RSD-SAS-07a | Each observer shall keep for each other platform one of the states Trusted, Watch, Restricted, Probation and Quarantined. | **T.** Unit test of the platform table. |
| RSD-SAS-07b | Ordinary transitions shall follow Table 4.12, with at most one ordinary transition per window. | **T, A.** Data-driven test of each row; UPPAAL property P3. |
| RSD-SAS-07c | Only the transitions listed in Table 4.12 shall occur, the state remaining unchanged when no condition holds. | **T, A.** Data-driven negative tests; UPPAAL property P3. |
| RSD-SAS-07d | The transitions from Watch and from Probation to Restricted shall require a valid new L3 basis, built on a finding that caused no earlier transition. | **T.** Two findings in one window give Watch; Restricted follows only with a new finding in a later window. |
| RSD-SAS-07e | A Restricted platform whose restriction bases have all become invalid shall return to Watch, and that episode does not count as a valid episode. | **T.** All bases of an episode invalidated by taint of the accuser. |
| RSD-SAS-07f | A remaining valid restriction basis shall prevent release when another basis becomes invalid. | **T.** Two bases, one invalidated: the state stays Restricted. |
| RSD-SAS-08 | @G Recovery windows (a–f). |  |
| RSD-SAS-08a | A window shall be Adverse for a concern when it brings a new valid adverse finding of that concern. | **T.** Unit test. |
| RSD-SAS-08b | A window shall be Clean for an F1 concern when the channel's new reports agree with at least two independent roots and bring no new contradiction, and Clean for an F2 concern when the platform's new findings in the scope are verified as supported and none is verified as unsupported. | **T.** Unit tests on UAV-6 after 06:30 and on USV-4 in windows 105–112. |
| RSD-SAS-08c | Every other window shall be Inconclusive, so that a window without relevant traffic is never Clean. | **T.** A silent window is Inconclusive. |
| RSD-SAS-08d | An Adverse or Inconclusive window shall reset the count of consecutive Clean windows to zero. | **T.** The sequence Clean, Clean, Inconclusive, Clean leaves the count at 1. |
| RSD-SAS-08e | Data used only for recovery shall enter neither ordinary fusion nor ordinary security support, and re-reading earlier evidence produces no Clean window. | **T.** Re-examining a previous finding gives no new Clean window. |
| RSD-SAS-08f | No recovery step shall be taken while a blocking condition holds, a blocking condition being an examination of a finding in the same scope still pending as Inconclusive under RSD-SAS-03c or a valid basis of another concern that has not recovered. | **T.** Three Clean windows with one Inconclusive examination pending give no recovery step; the step follows at the first evaluation after the examination ends. |
| RSD-SAS-09 | @G Recovery durations and episodes (a–f). |  |
| RSD-SAS-09a | The first valid Restricted episode of a platform shall last at least 60 s and the second at least 120 s. | **T, A.** UPPAAL property P4; reference run: USV-4 enters Probation not before 09:15 and 12:00. |
| RSD-SAS-09b | The transition from Restricted to Probation shall require both the minimum duration and three consecutive Clean windows, counting Clean windows that fall within the minimum duration. | **T.** A second episode that starts at 10:00 enters Probation at 12:00 at the earliest. |
| RSD-SAS-09c | The transition from Probation to Trusted shall require three new consecutive Clean windows counted from the Probation entry. | **T.** With Probation at 12:00, Trusted follows at 12:15 at the earliest. |
| RSD-SAS-09d | After a third valid Restricted episode, the platform shall remain Restricted for the rest of the run, without normal recovery and without a quarantine on account of the episode count. | **T, A.** UPPAAL property P5; reference run: USV-4 stays Restricted from 12:45 to the end. |
| RSD-SAS-09e | Only episodes with a valid basis shall count, an episode whose bases have all become invalid being removed from the count while its executed events stay in the log. | **T.** Three episodes with all bases of one invalidated: the count is 2, and three entry events remain. |
| RSD-SAS-09f | A restriction basis shall stay active until it becomes invalid or the related recovery is complete, and a valid past episode is never deleted. | **T.** Removing one of two bases compared with removing both. |
| RSD-SAS-10 | @G Restriction scope (a–c). |  |
| RSD-SAS-10a | The platform restriction scope shall be FindingContribution, under which the platform's findings serve only recovery, together with GuestOrNewRole, under which no guest participation or new role is granted outside Trusted. | **T.** Unit test of the scope query. |
| RSD-SAS-10b | A channel L2 response shall be handled by the channel state machine and not as a platform scope. | **T.** Limiting a channel changes no platform scope. |
| RSD-SAS-10c | No restriction shall limit relaying or the carriage of independently verifiable records of a third party. | **T.** A Restricted platform forwards packets, and third-party records it carries are verified and admitted. |
| RSD-SAS-11 | @G Permissions (a–c). |  |
| RSD-SAS-11a | A receiver shall apply Table 4.13 according to its local state of the origin. | **T.** Data-driven test of every cell. |
| RSD-SAS-11b | Restricted and Probation shall grant the same permissions and differ only in the recovery stage. | **T.** The permission columns are equal; the recovery counters differ. |
| RSD-SAS-11c | Local safety, C0 telemetry and the verification of G3 proof material and third-party signed records shall not depend on the origin's state. | **T.** Data-driven test of the three rows for all five states. |
| RSD-SAS-12 | @G Decisive conditions (a–b). |  |
| RSD-SAS-12a | Besides the catalog rules, only a configured common-cause tag, the rule that loss of connectivity is no finding, the zero contribution of a Limited channel, late-record recomputation and the exclusion of invalid records shall change a security or claim decision. | **T.** Changing a common-cause tag changes the root count; changing an explanation text changes nothing. |
| RSD-SAS-12b | Other possible explanations shall be recorded as explanation text only, vetoing neither a G3 proof nor eligible observation support. | **T.** Unit test with a recorded alternative explanation and a G3 proof. |
| RSD-SAS-13 | @G Quarantine (a–e). |  |
| RSD-SAS-13a | A valid G3 proof shall quarantine its subject at the first Security and Apply stages after the proof's admission, without intermediate states. | **T.** UAV-11 is Quarantined in group C at 15:40, directly from Trusted. |
| RSD-SAS-13b | Quarantined shall be absorbing for the rest of the run, unchanged by later ordinary or Clean input. | **T, A.** UPPAAL property P2; a later Clean window leaves Quarantined. |
| RSD-SAS-13c | The ordinary records of a Quarantined platform shall be tainted under RSD-EVS-11 and contribute to no fusion, finding or new guest participation. | **T.** After 15:40, UAV-11's observations count in no claim of group C observers. |
| RSD-SAS-13d | The same proof evaluated twice shall cause one state change. | **T.** Two copies of the proof from two detectors give one transition. |
| RSD-SAS-13e | Quarantine shall cause no Return, no self-quarantine and no central revocation. | **T.** Reference run: UAV-11 continues its own plan and returns at plan end. |
| RSD-SAS-14 | @G Own mission and interaction (a–d). |  |
| RSD-SAS-14a | A platform's eligibility for its own tasks shall depend only on time, its tasks, its control flags and M-LSC. | **T.** USV-4's own task continues while USV-4 is Restricted in other agents' views. |
| RSD-SAS-14b | An interaction with another platform shall depend on the receiver's local permission view of that platform. | **T.** OPP-G2 is declined by USV-1 because USV-4 is Restricted in USV-1's view. |
| RSD-SAS-14c | A predefined task condition that cannot be met for a security reason shall be recorded with that reason. | **T.** The rejected guest task of OPP-G2 carries PermissionDeclined. |
| RSD-SAS-14d | No vote, central verdict or forced alignment of local views shall be used. | **S, T.** No such interface exists; two agents may hold different states of one platform. |
| RSD-SAS-15 | @G Identities without a platform state (a–b). |  |
| RSD-SAS-15a | No platform security state shall be assigned to an operator identity or to SUP-EP. | **T.** The platform tables of all agents contain only the 19 platforms. |
| RSD-SAS-15b | A record signed with an operator key whose content is forbidden for the Operator role shall be rejected with RoleMismatch, its signed material being kept in the audit log as G3 evidence. | **T.** An Observation signed by OP-1 is rejected with RoleMismatch, an audit entry holds the material, and no platform state changes. |

**Design rationale.**
- The finding catalog is closed so that no anomaly outside it can harden into a sanction, and every finding is re-derived by the receiver, so that a false accusation cannot propagate as a verdict. This is the distinction between evidence and judgment in accountability systems [24] and the reason why watchdog-style reputation must be cross-checked [30], [28].
- F2 makes a false accuser accountable on the same evidence it cites: an accusation that its own references do not support is itself a finding. Counting roots by target and by referenced record sets keeps one false accusation, repeated, from looking like independent support, which is the Sybil-like inflation that identity-based counting invites [27].
- Grades limit the response. Only an independently verifiable proof, which any receiver can check from the material alone, leads to quarantine; weaker findings restrict a channel or a scope for a bounded time [5, §3.6.1].
- Recovery needs positive evidence, minimum durations and a separate Probation stage, and a third valid episode ends normal recovery. A participant that alternates between correct and incorrect behavior therefore loses its permissions faster than it regains them, which is the defense against on-off attacks [31]; silence does not count as good behavior [29]. The minimum durations of 60 s and 120 s are policy values of the simulation, not detection thresholds.
- Exoneration and rehabilitation are kept apart: an invalidated basis releases a restriction without a penalty, while a valid past episode stays in the count [5, §3.6.2]. The channel and platform machines are independent, because a faulty sensor and a misbehaving platform are different problems [5, §3.6.4].
- The state machine is checked in UPPAAL against the properties of Table 5.3, with constants generated from the same policy file as the agents [17], [19], [18].

## 4.7 Mission execution and guest participation (MSN)

M-MIS executes a fixed plan: tasks, participants, waypoints and guest opportunities are defined before the run, and the run decides only whether and when each predefined activity proceeds [5, §3.7]. The requirements fix the plan record, the seven task statuses, the effect of HOLD and ABORT, the Return and its outcomes, and the guest participation flow from an operator's SUPPORT through the host's decision and the pairwise session to active participation and its end. Table 4.15 defines the task statuses and Table 4.16 the states of a guest request.

**Table 4.15. Task statuses.**

| Status | Meaning | Terminal |
|---|---|---|
| NotStarted | The earliest start time of the task has not been reached | No |
| Deferred | The start time has passed, but a temporary obstacle blocks the start: an active HOLD in scope, a predecessor that is not terminal, a refusal by M-LSC, or a missing permission or session of a guest task | No |
| Active | The task is being executed | No |
| Completed | The last waypoint has been reached and the final wait has ended no later than the deadline | Yes |
| TimedOut | The deadline passed before completion, or the mission ended with the task not terminal (reason MissionEnded) | Yes |
| Rejected | The task can no longer start or continue in this run; reason PermissionDeclined, PermissionWithdrawn, OpportunityClosed or SessionSetupFailed | Yes |
| Aborted | An applied ABORT covered the task before it was terminal | Yes |

**Table 4.16. States of a guest request, kept separately by the host and by the guest.**

| State | Meaning |
|---|---|
| Proposed | The SUPPORT has been applied, and the host's decision is awaited |
| Accepted | The host has granted permission, and participation has not started |
| Declined | The host refused because the guest is not Trusted in its view (reason PermissionDeclined) |
| Inapplicable | The host could not decide because the opportunity window had closed, an ABORT applied to the host or the host's mission had ended |
| Active | The guest participates in the host group's activity |
| Ended | The request or the participation ended; reason ParticipationCompleted, PermissionWithdrawn, OpportunityClosed, SessionSetupFailed, Aborted or MissionEnded |

**Table 4.17. Mission execution and guest participation requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-MSN-01 | @G Fixed mission plan (a–e). |  |
| RSD-MSN-01a | The mission plan shall define every task, participant, waypoint and opportunity before the run, with no task, participant or route generated during the run. | **S, T.** M-MIS has no task or route constructor reachable at run time; the plan digest and the counts of tasks (22) and participants are constant in the reference run. |
| RSD-MSN-01b | Each task shall have taskId, platformId, groupId, taskType, earliestStartMs, latestEndMs, prerequisiteTaskIds and an ordered list of waypoints with wait times. | **T.** Schema validation of the plan; a task without a field is rejected with MissingField. |
| RSD-MSN-01c | The prerequisite list of a platform's first task and of a guest task shall be empty, and that of every other task contains only the preceding task of the same platform. | **T.** A prerequisite on another platform's task is rejected with UnknownReference; the guest tasks of OPP-G1 and OPP-G2 have no prerequisite. |
| RSD-MSN-01d | A task shall start only when its predecessor is terminal, its earliest start has been reached, no active HOLD covers it and M-LSC accepts its first movement. | **T.** One unit test for each condition held false. |
| RSD-MSN-01e | A task delayed by a temporary obstacle shall keep its identifier and its deadline. | **T.** After an obstacle is removed, the same task proceeds with the same taskId and latestEndMs. |
| RSD-MSN-02 | @G Task statuses (a–i). |  |
| RSD-MSN-02a | Each task shall have one status of Table 4.15 at any time, changing only by the transitions of Table 3.1. | **T.** Data-driven test of every permitted and every forbidden transition. |
| RSD-MSN-02b | The statuses Completed, TimedOut, Rejected and Aborted shall be terminal and unchangeable. | **T.** No input changes a terminal status. |
| RSD-MSN-02c | A temporary obstacle shall be re-evaluated at every 5 s step without moving the deadline. | **T.** A Deferred task is re-evaluated every 5 s with the same latestEndMs. |
| RSD-MSN-02d | A task shall be Completed when its last waypoint is reached and its final wait has ended no later than latestEndMs, so that a completion exactly at the deadline is Completed and one 1 ms later is TimedOut. | **T.** Two unit tests at the deadline and 1 ms after it; one terminal event each. |
| RSD-MSN-02e | A new temporary obstacle during an Active task shall keep the task Active, with the blocked movement waiting at the last valid position. | **T.** A zone that becomes active during a movement keeps the task Active at its last position. |
| RSD-MSN-02f | A completion at the same logical instant as an applied ABORT or as the deadline shall be processed first. | **T.** A task completing at the instant of an ABORT is Completed. |
| RSD-MSN-02g | A task that is not terminal at mission end shall become TimedOut with the reason MissionEnded. | **T.** Unit test at 30:00. |
| RSD-MSN-02h | Every status change shall be recorded with taskId, previous status, new status, time and reason. | **T.** Reference run: every status change has all five fields. |
| RSD-MSN-02i | Rejected shall be used only when the task can no longer start or continue in the run, with one of the reasons PermissionDeclined, PermissionWithdrawn, OpportunityClosed and SessionSetupFailed. | **T.** Data-driven test of the four reasons; no other reason is accepted. |
| RSD-MSN-03 | @G HOLD (a–c). |  |
| RSD-MSN-03a | An active HOLD shall prevent the start of new tasks in its scope. | **T.** Reference run: UAV-8's second task is Deferred from 24:30 while the HOLD of DP1 is active. |
| RSD-MSN-03b | A HOLD shall not end an Active task. | **T.** Reference run: UAV-8's first task, Active when the HOLD is applied at 23:05, completes at 24:30. |
| RSD-MSN-03c | A HOLD shall change neither the simulation clock nor any security state. | **T.** Network events and evaluations continue during the HOLD, and no security state changes because of it. |
| RSD-MSN-04 | @G Return (a–f). |  |
| RSD-MSN-04a | A platform shall request a Return when its plan has ended or when an applied ABORT covers it. | **T.** Reference run: Returns at 28:30 for plan end and at 27:05 for USV-7's ABORT. |
| RSD-MSN-04b | The completion of one task, a connectivity class and a security state shall not trigger a Return by themselves. | **T, S.** Unit tests for the three cases. Static check: the Return trigger of M-MIS takes neither a connectivity class nor a security state as input (invariant MD4). |
| RSD-MSN-04c | The Return point of a platform shall be its start point. | **I.** The plan sets the Return point of every platform to its start point (Table 1.2). |
| RSD-MSN-04d | When both triggers occur in one step, one Return shall be requested. | **T.** Unit test with plan end and ABORT in one step: one request, one movement. |
| RSD-MSN-04e | A Return shall end as Returned when the platform reaches its Return point, as ReturnBlocked with the reason MissionEnded and the last refusal reason of M-LSC when no Return movement was accepted before mission end, and as ReturnIncomplete when an accepted Return movement had not finished by mission end. | **T.** Three short runs: arrival, continuous refusal and late acceptance. In the last 5 s no position changes. |
| RSD-MSN-04f | No movement shall be executed in the drain [30:00, 30:05). | **T.** Unit test with a movement still in progress at 30:00. |
| RSD-MSN-05 | @G Execution under local safety (a–e). |  |
| RSD-MSN-05a | Every movement, the Return included, shall be requested from M-LSC as an abstract execution request before it is executed. | **S, T.** The only path to the mobility model passes through the M-LSC decision. |
| RSD-MSN-05b | A refused movement shall not be executed, the platform waiting at its last valid position. | **T.** Reference run: USV-7 stays at (850, 350) from 27:05 to 28:00. |
| RSD-MSN-05c | A refused Return shall be requested again at every 5 s step until it is accepted or the mission ends. | **T.** Reference run: 11 refusals of USV-7's Return between 27:05 and 27:55. |
| RSD-MSN-05d | After acceptance, a movement shall start from the actual position and time, without a new route. | **T.** USV-7 leaves (850, 350) at 28:00 on the straight segment to (500, 50). |
| RSD-MSN-05e | A platform whose Return is refused shall keep the Return in progress instead of resuming an earlier task. | **T.** USV-7's aborted task stays Aborted during the refusals. |
| RSD-MSN-06 | @G Planned and executed movement (a–d). |  |
| RSD-MSN-06a | M-SIM shall execute movement with the ns-3 WaypointMobilityModel and linear interpolation between waypoints. | **I, T.** Inspection of the mobility set-up; a position sample at the middle of a segment lies on the segment. |
| RSD-MSN-06b | Only movement accepted by M-LSC shall be passed to the mobility model. | **T.** A refused segment adds no waypoint to the mobility model. |
| RSD-MSN-06c | UAVs shall move at 25 m/s at a height of 150 m, and USVs at 8 m/s at a model height of 0 m. | **I.** Inspection of the plan and of harness.json. |
| RSD-MSN-06d | The trajectory recorder shall record the executed position of every platform every second. | **T.** Reference run: 1806 samples per platform from 00:00 to 30:05. |
| RSD-MSN-07 | @G Guest decision by the host (a–d). |  |
| RSD-MSN-07a | The host of an opportunity shall decide on a guest request with its own local security view of the guest and its own mission eligibility. | **T.** Two hosts with different views of the same guest reach different decisions. |
| RSD-MSN-07b | The host shall accept only when the guest is Trusted in the host's view. | **T.** Reference run: OPP-G2 is declined by USV-1 because USV-4 is Restricted in its view. |
| RSD-MSN-07c | The guest shall not assess its own security state for the request. | **T.** The guest's request processing reads no self-assessment. |
| RSD-MSN-07d | No group leader, vote or participation of the whole group shall be required. | **S, T.** No such record type exists, and a decision involves only host and guest. |
| RSD-MSN-08 | @G Opening of a guest request (a–f). |  |
| RSD-MSN-08a | A guest request shall be opened only by a valid and applicable SUPPORT, never automatically. | **T.** Without a SUPPORT, no request exists for OPP-G1 and OPP-G2. |
| RSD-MSN-08b | A SUPPORT shall carry only the OpportunityId, the host, guest, target group, opportunity window, meeting point and maximum participation time being read from the pre-mission opportunity record. | **T.** The command schema of SUPPORT has no other parameter. |
| RSD-MSN-08c | The requestId of a guest request shall be the CommandId of its SUPPORT. | **T.** Unit test. |
| RSD-MSN-08d | A SUPPORT shall be delivered to the host and the guest of its opportunity, each of which applies it under RSD-HTL-04. | **T.** Reference run: the SUPPORT of DP2 is APPLIED by UAV-9 and UAV-3 at 24:05. |
| RSD-MSN-08e | Applying a SUPPORT shall open the guest request of its opportunity without creating a task, route or participant. | **T.** The counts of tasks (22), routes and participants are equal before and after the SUPPORT of DP2 is applied. |
| RSD-MSN-08f | Each guest opportunity shall define in the pre-mission plan one guest task for its guest, limited by the opportunity window and leading to the meeting point. | **I.** Inspection of scenario.json: OPP-G1 and OPP-G2 each define one guest task. |
| RSD-MSN-09 | @G Guest request records (a–e). |  |
| RSD-MSN-09a | Host and guest shall each keep a record of the request with the states of Table 4.16 and the fields requestId, opportunityId, participantId, targetGroup, validity, outcome and reason. | **T.** Unit test of both records. |
| RSD-MSN-09b | The host shall publish its decision and any later end of its permission as a Support/Authorization record in its next window bundle. | **T.** UAV-9's Accepted record of OPP-G1 is in its bundle of window 289. |
| RSD-MSN-09c | The guest shall process a verified Support/Authorization record of the host at its first evaluation under RSD-EVS-02. | **T.** The guest does not act on the record before the evaluation that includes it. |
| RSD-MSN-09d | Different states of the host's record and the guest's record at the same time shall not be treated as an error. | **T.** Accepted at the host and Proposed at the guest coexist for at least one step. |
| RSD-MSN-09e | The guest shall notify the host with an acknowledged C1 ParticipationNotice in their session when its participation becomes Active and when it ends, the host's record becoming Active and Ended on that notice. | **T.** Reference run: UAV-9's record of OPP-G1 becomes Active and Ended only after UAV-3's two notices are delivered. |
| RSD-MSN-10 | @G Start of participation (a–e). |  |
| RSD-MSN-10a | Participation shall become Active only at an Apply stage at which the guest holds a verified Accepted record, a session with the host exists, its own mission permits the guest task, no active HOLD covers the guest and M-LSC accepts the movement to the meeting point. | **T.** Accepted without a session stays Deferred; session without M-LSC acceptance stays Deferred; with all conditions one Active. |
| RSD-MSN-10b | After processing the Accepted record, the guest shall set up the pairwise session with the host using C1 messages. | **T.** Reference run: the session set-up of OPP-G1 starts after the guest has processed UAV-9's record. |
| RSD-MSN-10c | A failed session set-up shall be retried at later Apply stages while the permission and the opportunity are valid, with at most three set-up attempts per request. | **T.** Unit test with the host unreachable: three attempts, no fourth. |
| RSD-MSN-10d | After the third failed set-up attempt, the request shall end with the reason SessionSetupFailed. | **T.** Same unit test: Ended (SessionSetupFailed) and the guest task Rejected (SessionSetupFailed). |
| RSD-MSN-10e | A failed session set-up shall cause no finding, no quarantine, no Return and no selection of another platform. | **T.** Same unit test: no such event. |
| RSD-MSN-11 | @G End of participation and of pending requests (a–j). |  |
| RSD-MSN-11a | Active participation shall end at the first of: the maximum participation time after its start, the end of the opportunity window, the processing of the host's withdrawal, an applied ABORT for the host or the guest, and mission end. | **T.** One unit test for each end condition. |
| RSD-MSN-11b | A pending request, Accepted but not Active, shall end at the first of: the end of the opportunity window, the withdrawal of the host's permission, an applied ABORT for the host or the guest, the third failed session set-up and mission end. | **T.** One unit test for each end condition. |
| RSD-MSN-11c | The host shall withdraw its permission, and announce the withdrawal with a Support/Authorization record, at its first Apply stage after the guest has left Trusted in the host's view. | **T.** Unit test with the guest moved to Watch during participation. |
| RSD-MSN-11d | When the host's records become tainted, the guest shall treat its permission as withdrawn at its next Apply stage. | **T.** Unit test with a G3 proof against the host during participation. |
| RSD-MSN-11e | Participation shall not continue beyond the end computed at its activation, even if a withdrawal notice is lost. | **T.** Unit test with the withdrawal record withheld. |
| RSD-MSN-11f | Participation shall not change the guest's identity, home group, security history or backlog. | **T.** The four values are equal before and after OPP-G1 (invariant MD15). |
| RSD-MSN-11g | The end of a participation shall create no Return and no new task, the guest then moving back to the current waypoint of its own active task. | **T.** Reference run: UAV-3 moves back to (40, 1000) after OPP-G1 and returns home only at 28:30. |
| RSD-MSN-11h | Regaining Trusted shall not reopen an ended participation. | **T.** Unit test: Trusted lost and regained; the ended record stays Ended. |
| RSD-MSN-11i | When an Active participation ends, the guest task shall become Completed after ParticipationCompleted or OpportunityClosed, Rejected after PermissionWithdrawn, Aborted after Aborted and TimedOut after MissionEnded. | **T.** One unit test for each end reason; reference run: UAV-3's guest task of OPP-G1 ends Completed. |
| RSD-MSN-11j | A guest task that is not Active when its request ends or its opportunity window closes shall become Rejected with PermissionDeclined, PermissionWithdrawn or SessionSetupFailed when its request ended for that reason, and with OpportunityClosed otherwise. | **T.** Reference run: USV-4's guest task of OPP-G2 becomes Rejected with PermissionDeclined at the first evaluation that includes USV-1's decline, not before 27:15; a guest task without a SUPPORT becomes Rejected with OpportunityClosed at the end of its window. |
| RSD-MSN-12 | @G One request, one effect (a–f). |  |
| RSD-MSN-12a | A repeated SUPPORT with the same CommandId shall return the earlier result and have no new effect. | **T.** Unit test: one participation for two deliveries. |
| RSD-MSN-12b | A SUPPORT with a new CommandId shall be evaluated anew only when no request of the opportunity is pending or Active and the opportunity is still open. | **T.** After a Declined request, a new SUPPORT in the open window opens a new request. |
| RSD-MSN-12c | A SUPPORT received while a request of the same opportunity is pending or Active shall be VOID. | **T.** Unit test during an Active participation. |
| RSD-MSN-12d | A completed participation, a closed opportunity and an applied ABORT shall not be reopened by a SUPPORT. | **T.** One unit test for each case. |
| RSD-MSN-12e | A declined request shall not lead to the selection of another platform. | **T.** Reference run: after OPP-G2 is declined, no other guest is proposed. |
| RSD-MSN-12f | A permission that arrives late for an earlier request shall not change a newer request. | **T.** Unit test with an Accepted record of an ended request delivered late. |
| RSD-MSN-13 | @G ABORT (a–c). |  |
| RSD-MSN-13a | An applied ABORT shall make every non-terminal task in its scope Aborted, except a task that completes at the same instant. | **T.** Reference run: USV-7's waiting task is Aborted at 27:05. |
| RSD-MSN-13b | An applied ABORT shall start a Return under RSD-MSN-04. | **T.** USV-7 requests its Return at 27:05. |
| RSD-MSN-13c | An applied ABORT shall be terminal for its scope, irreversible by RESUME or any later command. | **T.** A RESUME after an ABORT is VOID and restarts no task. |

**Design rationale.**
- The plan is fixed so that a difference between two runs can be traced to a local decision or a delivery time and not to a planner [5, §3.7.1]. Dynamic task allocation is a separate research problem and is excluded (Section 6.5).
- Seven task statuses separate a temporary obstacle from a final outcome. A deadline that does not move and a five-second re-evaluation make the outcome of every task a deterministic function of its inputs, and a task completing exactly at its deadline is Completed so that equal inputs never give different terminal statuses.
- HOLD blocks only new starts. An operator can stop the next step of a plan without cutting short an activity that is already running, which keeps the human decision bounded and predictable [44].
- A Return is triggered only by the end of the plan or by an applied ABORT. Loss of connectivity or a security state of the platform does not send it home, because neither is a mission decision [5, §3.7.1]; the Return is also subject to M-LSC, so local safety bounds even an operator's ABORT.
- Guest participation is decided by the host with its own local view, since only the host bears the consequence of admitting the guest [5, §3.7.2]. Permission, session and activity are separate steps, so a permission that never turns into participation is visible as such. Every end condition is local and bounded by the end computed at activation, which keeps two agents with different knowledge from extending a participation indefinitely.

## 4.8 Human-on-the-Loop supervision and simplified SATCOM (HTL)

Human supervision is modeled as a recorded human session: operators read the information delivered to the supervision endpoint and issue one of four commands, which the platforms verify and apply under their own rules [5, §3.8]. The operators stay on the loop rather than in it; they can stop, resume, end or request predefined activities, but they cannot set a security state, override local safety or change a host's decision [44]. Supervision traffic uses one abstract SATCOM channel with one endpoint, SUP-EP, and 19 pairwise sessions. Table 4.18 lists the commands and Table 4.19 the result layers recorded for every command.

**Table 4.18. Operator commands.**

| Command | Effect | Operator signatures | Scope | Validity |
|---|---|---|---|---|
| HOLD | Blocks new task starts in its scope | Two | PLATFORM, GROUP or MISSION | Default 600 s, at most 1800 s |
| RESUME | Removes the HOLD it references | Two | PLATFORM, GROUP or MISSION | 120 s |
| ABORT | Ends the tasks in its scope and starts their Return | Two | PLATFORM, GROUP or MISSION | Until mission end |
| SUPPORT | Opens a guest request for one predefined opportunity | One | Host and guest of the opportunity | 120 s |

**Table 4.19. Result layers of a command, recorded per recipient.**

| Layer | Recorded by | Values |
|---|---|---|
| Delivery | M-DEL of the sender | Queued, Submitted, Deferred, Delivered, Expired, Rejected, or Failed with CapacityExceeded or RetryExhausted |
| Acceptance | M-CRY and M-EVS of the recipient | Admitted, Duplicate, or Rejected with a RejectReason; Expired for a verified command received after its validity |
| Application | M-MIS of the recipient | APPLIED, VOID or REJECTED, with a reason |

**Table 4.20. Human-on-the-Loop and SATCOM requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-HTL-01 | @G Command vocabulary (a–c). |  |
| RSD-HTL-01a | The operator command vocabulary shall consist of exactly HOLD, RESUME, ABORT and SUPPORT. | **S, T.** The command parser, the console menu and the test generator list the same four commands. |
| RSD-HTL-01b | Each command shall carry CommandId, commandType, scope, issue time, expiry, parameters and the identities and signatures of its operators. | **T.** Schema validation of the four command types. |
| RSD-HTL-01c | A CommandId shall be unique within the run. | **T.** The console rejects a duplicate identifier; DP4 produces two different CommandIds. |
| RSD-HTL-02 | @G Scope (a–d). |  |
| RSD-HTL-02a | The scope of a command shall be PLATFORM, GROUP or MISSION for HOLD, RESUME and ABORT, and the host and guest of one predefined opportunity for SUPPORT. | **T.** One unit test per scope. |
| RSD-HTL-02b | A scope shall be expanded from the pre-mission roster into an ordered list of recipients, without forming any group during the run. | **T.** GROUP B expands to UAV-5, UAV-6, UAV-7, UAV-8, USV-3, USV-4 and USV-5. |
| RSD-HTL-02c | Results shall be recorded for each pair of CommandId and recipient. | **T.** Reference run: the HOLD of DP1 has seven result rows; a missing result shows six results and one unknown. |
| RSD-HTL-02d | A scope shall not override security permissions or M-LSC. | **T.** A MISSION-scoped command applies to each recipient only within its own permissions. |
| RSD-HTL-03 | @G Validity (a–f). |  |
| RSD-HTL-03a | Validity shall be computed from the command's logical issue time, unaffected by transmission delay. | **T.** A command delayed in the SATCOM queue keeps its original expiry. |
| RSD-HTL-03b | A command shall be applicable only when issue time ≤ apply time < expiry, and never after mission end. | **T.** Apply times equal to the issue time and to the expiry. |
| RSD-HTL-03c | HOLD shall have a default validity of 600 s and at most 1800 s, RESUME and SUPPORT a validity of 120 s, and ABORT a validity until mission end. | **I, T.** Inspection of the command constructor; a HOLD of 1801 s is rejected by the console. |
| RSD-HTL-03d | A HOLD applied late shall act only for its remaining validity. | **T.** A 600 s HOLD applied 590 s after issue acts for at most 10 s. |
| RSD-HTL-03e | An expired HOLD shall lose its effect. | **T.** A deferred task starts at the first step after the HOLD's expiry. |
| RSD-HTL-03f | A verified command received after its expiry shall be recorded with the acceptance result Expired and the application result VOID. | **T.** Unit test with a SUPPORT received 121 s after issue. |
| RSD-HTL-04 | @G Application time (a–d). |  |
| RSD-HTL-04a | A command received and verified strictly before a step boundary shall be applied at the Apply stage of that step, and a command received exactly at the boundary at the next step. | **T.** A command received at 27:04.999 is applied at 27:05; one received at 27:05.000 at 27:10. |
| RSD-HTL-04b | Received commands shall be frozen in a command snapshot of the step, separate from the evidence snapshot. | **T.** The command snapshot and the evidence snapshot have separate identities. |
| RSD-HTL-04c | Validity, scope and current eligibility shall be checked again at the Apply stage. | **T.** A command that expires between receipt and Apply is VOID. |
| RSD-HTL-04d | A command shall take effect only at an Apply stage and become visible to other agents only with the publication of its step. | **T.** No command effect appears between steps. |
| RSD-HTL-05 | @G Order within an Apply stage (a–c). |  |
| RSD-HTL-05a | At the Apply stage, an agent shall first remove expired commands and HOLDs, then apply commands in the type order ABORT, HOLD, RESUME, SUPPORT, and then evaluate mission eligibility and M-LSC. | **T.** ABORT and RESUME, HOLD and RESUME, two HOLDs, and ABORT and SUPPORT in one step. |
| RSD-HTL-05b | Commands of one type shall be applied in ascending issue time and then ascending CommandId. | **T.** Two HOLDs with equal issue time. |
| RSD-HTL-05c | When a RESUME and the expiry of the HOLD it references fall on the same step, the expiry shall be processed first, which makes the RESUME VOID. | **T.** Unit test at the expiry instant. |
| RSD-HTL-06 | @G Concurrent control records (a–d). |  |
| RSD-HTL-06a | Each active HOLD shall be kept as a separate record with its CommandId, scope and expiry. | **T.** A PLATFORM and a GROUP HOLD coexist as two records. |
| RSD-HTL-06b | A new task start shall be blocked while at least one active HOLD covers it. | **T.** Removing the PLATFORM HOLD alone keeps the start blocked until the GROUP HOLD ends. |
| RSD-HTL-06c | A RESUME shall remove only the HOLD it references. | **T.** Same unit test. |
| RSD-HTL-06d | An applied ABORT shall be terminal, no later command reopening the tasks it ended. | **T.** A RESUME after an ABORT is VOID. |
| RSD-HTL-07 | @G RESUME eligibility (a–d). |  |
| RSD-HTL-07a | A RESUME shall be APPLIED only when it carries two valid operator signatures, is valid, covers the recipient, references a HOLD that is active at the recipient and the recipient's mission is not terminal. | **T.** One negative unit test for each condition. |
| RSD-HTL-07b | The security state of the recipient shall not prevent the removal of a HOLD. | **T.** A RESUME is APPLIED at a recipient that is Restricted in other agents' views. |
| RSD-HTL-07c | A RESUME shall neither lift a security restriction nor start a task by itself, the start remaining subject to mission eligibility and M-LSC. | **T.** A RESUME applied while M-LSC refuses the start leaves the task Deferred. |
| RSD-HTL-07d | A RESUME that references no HOLD active at the recipient shall be VOID. | **T.** Unit test. |
| RSD-HTL-08 | @G Result layers (a–f). |  |
| RSD-HTL-08a | The delivery, acceptance and application results of a command shall be recorded separately as in Table 4.19. | **T.** Reference run: every command result row has the three layers. |
| RSD-HTL-08b | APPLIED shall mean that the command took effect, VOID that it was verified but not applicable, and REJECTED that its signatures or authority failed. | **T.** A failed authority, an expired valid command and an applicable command give REJECTED, VOID and APPLIED. |
| RSD-HTL-08c | An expiry, RetryExhausted or CapacityExceeded at the sender shall not create a VOID at a recipient. | **T.** Unit test: a command never delivered has no application result at the recipient. |
| RSD-HTL-08d | An expiry between acceptance and the Apply stage shall give VOID without changing the acceptance result. | **T.** Unit test. |
| RSD-HTL-08e | For a verified CommandId and recipient, a repeated command shall return the earlier result, so that a VOID command is never applied later. | **T.** Unit test with a repeated delivery. |
| RSD-HTL-08f | A command shall never change a security state, the roster, a key, the policy or a threshold. | **S, T.** Command handling has no interface to M-SEC or M-CRY (invariant MD18). |
| RSD-HTL-09 | @G Receipts (a–d). |  |
| RSD-HTL-09a | Each recipient shall send SUP-EP a Receipt with CommandId, recipient, result, reason and time, protected by HMAC-SHA-384. | **T.** Reference run: one Receipt per command and recipient. |
| RSD-HTL-09b | A delivery acknowledgment shall not be treated as a Receipt. | **T.** A delivered command without a Receipt is shown as delivered, not as applied. |
| RSD-HTL-09c | Receipts shall be kept in the audit history until mission end, separately from the transmission queue. | **T.** The audit history holds every Receipt after the queue is empty. |
| RSD-HTL-09d | When no Receipt arrives, the console shall take the result from a later delivered Summary that reports it, or else show the result as unknown. | **T.** Two cases: Receipt lost and Summary delivered; both lost. |
| RSD-HTL-10 | @G Supervision Summaries (a–f). |  |
| RSD-HTL-10a | Each platform shall produce a Supervision Summary at every Apply stage whose time is a multiple of 30 s, from 00:30 to 30:00. | **T.** Reference run: 60 Summaries per platform. |
| RSD-HTL-10b | A Summary shall contain platformId, home group, time, the platform's local security assessments of the other platforms with short reasons, its task statuses, its connectivity class, its command results and its guest participation. | **T.** Schema validation of the reference-run Summaries. |
| RSD-HTL-10c | A Summary shall contain no raw evidence, no log-likelihood history and no ground truth. | **S, T.** The Summary schema has no such field. |
| RSD-HTL-10d | A Summary shall be sent only as a C2 message in the platform's SUP-EP session, protected by AES-256-GCM, without an ML-DSA signature and never in a window bundle. | **T.** Packet trace and bundle contents of the reference run. |
| RSD-HTL-10e | A Summary shall expire 30 s after its creation. | **T.** A Summary delayed by more than 30 s is not delivered. |
| RSD-HTL-10f | A Summary shall serve neither as a security verdict nor, through its authentication, as proof of its correctness. | **I.** No consumer of Summaries other than the console exists. |
| RSD-HTL-11 | @G Recorded human session and console (a–k). |  |
| RSD-HTL-11a | The commands of the reference run shall be the commands of the session card, entered at the decision points by scripted console input that the trace and the manifest mark as scripted, with an empty session label. | **I, T.** The trace and the manifest of the reference run carry the mark scripted, and the RunId is computed with an empty session label. |
| RSD-HTL-11b | At a decision point, which lies at a multiple of 5 s, the logical clock shall wait after the Apply stage and its publication until the operators have finished their input. | **T.** Simulated time does not advance while the console waits. |
| RSD-HTL-11c | The console shall show only information delivered to SUP-EP, with its source and age. | **T.** A delayed Summary is shown with its creation time and age. |
| RSD-HTL-11d | A newer Summary shall replace the displayed state of its platform, which an older Summary never replaces. | **T.** Two Summaries delivered in reverse order. |
| RSD-HTL-11e | The issue time of a command shall be the logical time of its decision point. | **T.** The HOLD of DP1 has the issue time 23:00.000. |
| RSD-HTL-11f | operator_trace.jsonl shall record, for each decision, the decision id, createdMs, sequence number, the Summaries shown with their ages, the choice, the operators and the signed command bytes. | **T.** Schema validation of the trace. |
| RSD-HTL-11g | A replay of a session shall read the commands from operator_trace.jsonl without signing them again and pass them to normal verification. | **T.** The replay gives the same command bytes and results. |
| RSD-HTL-11h | The console shall record an empty choice and an authority rejection in the trace, ask again after a syntax error without recording it, and end the run as Failed at an unexpected end of input. | **T.** One unit test for each case. |
| RSD-HTL-11i | A scripted command fixture shall not be reported as a human decision. | **I.** Reports and the manifest mark scripted fixtures as such. |
| RSD-HTL-11j | The commands of the human session of gate G6 shall come from operators who enter their decisions on a text console in the simulation process, the session and its replay forming a run separate from the reference run. | **I, T.** The session record identifies the operators and the decision points, and its session label differs from that of the reference run. |
| RSD-HTL-11k | At each decision point, the console shall offer only the command of the session card and the choice of no command. | **T.** Unit test: another command entered at a decision point is refused and the operators are asked again; oracle.json holds the predicates of both branches of every point. |
| RSD-HTL-12 | @G Simplified SATCOM (a–g). |  |
| RSD-HTL-12a | Supervision traffic shall be carried only by one abstract SATCOM channel between the logical endpoint SUP-EP and each platform. | **I, T.** Packet trace: every C2 message uses a SATCOM link. |
| RSD-HTL-12b | SUP-EP shall have 19 virtual links, one per platform, each with a one-way delay of 270 ms and a rate of 2 Mb/s. | **I, T.** Inspection of harness.json; a single message's delivery delay is 270 ms plus its serialization time. |
| RSD-HTL-12c | Evidence and all other platform-to-platform traffic shall use only the Wi-Fi network. | **T.** No C3 or C1 packet on a SATCOM link. |
| RSD-HTL-12d | Türksat 5B shall be used only as a conceptual label in the viewer, with no orbital, antenna or radio model. | **I.** Inspection of the viewer assets and the simulation set-up. |
| RSD-HTL-12e | SUP-EP shall be a run-local logical identity that is neither a platform nor a security authority. | **S, T.** SUP-EP has no agent, no platform state and no write path to any agent state. |
| RSD-HTL-12f | Operator signing authority and the authority of the transport session shall be separate. | **S.** SUP-EP's session keys cannot sign a command. |
| RSD-HTL-12g | There shall be no gateway platform and no second supervision endpoint. | **I.** The roster has no gateway role, and the manifest lists one endpoint. |
| RSD-HTL-13 | @G Planned SATCOM outage (a–c). |  |
| RSD-HTL-13a | The SATCOM channel shall have the states Available and Unavailable, with deterministic changes defined in harness.json. | **I.** Inspection of harness.json. |
| RSD-HTL-13b | In the reference run, all 19 links shall be Unavailable in [25:02.5, 26:02.5). | **M.** The log shows the two changes at 25:02.5 and 26:02.5. |
| RSD-HTL-13c | An outage shall cause no security transition and no Return, local evaluation continuing during it. | **T, M.** The number of evaluation steps during the outage equals that of any other minute. |
| RSD-HTL-14 | @G Deferred supervision traffic (a–e). |  |
| RSD-HTL-14a | Each platform shall keep a deferred-sending queue of 2 MiB for its SATCOM link, and SUP-EP one queue of 2 MiB shared by its 19 links. | **T.** Unit tests of both limits. |
| RSD-HTL-14b | SATCOM messages shall follow the send limits of RSD-COM-06, with no counted send while the link is Unavailable. | **T.** The RESUME of DP3 is first sent at 26:02.5 and counted as its first send. |
| RSD-HTL-14c | In a queue, only a Summary not yet sent shall be replaced by a newer Summary of the same platform, and never a command, Receipt or evidence. | **T.** During the outage, each platform's queue holds at most one Summary. |
| RSD-HTL-14d | Only messages that are still valid shall be sent, a delay in the queue never extending a command's validity. | **T.** A command that expires in the queue is not sent. |
| RSD-HTL-14e | The audit history of commands and Receipts shall be kept separately from the queues until mission end. | **T.** Removing a message from a queue leaves its audit entry. |
| RSD-HTL-15 | @G Limits of operator authority (a–c). |  |
| RSD-HTL-15a | No operator command shall override a refusal of M-LSC. | **T.** An ABORT does not move USV-7 into Z1 while Z1 is active. |
| RSD-HTL-15b | No operator command shall override a host's local guest decision. | **T.** A second SUPPORT does not change USV-1's decision on USV-4. |
| RSD-HTL-15c | No operator command shall write a security state or an evidence record. | **S.** No command handler has an interface to M-SEC or M-EVS writes. |

**Design rationale.**
- The commands, their signatures and their validity follow the HOTL design of the DSD [5, §3.8.3]. Two operators sign the commands that stop or end activity, one signs a request for a predefined activity, and no command reaches security state; a human operator can thus be wrong or impersonated without taking over the collective.
- Commands are applied at the first Apply stage after receipt. They do not wait the extra step that evidence waits, because they are not combined with other agents' records, while the fixed Apply order ABORT, HOLD, RESUME, SUPPORT makes concurrent commands deterministic.
- Three result layers keep a delivery problem from being read as a refusal and a refusal from being read as an application. A Receipt and a later Summary are two independent ways for the operator to learn the result; if neither arrives, the console says that it does not know.
- SATCOM is one abstract channel with one endpoint and fixed link properties. The planned outage tests the queue and validity rules, and the separation of supervision from evidence traffic keeps local evaluation independent of the supervision link [5, §3.8.4]. No satellite, orbit or antenna is modeled (Section 6.4).
- The recorded human session makes the human decision a reproducible input: the trace holds the signed bytes, so a replay verifies the same commands without asking the operators again [5, §3.8.2].

## 4.9 Local safety (LSC)

M-LSC is the last check before a movement is executed. It evaluates an abstract execution request against the area, the land square and the timed restricted zones of the scenario, and it is independent of evidence and security [5, §3.9]. Keeping this check small and separate follows the principle that a simple, verifiable component should guard a complex one [43]. M-LSC is not a flight controller and makes no collision-avoidance claim.

**Table 4.21. Local safety requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-LSC-01 | @G Execution requests (a–d). |  |
| RSD-LSC-01a | An execution request shall contain requestId, the platform, the start and end positions of one straight movement segment in local meters and its start and end times. | **T.** Schema validation of the request type. |
| RSD-LSC-01b | M-LSC shall check the whole segment, not only its end points, against the area, the land square for USVs and the timed restricted zones. | **T.** A USV segment whose end points are at sea and whose middle crosses the land square is refused. |
| RSD-LSC-01c | M-LSC shall accept a request or refuse it with exactly one reason, the first that applies in the order Malformed, OutsideArea, OnLand, RestrictedZone. | **T.** Four inputs with one failing condition each give the four reasons; a USV request that is both outside the area and inside an active zone is refused as OutsideArea. |
| RSD-LSC-01d | A request with a missing, non-finite or inconsistent value shall be refused as Malformed. | **T.** A request whose end time precedes its start time is Malformed. |
| RSD-LSC-02 | @G Geometry and zones (a–d). |  |
| RSD-LSC-02a | A position shall be inside the area when 0 ≤ x ≤ 1000 m and 0 ≤ y ≤ 1000 m. | **T.** Positions on the boundary are inside; a position at x = 1000.001 m is outside. |
| RSD-LSC-02b | A USV segment that touches the land square [400, 600] × [400, 600] m shall be refused as OnLand. | **T.** A segment that touches a corner of the square is refused. |
| RSD-LSC-02c | A segment shall be refused as RestrictedZone when it intersects an active zone and its movement interval, which includes the start and the arrival time, overlaps the zone's active interval [start, end). | **T.** The Return of USV-7 is refused when requested at 27:05 and accepted at 28:00, when Z1 is no longer active; a movement that arrives in a zone exactly when the zone becomes active is refused. |
| RSD-LSC-02d | Zone Z1 of the reference scenario shall be the square [600, 750] × [100, 250] m, active in [26:30, 28:00). | **I.** Inspection of scenario.json. |
| RSD-LSC-03 | @G Independence of local safety (a–d). |  |
| RSD-LSC-03a | M-LSC shall have no interface to evidence, observations or security states. | **S.** Include scan and link graph of the M-LSC target (invariant MD19). |
| RSD-LSC-03b | M-LSC shall be active in every security state of its platform. | **T.** Requests are evaluated for a platform that is Quarantined in other agents' views (invariant MD10). |
| RSD-LSC-03c | No operator command or other authority shall bypass M-LSC. | **S, T.** The mobility model has no input other than accepted requests. |
| RSD-LSC-03d | A refusal shall be an ordinary recorded result and not a run failure. | **T.** A run with refusals completes normally. |
| RSD-LSC-04 | @G Safety decisions (a–b). |  |
| RSD-LSC-04a | Each decision of M-LSC shall be recorded as an immutable SafetyDecision with requestId, time, result and reason. | **T.** Reference run: 11 refusals and one acceptance for USV-7's Return, each with its record. |
| RSD-LSC-04b | The executed trajectory, not the planned route, shall be recorded and replayed. | **T.** USV-7's replayed track stays at (850, 350) until 28:00. |

**Design rationale.**
- The closed list of refusal reasons explains every refused movement in the log and in the viewer, and checking the whole segment prevents a movement from passing through a forbidden region between two permitted end points.
- The zone rule combines space and time: Z1 is fixed in space and active only for an interval, so the first accepted Return of USV-7 shows that the decision followed the zone's schedule and not a new route. The geometry of the example is computed in Section 3.11.
- Security and local safety are independent. A platform that other agents distrust still receives local safety, and no security decision can command motion; the same separation appears in safety architectures where a simple monitor bounds a complex controller [43].

## 4.10 Simulation harness and reference experiment (EXP)

M-SIM owns the scenario, the scheduling of inputs, the network and mobility models, the test fixtures and the instrumentation; the oracle and the evaluator stand outside it and outside the agents [5, §3.10]. The requirements of this section define the seven experiment types, the reference run and its acceptance conditions, the input files and their separation, the reproducibility rules and the verdicts. Expected results are registered before a run and never reach an agent, so that the agents compute their decisions without an answer key [5, §1.5].

**Table 4.22. Simulation harness and reference experiment requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-EXP-01 | @G Experiment types (a–c). |  |
| RSD-EXP-01a | The harness shall support the experiment types S1 false synthetic observation from one root or a common root, S2 unsupported accusation, S3 equivocating signed bundle, S4 forbidden signed type, S5 canonically malformed signed record, S6 on-off behavior and S7 delivery interruption. | **I.** Inspection of the fixture catalog of harness.json (Table 3.6). |
| RSD-EXP-01b | Each experiment type shall be evaluated through its finding type: S1 through F1, S2 through F2, S3, S4 and S5 through F3, S6 through F2 with recovery, and S7 through delivery and connectivity records only. | **I, T.** The evaluator maps each fixture to its finding type; a run that changes only the link conditions differs only in delivery and connectivity records. |
| RSD-EXP-01c | No agent shall receive the experiment type or the expected outcome of an input. | **S, T.** The agent-facing schemas contain no such field. |
| RSD-EXP-02 | @G Representation of the experiment types (a–e). |  |
| RSD-EXP-02a | S1 shall be represented in observations.jsonl. | **I.** Inspection of the observation recipe. |
| RSD-EXP-02b | S2 and S6 shall be represented by scripted findings in harness.json, which the experiment driver passes to M-SEC of the subject's agent through interface I32 and which the agent publishes as its own Finding records with its own key. | **I, T.** The scripted findings of USV-4 appear in USV-4's bundles signed with USV-4's key. |
| RSD-EXP-02c | S3, S4 and S5 shall be represented by the test signer and the test endpoint of M-SIM. | **I, T.** The S3 to S5 material is produced only by the test signer. |
| RSD-EXP-02d | S7 shall be represented in the ns-3 link model. | **I.** The S7 interval is a change of the loss matrix in harness.json. |
| RSD-EXP-02e | The normal agent build shall depend on neither the experiment driver, the test signer nor the test endpoint, and no agent signing permission is extended for them. | **S.** Link graph of the agent targets; the role table of Table 4.4 is unchanged. |
| RSD-EXP-03 | @G Reference run (a–d). |  |
| RSD-EXP-03a | The reference run shall cover 30 minutes of logical time and the 5 s drain, in the time blocks of Table 3.3. | **I, M.** The run log starts at 0 ms and ends at 1 805 000 ms. |
| RSD-EXP-03b | The time blocks shall be a test design, with no state outcome written into any agent input. | **S, I.** Inspection of the agent-facing files: no state field. |
| RSD-EXP-03c | Network and SATCOM changes shall be scheduled 2.5 s away from window boundaries, observation times, decision points and zone limits keeping their stated times. | **I.** Inspection of harness.json and scenario.json against Tables 3.4, 3.10 and 3.11. |
| RSD-EXP-03d | The reference run shall use the roster, area, plan and opportunities of Section 1.4 and Section 3.11. | **I.** Inspection of scenario.json. |
| RSD-EXP-04 | @G Acceptance conditions of the reference run (a–g). |  |
| RSD-EXP-04a | S1 shall produce F1 findings against UAV-6's EO channel on at least two different claims with independent roots, K3 being Refuted with four independent negative roots against one positive root under the modality conditions. | **M.** Event log of the reference run checked by the oracle predicates of S1. |
| RSD-EXP-04b | UAV-6's channel shall return to Normal through Flagged, each step after three consecutive Clean windows. | **M.** In the observers of group B, Flagged at 06:50 and Normal at 07:05 at the earliest. |
| RSD-EXP-04c | S6 shall produce three valid Restricted episodes of USV-4, of which the first two last at least 60 s and 120 s and end through Probation and Trusted after three and three Clean windows, and the third has no normal recovery until the end of the run. | **M.** The S6 predicates of Table 3.8 hold in the observers of group B. |
| RSD-EXP-04d | The partition of group C shall produce a digest difference and a reconciliation after the merge, the independent verification of the S3 proof in groups A and B and at least one late-record correction in groups A and B. | **M.** Predicates of the partition block. |
| RSD-EXP-04e | K4 shall consume its three unique opportunities and become Unknown. | **M.** At UAV-4, the budget is 2, 1 and 0 at 21:05, 22:35 and 25:05, and the status is Unknown from 25:05. |
| RSD-EXP-04f | TEST-S4 and TEST-S5 shall be Quarantined in UAV-4's separate view of identities outside the roster, each of S3, S4 and S5 also having a positive and a negative unit test. | **M, T.** Reference run predicates and unit tests. |
| RSD-EXP-04g | S7 shall produce delivery and connectivity records for USV-2 and no finding, security transition or Return. | **M.** Predicates of the S7 interval. |
| RSD-EXP-05 | @G Contact outcomes at the primary observer (a–g). |  |
| RSD-EXP-05a | At UAV-4, Exists(K1) shall be 8832 and Confirmed before USV-2's late records are admitted and 11776 and Confirmed afterward, the change appearing as HistoryCorrection events from window 170. | **M.** Oracle predicates for K1. |
| RSD-EXP-05b | At UAV-4, Exists(K2) shall be 8832 and Confirmed while UAV-6's opposing contribution does not count and 5888 and Corroborated while it counts, TypeIs(K2) being −8832 and Refuted. | **M.** Oracle predicates for K2. |
| RSD-EXP-05c | At UAV-4, Exists(K3) shall be Refuted, reaching −8832 with all five roots eligible. | **M.** Oracle predicates for K3. |
| RSD-EXP-05d | At UAV-4, Exists(K4) shall stay at 2944 with one root, be Pending from 03:10 and become Unknown at 25:05. | **M.** Oracle predicates for K4. |
| RSD-EXP-05e | At UAV-4, Exists(K5) shall be 5888 and Corroborated before the S3 proof is admitted and 2944 with one positive root and Unknown afterward, never Retracted. | **M.** Oracle predicates for K5. |
| RSD-EXP-05f | At UAV-4, Exists(K6) shall be 2944 with one root and one modality and Unknown from 05:40, never Corroborated. | **M.** Oracle predicates for K6. |
| RSD-EXP-05g | Exists(K7) shall be 5888 and Corroborated in the observers of group C from 16:10, and in the observers of groups A and B only after the merge, with HistoryCorrection events for the windows from 192. | **M.** Oracle predicates for K7. |
| RSD-EXP-06 | @G S6 sequence (a–c). |  |
| RSD-EXP-06a | In the observers of group B, USV-4 shall enter Watch at 08:10, 09:55 and 12:40 and Restricted at 08:15, 10:00 and 12:45. | **M.** Oracle predicates of Table 3.8, with the allowance of RSD-EXP-07b. |
| RSD-EXP-06b | In the observers of group B, USV-4 shall enter Probation at 09:15 and 12:00 and Trusted at 09:30 and 12:15. | **M.** Same predicates. |
| RSD-EXP-06c | Each escalation of USV-4 shall cite a finding that caused no earlier transition, and every recovery window new supported findings. | **M.** The decision references of each transition match Table 3.7. |
| RSD-EXP-07 | @G Network-dependent targets (a–c). |  |
| RSD-EXP-07a | The network-dependent targets of Table 3.13 shall be met: the late K1 records admitted at UAV-4 by 15:30, UAV-11's quarantine visible in groups A and B by 18:00, the K5 and K7 corrections applied at UAV-4 by 18:30, and the RESUME of DP3 delivered by 26:10 and applied by 26:15. | **M.** Predicates of Table 3.13. |
| RSD-EXP-07b | A timed expectation that oracle.json marks as network-dependent, other than the targets of Table 3.13, shall be met at its first eligible evaluation or within the two following steps, this allowance changing neither exact logical limits nor unit tests. | **M.** The evaluator applies the allowance only to predicates marked as network-dependent. |
| RSD-EXP-07c | The convergence of local views at 19:00 shall be reported as a descriptive measure. | **M.** The result report lists, for each observer pair, the number of differing claim statuses at 19:00. |
| RSD-EXP-08 | @G S3, S4 and S5 fixtures (a–d). |  |
| RSD-EXP-08a | In window 186, UAV-11 shall publish its normal bundle with the observation K5.186.UAV-11.exists, while at 15:35 the test endpoint broadcasts from UAV-11's node a second bundle of window 186, signed with UAV-11's key, whose content digest differs. | **I, M.** Packet trace: two bundles of slot (UAV-11, 186) at 15:35. |
| RSD-EXP-08b | The members of group C other than UAV-11 shall quarantine UAV-11 at 15:40, and the members of groups A and B after admitting the proof following the merge. | **M.** Oracle predicates of S3. |
| RSD-EXP-08c | UAV-4 shall quarantine TEST-S4 in its separate view of identities outside the roster at 19:35, after the test endpoint has delivered to it at 19:30 a bundle of TEST-S4 for window 233 that contains a Supervision Command signed with TEST-S4's key. | **M.** Oracle predicates of S4. |
| RSD-EXP-08d | UAV-4 shall quarantine TEST-S5 in its separate view of identities outside the roster at 21:35, after the test endpoint has delivered to it at 21:30 a bundle of TEST-S5 for window 257 whose header binds a record not in canonical form. | **M.** Oracle predicates of S5. |
| RSD-EXP-09 | @G Decision points of the human session (a–e). |  |
| RSD-EXP-09a | A HOLD for GROUP B with a validity of 600 s, issued at DP1 (23:00), shall be APPLIED at 23:05 by the seven members of group B, UAV-8's second task being Deferred from 24:30. | **M.** Predicates of DP1 conditioned on the recorded command. |
| RSD-EXP-09b | A SUPPORT for OPP-G1, issued at DP2 (24:00), shall be APPLIED at 24:05 by UAV-9 and UAV-3 and accepted by UAV-9, the participation becoming Active only after the session set-up and M-LSC acceptance and ending by 26:30. | **M.** Predicates of DP2. |
| RSD-EXP-09c | A RESUME referencing the HOLD of DP1, issued at DP3 (25:30) during the SATCOM outage, shall be sent first at 26:02.5 with 87.5 s of validity left and APPLIED at 26:05, when UAV-8's second task becomes Active. | **M.** Predicates of DP3. |
| RSD-EXP-09d | An ABORT for USV-7 and a SUPPORT for OPP-G2 with two different CommandIds, issued at DP4 (27:00), shall both be APPLIED at 27:05, USV-1 declining OPP-G2 with PermissionDeclined and USV-7's Return being refused 11 times from 27:05 to 27:55, accepted at 28:00 and ended as Returned at 28:57.623. | **M.** Predicates of DP4: refusals are counted from the first Return request up to, but not including, 28:00; the OPP-G2 check passes only if USV-1's own record shows USV-4 as Restricted at its decision and the permission is declined for that reason, never through expiry, delivery loss or another observer's decision. |
| RSD-EXP-09e | Expected outcomes shall follow the choice recorded at each decision point, the card's command or no command, the predicates of both branches being registered in oracle.json before the run. | **I, M.** The oracle predicates of DP1 to DP4 are conditional on the recorded choice; the reference run evaluates the card's branch, and the human session the branch the operators chose. |
| RSD-EXP-10 | @G Reproducibility (a–e). |  |
| RSD-EXP-10a | Each run shall have a fixed seed and run number, seed 1 and run number 1 for the reference run. | **I.** The result manifest records both values. |
| RSD-EXP-10b | The harness shall assign the ns-3 random streams with AssignStreams in fixed, non-overlapping ranges: 0–999 for the channel, 1000–9999 for Wi-Fi, 10000–19999 for OLSR, 20000–20999 for the IP stack and 21000–21999 for the agents, in type and PlatformId order. | **T.** Two set-ups give equal assignments; an overlap or an overflow of a range stops the run before scheduling. |
| RSD-EXP-10c | The manifest shall record, for each component, the first assigned stream and the number of streams used, also when the number is zero. | **T.** Inspection of the result manifest of the small scenario. |
| RSD-EXP-10d | Agents shall generate no random event, observation or security event. | **S.** Covered by the static check of RSD-ARC-03b. |
| RSD-EXP-10e | Two runs with the same inputs, seed, run number and build shall produce identical event logs, a difference being reported with the first differing event. | **T.** Two runs of the reference scenario compared line by line. |
| RSD-EXP-11 | @G Verdicts (a–e). |  |
| RSD-EXP-11a | Verification shall consist of one recorded human session, one replay of its trace and one deterministic run for each independent test input, without Monte Carlo repetition and without statistical tests. | **I.** Inspection of the verification plan (Section 5.1). |
| RSD-EXP-11b | The tolerance for differences in decisions and logical times between a run and its expected result, or between a run and its replay, shall be zero outside the allowance that RSD-EXP-07b declares for network-dependent expectations. | **T.** One differing logical time gives FAIL. |
| RSD-EXP-11c | A check shall end as PASS when all its predicates hold, as FAIL when a predicate is violated and as INCONCLUSIVE when required evidence is missing. | **T.** One unit test of the evaluator for each verdict. |
| RSD-EXP-11d | Only fields declared in advance as host measurements shall be excluded from a comparison. | **T.** A difference in host time does not change the verdict; a difference in any other field does. |
| RSD-EXP-11e | A predicate of the primary observer UAV-4 whose events are missing shall end as INCONCLUSIVE, whatever the backup observer UAV-8 recorded. | **T.** A log without UAV-4's K1 events but with UAV-8's gives INCONCLUSIVE for the K1 predicates. |
| RSD-EXP-12 | @G Run life cycle (a–e). |  |
| RSD-EXP-12a | A run shall pass through the states Configuring, Ready, Running, Exporting and Completed, entering Failed from any state before Completed when an error occurs. | **T.** One unit test for each state change. |
| RSD-EXP-12b | A configuration error shall prevent the run from starting. | **T.** An invalid scenario never reaches Running. |
| RSD-EXP-12c | An expected negative outcome of an experiment, such as a rejected record, shall not make the run fail. | **T.** A run with rejections ends Completed. |
| RSD-EXP-12d | An output that has not been written completely shall not be marked Completed. | **T.** An export interrupted by a forced error ends Failed. |
| RSD-EXP-12e | Each change of the run state shall be recorded with its time and reason. | **T.** Inspection of the life-cycle log of the small scenario. |
| RSD-EXP-13 | @G Input files (a–f). |  |
| RSD-EXP-13a | The inputs of a run shall be scenario.json for agents and viewer, policy.json for agents and the model generator, observations.jsonl, operator_trace.jsonl, harness.json for M-SIM only and oracle.json for the evaluator only. | **I.** Inspection of the run directory. |
| RSD-EXP-13b | Each input file shall be validated against its JSON Schema before the run. | **T.** A file with a missing field is rejected with MissingField. |
| RSD-EXP-13c | Cross-file checks of identifiers, times and scopes shall follow schema validation, an error in a JSONL file being reported with the file and the line. | **T.** A reference to a missing task and an observation after mission end are reported with file and line. |
| RSD-EXP-13d | harness.json shall hold the scripted findings of S2 and S6, the fixtures of S3 to S5, the channel profile, the link table with its change times and the SATCOM link properties and outage. | **I.** Inspection of the reference harness.json. |
| RSD-EXP-13e | The provisioning package shall be generated from scenario.json and signed before the run. | **T.** Covered by RSD-KEY-02. |
| RSD-EXP-13f | Agent-facing inputs shall contain no expected status, ground-truth label or future evidence, a field intended only for expected results causing rejection. | **T.** A scenario with an expected-status field is rejected with BadSchema. |
| RSD-EXP-14 | @G Observation file (a–e). |  |
| RSD-EXP-14a | observations.jsonl shall be an explicit list generated by a Python script from a short recipe. | **I.** Inspection of the recipe and the script. |
| RSD-EXP-14b | Timed observations shall be produced every 5 s over intervals that include their start and exclude their end, ordered by time, source and claim. | **T.** A one-minute interval gives 12 observations per source and claim. |
| RSD-EXP-14c | Before writing the file, the generator shall check the profiles, the roots, the permitted values and the acceptance conditions of Section 3.11. | **T.** A recipe that gives K3 fewer than four negative roots is rejected. |
| RSD-EXP-14d | The same recipe shall give a byte-identical file, whose digest is recorded in the input manifest. | **T.** Two generations compared byte by byte; the reference recipe gives 850 rows. |
| RSD-EXP-14e | After 23:00, no observation shall be scheduled for the platforms whose execution depends on the recorded decisions, namely group B, UAV-3, UAV-9, USV-1 and USV-7. | **I.** Inspection of observations.jsonl; the only input after 23:00 is UAV-1's OPP-V3 observation. |
| RSD-EXP-15 | @G Oracle (a–d). |  |
| RSD-EXP-15a | oracle.json shall hold the ground truth and declarative predicates, each with observer, event type, precondition, time interval and expected value. | **I.** Schema validation of oracle.json. |
| RSD-EXP-15b | The evaluator shall be written in Python, read the run event log eventlog.jsonl and report for each failed predicate its first differing record. | **T.** Three small logs: precondition met, predicate violated and data missing. |
| RSD-EXP-15c | The digest of oracle.json shall be committed before the run, no predicate changing after a test run has been seen. | **I.** The commit of oracle.json precedes the run in the repository history; its digest is in the input manifest. |
| RSD-EXP-15d | Changing only oracle.json shall change no agent output. | **T.** Two runs that differ only in a ground-truth label give identical event logs (invariant MD9). |
| RSD-EXP-16 | @G Manifests and run identity (a–f). |  |
| RSD-EXP-16a | Before the run, an input manifest shall record the schema versions and the digests of all input files, the policy file and oracle.json, its own digest entering the provisioning package. | **T.** Changing one input changes the input manifest digest. |
| RSD-EXP-16b | After the run, a result manifest shall record the input manifest digest, the commit, the Docker image digest, the toolchain and library versions, the life-cycle result, the time bounds 0–1 805 000 ms, the coordinate and display conventions, the stream assignment, the digest of the operator trace and the memory measurement. | **T.** Schema validation of the result manifest. |
| RSD-EXP-16c | The RunId shall be the SHA-384 digest of the canonical encoding of the scenario digest, the policy digest, the seed, the run number and the session label. | **T.** The C++ and Python computations agree; two different session labels give two RunIds. |
| RSD-EXP-16d | The session label shall be set before a human session, read from operator_trace.jsonl in a replay and empty in automated runs, the scenario digest never containing the RunId. | **T.** The replay of the reference session has the RunId of the original session. |
| RSD-EXP-16e | The digest of a file shall be the SHA-384 digest of its exact bytes. | **T.** Unit test of the digest function. |
| RSD-EXP-16f | A run whose outputs are incomplete shall not receive a completion mark. | **T.** Covered by RSD-EXP-12d. |
| RSD-EXP-17 | @G Ground-truth isolation (a–b). |  |
| RSD-EXP-17a | The ground-truth store shall be readable only by M-SIM and by the evaluator, and the oracle only by the evaluator. | **S.** Include scan and link graph: no target other than the evaluator opens oracle.json (invariant MD9). |
| RSD-EXP-17b | The evaluator shall have no write path to agent state or agent inputs. | **S.** The evaluator reads files only. |
| RSD-EXP-18 | @G Policy file and model constants (a–c). |  |
| RSD-EXP-18a | Policy values shall be loaded at run time from policy.json rather than compiled into agent code. | **S, T.** The static checker finds no policy constant in agent code; a changed policy value changes the loaded value. |
| RSD-EXP-18b | The constants of the UPPAAL model shall be generated by a script from policy.json, with units, ranges and rounding mapped explicitly. | **T.** A controlled change of one threshold changes both the agents' behavior and the generated model constant. |
| RSD-EXP-18c | The model, its queries, the digest of the policy file and the results shall be stored together. | **I.** Inspection of the formal verification directory. |
| RSD-EXP-19 | @G Traceability register (a–b). |  |
| RSD-EXP-19a | traceability.csv shall link each atomic requirement to its decision, its DSD section, its module, its checks, its status and the path to its evidence, with one row for each link. | **I.** Inspection of the register. |
| RSD-EXP-19b | CI shall check that every atomic requirement has at least one check and that every identifier a check names is an existing requirement. | **T.** Removing one link produces a report of the uncovered requirement; a check with an unknown identifier is reported; a check that names two identifiers covers both. |
| RSD-EXP-20 | @G Demonstration list (a–b). |  |
| RSD-EXP-20a | Each item of the demonstration list of Section 5.7 shall be linked to its input, its expected event, its viewer time and its evidence file. | **I.** Inspection of the demonstration checklist. |
| RSD-EXP-20b | An item whose event is missing from the recorded dataset shall be reported as missing, and the demonstration then remains incomplete. | **T.** A dataset without the RESUME of DP3 produces a report of the missing item. |

**Design rationale.**
- Seven experiment types each test one mechanism. Separating a false observation from a delivery interruption is necessary because both lower the support of a claim, yet only the first is misbehavior [5, §1.5].
- Scripted findings pass through the subject's own agent and key, so the receivers face exactly what a misbehaving platform would send; the test signer is the only component that can produce a second signature for one slot or a forbidden type, and the normal build cannot reach it.
- The reference run is a controlled experiment and not a sample: one seed, one run, fixed ns-3 streams and a deterministic generator give one reproducible event log [3], [21], [22]. Network measurements are therefore descriptive. Decisions are compared with zero tolerance, because any difference in a deterministic system points to a defect.
- Expected results live in oracle.json, whose digest is committed before the run. This prevents thresholds from being chosen after the results are known and keeps the ground truth out of reach of the agents [5, §3.10.1].
- The human decisions are inputs of the experiment. The session card proposes them, the operators decide, and the predicates are conditioned on the commands that were actually applied, so a different human choice is evaluated rather than counted as a failure.

## 4.11 Replay dataset and viewer (VIS)

The viewer replays a completed run. It reads the replay dataset, reconstructs the state recorded at the selected time for the selected observer and shows it in a SIMDIS scene with Dear ImGui panels [4], [20]. It never computes a decision and has no path back to the simulation [5, §3.11, §3.12]. The dataset uses JSON and JSON Lines [15], [16].

**Table 4.23. Replay dataset and viewer requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-VIS-01 | @G Replay dataset (a–d). |  |
| RSD-VIS-01a | For each completed run, the exporter shall write scenario.json without the oracle and private material, manifest.json, events.jsonl, metrics.json and test_results.json. | **T.** The reference-run dataset contains the five files, and scenario.json contains no oracle field. |
| RSD-VIS-01b | The dataset shall be the only interface from the simulation to the viewer. | **S.** The viewer links no simulation library and opens no network connection. |
| RSD-VIS-01c | The manifest shall be written only after all event files have been closed successfully. | **T.** An export interrupted before closing leaves no manifest. |
| RSD-VIS-01d | test_results.json shall be an independent artifact that determines no displayed classification. | **S, T.** The viewer does not read test_results.json for the scene or the panels. |
| RSD-VIS-02 | @G Replay schema (a–g). |  |
| RSD-VIS-02a | One replay schema shall define the envelope fields schema_version, run_id, sequence, sim_time, event_type, platform_id, observer_id, subject_id, policy_version, reason_refs and payload. | **T.** Schema validation of the sample dataset in the producer and viewer tests. |
| RSD-VIS-02b | The event catalog shall consist of PlatformSample, LocalSecurityAssessment, ChannelStateChange, ObservationEvaluation, BacklogUpdate, MissionOutcome, GuestOutcome, ConnectivityLog, SatcomEvent, OperatorInput, OperatorOutcome, SafetyDecision, HistoryCorrection and Diagnostic. | **T.** The schema enumerates exactly these types. |
| RSD-VIS-02c | sequence shall be unique and strictly increasing in file order, with sim_time a non-decreasing integer number of milliseconds within the bounds of the manifest. | **T.** Three events with equal sim_time are shown in sequence order. |
| RSD-VIS-02d | An event of an unknown type or with a missing mandatory field shall cause a load error instead of being dropped silently. | **T.** Two invalid fixtures produce line-specific errors. |
| RSD-VIS-02e | Optional identity fields shall be absent when they do not apply, an empty string never replacing a required identifier. | **T.** An empty platform_id in a PlatformSample is a load error. |
| RSD-VIS-02f | policy_version shall be present in every decision event. | **T.** A LocalSecurityAssessment without it is a load error. |
| RSD-VIS-02g | A PlatformSample shall carry the platform's heading, and a HistoryCorrection the sequence number of the earlier event it corrects. | **T.** Schema validation; a HistoryCorrection whose reference does not resolve to an earlier event is a load error. |
| RSD-VIS-03 | @G Coordinates (a–c). |  |
| RSD-VIS-03a | Replay positions shall be coordinates of the local east-north-up frame, written as integer millimeters in fields whose names state the unit. | **T.** Schema validation of PlatformSample; the viewer shows a value of 380 000 mm as 380 m. |
| RSD-VIS-03b | The viewer shall convert local positions to WGS 84 for display only, with the origin and display conventions of the manifest. | **T.** The origin, a point 100 m east and a point 100 m north appear at the expected display positions. |
| RSD-VIS-03c | USVs shall be displayed at the sea surface, with their recorded model height unchanged in the data. | **T.** The displayed height of a USV is zero, and the sample bytes are unchanged. |
| RSD-VIS-04 | @G Sampling (a–c). |  |
| RSD-VIS-04a | PlatformSample events shall be written for every platform at 1 Hz from 0 s to 1805 s. | **T.** Reference run: 1806 samples per platform. |
| RSD-VIS-04b | Other events shall be written when their value changes, every initial state at t = 0 being written exactly once. | **T.** No duplicate event at t = 0. |
| RSD-VIS-04c | A state change between two position samples shall appear in the event list at its own time. | **T.** A change at 08:15.000 appears between the samples of 08:15 and 08:16 in sequence order. |
| RSD-VIS-05 | @G Viewer application (a–d). |  |
| RSD-VIS-05a | The viewer shall be a native Windows application built with Visual Studio 2026, using SIMDIS SDK 1.25 for the scene and Dear ImGui for the panels. | **I.** Inspection of the build configuration. |
| RSD-VIS-05b | The viewer shall run without an ns-3 process and with offline assets only. | **T.** The reference dataset opens on a machine without network access and without ns-3. |
| RSD-VIS-05c | The viewer shall map each PlatformId to a SIMDIS entity through a mapping built from the manifest. | **T.** The mapping is unique; a sample with an undeclared identifier is a load error (R-05). |
| RSD-VIS-05d | Missing required data shall be a load error, a missing optional asset being shown as a labeled placeholder. | **T.** One fixture for each case. |
| RSD-VIS-06 | @G Observer selection (a–c). |  |
| RSD-VIS-06a | The viewer shall show the recorded assessments of one selected observer in the scene and in the security panel. | **T.** Switching between UAV-4 and UAV-12 at 16:00 shows their different views of UAV-11 (R-06). |
| RSD-VIS-06b | The row of the selected observer itself shall read "Self / Not assessed". | **T.** Unit test of the panel model. |
| RSD-VIS-06c | When the selected observer has no recorded assessment of a subject, the panel shall show the value as not available instead of borrowing another observer's value. | **T.** A dataset fixture in which the selected observer has no assessment event for one subject shows that subject as not available, not the value of another observer. |
| RSD-VIS-07 | @G Time and history (a–d). |  |
| RSD-VIS-07a | A seek shall show exactly the state recorded at or before the selected time and no later information. | **T.** Replay checks R-01 and R-02. |
| RSD-VIS-07b | HistoryCorrection events shall appear in the event list with a label that distinguishes them from execution-time events. | **T.** K1's correction from 8832 to 11776 appears labeled, and not before its correction time. |
| RSD-VIS-07c | The execution-time view shall be the default, a retrospective view being labeled as such. | **T.** Unit test of the view mode. |
| RSD-VIS-07d | Play, pause, seek, rewind and speed changes shall change only the viewer cursor, creating no command. | **T.** Replay check R-07. |
| RSD-VIS-08 | @G Read-only replay (a–d). |  |
| RSD-VIS-08a | The viewer shall have no write path to the simulation, to the dataset or to any agent. | **S.** The viewer opens dataset files read-only and has no output channel to the simulation. |
| RSD-VIS-08b | The viewer shall never compute a security decision or a claim status. | **S.** The viewer links no evaluation code. |
| RSD-VIS-08c | Every state shall be shown with a text label in addition to its color. | **I.** Inspection of the panels and the legend. |
| RSD-VIS-08d | A Quarantined platform shall stay visible in the scene with its label. | **T.** UAV-11 stays in the scene after 15:40. |
| RSD-VIS-09 | @G Load validation (a–c). |  |
| RSD-VIS-09a | The viewer shall reject a dataset with an unsupported schema version, a run_id that differs from the manifest or an invalid sequence, with a diagnostic and without changing the source files. | **T.** Replay checks R-03 and R-08. |
| RSD-VIS-09b | A recorded rejected message or inconclusive result shall be shown as valid experimental data. | **T.** The REJECTED command of a test fixture is shown in the operator history. |
| RSD-VIS-09c | No panel shall repair an invalid record or invent a classification. | **T.** A fixture with a malformed assessment shows a diagnostic, not a state. |
| RSD-VIS-10 | @G Panels (a–g). |  |
| RSD-VIS-10a | The Mission Overview panel shall show the recorded run and mission outcomes and the logical time, and select a platform or an activity. | **T.** Panel-model test on the sample dataset: the outcomes shown at 24:30 equal the recorded MissionOutcome events. |
| RSD-VIS-10b | The Platform Inspector shall show the identity, home group, sensor profile and build class of the selected platform with its recorded state. | **T.** Selecting UAV-6 shows group B, EO-X and build R. |
| RSD-VIS-10c | The Security / Evidence Inspector shall show, for the selected observer and subject, the recorded state, its logical time, the policy and the referenced records, with no edit. | **T.** UAV-5's view of USV-4 at 08:15 shows Restricted with the references of F.096.a and F.096.b. |
| RSD-VIS-10d | The Observation / Backlog Inspector shall show, for the selected observer and claim, the recorded status, the log-likelihood summary, the roots and the backlog need, budget and opportunity history. | **T.** UAV-4's view of Exists(K4) at 22:35 shows 2944, Pending and a budget of 1. |
| RSD-VIS-10e | The Guest Participation panel shall show the recorded guest requests with their states, outcomes and reasons. | **T.** OPP-G1 and OPP-G2 are shown with the states recorded by host and guest. |
| RSD-VIS-10f | The Network / SATCOM Monitor shall show the recorded physical link view and the logical connectivity view under separate labels, with a satellite status symbol for the recorded SATCOM availability. | **T.** At 25:30 the symbol shows Unavailable, and the two views carry different labels. |
| RSD-VIS-10g | The viewer shall show an illustrative sensor representation for each platform's profile, with the visibility of each display layer selectable. | **I, T.** Inspection of the legend; hiding the sensor layer changes no other layer. |

**Design rationale.**
- An offline dataset decouples the Linux simulation from the Windows viewer: neither needs the other's binaries or clock, and a demonstration needs no live simulation [5, §2.1]. JSON Lines keeps one event per line, which makes validation errors precise.
- Replay shows the state that the selected observer had at the selected time. Showing later knowledge, or another observer's view, would hide precisely the local differences the project studies [5, §3.12.4].
- Positions are stored in local meters and converted to WGS 84 only for display [48]. The synthetic area makes no geographic claim, and the visual origin near Marmara Island is a display choice (Section 1.4).

## 4.12 Interfaces and data formats (IFC)

This section fixes the identifier and value types, the closed sets of reasons, the canonical encoding, the record contract and the internal interfaces. Table 4.24 lists the types and closed value sets, Table 4.25 the internal interfaces and Table 4.26 the record types. The byte layout of each record and message is specified in docs/design/encodings.md and is tested against these tables.

**Table 4.24. Identifier types and closed value sets.**

| Item | Definition |
|---|---|
| PlatformId, ClaimId, OpportunityId, TaskId, CommandId | UTF-8 text defined by the scenario; CommandIds are assigned by the console and are unique in the run |
| WindowIndex | uint32 |
| Logical time | uint64 milliseconds from the start of the run |
| Log-likelihood value | int64 in units of 1/1000 |
| RecordId, PolicyId and file digests | SHA-384, 48 B; in JSON, 96 lowercase hexadecimal characters |
| RunId | SHA-384 over the canonical encoding of scenario digest, policy digest, seed (uint32), run number (uint64) and session label (text) |
| Exported positions | Integer millimeters of the local east-north-up frame, in fields whose names state the unit; a reader divides by 1000 to obtain meters |
| ConfigError | DuplicateId, UnknownReference, BadSchema, OutOfRange, MissingField |
| RejectReason | BadSignature, UnknownOrigin, RoleMismatch, Schema, Expired, OtherMission, InvalidProof, PolicyDenied |
| DeliveryFailureReason | CapacityExceeded, RetryExhausted |
| Admission result | Admitted, Duplicate, Rejected |
| Command result | APPLIED, VOID, REJECTED |
| M-LSC refusal reason | OutsideArea, OnLand, RestrictedZone, Malformed |
| Return outcome | Returned, ReturnBlocked, ReturnIncomplete |

**Table 4.25. Internal interfaces.**

| # | Producer → consumer | Kind | Content |
|---|---|---|---|
| I1 | M-COM ⇄ M-DEL | Local call | Route presence from the window copy of the OLSR tables; transmission requests and their outcomes |
| I3 | M-DEL → M-CRY, M-EVS | Delivered message | Received bundles, digests, pulled bundles, commands and session messages for verification and admission |
| I4 | Synthetic input → M-OBS → M-EVS | Value, then signed record | A configured synthetic observation and the Observation record built from it |
| I5 | M-MIS → M-EVS | Signed record | Support/Authorization records for the next bundle |
| I6 | M-CRY → all modules | Local service | Role-restricted signing, verification, digests, sessions, encryption and MACs |
| I7 | M-EVS → M-OBS, M-SEC | Frozen snapshot | Admitted records, provenance, eligibility and taint |
| I8 | M-OBS → M-SEC | Derived view | Final claim results with the contribution of each root, for F1 derivation |
| I11 | M-SEC → M-MIS | Derived view | Permission view and platform states; never a motion instruction |
| I12 | M-COM → M-MIS | Local state | Connectivity class |
| I14 | M-MIS → M-LSC | Request | Abstract execution request |
| I17 | M-LSC → M-MIS | Reply | Acceptance or refusal with its reason |
| I18 | M-OBS → M-MIS | Derived view | Uncertainty record for the verification backlog |
| I19 | M-MIS → M-DEL | Local call | C1 messages: guest session set-up messages built through I6 and ParticipationNotice messages |
| I20 | M-MIS → M-DEL | Local call | Supervision Summaries and Receipts (C2) for SUP-EP |
| I21 | M-EVS → M-MIS | Frozen snapshot | Command snapshot and admitted Support/Authorization records |
| I24 | Agent modules → event sink | Write-only event | Decision, state and diagnostic events for export |
| I25 | M-SIM → agent | Configured input | Identity, provisioning view, stream numbers, synthetic inputs, modeled deliveries and the SimNetworkAdapter services: UDP sending, reception notification and the OLSR table copy |
| I26 | M-MIS → M-OBS | Derived view | Updated backlog view for final classification |
| I27 | M-SEC → M-EVS | Signed record | Finding records for the next bundle |
| I28 | M-SEC → M-OBS | Derived view | Applied channel states, used from the next window |
| I29 | M-EVS ⇄ M-DEL | Local call | Bundles, digests, full lists, pull requests and pulled bundles (C3) |
| I30 | Exporter → viewer | File set | Completed replay dataset |
| I31 | Run event log and oracle → evaluator | File set | Recorded events of eventlog.jsonl and expected predicates |
| I32 | Experiment driver → M-SEC of the subject | Configured input, test only | Scripted findings, S2 and S6 only |
| — | Delivery quality → M-EVS or M-SEC | Forbidden | Invariant MD1 |
| — | M-SEC → M-LSC or the mobility model | Forbidden | Invariant MD5 |
| — | Ground truth or oracle → any agent | Forbidden | Invariant MD9 |
| — | Command handling → M-SEC or M-CRY state | Forbidden | Invariant MD18 |
| — | Any record decoder → M-LSC | Forbidden | Invariant MD19 |
| — | Viewer → simulation, dataset or agent | Forbidden | RSD-VIS-08a |

The interface numbers I2, I9, I10, I13, I15, I16, I22 and I23 are retired, because link-state records, relay restrictions, key epochs, predicted contacts, a live viewer bridge, connectivity repair, an LSC heartbeat and jamming indicators are outside this version (Section 6.5). Retired numbers are not reused.

**Table 4.26. Record types.**

| Type | Producer | Payload | Uniqueness |
|---|---|---|---|
| Observation | M-OBS | ObservationId, ClaimId, contactId, profileId, channelId, modeledOutcome | ObservationId, defined by the scenario |
| Finding | M-SEC | findingId, subjectId, scope, finding type (F1 or F2), claim or target references, accusing and clearing root references, evidence references, window | RecordId |
| Proof | M-EVS | proofCategory, subjectId, slot or record type, the signed raw material and its context references | Category and the ordered digests of its material |
| Support/Authorization | M-MIS | requestId, opportunityId, participantId, targetGroup, validity, outcome, reason, references | requestId and the window of the outcome |
| Supervision Command | Operator console | CommandId, commandType, scope, issue time, expiry, parameters, operator identities and signatures | CommandId |
| Supervision Summary | M-MIS of each platform | Fields of RSD-HTL-10b | platformId and creation time |
| Supervision Receipt | M-MIS of each recipient | CommandId, recipient, result, reason, time | CommandId and recipient |

Every record also carries version, runId, originId, eventTimeMs, window, type, provenance and RecordId (RSD-EVS-03b). Summaries and Receipts are messages for SUP-EP; agents do not admit them into their evidence stores.

**Table 4.27. Interface and data format requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-IFC-01 | @G Identifier and value types (a–e). |  |
| RSD-IFC-01a | PlatformId, ClaimId, OpportunityId, TaskId and CommandId shall be UTF-8 text identifiers. | **T.** Schema validation of the reference files. |
| RSD-IFC-01b | WindowIndex shall be a uint32, logical times uint64 milliseconds and log-likelihood values int64 in units of 1/1000. | **S, T.** The types of module/common; round trip of extreme values. |
| RSD-IFC-01c | RecordId, PolicyId and all digests shall be SHA-384 values of 48 B, written in JSON as 96 lowercase hexadecimal characters. | **T.** An uppercase or 95-character digest is rejected with BadSchema. |
| RSD-IFC-01d | PolicyId shall be the digest of the policy file. | **T.** Changing one byte of policy.json changes the PolicyId. |
| RSD-IFC-01e | No random identifier, such as a UUID, shall be used for a run, a record or a command. | **S.** The static checker finds no UUID generation. |
| RSD-IFC-02 | @G Reason sets (a–d). |  |
| RSD-IFC-02a | Configuration errors shall use only the ConfigError values of Table 4.24. | **T.** One invalid scenario for each value. |
| RSD-IFC-02b | Admission rejections at a receiver shall use only the RejectReason values of Table 4.24. | **T.** One rejected record for each value; for PolicyDenied, one rejected C1 message from a Quarantined origin (Table 4.13). |
| RSD-IFC-02c | Delivery failures at a sender shall use only the DeliveryFailureReason values of Table 4.24. | **T.** CapacityExceeded and RetryExhausted appear only in sender records. |
| RSD-IFC-02d | Duplicate shall be an idempotent admission result and not an accusation, the three reason sets being kept apart in all logs. | **T.** A duplicate produces no finding; no log line mixes two reason sets. |
| RSD-IFC-03 | @G Canonical encoding (a–g). |  |
| RSD-IFC-03a | Records, bundle headers and signed command content shall be encoded canonically, with a type tag, a fixed field order per type and big-endian integers. | **T.** Golden byte examples for each type. |
| RSD-IFC-03b | Versions and enumerations shall be encoded as uint16, lengths, counts and indexes as uint32 and times as uint64. | **T.** Golden byte examples. |
| RSD-IFC-03c | The encoding shall prefix text and byte fields with a uint32 length, encode lists as a count followed by the elements and mark an optional field with a presence flag. | **T.** Golden byte examples with an empty list and an absent optional field. |
| RSD-IFC-03d | A decoder shall consume a payload completely and reject trailing bytes, unknown enumeration values and missing fields. | **T.** One negative example for each case. |
| RSD-IFC-03e | A new field shall require a new version of its type. | **I.** Review rule for docs/design/encodings.md. |
| RSD-IFC-03f | The JSONL export shall not be used as the signed representation of any record. | **S.** No verification path reads JSONL. |
| RSD-IFC-03g | The C++ encoder and the Python reference encoder shall produce identical bytes for all examples in docs/design/encodings.md. | **T.** Cross-language comparison in CI. |
| RSD-IFC-04 | @G Record contract (a–b). |  |
| RSD-IFC-04a | The record types shall have the producers, payload fields and uniqueness keys of Table 4.26. | **I, T.** Inspection of the schemas; one valid record of each type. |
| RSD-IFC-04b | The Observation record shall carry its ObservationId in the payload and no common-cause tag. | **T.** Schema validation. |
| RSD-IFC-05 | @G Interface catalog (a–c). |  |
| RSD-IFC-05a | Interfaces shall be identified as in Table 4.25, with the numbers I1 to I23 kept where an interface continues and new interfaces numbered from I24. | **I.** Inspection of the interface declarations in module/common and agent/root. |
| RSD-IFC-05b | Retired interface numbers shall not be reused. | **I.** Table 4.25 and the list of retired numbers are disjoint. |
| RSD-IFC-05c | An interface change shall be made in one change that updates the producer, the consumer and Table 4.25 together. | **I.** Review rule of the repository. |
| RSD-IFC-06 | @G Event log lines (a–c). |  |
| RSD-IFC-06a | Event log lines shall be deterministic, with integer times, fields in a fixed order, no memory addresses and no floating-point formatting. | **T.** The log of two equal runs is byte-identical; the static checker finds no float formatting in the sink. |
| RSD-IFC-06b | Events at equal times shall be ordered by a stable sequence number. | **T.** Covered by RSD-VIS-02c. |
| RSD-IFC-06c | Positions shall be written as integer millimeters in fields whose names state the unit. | **T.** Covered by RSD-VIS-03a. |
| RSD-IFC-07 | @G Run event log (a–f). |  |
| RSD-IFC-07a | The event sink shall write the run event log eventlog.jsonl, which the evaluator reads. | **T.** The small scenario produces eventlog.jsonl, and the evaluator reads no other event file. |
| RSD-IFC-07b | The run event log shall contain, in addition to the event types of the replay catalog, the types RecordAdmission, MessageDelivery for C1, C2 and C3, Reconciliation for digest differences, full lists and pulls, SessionSetup, SupervisionMessage for Summaries and Receipts, and SnapshotDigest with the digests of the evidence and command snapshots of every agent and step. | **T.** Schema validation of the small-scenario log: every listed type occurs, and every agent has one SnapshotDigest per step. |
| RSD-IFC-07c | The payload schema of every event type of the run event log shall be defined in docs/design/. | **I.** Inspection of the schemas; the log of the small scenario validates against them. |
| RSD-IFC-07d | Every admitted record shall be written to the run event log with its RecordId, type, origin, window and payload. | **T.** Every RecordId referenced by a decision in the small-scenario log has a RecordAdmission event. |
| RSD-IFC-07e | The digest of the run event log shall be recorded in the result manifest. | **T.** Changing one byte of the log makes the manifest check fail. |
| RSD-IFC-07f | events.jsonl shall be the projection of the run event log onto the replay catalog. | **T.** Filtering the reference-run log to the replay catalog gives events.jsonl except for the sequence numbering. |

**Design rationale.**
- Content-derived identifiers and file digests make every identifier reproducible from the inputs, which a random identifier would prevent. The SHA-384 digest is used throughout for uniformity [12].
- Three separate reason sets keep a broken fixture, a rejected record and a failed transmission apart; otherwise a configuration error could be reported as successful defensive behavior [5, §3.1.2].
- The canonical encoding is deliberately simple: fixed order, fixed-width big-endian integers and length prefixes. Two encoders in two languages can then be compared byte for byte, and a non-canonical record is detectable, which the third proof category requires.
- Interface numbers are stable references for tests and design documents. A continuing interface keeps its number with new content, and a withdrawn number is never given to a new interface.

## 4.13 Performance and resource limits (PRF)

The run is evaluated in logical time. Processing on the host takes real time, but it does not move the logical clock, so the result of a run does not depend on the speed of the host. Resource use is measured and reported for the reference run; no performance figure of a real platform is claimed.

**Table 4.28. Performance and resource requirements.**

| ID | Requirement | Verification and acceptance |
|---|---|---|
| RSD-PRF-01 | @G Processing time model (a–c). |  |
| RSD-PRF-01a | Only the delays computed by the network and mobility models shall advance logical time, cryptographic and other application processing taking 0 ms. | **T.** A signature computed at a step boundary carries the boundary time. |
| RSD-PRF-01b | Host processing time shall be measured separately and reported in the result manifest. | **T.** The manifest contains the host measurements. |
| RSD-PRF-01c | Running the same trace on a slower host shall not change any decision time. | **T.** The same trace run with an artificial host delay gives an identical event log. |
| RSD-PRF-02 | @G Evidence store capacity (a–c). |  |
| RSD-PRF-02a | The evidence store shall keep every admitted record to the end of the run, with no artificial limit on their number. | **T.** Reference run: the number of admitted records never decreases. |
| RSD-PRF-02b | The number of admitted records, the bytes of raw data, signatures, indexes and derived state, and the peak memory shall be recorded in the result manifest. | **M.** Inspection of the reference-run manifest, including the curve over the densest windows. |
| RSD-PRF-02c | An exhaustion of memory shall end the run as Failed with a diagnostic, never by silently dropping records. | **T.** Unit test: a std::bad_alloc injected into the evidence store ends the run Failed with a diagnostic. |
| RSD-PRF-03 | @G Descriptive measures (a–c). |  |
| RSD-PRF-03a | The result report shall give, for each message class, the numbers of submitted, delivered, deferred, expired and failed messages and the logical delays of the delivered messages. | **M.** Inspection of metrics.json of the reference run. |
| RSD-PRF-03b | Network measurements shall be reported as descriptive values of the reference run, without confidence intervals and without claims about other configurations. | **I.** Review of the result report. |
| RSD-PRF-03c | Host runtime and memory shall be reported separately from logical time. | **M.** The two measurement groups are separate in metrics.json. |
| RSD-PRF-04 | @G Decision and consistency metrics (a–e). |  |
| RSD-PRF-04a | The result report shall give the decision correctness as the number of oracle predicates on security and mission decisions that end PASS, with the number evaluated, per observer. | **M.** Unit: count. Sample set: the decision predicates of oracle.json for the run. Method: the evaluator report. |
| RSD-PRF-04b | The result report shall give the false intervention count as the number of L2, L3 and L4 responses, in any observer, against a subject that oracle.json does not label as misbehaving at the time of the response. | **M.** Unit: count. Sample set: every response event of the run event log. Method: comparison with the ground-truth labels by the evaluator. |
| RSD-PRF-04c | The result report shall give the observation status correctness as the number of claim statuses at the primary observer that equal the expected status of Table 3.12, with the number evaluated. | **M.** Unit: count and fraction. Sample set: the claim predicates of UAV-4. Method: the evaluator report. |
| RSD-PRF-04d | The result report shall give the duplicate handling as the number of Duplicate admissions and the number of those that produced a second contribution or effect. | **M.** Unit: count; the second number is expected to be 0. Sample set: the RecordAdmission and MessageDelivery events of the run event log. Method: the evaluator report. |
| RSD-PRF-04e | The result report shall give the local convergence under equivalent inputs as the number of differing derived results between agents whose SnapshotDigest values are equal in the same step. | **M.** Unit: count; expected to be 0 (invariant MD8). Sample set: every pair of agents and step with equal snapshot digests. Method: the evaluator report. |

**Design rationale.**
- A zero processing delay keeps the decision sequence independent of the host, which is what makes a run reproducible on another machine; the cost is that the model does not represent computation time (Section 6.3).
- The store is not trimmed during a 30-minute run because a late record may change any earlier window. Memory is measured instead of assumed, and exhaustion is an explicit failure.
- One deterministic run supports descriptive measures only. A rate or a delay observed in this run describes this run and this channel model; it is not an estimate for a real network [5, §4.9].

# 5 Verification

## 5.1 Verification approach

TULPAR is verified by deterministic checks only. Every check has an expected result fixed before it runs, compares observable values and not the appearance of a display, and reports the commit, the inputs and, for run-based checks, the run identity and seed. The demonstration explains computed behavior; it does not replace any check [5, §4.1]. A predicate of a decision branch that the recorded session did not select is not evaluated and earns no PASS. Table 5.1 lists the verification levels.

**Table 5.1. Verification levels.**

| Level | Scope | Acceptance principle | Evidence |
|---|---|---|---|
| Static | Build targets, link graph, includes, forbidden calls, types | No violation of the allow-list or of a forbidden-call rule | Output of tools/check_static.py in CI |
| Unit | One module or class with controlled fixtures | Every predicate of the requirement holds | Test log with commit and inputs |
| Integration | Chains of modules, tests I-01 to I-07 | Data flow and outputs match the expected values; no forbidden dependency is used | Test log with commit and inputs |
| Replay | Dataset loading and viewer projection, checks R-01 to R-08 | The displayed state equals the recorded state at the selected time | Test log and recorded dataset |
| Reference run | Event log of the reference run against oracle.json | PASS, FAIL or INCONCLUSIVE per predicate, with zero tolerance | Event log, run identity, seed, evaluator report |
| Formal | UPPAAL model of the platform state machine, properties P1 to P8 | Every property is satisfied | Model, queries, policy digest and result |
| Reproducibility | Repeated runs and the replay of the recorded session | Identical event logs | Comparison report with the first differing event, if any |

The verification design follows three rules. First, there is one recorded human session, one replay of its trace, and one deterministic run for each independent test input; there are no Monte Carlo repetitions and no statistical tests, so network measurements are descriptive (RSD-EXP-11). Second, the tolerance for differences in decisions and logical times is zero; only host measurements declared in advance are excluded from comparisons. Third, a failed check cannot be turned into a pass by changing its expected result after the result is known: oracle predicates are committed before the run, and a changed requirement or parameter leads to a new registered expectation and a new run (RSD-EXP-15).

The name of every automated check contains the identifiers of all requirements it verifies, for example the test case "RSD-EVS-02c record received at the evaluation boundary waits one step". One check may verify several requirements, so that an obligation repeated in two requirements needs no separate test (RSD-EXP-19b). Static criteria are implemented in tools/check_static.py; run-based criteria are oracle predicates or tests in the ns-3 test suite.

The small scenario is a single test fixture used by unit and integration tests: UAV-1 and UAV-2 of group A and UAV-5 and USV-3 of group B, connected as the chain UAV-1–UAV-2–UAV-5–USV-3, with a duration of 120 s and one contact observed by all four platforms.

## 5.2 Architectural invariants and acceptance rules

Table 5.2 lists the invariants that every run must satisfy, with the check that enforces each. The labels MD11, MD12, MD13, MD16 and MD20 are retired, because relay filtering, suspect sets of corrupted copies, connectivity repair, predicted link states and backhaul links are outside this version; retired labels are not reused.

**Table 5.2. Architectural invariants.**

| ID | Invariant | Check |
|---|---|---|
| MD1 | Packet loss or disconnection alone never produces a finding | Static: no interface from delivery or connectivity to M-EVS or M-SEC. Run: S7 and the partition produce no finding |
| MD2 | A valid signature does not make content true | Test: a signed false observation from one root never makes a claim Corroborated |
| MD3 | The same record arriving over several paths counts once | RecordId is the digest of the canonical content. Test: two paths, one root |
| MD4 | Disconnection is not a Return | Static: the Return trigger and M-SEC take no connectivity class as input. Test: Alone never leads to Return without another trigger |
| MD5 | Security never commands motion | Static: no interface from M-SEC to M-LSC or the mobility model. Run: no execution request cites a security decision |
| MD6 | No Corroborated or Confirmed claim from one root | Test of the status rules with one root |
| MD7 | Quarantine only with a valid G3 proof | Run-time check on every run and UPPAAL property P1 |
| MD8 | Equal admitted evidence and policy give equal results for the same window | Test: two agents given the same snapshot produce equal results. Run: agents whose snapshot digests are equal publish equal results |
| MD9 | Ground truth never reaches an agent | Static: no agent code includes the harness store or the oracle. Test: changing only oracle.json changes no decision |
| MD10 | Local safety is active in every security state | Test: execution requests are evaluated in all five states |
| MD14 | A support request is never a command to the host | Test: a SUPPORT alone never makes a participation Active without the host's acceptance |
| MD15 | Guest participation never changes identity, group, security history or policy | Test of the guest path before and after participation |
| MD17 | Fusion uses the channel states applied in the previous step, and a channel restriction never removes the evidence that caused it | Test: at most one channel transition per window and no loss of records |
| MD18 | An operator command never changes a security state, the roster, a key, the policy or a threshold | Static: no interface from command handling to M-SEC or M-CRY state. Test: no command, valid or invalid, changes a state |
| MD19 | M-LSC parses no evidence record, bundle or command; its only input is the abstract execution request | Static: the M-LSC target includes and links only module/common |

The evaluator applies six rules to the event log of every run, in addition to the predicates of the experiment: no quarantine without a G3 proof (MD7); the same record over several paths counts once (MD3); agents with equal snapshot digests publish equal results (MD8); changing only the ground truth changes no decision (MD9); the same inputs, seed and run number give the same event log (RSD-EXP-10e); and every invariant of Table 5.2 holds.

## 5.3 Tests and formal verification

**Formal verification.** UPPAAL is used only for the platform security state machine [17]. The model is a timed automaton of the machine of Table 4.12, driven by an abstract input alphabet of valid findings at G1 and G2, valid proofs, invalidations of bases and Clean, Adverse and Inconclusive windows, with a clock for the 5 s steps and the minimum durations [18], [19]. Its constants are generated by a script from policy.json, the same file the agents load, and the model, the queries, the policy digest and the results are stored together (RSD-EXP-18). Table 5.3 lists the properties. A model check covers only the modeled abstraction; the C++ implementation is verified separately by the unit tests of Section 4.6 [5, §4.8].

**Table 5.3. Properties of the UPPAAL model.**

| ID | Property | Expected result |
|---|---|---|
| P1 | Quarantine prerequisite | Quarantined is unreachable without a valid proof input |
| P2 | Absorbing quarantine | Once Quarantined, no other state is reachable |
| P3 | Ordinary progression | No transition outside Table 4.12 and at most one ordinary transition per step |
| P4 | Minimum duration | Probation is not entered earlier than 60 s after the first valid Restricted entry or 120 s after the second |
| P5 | Third valid episode | Probation is unreachable after the third valid Restricted entry |
| P6 | Clean windows | Probation and Trusted are entered only after three consecutive Clean windows; an Adverse or Inconclusive window resets the count |
| P7 | Recovery path | From Restricted, Trusted is reached only through Probation or, after all bases become invalid, through Watch |
| P8 | Progress | The model has no deadlock under its declared environment |

**Unit tests.** Each requirement with method T has unit tests in the test suite of its module. Table 5.4 groups them into the test families of the DSD [5, §4.6] and names the requirement groups each family covers.

**Table 5.4. Unit test families and the requirements they cover.**

| Family | Package | Controlled input | Requirement groups |
|---|---|---|---|
| U-01 | M-SIM | Duplicate identifier, unknown reference, invalid schema | RSD-EXP-12, RSD-EXP-13, RSD-IFC-02 |
| U-02 | M-COM | Loss and interruption of links; stale tables | RSD-COM-08, RSD-COM-10 |
| U-03 | M-DEL | Repeated, expired and unacknowledged messages; full queue | RSD-COM-03 to RSD-COM-06 |
| U-04 | M-CRY | Valid and invalid signatures, sessions, IVs, roles | RSD-KEY-01 to RSD-KEY-12 |
| U-05 | M-EVS | The same record over two paths; invalid bundles | RSD-EVS-04, RSD-EVS-05, RSD-EVS-08 |
| U-06 | M-EVS | Equal evidence in different input orders; late records; taint | RSD-EVS-02, RSD-EVS-10 to RSD-EVS-12 |
| U-07 | M-OBS | One root | RSD-FUS-03, RSD-FUS-08 |
| U-08 | M-OBS | Strong opposing contributions in one root | RSD-FUS-04, RSD-FUS-05 |
| U-09 | M-OBS | All seven statuses and the overlaps of their conditions | RSD-FUS-06 to RSD-FUS-10 |
| U-10 | M-MIS backlog | Repeated and multi-window opportunities | RSD-FUS-11, RSD-FUS-12 |
| U-11 | M-MIS backlog | Exhausted episode and later evidence | RSD-FUS-13, RSD-FUS-14 |
| U-12 | M-SEC | Unattributed, insufficient and repeated findings | RSD-SAS-01 to RSD-SAS-05, RSD-SAS-12 |
| U-13 | M-SEC | Permitted and forbidden transitions of both machines | RSD-SAS-06, RSD-SAS-07, RSD-SAS-13 |
| U-14 | M-SEC | Clean, Adverse and Inconclusive sequences; episodes | RSD-SAS-08 to RSD-SAS-11, RSD-SAS-14, RSD-SAS-15 |
| U-15 | M-MIS | Tasks, HOLD, Return and guest requests | RSD-MSN-01 to RSD-MSN-13 |
| U-16 | HOTL | Valid, invalid, expired, inapplicable and repeated commands | RSD-HTL-01 to RSD-HTL-15 |
| U-17 | M-LSC | Requests with each refusal reason and zone timings | RSD-LSC-01 to RSD-LSC-04 |
| U-18 | Replay | Invalid schema, missing identifier, unknown event type | RSD-VIS-01 to RSD-VIS-10, RSD-IFC-03 |

**Integration tests.** Table 5.5 lists the integration tests, which check the chains between modules with fixed inputs [5, §4.7.1].

**Table 5.5. Integration tests.**

| Test | Interfaces | Acceptance criterion |
|---|---|---|
| I-01 Record life cycle | M-DEL → M-CRY → M-EVS → M-OBS, M-SEC | An admitted input is traceable to every result that uses it; a rejected input contributes nothing |
| I-02 Observation and backlog | M-OBS → M-MIS → M-OBS | One backlog update and exactly one final status per claim and step |
| I-03 Security and mission | M-SEC → M-MIS | A permission decision is reflected in the mission outcome (OPP-G2 declined by USV-1) |
| I-04 Late record | M-EVS → staged evaluation → event sink | Derived history corrected; executed events kept (K1) |
| I-05 Supervision | Console → SUP-EP → SATCOM → M-DEL → M-MIS | Delivery, acceptance and application recorded separately for a scripted copy of DP1 to DP4 |
| I-06 Executed replay | Exporter → loader → viewer | Time, identity and displayed state match the recorded events |
| I-07 Independence | Agent inputs and oracle | No expected outcome is reachable from any agent input |

**Replay checks.** Table 5.6 lists the replay checks on small datasets with known content [5, §4.7.1].

**Table 5.6. Replay checks.**

| Check | Controlled input | Expected result |
|---|---|---|
| R-01 Time boundary | An event at 10 000 ms; cursor at 9999 ms, then 10 000 ms | The event is absent at the first position and present at the second |
| R-02 Rewind | Seek to the end and back to an earlier time | The projection equals the one obtained by opening the dataset and seeking to that time directly |
| R-03 Run identity | An event whose run_id differs from the manifest | Load rejected with a run-identity diagnostic; files unchanged |
| R-04 Equal times | Two events with one sim_time and ordered sequences | Both shown in sequence order; repeated seeks give the same projection |
| R-05 Missing identity | A sample of an undeclared platform | Validation failure; no entity is created |
| R-06 Observer selection | Two observers with different assessments at one time | Switching the observer changes only the projection; the dataset is unchanged |
| R-07 Playback controls | Pause and resume | Only the cursor changes; no command is created |
| R-08 Incomplete dataset | Missing or invalid manifest | Playback refused with a diagnostic |

**Reference-run checks.** The predicates of oracle.json implement the acceptance criteria of the requirements with method M, in particular RSD-EXP-04 to RSD-EXP-09 and the expected outcomes of Tables 3.8, 3.11, 3.12 and 3.13. Each predicate names its observer, event type, precondition, time interval and expected value, and the evaluator reports the first differing record of every failed predicate.

## 5.4 Development phases and integration gates

Development proceeds through seven gates. A gate is passed when the acceptance checks of the requirements assigned to it pass in CI; a later gate's acceptance runs are made only after the earlier gates have passed. A check that needs the reference run is made at G5, and a check that needs a module of a later gate is made at that gate; neither holds back the gate to which its requirement is assigned. Table 5.7 defines the gates, and Table 5.8 assigns each requirement group to the gate in which its acceptance check is first required. Gate labels in the issue tracker follow Table 5.8.

**Table 5.7. Integration gates.**

| Gate | Content | Exit criterion |
|---|---|---|
| G0 | Environment: Docker image, toolchain, build targets, static checks, deterministic log format and CI | Every static check of the G0 requirements passes in CI |
| G1 | Schemas and small scenario: scenario, observation, oracle, event and replay schemas; record encoding; provisioning; a small scenario through the evaluation cycle | Schema validation, encoding comparisons and small-scenario tests pass |
| G2 | Delivery, sample replay and viewer: network stack, channel model, delivery, connectivity, reconciliation and SATCOM model; a sample dataset in the viewer | Network tests, the OLSR pre-test and R-01 to R-08 on the sample dataset pass |
| G3 | Independent module tests: cryptography, evidence, fusion, security, mission, supervision and local safety | Unit tests of the G3 requirements pass |
| G4 | Policy and scenario fixing: policy.json and the reference scenario files frozen; oracle predicates committed with their digests; UPPAAL properties checked with the frozen policy | Digests committed before any acceptance run; P1 to P8 satisfied |
| G5 | Integration: the reference run with the commands of the session card entered by scripted console input, I-01 to I-07, the reference-run predicates and the resource and decision metrics | Every G5 predicate is PASS |
| G6 | Demonstration: the recorded human session, a run separate from the reference run, its replay and the demonstration list of Section 5.7 | The replay reproduces the session's run event log; the predicates of the branches chosen in the session pass; every demonstration item is present in the dataset |

**Table 5.8. Assignment of requirement groups to gates.**

| Gate | Requirements whose acceptance check belongs to the gate |
|---|---|
| G0 | RSD-ARC-01, RSD-ARC-02, RSD-ARC-03, RSD-KEY-01, RSD-EXP-10, RSD-EXP-17, RSD-EXP-19, RSD-IFC-05 |
| G1 | RSD-ARC-05, RSD-ARC-06, RSD-KEY-02, RSD-KEY-09, RSD-EVS-01, RSD-EVS-02, RSD-EVS-03, RSD-EVS-04, RSD-EVS-09, RSD-MSN-01, RSD-HTL-01, RSD-EXP-01, RSD-EXP-02, RSD-EXP-12, RSD-EXP-13, RSD-EXP-14, RSD-EXP-16, RSD-VIS-02, RSD-IFC-01, RSD-IFC-02, RSD-IFC-03, RSD-IFC-04, RSD-IFC-06, RSD-IFC-07, RSD-PRF-01 |
| G2 | RSD-COM-01, RSD-COM-02, RSD-COM-03, RSD-COM-04, RSD-COM-05, RSD-COM-06, RSD-COM-07, RSD-COM-08, RSD-COM-09, RSD-COM-10, RSD-COM-11, RSD-KEY-12, RSD-EVS-06, RSD-HTL-12, RSD-HTL-13, RSD-HTL-14, RSD-VIS-01, RSD-VIS-03, RSD-VIS-04, RSD-VIS-05, RSD-VIS-06, RSD-VIS-07, RSD-VIS-08, RSD-VIS-09, RSD-VIS-10 |
| G3 | RSD-ARC-04, RSD-KEY-03, RSD-KEY-04, RSD-KEY-05, RSD-KEY-06, RSD-KEY-07, RSD-KEY-08, RSD-KEY-10, RSD-KEY-11, RSD-EVS-05, RSD-EVS-07, RSD-EVS-08, RSD-EVS-10, RSD-EVS-11, RSD-EVS-12, RSD-EVS-13, RSD-EVS-14, RSD-FUS-01, RSD-FUS-02, RSD-FUS-03, RSD-FUS-04, RSD-FUS-05, RSD-FUS-06, RSD-FUS-07, RSD-FUS-08, RSD-FUS-09, RSD-FUS-10, RSD-FUS-11, RSD-FUS-12, RSD-FUS-13, RSD-FUS-14, RSD-SAS-01, RSD-SAS-02, RSD-SAS-03, RSD-SAS-04, RSD-SAS-05, RSD-SAS-06, RSD-SAS-07, RSD-SAS-08, RSD-SAS-09, RSD-SAS-10, RSD-SAS-11, RSD-SAS-12, RSD-SAS-13, RSD-SAS-14, RSD-SAS-15, RSD-MSN-02, RSD-MSN-03, RSD-MSN-04, RSD-MSN-05, RSD-MSN-06, RSD-MSN-07, RSD-MSN-08, RSD-MSN-09, RSD-MSN-10, RSD-MSN-11, RSD-MSN-12, RSD-MSN-13, RSD-HTL-02, RSD-HTL-03, RSD-HTL-04, RSD-HTL-05, RSD-HTL-06, RSD-HTL-07, RSD-HTL-08, RSD-HTL-09, RSD-HTL-10, RSD-HTL-15, RSD-LSC-01, RSD-LSC-02, RSD-LSC-03, RSD-LSC-04 |
| G4 | RSD-EXP-15, RSD-EXP-18 |
| G5 | RSD-EXP-03, RSD-EXP-04, RSD-EXP-05, RSD-EXP-06, RSD-EXP-07, RSD-EXP-08, RSD-EXP-09, RSD-EXP-11, RSD-PRF-02, RSD-PRF-03, RSD-PRF-04 |
| G6 | RSD-HTL-11, RSD-EXP-20 |

## 5.5 Traceability and coverage

Traceability is kept in the file traceability.csv in the repository. Each row links one atomic requirement to the decision it restates, the DSD section it makes verifiable, the module that implements it, the check that verifies it, its status and the path to its evidence (commit, run identity and seed). A requirement with several checks has several rows. The register is checked in CI: every atomic requirement of this document has at least one check, and every check names an existing requirement. Table 5.9 shows how the sections of the DSD are covered.

**Table 5.9. Coverage of the DSD by the requirement areas.**

| DSD section | Topic | Requirement areas |
|---|---|---|
| §2, §3.1 | Architecture, main module, life cycle | ARC, EXP |
| §3.2 | Communication and delivery | COM |
| §3.3 | Identity and cryptography | KEY |
| §3.4 | Evidence store and deterministic evaluation | EVS |
| §3.5 | Observation fusion and verification backlog | FUS |
| §3.6 | Security assessment | SAS |
| §3.7 | Fixed mission and guest participation | MSN |
| §3.8 | Human-on-the-Loop and simplified SATCOM | HTL |
| §3.9 | Local safety | LSC |
| §3.10 | Simulation harness and ground-truth isolation | EXP |
| §3.11, §3.12 | Replay dataset and viewer | VIS |
| §3.13 | Internal interfaces | IFC, ARC |
| §4 | Testing design | Chapter 5, EXP, PRF |

## 5.6 Validation and verification status

Approval, implementation and verification are recorded separately. Every requirement of this version restates a decision taken by the project team between 11 and 14 December 2026, and the document takes effect when it is merged to the main branch of the repository. Implementation progress is tracked per requirement in the issue tracker. At the merge of this version no requirement is recorded as verified: a check that passed against earlier text is run again against the text of this version before the requirement is marked verified. Table 5.10 summarizes the status by area.

**Table 5.10. Status of the requirements at the merge of this version.**

| Area | Code | Atomic requirements | Restating an approved decision | Verified at merge |
|---|---|---|---|---|
| System architecture | ARC | 28 | 28 | 0 |
| Communication and delivery | COM | 54 | 54 | 0 |
| Identity and cryptography | KEY | 55 | 55 | 0 |
| Evidence store and deterministic evaluation | EVS | 63 | 63 | 0 |
| Observation fusion and verification backlog | FUS | 47 | 47 | 0 |
| Security assessment and responses | SAS | 66 | 66 | 0 |
| Mission execution and guest participation | MSN | 71 | 71 | 0 |
| Human-on-the-Loop supervision and simplified SATCOM | HTL | 73 | 73 | 0 |
| Local safety | LSC | 14 | 14 | 0 |
| Simulation harness and reference experiment | EXP | 86 | 86 | 0 |
| Replay dataset and viewer | VIS | 42 | 42 | 0 |
| Interfaces and data formats | IFC | 30 | 30 | 0 |
| Performance and resource limits | PRF | 14 | 14 | 0 |
| Total | | 643 | 643 | 0 |

## 5.7 Demonstration acceptance scope

The final demonstration replays the recorded human session. It is complete when the recorded dataset contains each of the following, each established by its checks before the demonstration:

- the acceptance conditions of the reference run (RSD-EXP-04), including S4 and S5 with their separate test subjects, which are also covered by unit tests;
- the results of the commands of the four decision points, including the declined guest request of DP4;
- the SATCOM outage and the RESUME that waited in the queue during it;
- the guest participation of OPP-G1 from the host's acceptance to its end;
- the Return of USV-7 with its waits for local safety and its arrival;
- a switch between observers that shows two different local views of one platform;
- the replay checks R-01 to R-08.

Table 5.11 links each item to the input that produces it, the evidence that establishes it and the time at which the viewer shows it (RSD-EXP-20).

**Table 5.11. Demonstration checklist.**

| Item | Input | Expected evidence | Viewer time | Evidence file |
|---|---|---|---|---|
| Channel recovery and three restriction episodes | S1, S2, S6 | Flagged, Limited and Normal for UAV-6's channel; the S6 sequence of Table 3.8 | 05:10–12:45 | events.jsonl |
| Late records, partition and equivocation | S7, partition, S3 | Late K1 records; different views of UAV-11 in groups A and C; K5 and K7 corrections | 14:02.5–19:00 | events.jsonl |
| Test-subject proofs | S4, S5 | Quarantine of TEST-S4 and TEST-S5 in UAV-4's test-subject view | 19:35 and 21:35 | events.jsonl |
| Exhausted verification budget | K4, OPP-V1 to OPP-V3 | Budget 2, 1 and 0, then Unknown | 21:05–25:05 | events.jsonl |
| HOLD and guest participation | DP1, DP2 | HOLD results; OPP-G1 from the host's acceptance to its end | 23:00–26:30 | events.jsonl |
| Outage and delayed RESUME | DP3, SATCOM outage | RESUME first sent at 26:02.5 and applied at 26:05 | 25:02.5–26:15 | events.jsonl |
| ABORT, refusals and Return | DP4, Z1 | OPP-G2 declined; refusals of USV-7's Return; arrival at 28:57.623 | 27:00–28:57.623 | events.jsonl |
| Observer switch and replay checks | R-01 to R-08 | Two views of UAV-11 at 16:00; replay checks passed | 16:00 and the whole run | events.jsonl, test_results.json |

An item whose event is missing from the dataset is reported as missing; the demonstration is not marked complete on the basis of a display alone.

# 6 Assumptions, Limitations and Exclusions

## 6.1 Assumptions

The requirements and the guarantees of Section 6.2 rest on the assumptions of Table 6.1. A result obtained in TULPAR holds under these assumptions and is not claimed beyond them.

**Table 6.1. Assumptions.**

| ID | Assumption | Requirements that rely on it |
|---|---|---|
| AS-01 | Synthetic sensing: every reference profile detects an existing contact with probability 0.95 and reports a non-existing one with probability 0.05; observations are fixed inputs, not physical measurements | RSD-FUS-02 |
| AS-02 | Independence: reports of one claim from different combinations of sensor profile and build class, with no declared common cause, are independent | RSD-FUS-03 |
| AS-03 | Processing takes no logical time; only the network and mobility models advance the logical clock | RSD-PRF-01 |
| AS-04 | The scenario is fixed: no event affects the run other than the inputs declared in scenario.json, observations.jsonl, operator_trace.jsonl and harness.json | RSD-EXP-03, RSD-EXP-13 |
| AS-05 | The provisioning authority is trustworthy before the run, and the signed provisioning package is correct when it is loaded | RSD-KEY-02 |
| AS-06 | The private key of a platform is used only by that platform's agent; misbehavior is exercised through the subject's own agent and key or, for S3, S4 and S5, through the test signer | RSD-KEY-06, RSD-EXP-02 |
| AS-07 | OP-1 and OP-2 are two different persons who hold their own keys | RSD-KEY-08 |
| AS-08 | Botan 3.13.0 implements the selected algorithms correctly, as checked with published test vectors | RSD-KEY-01 |
| AS-09 | The loss matrix produces the declared link pattern, and OLSR converges within the time left after each scheduled change, as the pre-test confirms | RSD-COM-02 |
| AS-10 | The SATCOM links have the fixed delay and rate of the model and fail only in the scheduled outage | RSD-HTL-12, RSD-HTL-13 |
| AS-11 | Misbehavior in the reference run is confined to the declared subjects of each experiment type: UAV-6 in S1, USV-4 in S2 and S6, UAV-11 in S3 and the test identities in S4 and S5 | RSD-EXP-04 to RSD-EXP-08 |

## 6.2 Guarantees and their boundaries

Under the assumptions of Section 6.1, the requirements give the guarantees of Table 6.2. The boundary column states where each guarantee ends.

**Table 6.2. Guarantees and their boundaries.**

| ID | Guarantee | Boundary |
|---|---|---|
| GU-01 | No platform is quarantined without a proof that carries the platform's own valid signature (RSD-SAS-05c) | Holds for any number of colluding platforms; a key used by someone other than its holder would quarantine the holder (AS-06) |
| GU-02 | Two agents with the same admitted evidence and policy reach the same results for the same window (RSD-ARC-05, MD8) | Agents with different evidence may legitimately reach different results |
| GU-03 | A record counts once, whatever the number of paths over which it arrives (MD3) | Reports with different content are different records even if they describe the same event |
| GU-04 | A single root never corroborates or confirms a claim (MD6) | Two or more colluding roots can corroborate a false claim (Section 6.3) |
| GU-05 | No operator command changes a security state or bypasses local safety (MD18, RSD-LSC-03) | An authorized pair of operators can still stop, end or request predefined activities |
| GU-06 | Local safety is evaluated in every security state (MD10) | Local safety checks the declared area, land and zones only; it is not collision avoidance |
| GU-07 | A supervision outage does not stop local evaluation (RSD-HTL-13c) | Commands issued during an outage may arrive late or expire in the queue |
| GU-08 | Silence never restores permissions, and a third valid restriction ends normal recovery for the run (RSD-SAS-08, RSD-SAS-09) | A participant that misbehaves only in ways that produce no finding is not restricted |
| GU-09 | The replay shows, for the selected observer and time, only information recorded at or before that time (RSD-VIS-07) | The retrospective view, when selected, is labeled and shows corrected history |
| GU-10 | Two runs with the same inputs, seed, run number and build produce identical event logs (RSD-EXP-10e) | A change of any input, of the build or of a library version may change the log, which the manifest records |

## 6.3 Known limitations

The design accepts the following limitations. Each is a consequence of a decision recorded in Chapter 4, and none is hidden by the acceptance criteria.

- **Deterministic randomness.** Cryptographic randomness comes from a generator seeded by the run seed. This makes runs repeatable but gives no secrecy against anyone who knows the seed; it is not a random bit generator in the sense of SP 800-90A [47] and has no value outside the simulation (RSD-KEY-07).
- **Build classes.** The build classes E, I and R are labels used to separate independence roots. They do not represent separately compiled or hardened binaries and say nothing about real software diversity (Section 1.4).
- **Channel model.** The loss matrix fixes which pairs can communicate. It models no distance, no interference and no radio range, and the received powers of −40 dBm and −160 dBm are consequences of the declared values, not predictions (RSD-COM-02).
- **Synthetic area.** The area, the land square and the zones are synthetic. Their display near Marmara Island carries no geographic claim (Section 1.4).
- **Digest prefix.** Digests compare only an 8-byte prefix of the list digest per origin, and no periodic full comparison is made. A collision of this prefix would hide a difference until the digest changes again; deliberate collisions are outside the threat model (RSD-EVS-06).
- **Equivocation detection.** An equivocation is detected only when one agent holds both conflicting headers. An origin that sends different bundles into two separated parts of the network is detected only after the parts reconnect and the bundles meet (Section 3.11.4).
- **Colluding roots.** Two or more colluding platforms with different roots can corroborate a false claim or produce an F1 finding against an honest channel, which can limit that channel. Such collusion cannot cause a quarantine (GU-01), and the channel recovers when independent evidence agrees with it.
- **On-off behavior.** The recovery policy limits how often a participant can regain its permissions, but it does not detect every alternating pattern. A participant whose misbehavior produces only weak or unverifiable evidence is not restricted by repetition alone [31].
- **Recovery needs activity.** Recovery from an F2 concern requires new findings of the subject that are verified as supported. A restricted platform that publishes no findings remains restricted, because silence is not Clean (RSD-SAS-08).
- **Processing time.** Computation takes no logical time, so the cost of signing, verification and recomputation is reported as host measurements only (RSD-PRF-01).
- **One run.** The reference run is one deterministic run with one seed. Its network measurements describe this run and this channel model and support no statistical statement (RSD-EXP-11).
- **Fixed parameters.** The summary period of 30 s, the queue size of 2 MiB, the three sends at 2 s intervals, the minimum durations of 60 s and 120 s and the budget of three opportunities are fixed reference values chosen for the experiment; they are not optimized values.
- **Delivery.** Delivery is not guaranteed. A command may never reach a recipient, and the console then shows its result as unknown (RSD-HTL-09).
- **Human session.** The study records one session with two operators. It demonstrates the supervision mechanism and does not evaluate human performance.
- **Formal model.** The UPPAAL model covers the platform state machine only. The network, cryptography, fusion and mission logic are verified by tests, not by model checking (Section 5.3).

## 6.4 What this document does not claim

This document makes no claim of operational certification and none about real radio, vehicle, satellite or cryptographic hardware performance. It makes no claim about the accuracy of any physical sensor, about the detection of every attack, or about resistance to attacks on the radio channel, the operating system or the hardware. Simulation in ns-3 is not hardware validation, and the SIMDIS display is a visualization of recorded results, not evidence. Türksat 5B is used only as a label in the display; no satellite, orbit or antenna is modeled. The library-backed algorithms are tested for correct use, which is not a certification of the system's security.

## 6.5 Excluded features

The features of Table 6.3 are outside this version. Each exclusion is a decision of the project, taken to keep the study focused on the four questions of Section 1.2 and verifiable within the project's resources.

**Table 6.3. Features excluded from this version.**

| Feature | Reason for the exclusion |
|---|---|
| Jamming and its detection | Requires a physical-layer interference model that the loss matrix does not provide |
| Command ship and physical headquarters | Replaced by pre-mission provisioning and one logical supervision endpoint |
| Connectivity repair, predicted contacts and relay restrictions | Require route planning or movement that the fixed plan does not include |
| Task tendering, auctions and dynamic task allocation | A separate research problem; the plan is fixed |
| PRIORITY command | Has no use in a fixed plan; the command set is HOLD, RESUME, ABORT and SUPPORT |
| Designated gateways and multiple supervision endpoints | One endpoint with one link per platform covers supervision |
| Beacon, liveness signal and safety envelope of the local safety controller | Local safety is an abstract check of execution requests |
| Separation distances and collision avoidance | No physical motion or vehicle model |
| Containment of a common-mode compromise | Requires real build diversity and attestation |
| Boot quotes and hardware attestation | No hardware is modeled |
| Group keys, key epochs and revocation records | Pairwise sessions and local quarantine make them unnecessary (deviation D3) |
| Per-hop routing, per-hop keys and a neighbor discovery protocol of TULPAR | Routing is provided by OLSR |
| Supersession of records | Records are immutable; corrections use new evidence (deviation D2) |
| Live viewer connection and commands issued from the viewer | The viewer replays completed runs only |
| Monte Carlo repetition and statistical experiments | Verification is deterministic with zero tolerance |
| Physical sensors, real vehicle control, real satellite links and binary diversification | The study is a software simulation |

## 6.6 Optional items and future work

This version contains no optional requirement: every requirement of Chapter 4 is CORE. The following topics are left to future work. Each would need new requirements, new decisions and new verification before it could enter the scope:

- evaluation over many seeds, channel profiles and attack placements, with a statistical analysis of detection and false-restriction rates;
- distance-based propagation and mobility-dependent links, so that partitions arise from motion rather than from a schedule;
- dynamic task allocation and connectivity repair, studied together with their security implications;
- containment of a common-mode compromise with real build diversity and attestation;
- hardware-backed keys and the treatment of a key used by someone other than its holder;
- a live connection between the simulation and the viewer, including operator input from the viewer;
- a study of operator decisions with several participants and sessions;
- supersession of records and its interaction with late-record correction;
- jamming and other attacks on the radio channel.

# References

[1] I. Bae and J. Hong, "Survey on the developments of unmanned marine vehicles: Intelligence and cooperation," Sensors, vol. 23, no. 10, Art. no. 4643, 2023, doi: 10.3390/s23104643.

[2] O. Ceviz, S. Sen and P. Sadioglu, "A survey of security in UAVs and FANETs: Issues, threats, analysis of attacks, and solutions," arXiv:2306.14281, 2023, doi: 10.48550/arXiv.2306.14281.

[3] ns-3 Project, "ns-3 network simulator," release ns-3.49, Model Library documentation and source code, https://www.nsnam.org.

[4] U.S. Naval Research Laboratory, "SIMDIS SDK," release 1.25, GitHub repository, https://github.com/USNavalResearchLaboratory/simdissdk.

[5] Ö. C. Güngör, C. Karabulut, B. Mursal, B. S. Mıynat and Ç. Mesci, "TULPAR Design Specifications Document," COMP4910 Senior Design Project 1, Department of Computer Engineering, Yaşar University, İzmir, Dec. 2026.

[6] IEEE, "IEEE Standard for Information Technology — Telecommunications and Information Exchange between Systems — Local and Metropolitan Area Networks — Specific Requirements — Part 11: Wireless LAN Medium Access Control (MAC) and Physical Layer (PHY) Specifications," IEEE Std 802.11-2020, 2021.

[7] T. Clausen and P. Jacquet, "Optimized link state routing protocol (OLSR)," RFC 3626, 2003, doi: 10.17487/RFC3626.

[8] J. Lloyd et al., "Botan: Crypto and TLS for modern C++," release 3.13.0, https://botan.randombit.net.

[9] NIST, "Module-lattice-based key-encapsulation mechanism standard," FIPS 203, 2024, doi: 10.6028/NIST.FIPS.203.

[10] NIST, "Module-lattice-based digital signature standard," FIPS 204, 2024, doi: 10.6028/NIST.FIPS.204.

[11] M. Dworkin, "Recommendation for block cipher modes of operation: Galois/Counter Mode (GCM) and GMAC," NIST SP 800-38D, 2007, doi: 10.6028/NIST.SP.800-38D.

[12] NIST, "Secure Hash Standard (SHS)," FIPS 180-4, 2015, doi: 10.6028/NIST.FIPS.180-4.

[13] H. Krawczyk, M. Bellare and R. Canetti, "HMAC: Keyed-hashing for message authentication," RFC 2104, 1997, doi: 10.17487/RFC2104.

[14] H. Krawczyk and P. Eronen, "HMAC-based extract-and-expand key derivation function (HKDF)," RFC 5869, 2010, doi: 10.17487/RFC5869.

[15] T. Bray, Ed., "The JavaScript Object Notation (JSON) data interchange format," RFC 8259, 2017, doi: 10.17487/RFC8259.

[16] JSON Lines, "JSON Lines text format documentation," https://jsonlines.org.

[17] UPPAAL model checker, version 5.0.0, 2023, https://uppaal.org.

[18] R. Alur and D. L. Dill, "A theory of timed automata," Theoretical Computer Science, vol. 126, no. 2, pp. 183–235, 1994, doi: 10.1016/0304-3975(94)90010-8.

[19] G. Behrmann, A. David and K. G. Larsen, "A tutorial on UPPAAL," in Formal Methods for the Design of Real-Time Systems (SFM-RT 2004), Lecture Notes in Computer Science, vol. 3185, Springer, 2004, pp. 200–236, doi: 10.1007/978-3-540-30080-9_7.

[20] O. Cornut and contributors, "Dear ImGui," source and documentation, https://github.com/ocornut/imgui.

[21] P. L'Ecuyer, "Good parameters and implementations for combined multiple recursive random number generators," Operations Research, vol. 47, no. 1, pp. 159–164, 1999.

[22] P. L'Ecuyer, R. Simard, E. J. Chen and W. D. Kelton, "An object-oriented random-number package with many long streams and substreams," Operations Research, vol. 50, no. 6, pp. 1073–1075, 2002, doi: 10.1287/opre.50.6.1073.358.

[23] S. Rose, O. Borchert, S. Mitchell and S. Connelly, "Zero trust architecture," NIST SP 800-207, 2020, doi: 10.6028/NIST.SP.800-207.

[24] A. Haeberlen, P. Kouznetsov and P. Druschel, "PeerReview: Practical accountability for distributed systems," in Proc. 21st ACM Symposium on Operating Systems Principles (SOSP '07), 2007, pp. 175–188, doi: 10.1145/1294261.1294279.

[25] L. Lamport, R. Shostak and M. Pease, "The Byzantine generals problem," ACM Transactions on Programming Languages and Systems, vol. 4, no. 3, pp. 382–401, 1982.

[26] C. Cachin, R. Guerraoui and L. Rodrigues, Introduction to Reliable and Secure Distributed Programming, 2nd ed. Berlin, Germany: Springer, 2011, doi: 10.1007/978-3-642-15260-3.

[27] J. R. Douceur, "The Sybil attack," in Peer-to-Peer Systems (IPTPS 2002), Lecture Notes in Computer Science, vol. 2429, Springer, 2002, pp. 251–260, doi: 10.1007/3-540-45748-8_24.

[28] J.-H. Cho, A. Swami and I.-R. Chen, "A survey on trust management for mobile ad hoc networks," IEEE Communications Surveys & Tutorials, vol. 13, no. 4, pp. 562–583, 2011, doi: 10.1109/SURV.2011.092110.00088.

[29] A. Jøsang, R. Ismail and C. Boyd, "A survey of trust and reputation systems for online service provision," Decision Support Systems, vol. 43, no. 2, pp. 618–644, 2007, doi: 10.1016/j.dss.2005.05.019.

[30] S. Marti, T. J. Giuli, K. Lai and M. Baker, "Mitigating routing misbehavior in mobile ad hoc networks," in Proc. 6th Annual International Conference on Mobile Computing and Networking (MobiCom 2000), 2000, pp. 255–265, doi: 10.1145/345910.345955.

[31] Y. Chae, L. DiPippo and Y. L. Sun, "Trust management for defending on-off attacks," IEEE Transactions on Parallel and Distributed Systems, vol. 26, no. 4, pp. 1178–1191, 2015, doi: 10.1109/TPDS.2014.2317719.

[32] Z. Chair and P. K. Varshney, "Optimal data fusion in multiple sensor detection systems," IEEE Transactions on Aerospace and Electronic Systems, vol. AES-22, no. 1, pp. 98–101, 1986, doi: 10.1109/TAES.1986.310699.

[33] H. L. Van Trees, Detection, Estimation, and Modulation Theory, Part I. New York, NY, USA: Wiley, 1968.

[34] B. Kailkhura, Y. S. Han, S. Brahma and P. K. Varshney, "Asymptotic analysis of distributed Bayesian detection with Byzantine data," IEEE Signal Processing Letters, vol. 22, no. 5, pp. 608–612, 2015, doi: 10.1109/LSP.2014.2365196.

[35] J. Llinas, C. Bowman, G. Rogova, A. Steinberg, E. Waltz and F. White, "Revisiting the JDL data fusion model II," in Proc. 7th International Conference on Information Fusion (FUSION 2004), Stockholm, Sweden, 2004, vol. 2, pp. 1218–1230.

[36] V. Cerf, S. Burleigh, A. Hooke, L. Torgerson, R. Durst, K. Scott, K. Fall and H. Weiss, "Delay-tolerant networking architecture," RFC 4838, 2007, doi: 10.17487/RFC4838.

[37] K. Fall, "A delay-tolerant network architecture for challenged internets," in Proc. ACM SIGCOMM, 2003, pp. 27–34.

[38] S. Burleigh, K. Fall and E. Birrane, "Bundle protocol version 7," RFC 9171, 2022, doi: 10.17487/RFC9171.

[39] A. Demers, D. Greene, C. Hauser, W. Irish, J. Larson, S. Shenker, H. Sturgis, D. Swinehart and D. Terry, "Epidemic algorithms for replicated database maintenance," in Proc. 6th Annual ACM Symposium on Principles of Distributed Computing (PODC '87), 1987, pp. 1–12.

[40] M. Shapiro, N. Preguiça, C. Baquero and M. Zawirski, "Conflict-free replicated data types," in Stabilization, Safety, and Security of Distributed Systems (SSS 2011), Lecture Notes in Computer Science, vol. 6976, Springer, 2011, pp. 386–400, doi: 10.1007/978-3-642-24550-3_29.

[41] S. Gilbert and N. Lynch, "Brewer's conjecture and the feasibility of consistent, available, partition-tolerant web services," ACM SIGACT News, vol. 33, no. 2, pp. 51–59, 2002, doi: 10.1145/564585.564601.

[42] R. Ross, V. Pillitteri, R. Graubart, D. Bodeau and R. McQuaid, "Developing cyber-resilient systems: A systems security engineering approach," NIST SP 800-160 Vol. 2 Rev. 1, 2021, doi: 10.6028/NIST.SP.800-160v2r1.

[43] L. Sha, "Using simplicity to control complexity," IEEE Software, vol. 18, no. 4, pp. 20–28, 2001, doi: 10.1109/MS.2001.936213.

[44] R. Parasuraman, T. B. Sheridan and C. D. Wickens, "A model for types and levels of human interaction with automation," IEEE Transactions on Systems, Man, and Cybernetics — Part A: Systems and Humans, vol. 30, no. 3, pp. 286–297, 2000, doi: 10.1109/3468.844354.

[45] L. Lamport, "Time, clocks, and the ordering of events in a distributed system," Communications of the ACM, vol. 21, no. 7, pp. 558–565, 1978, doi: 10.1145/359545.359563.

[46] ISO/IEC/IEEE, "Systems and software engineering — Life cycle processes — Requirements engineering," ISO/IEC/IEEE 29148:2018, 2018.

[47] E. Barker and J. Kelsey, "Recommendation for random number generation using deterministic random bit generators," NIST SP 800-90A Rev. 1, 2015, doi: 10.6028/NIST.SP.800-90Ar1.

[48] National Imagery and Mapping Agency, "Department of Defense World Geodetic System 1984: Its definition and relationships with local geodetic systems," NIMA TR8350.2, 3rd ed., 2000.
