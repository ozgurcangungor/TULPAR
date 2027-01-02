# Run event log: events and fields (TULPAR-513)

**Status:** Approved by Özgür Can Güngör. Section 6 lists the decisions.

This document defines every line of `eventlog.jsonl` (RSD-IFC-07c). The producing modules, the exporter, the evaluator with its oracle and the viewer use the names given here. Three files belong together:

| File | Content |
|---|---|
| `run-event-log.md` | Meaning of the events and fields, producers and rules |
| `run-event.schema.json` | Names, types, permitted values and mandatory fields of the 20 event types, machine-readable |
| `run-event.examples.jsonl` | Made-up example lines that cover every event type; no run produced them |

Where this document and the RSD differ, the RSD governs. A name marked **(n)** is given by this document because the RSD describes the value in words and fixes no name.

## 1. One line

Each line is one JSON object. Its fields stand in the order of the schema, and so do the fields of every payload; a field that does not apply is absent (RSD-IFC-06a, RSD-VIS-02e).

| Field | Meaning |
|---|---|
| `schema_version` | 1 |
| `run_id` | RunId, 96 lowercase hexadecimal characters |
| `sequence` | Strictly increasing in file order; orders events of equal time |
| `sim_time` | Logical time in integer milliseconds |
| `event_type` | One of the 20 types of Section 2 |
| `platform_id` | The platform that the event is about |
| `observer_id` | The agent that decided or recorded the event |
| `subject_id` | The platform that the observer assesses |
| `policy_version` | PolicyId, the SHA-384 digest of the policy file in 96 lowercase hexadecimal characters (RSD-IFC-01c, 01d); mandatory in the decision events of Section 2 |
| `reason_refs` | RecordIds, or sequence numbers of earlier decision events, that determined the decision; no fixed limit (RSD-EVS-13) |
| `payload` | The fields of the event type |

When an agent records an event about itself, `platform_id` and `observer_id` are equal. In a `GuestOutcome`, `platform_id` is the guest and `observer_id` is the host or the guest that keeps the record (RSD-MSN-09a).

All numbers are integers. Names state the unit: `Mm` is millimeters, `Mdeg` thousandths of a degree, `Ms` milliseconds. Log-likelihood values (`sum`, `positiveSum`, `negativeSum`, `contribution`) are in units of 1/1000 (RSD-IFC-01b).

## 2. Event types

The first 14 types form the replay catalog (RSD-VIS-02b) and appear in `events.jsonl` too. The other six appear only in `eventlog.jsonl` (RSD-IFC-07b). "Decision" marks the types with a mandatory `policy_version`.

| Event type | Producer | Decision | Written when | RSD |
|---|---|---|---|---|
| `PlatformSample` | M-SIM | | Every second from 0 s to 1805 s | VIS-02g, VIS-03a, VIS-04a |
| `LocalSecurityAssessment` | M-SEC | Yes | The state of a subject changes, or a restriction episode starts or ends | EVS-14, KEY-09c |
| `ChannelStateChange` | M-SEC | Yes | The state of a sensor channel changes | VIS-02b |
| `ObservationEvaluation` | M-OBS | Yes | A value of a claim result changes | FUS-02d, FUS-05a, EVS-13a |
| `BacklogUpdate` | M-MIS | | Need, budget or used opportunity changes | FUS-11, FUS-12 |
| `MissionOutcome` | M-MIS | | A task status or the outcome of the Return changes | MSN-02h |
| `GuestOutcome` | M-MIS | | The host's or the guest's record of a request changes | MSN-09a |
| `ConnectivityLog` | M-COM, M-MIS | | See Section 3.5 | COM-08, COM-09a |
| `SatcomEvent` | M-DEL | | The SATCOM link of the platform changes | VIS-10f |
| `OperatorInput` | M-SIM | | The operators decide at a decision point, "no command" included | HTL-11, EXP-09e |
| `OperatorOutcome` | M-DEL, M-EVS, M-MIS | | A delivery, acceptance or application result of a command is known | HTL-08a |
| `SafetyDecision` | M-LSC | Yes | Every answer of M-LSC to an execution request | MSN-05 |
| `HistoryCorrection` | M-EVS, M-OBS, M-SEC, M-MIS | | A late record changes a past result | EVS-10d, EVS-14c |
| `Diagnostic` | Every module | | See Section 3.8 | VIS-02b |
| `RecordAdmission` | M-EVS | | Every received or own record is admitted, recognized as a duplicate or rejected | IFC-07d, EVS-01b |
| `MessageDelivery` | M-DEL | | The state of a C1, C2 or C3 message changes at its sender, or the message reaches a receiver | COM-05a, IFC-07b |
| `Reconciliation` | M-EVS | | A digest differs, or a full list or a pull is sent | IFC-07b |
| `SessionSetup` | M-CRY | | A set-up attempt starts, succeeds or fails | IFC-07b |
| `SupervisionMessage` | M-MIS | | A Summary or Receipt is created | HTL-10b, IFC-07b |
| `SnapshotDigest` | M-EVS | | Once for each agent and step | IFC-07b |

`events.jsonl` keeps the `sequence` of `eventlog.jsonl`; gaps are permitted (RSD-VIS-02c). `reason_refs` and `correctedSequence` therefore name the same event in both files. A RecordId in `reason_refs` resolves in `eventlog.jsonl`, because `RecordAdmission` is not part of `events.jsonl`.

At t = 0 every initial state is written once (RSD-VIS-04b): the task status NotStarted of every task, the connectivity class and SATCOM state of every platform, every link of the `Physical` view and, for every observer, the state of every other platform and its sensor channel and the result of every claim. Before any evidence the status of a claim is Reported, because no other row of RSD Table 4.7 holds; all its numbers are 0 and `roots` is empty. An initial event has no `window`. A backlog episode, a guest request and a command have no initial state.

`SafetyDecision` is written for every request and not only on a change, because the reference run counts 11 equal refusals (RSD-MSN-05c).

## 3. Payload fields that need an explanation

The schema lists all fields. This section explains those whose meaning the name does not give.

### 3.1 Security

- `LocalSecurityAssessment.grade`: G1, G2 or G3 of the basis of the state.
- `view`: `TestSubject` **(n)** marks an assessment of TEST-S4 or TEST-S5, which is kept outside the 342 platform relationships (RSD-KEY-09c). Otherwise the field is absent.
- `episode`: present in the start and the end event of a restriction episode. `boundary` is `Start` or `End` **(n)**; `endTimeMs` is null while the episode is open (RSD-EVS-14b). `observer_id` and `subject_id` of the line are the observerId and subjectId that RSD-EVS-14a requires.

### 3.2 Claims and backlog

- `ObservationEvaluation.status` is one of the seven claim statuses. `Pending` is not among them: it is the `need` of a `BacklogUpdate`.
- `positiveRoots` and `negativeRoots` are n+ and n−; `positiveModalities` and `negativeModalities` are m+ and m− (RSD-FUS-05a).
- `roots` lists every independent root with its key, its selected contribution and the RecordIds of that contribution. A root whose contribution is zero by conflict lists both opposing records (RSD-EVS-13a) and no `modality`.
- `root` is the key as text: `<sensorProfileId>/<buildClass>` or `cause:<commonCauseTag>` **(n)**.
- `BacklogUpdate.opportunityId` names the verification opportunity that consumed the last budget unit.

### 3.3 Mission

- `MissionOutcome` carries either `taskId` or `movement` = `Return`.
- `reason` for the cases that the RSD describes only in words **(n)**: `StartConditionsMet`, `WaypointsCompleted`, `DeadlinePassed`; and for Deferred: `HoldActive`, `PredecessorNotTerminal`, `LocalSafetyRefusal`, `PermissionMissing`, `SessionMissing`.
- `previousState` and `reason` stand in every task status change (RSD-MSN-02h) and are absent only in the initial state at t = 0.
- `lastRefusal`: the last reason of M-LSC in a `ReturnBlocked`.
- `GuestOutcome.requestId` is the CommandId of the SUPPORT.

### 3.4 Commands

Each result has its `layer` (RSD-HTL-08a), and the three layers are separate events:

| `layer` | Recorded by | Permitted `result` | `reason` |
|---|---|---|---|
| `Delivery` | SUP-EP's M-DEL | Queued, Submitted, Deferred, Delivered, Expired, Rejected, Failed | DeliveryFailureReason with Failed |
| `Acceptance` | M-EVS of the recipient | Admitted, Duplicate, Rejected, Expired | RejectReason with Rejected |
| `Application` | M-MIS of the recipient | APPLIED, VOID, REJECTED | Below |

- `platform_id` is the recipient in all three layers; `observer_id` is the recorder, SUP-EP in the delivery layer.
- The first send of a command is its first event with the layer `Delivery` and the result `Submitted`. This gives the evidence that the RESUME of DP3 is first sent at 26:02.5, in `events.jsonl` as Table 5.11 requires.
- Reasons of VOID **(n)**: `Expired`, `OutOfScope`, `HoldNotActive`, `RequestOpen`, `OpportunityClosed`, `Aborted`, `MissionEnded`, `ParticipationCompleted`. REJECTED carries a RejectReason.
- `OperatorInput` carries the decision point and the choice, also when no command is issued. `scripted` is true for the reference run (RSD-HTL-11a).

### 3.5 Connectivity

One event type carries three views, which the viewer labels separately (RSD-VIS-10f):

| `view` | Meaning | Fields |
|---|---|---|
| `Physical` | Link of the network model between two platforms | `peerId`, `state` = Open or Closed **(n)** |
| `Logical` | Connectivity class of the platform | `state` = Connected, Partial, Alone or Unknown |
| `Peer` **(n)** | Observation of RSD-COM-09a | `peerId`, `window`, `routePresent`, `freshness`, `successCount`, `failureCount` |

The `Peer` view is written when one of its values other than `window` changes. In it, `platform_id` is the observerId and `sim_time` the timeMs of RSD-COM-09a. `freshness` is Fresh, Stale or Missing **(n)**. `successCount` and `failureCount` count the window alone and do not accumulate.

### 3.6 Records

- `receptionMs` and `evaluationMs` are kept apart from `eventTimeMs` (RSD-EVS-01b).
- An admitted record has `recordId`, `recordType`, `originId`, `window` and `record`, its payload with the field names of RSD Table 4.26 (RSD-IFC-07d).
- A rejected record has `reason` and, if it could not be identified, `rawDigest` instead of `recordId`.
- `signedMaterial` is present only for a record signed with an operator key whose content is forbidden for the Operator role (RSD-SAS-15b).
- `recordType` has the record types that agents admit. Summaries and Receipts are not among them: they are messages for SUP-EP, which agents do not admit into their evidence stores (RSD Table 4.26). They appear as `SupervisionMessage`.
- `source`: `Own`, `Bundle` or `Pull` **(n)**.

### 3.7 Messages and digests

- `MessageDelivery.role` is `Sender` or `Receiver` **(n)**. C3 messages are not acknowledged, so their sender records only Submitted. A receiver writes one event for each message that it obtains, always with the state Delivered, which says nothing about the content (RSD-COM-05c).
- `duplicate` = true marks a repeated message at the receiver. Together with the Duplicate results of `RecordAdmission` it gives the count of RSD-PRF-04.
- `SnapshotDigest` holds the digests of the evidence and the command snapshot and the number of their entries. Two agents have converged when their digests are equal.

### 3.8 Diagnostic

| `kind` **(n)** | Producer | Use |
|---|---|---|
| `UnauthenticatedMessage` | M-EVS | G0 observation: a message that proves nothing about its claimed origin |
| `FindingExamination` | M-SEC | Result of the examination of a finding: Supported, Unsupported or Inconclusive |
| `OriginTainted` | M-EVS | The records of an origin become ineligible; the proof stands in `reason_refs` |

### 3.9 History corrections

A `HistoryCorrection` names the corrected event, the window, the changed `field` and the value before and after. If several fields change, there is one event for each, with the same `correctedSequence`, `window` and time. The fields are those of the schema: every field of `ObservationEvaluation` that depends on the evidence, `need`, `budget` and `opportunityId` of `BacklogUpdate`, `state` and `grade` of the two security events, and the two times of an episode. A value is null if the field was absent. The original event stays unchanged (RSD-EVS-10d).

`correctedSequence` names the last event of the same observer about the same claim, subject or episode that was in force in the corrected window. If the window has no event of its own, this is an earlier event, at the latest the initial one at t = 0.

## 4. Rules that the schema cannot state

A reader checks these after the schema:

1. `reason_refs` holds only RecordIds (text) and sequence numbers (integers). Each resolves to a `RecordAdmission` or to an earlier decision event of the run event log (RSD-EVS-13c).
2. `LocalSecurityAssessment.episode.endTimeMs` is an integer or null.
3. `MissionOutcome` has exactly one of `taskId` and `movement`. The states Returned, ReturnBlocked and ReturnIncomplete belong to `movement`, the task statuses to `taskId`.
4. `OperatorOutcome.result` and `reason` belong to the `layer` by the table of Section 3.4.
5. `SafetyDecision.reason` is present exactly when the result is Refused.
6. `OperatorInput` carries `commandId`, `command`, `target`, `operatorIds` and `expiresMs` exactly when `choice` is Command, and `holdCommandId` only for a RESUME.
7. `SupervisionMessage` has `summary` or `receipt`, as its `kind` says.
8. `HistoryCorrection.previousValue` and `correctedValue` have the type of the corrected field or are null. `correctedSequence` names an earlier event of the same observer, and that event type has the field.
9. `ConnectivityLog` has the fields that Section 3.5 gives for its `view`.
10. A `MissionOutcome` with a `taskId` has `previousState` and `reason`, except at t = 0.
11. `window` is absent in a state event only at t = 0.
12. No field holds a key, a shared secret or ground truth (RSD-KEY-12a).

## 5. Changes in existing files

The names follow the code on `main` wherever the RSD permits it. These places differ and change after this document is on `main`:

| File | Change |
|---|---|
| `module/sim/inputs/schema/replay-event.schema.json` | Take the payloads of the 14 replay types from `run-event.schema.json` |
| `scripts/make_sample_dataset.py`, `OperatorInput` | Add `point`, `choice`, `scripted` |
| same, `OperatorOutcome` | One event for each recipient, with `platform_id`, `observer_id`, `commandId` and `layer` |
| same, `ObservationEvaluation` | Add the sums and counts; `roots` becomes a list of objects; K4 has the status Reported, and Pending only in the backlog |
| same, `BacklogUpdate`, `GuestOutcome` | Add `episodeId`; add `requestId` |
| same, `HistoryCorrection` | Add `field` |
| same, `MissionOutcome`, `SafetyDecision` | Add `observer_id` |
| same, initial states | Add the claim results, sensor channels and task statuses at t = 0; `policy_version` becomes a digest |
| `module/sim/tulpar-replay-log.cc` | Keep the sequence numbers of `eventlog.jsonl` instead of numbering from 1 |
| `scripts/demonstration.json` | The first send of the RESUME is now defined (Section 3.4) |
| `scripts/evaluator/test_decision_points.py` | Select the layer Application in the predicates of command results |
| `module/examples/simdis-i01/` | Read the new form of `roots`; group command results by layer; keep the `Peer` view apart from the physical links; show all corrected fields of an event together |
| `module/agent/lsc/tulpar-lsc.cc` (TULPAR-71) | The event is `SafetyDecision` and the field `requestId` |

The results of the replay checks R-01 to R-08 are not events of a run; they stand in `test_results.json` (RSD Table 5.11).

## 6. Decisions

| No. | Decision | Reason |
|---|---|---|
| 1 | The `Peer` view is written only when a value changes. | RSD-VIS-04b writes events on a change. Each window has 19 × 18 = 342 observations, about 123 000 lines in a run if all were written. |
| 2 | The names marked **(n)** are valid names of the log. | The RSD describes these values in words and fixes no name. |
| 3 | A late record gives one `HistoryCorrection` for each changed field. | The values stay simple, and the viewer reads them as it does now. |
