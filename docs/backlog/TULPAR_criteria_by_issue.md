# Acceptance criteria verified in another issue

Some acceptance criteria need the work of a later issue or the reference run. Such a criterion is verified in the issue that finishes last, so that the issue that implements it can close when its own code and tests are on `main`.

- The issue in the first column implements the requirement and closes without waiting for the criterion.
- The issue in the third column closes only when the criterion passes. The owner of the first issue writes the test.
- The RSD text of the requirement and its criterion stays in the description of the first issue and does not change.
- TULPAR-508 holds the criteria of the reference run.
- This file names where a criterion is verified; Jira governs the dates and assignees.

| Implemented in | Criterion | Verified in |
|---|---|---|
| TULPAR-34 (Berra) | RSD-MSN-10b, RSD-MSN-11g, RSD-MSN-11i, RSD-MSN-11j, RSD-MSN-12e | TULPAR-508 (Berkan) |
| TULPAR-36 (Özgür) | RSD-KEY-09b | TULPAR-42 (Özgür) |
| TULPAR-36 (Özgür) | RSD-KEY-09c, RSD-KEY-09e | TULPAR-508 (Berkan) |
| TULPAR-38 (Berra) | RSD-MSN-09e, RSD-MSN-07b, RSD-MSN-08d | TULPAR-508 (Berkan) |
| TULPAR-42 (Özgür) | RSD-EVS-05e | TULPAR-67 (Berkan) |
| TULPAR-42 (Özgür) | RSD-EVS-05a | TULPAR-508 (Berkan) |
| TULPAR-43 (Özgür) | RSD-EVS-03e | TULPAR-42 (Özgür) |
| TULPAR-43 (Özgür) | RSD-EVS-08d, RSD-EVS-09c | TULPAR-45 (Özgür) |
| TULPAR-43 (Özgür) | RSD-EVS-08e | TULPAR-61 (Berkan) |
| TULPAR-43 (Özgür) | RSD-EVS-09a | TULPAR-508 (Berkan) |
| TULPAR-45 (Özgür) | RSD-EVS-10d, RSD-EVS-13c, RSD-EVS-14a | TULPAR-508 (Berkan) |
| TULPAR-47 (Berkan) | RSD-FUS-08c | TULPAR-61 (Berkan) |
| TULPAR-47 (Berkan) | RSD-FUS-10b | TULPAR-65 (Berkan) |
| TULPAR-48 (Berkan) | RSD-FUS-06d | TULPAR-87 (Çağlar) |
| TULPAR-51 (Cemre) | RSD-COM-11c, RSD-EVS-06f | TULPAR-508 (Berkan) |
| TULPAR-52 (Cemre) | RSD-COM-01c | TULPAR-51 (Cemre) |
| TULPAR-52 (Cemre) | RSD-COM-01b | TULPAR-56 (Cemre) |
| TULPAR-52 (Cemre) | RSD-COM-01a | TULPAR-504 (Özgür) |
| TULPAR-52 (Cemre) | RSD-COM-01e, RSD-COM-02e | TULPAR-508 (Berkan) |
| TULPAR-53 (Cemre) | RSD-COM-09b | TULPAR-61 (Berkan) |
| TULPAR-53 (Cemre) | RSD-COM-08f | TULPAR-65 (Berkan) |
| TULPAR-53 (Cemre) | RSD-COM-10b | TULPAR-508 (Berkan) |
| TULPAR-56 (Cemre) | RSD-COM-06f | TULPAR-51 (Cemre) |
| TULPAR-56 (Cemre) | RSD-COM-05c | TULPAR-77 (Berra) |
| TULPAR-57 (Özgür) | RSD-KEY-07c | TULPAR-42 (Özgür) |
| TULPAR-57 (Özgür) | RSD-KEY-07b | TULPAR-504 (Özgür) |
| TULPAR-58 (Özgür) | RSD-KEY-06d | TULPAR-67 (Berkan) |
| TULPAR-58 (Özgür) | RSD-KEY-10b | TULPAR-508 (Berkan) |
| TULPAR-61 (Berkan) | RSD-SAS-03f | TULPAR-65 (Berkan) |
| TULPAR-61 (Berkan) | RSD-SAS-01c | TULPAR-508 (Berkan) |
| TULPAR-61 (Berkan) | RSD-SAS-05c | TULPAR-510 (Berkan) |
| TULPAR-62 (Berkan) | RSD-SAS-14c | TULPAR-34 (Berra) |
| TULPAR-62 (Berkan) | RSD-SAS-14b | TULPAR-38 (Berra) |
| TULPAR-65 (Berkan) | RSD-SAS-07e | TULPAR-45 (Özgür) |
| TULPAR-65 (Berkan) | RSD-SAS-06d, RSD-SAS-09a, RSD-SAS-09d | TULPAR-508 (Berkan) |
| TULPAR-65 (Berkan) | RSD-SAS-07b, RSD-SAS-07c | TULPAR-510 (Berkan) |
| TULPAR-67 (Berkan) | RSD-SAS-13c | TULPAR-45 (Özgür) |
| TULPAR-67 (Berkan) | RSD-SAS-13a | TULPAR-65 (Berkan) |
| TULPAR-67 (Berkan) | RSD-SAS-13e | TULPAR-508 (Berkan) |
| TULPAR-67 (Berkan) | RSD-SAS-13b | TULPAR-510 (Berkan) |
| TULPAR-71 (Çağlar) | RSD-LSC-04a, RSD-LSC-04b | TULPAR-508 (Berkan) |
| TULPAR-76 (Berra) | RSD-HTL-03d, RSD-HTL-03e | TULPAR-75 (Berra) |
| TULPAR-76 (Berra) | RSD-HTL-01a, RSD-HTL-01c, RSD-HTL-03c | TULPAR-78 (Berra) |
| TULPAR-76 (Berra) | RSD-HTL-03a | TULPAR-79 (Cemre) |
| TULPAR-76 (Berra) | RSD-HTL-02c | TULPAR-508 (Berkan) |
| TULPAR-77 (Berra) | RSD-HTL-15b | TULPAR-38 (Berra) |
| TULPAR-77 (Berra) | RSD-HTL-09d | TULPAR-78 (Berra) |
| TULPAR-77 (Berra) | RSD-HTL-08a, RSD-HTL-09a | TULPAR-508 (Berkan) |
| TULPAR-79 (Cemre) | RSD-HTL-13b, RSD-HTL-13c | TULPAR-508 (Berkan) |
| TULPAR-85 (Çağlar) | RSD-VIS-01a, RSD-VIS-04a | TULPAR-508 (Berkan) |
| TULPAR-160 (Özgür) | RSD-IFC-02c | TULPAR-56 (Cemre) |
| TULPAR-160 (Özgür) | RSD-IFC-02b | TULPAR-62 (Berkan) |
| TULPAR-480 (Cemre) | RSD-COM-04e | TULPAR-42 (Özgür) |
| TULPAR-480 (Cemre) | RSD-COM-04g | TULPAR-508 (Berkan) |
| TULPAR-499 (Özgür) | RSD-ARC-02a | TULPAR-500 (Cemre) |
| TULPAR-501 (Çağlar) | RSD-COM-01a | TULPAR-504 (Özgür) |
| TULPAR-502 (Berkan) | RSD-ARC-06c | TULPAR-508 (Berkan) |
| TULPAR-503 (Çağlar) | RSD-EVS-02e | TULPAR-45 (Özgür) |
| TULPAR-503 (Çağlar) | RSD-EVS-02f | TULPAR-508 (Berkan) |
| TULPAR-504 (Özgür) | RSD-KEY-05a | TULPAR-77 (Berra) |
| TULPAR-504 (Özgür) | RSD-KEY-03h | TULPAR-508 (Berkan) |
| TULPAR-505 (Berra) | RSD-MSN-13c | TULPAR-75 (Berra) |
| TULPAR-505 (Berra) | RSD-MSN-13b | TULPAR-506 (Berra) |
| TULPAR-505 (Berra) | RSD-MSN-01a, RSD-MSN-02h, RSD-MSN-03a, RSD-MSN-03b, RSD-MSN-13a | TULPAR-508 (Berkan) |
| TULPAR-506 (Berra) | RSD-MSN-04a, RSD-MSN-05b, RSD-MSN-05c, RSD-MSN-06d | TULPAR-508 (Berkan) |
| TULPAR-507 (Çağlar) | RSD-EXP-13a | TULPAR-78 (Berra) |
| TULPAR-507 (Çağlar) | RSD-EXP-03a | TULPAR-508 (Berkan) |
| TULPAR-512 (Çağlar) | RSD-VIS-05b | TULPAR-508 (Berkan) |
| TULPAR-513 (Özgür) | RSD-IFC-07b | TULPAR-78 (Berra) |
| TULPAR-513 (Özgür) | RSD-IFC-07f | TULPAR-508 (Berkan) |

## Integration tests

RSD Table 5.7 requires I-01 to I-07 at G5. Each test has one author and one issue.

| Test | Author | Issue |
|---|---|---|
| I-01 Record life cycle | Özgür | TULPAR-45 |
| I-02 Observation and backlog | Berra | TULPAR-39 |
| I-03 Security and mission | Berkan | TULPAR-508 |
| I-04 Late record | Özgür | TULPAR-45 |
| I-05 Supervision | Berra | TULPAR-78 |
| I-06 Executed replay | Çağlar | TULPAR-512 |
| I-07 Independence | Çağlar | TULPAR-87 |

## Dates before the reference run

| Date | Ready | Issue |
|---|---|---|
| 29 January 2027 | First version of `policy.json`, used by the fusion and security modules; frozen at G4 | TULPAR-510 |
| 26 March 2027 | `oracle.json` on `main`; it does not change after the trial run (RSD-EXP-15c) | TULPAR-87 |
| Week of 29 March 2027 | Trial run without the console | TULPAR-508 |
| 2 April 2027 | Scripted console, Summary and `operator_trace.jsonl` | TULPAR-78 |
| 2 April 2027 | Code that writes `metrics.json` | TULPAR-514 |
| 5 to 9 April 2027 | Reference run | TULPAR-508 |
| 20 April 2027 | Recorded human session | TULPAR-78 |
