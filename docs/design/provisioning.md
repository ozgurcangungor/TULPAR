# TULPAR provisioning package and certificates: byte-level encodings

**Status:** Approved by Özgür Can Güngör (PR #37). The sections of the policy set and of the mission plan that Section 6 leaves to their modules are defined and approved by those modules' owners. The seed rows of Section 7 are in `crypto.md`, Section 5.4, and are approved with it. No code is written against this document before the common rules of `docs/design/encodings.md` (TULPAR-160) are approved. The RSD corrections of Section 8 are proposed in a separate pull request.
**Issue:** TULPAR-481, "Freeze byte-level encodings of the operator certificate and the provisioning package". Common rules: TULPAR-160.

## 0. Sources

The sources and their priority are those of `docs/design/encodings.md`, Section 0: the RSD governs; then the HOTL & National SATCOM Final Integration Package (HL-07, HL-13, HL-30, HL-44); then the V13.3 Change Set (C07, C19); then V13.2 (Sections 7.2, 7.4, 7.6; Table 7.5; Table C.4). The markers of `encodings.md`, Section 1 apply (✔, A, †, proposal, added field, derived, assumption). The canonical rules K1 to K14 and the common types of `encodings.md`, Sections 2 and 3 apply to every format here; this document defines only the formats of the provisioning package and replaces `encodings.md`, Section 4.14 (GCS service certificate).

What the sources say about the package:

- RSD-ORG-05a: *"Headquarters shall sign one provisioning package per mission and load it into every vehicle and the command ship before the mission starts."* Acceptance: *"Inspection of the provisioning-script output: one package per mission, with every item signed."*
- RSD Section 4.1, design rationale: *"The load receipt carries a mission manifest hash over the shared part of the package and a device envelope hash over the vehicle's own keys."*
- V13.2 Section 7.6: the mission manifest hash covers *"root certificate, all certificates, roster, policy set, mission plan, exclusion list, discovery key and initial swarm key"*; V13.3 C07 adds *"The mission manifest hash covers the schema version, which is the same in every vehicle."*
- V13.2 Table 7.5 and V13.3 C07 (Table 7.5, added rows) list the items: root certificate, vehicle certificates, own private keys, roster, policy set, mission plan, discovery key, swarm key of epoch e0, exclusion list, operator certificates, build references, and standing orders, rally points and separation plan as part of the mission plan.
- HL-07: *"The package includes the GCS service certificate (HL-44), the operator certificates and the signed mission plan with its list of designated gateways."*
- RSD-CRY-02b: *"The key provider shall refuse to sign the record types reserved for headquarters: roster, certificate, policy set and exclusion list."*
- RSD-HOT-06c: *"A vehicle shall ignore a command record that lacks the required number of valid signatures from distinct operator certificates of the mission's provisioning package, each over the canonical encoding of every other field."*
- RSD-CMC-05b, acceptance: *"Provisioning package: build references are keyed by E, I and R, each with the reference boot measurement of its build, and every vehicle carries a build tag."*

In the simulation the package is produced by a provisioning step of the harness from the scenario configuration, with real ML-DSA-87 signatures under a simulated root key (V13.2 Section 7.6); loading is the agent's start-up. Nothing in the package is sent over the radio except certificate identifiers and the public keys inside handshakes.

## 1. Structure

| Part | Content | Identical in every vehicle | Covered by |
|---|---|---|---|
| Shared part | Root certificate, roster, vehicle certificates, operator certificates, policy set, mission plan, build references, exclusion list, discovery key, swarm key of epoch e0 | Yes | Mission manifest hash (Section 5) |
| GCS service certificate | Section 2 | Yes | Its root signature, and the device envelope hash (Section 5) |
| Device envelope | The vehicle's key seeds and runtime seed | No | Device envelope hash (Section 5) |

Every item that headquarters signs (certificates, roster, policy set, mission plan, build references, exclusion list) has the same frame:

| Field | Width | Marker | Rationale |
|---|---|---|---|
| suite and schema identifier | 1 | A | SuiteSchemaId (`encodings.md`, Section 3); the mission's schema version (V13.3 C07). |
| item type | 1 | proposal codes | u8, Table 1.1. |
| body | per type | | Sections 2 to 4 and 6. |
| headquarters signature | 4627 | † | ML-DSA-87 over `"TULPAR/1/hq-item"` ‖ suite and schema identifier ‖ item type ‖ body. One label for every item, because the item type is inside the signed bytes; the label keeps these signatures apart from record, bundle and command signatures (K12). |

**Table 1.1. Item types (proposal).** The codes are taken from the record-type code space, where 0xE0 to 0xEF is reserved for headquarters (`encodings.md`, Section 4.1, type row).

| Code | Item |
|---|---|
| 0xE1 | Certificate (every role) |
| 0xE2 | Roster |
| 0xE3 | Policy set |
| 0xE4 | Mission plan |
| 0xE5 | Build references |
| 0xE6 | Exclusion list |

**Reserved types and proofs (RSD-CRY-02b, RSD-SEC-01d).** A vehicle key signs only records, bundles, handshake transcripts and link-state advertisements, each after the provider's canonical check (V13.3 C07). The provider reads the type byte of the common record header and refuses every type in 0xE0 to 0xEF. A record of such a type that arrives inside a validly signed bundle is therefore not a malformed record: it is a forbidden-type proof ("a headquarters-only type under a vehicle key", RSD-SEC-01d), carried as proof kind 2 of `encodings.md`, Section 4.9. An item in the frame above never travels over the radio, so no proof is defined for it. RSD-CRY-02b names roster, certificate, policy set and exclusion list; mission plan and build references are signed by the same root and reserved here as well (P1).

## 2. Certificates

One layout for all four roles; the role decides which fields follow (K8: presence follows the type, no flag). Fields in this order:

| Field | Width | Marker | Rationale |
|---|---|---|---|
| role | 1 | proposal codes | 1 vehicle, 2 operator, 3 gcs, 4 root. |
| operator number | 1 (operator only) | proposal | u8, 1 to 8, unique in the package. V13.3 C19 lists "Operator id". It names the operator in logs and on the console; commands name operators by certificate identifier (`encodings.md`, Section 4.11). |
| mission id | 48 (gcs only) | † | Table 4.26: "Role "gcs", mission id, ...". Mission manifest hash (RSD-HOT-02d), SHA-384. |
| validity | 8 | proposal | Two Window values, not before and not after, inclusive. V13.2 Table 7.5: "valid for the mission window". |
| ML-DSA-87 public key | 2592 | † | Every role. Table 2.1. |
| ML-KEM-1024 public key | 1568 (vehicle and gcs) | † | V13.2 Table 7.5: "ML-KEM-1024 static-key certificate"; Table 4.26 for the GCS. |
| attestation public key | 2592 (vehicle only) | added field, assumption | ML-DSA-87 public key of the key provider's attestation key, which signs boot quotes (RSD-CMC-04a). No source says how a verifier obtains it; the certificate is the natural place. ML-DSA-87 is assumed as in `encodings.md` F2. |

The root certificate is self-signed; every other certificate is signed by the root.

**Certificate identifier.** CertId = the first 8 bytes of SHA-384(`"TULPAR/1/cert-id"` ‖ suite and schema identifier ‖ item type ‖ body), so the identifier does not depend on the signature bytes (as BundleId, `encodings.md`, Section 3). V13.2 Section 7.2 fixes the width ("an 8-byte certificate identifier") but not the derivation. Identifiers must be unique in the package and differ from the reserved NodeId values all-zero (headquarters) and all-ones (broadcast); a package that breaks this is regenerated with other keys before the mission. Truncation to 64 bits is safe here because only headquarters issues certificates (AS3) and it checks uniqueness; no certificate can be added during the mission.

**Sizes, including the 2-byte frame and the signature:**

| Role | Bytes |
|---|---|
| Vehicle | 3 + 8 + 2592 + 1568 + 2592 + 4627 = **11 390** |
| Operator | 3 + 1 + 8 + 2592 + 4627 = **7 231** |
| GCS service | 3 + 48 + 8 + 2592 + 1568 + 4627 = **8 846** |
| Root | 3 + 8 + 2592 + 4627 = **7 230** |

**One certificate per vehicle.** V13.2 Section 7.2 gives each vehicle a signing-key certificate and a separate ML-KEM certificate. Here one vehicle certificate carries both public keys and the attestation key (D1): a vehicle then has one 8-byte identity, which the roster, the record header and the overlay header all use, and its keys share one validity. A separate KEM certificate would need its own identifier and a rule for which identifier is the vehicle's.

## 3. Roster

| Field | Width | Marker | Rationale |
|---|---|---|---|
| count N | 1 | proposal | u8, 1 to 20 (RSD Section 1.4: up to 20 nodes; RSD-SIM-06). |
| entries | 12 · N | | In rank order. |
| entry: CertId | 8 | A | V13.2 Table 7.5: "8-byte certificate identifiers". |
| entry: vehicle type | 1 | proposal codes | 1 UAV, 2 USV, 3 command ship. |
| entry: group | 1 | proposal codes | 1 A, 2 B, 3 C, 0xFF none (RSD-ORG-01c: the command ship has none). |
| entry: sensor profile | 1 | proposal codes | 1 EO-X, 2 IR-Y, 3 radar-Z, 0xFF none (RSD-ORG-01b, RSD-ORG-01d). The same codes as the sensor-profile tag of the common record header, where 0xFF also means "not applicable" (`encodings.md`, Section 4.1). If the RSD adds sensor profiles (TULPAR-156), codes are added with a new schema version. |
| entry: build tag | 1 | proposal codes | BuildId: 1 E, 2 I, 3 R (`encodings.md`, Section 3; RSD-CMC-05b "every vehicle carries a build tag"). |
| rank number | 0 | derived | Rank = position + 1. V13.2 Table 7.5 lists "rank number"; Table 2.1 numbers the fleet without gaps, so the position carries it (K14). The roster bitmaps of K10 use the same positions. |

Size: 3 + 12 · N + 4627 (frame and count included); for N = 20, **4 870 B**.

## 4. Build references and exclusion list

**Build references (RSD-CMC-04b, RSD-CMC-05b; V13.3 C07).**

| Field | Width | Marker | Rationale |
|---|---|---|---|
| build count | 1 | proposal | u8, 1 to 3. |
| per build: build id | 1 | proposal codes | BuildId, strictly ascending. RSD-CMC-05b keys references by E, I and R (D6 of `encodings.md`). |
| per build: measurement count | 1 | proposal | u8, 1 to 4. RSD-CMC-04b speaks of "the reference set of that vehicle's build". |
| per build: measurements | 48 each | † / assumption | SHA-384 of the agent image, strictly ascending (K6). The measured content is an assumption; in the simulation the boot measurement is a fixed value per build (LIM-32). |

Reference configuration (three builds, one measurement each): 3 + 3 · 50 + 4627 = **4 780 B**.

**Exclusion list (V13.2 Table 7.5: "Certificate identifiers revoked before this mission").**

| Field | Width | Marker | Rationale |
|---|---|---|---|
| count | 2 | proposal | u16, 0 to 1024. |
| certificate identifiers | 8 each | A | CertId, strictly ascending (K6). |

Empty list: 2 + 2 + 4627 = **4 631 B**.

## 5. Package, manifest hash and device envelope

**Shared part.** The concatenation, in this order, of:

1. the root certificate;
2. the roster;
3. the vehicle certificates, one per roster entry, in roster order (their number is N, derived);
4. the operator count (u8, 1 to 8) and the operator certificates in ascending operator number;
5. the policy set, the mission plan, the build references and the exclusion list;
6. the discovery key (48 B, proposal: the output length of SHA-384, the shortest key RFC 2104 recommends for HMAC-SHA-384) and the swarm key of epoch e0 (32 B, †: AES-256).

Each signed item is preceded by its length as u32 (K7 as amended for items, `encodings.md` Section 2: a mission plan may exceed 65 535 B). The two keys have fixed lengths and no prefix. The order is fixed, so one package has one byte string.

| Value | Definition |
|---|---|
| Mission manifest hash = mission id | SHA-384(`"TULPAR/1/mission-manifest"` ‖ shared part). The suite and schema identifier is in every item, so the hash covers the schema version (V13.3 C07). |
| Device envelope | Vehicle CertId (8) ‖ ML-DSA-87 seed ξ (32) ‖ ML-KEM-1024 seed d ‖ z (64) ‖ attestation seed ξ (32) ‖ runtime seed (48) ‖ SHA-384 of the GCS service certificate (48). The private keys are given by their FIPS 204 and FIPS 203 key-generation seeds (`crypto.md`, Section 5.4, and Section 7 below), which fix them completely and have one encoding. |
| Device envelope hash | SHA-384(`"TULPAR/1/device-envelope"` ‖ device envelope). V13.2 Section 7.6 also covers "their sealing"; sealing is not modelled in the simulation (assumption). |

**GCS service certificate.** The certificate carries the mission id (Table 4.26), and the mission id is the mission manifest hash (RSD-HOT-02d). If the certificate were part of the shared part, its own hash would have to contain itself, so it is kept out of the shared part (D2). It is bound in two ways: by its mission id under the root signature, and by its hash inside every device envelope. Headquarters records the device envelope hash when it generates the vehicle's keys, so a vehicle loaded with another GCS certificate reports a device envelope hash that does not match, and RSD-ORG-05c stops the mission.

**Unsigned keys.** The discovery key and the swarm key of epoch e0 are confidential and carry no signature (V13.2 Table 7.5: "Headquarters (confidential; loaded, never transmitted)"). Their integrity rests on the mission manifest hash, which every vehicle reports and headquarters compares (RSD-ORG-05c); the device envelope likewise rests on its hash. RSD-ORG-05a's acceptance asks for "every item signed" (P3).

**Checks at load.** The package is rejected if any of these fails:

- every encoding passes K1 to K14 and the bounds of this document, and every item carries the mission's schema version;
- there is exactly one root certificate, it is first, it verifies under its own key, and no other certificate has role 4;
- every other signed item verifies under the root certificate;
- certificate identifiers are unique and not reserved; operator numbers are unique;
- the roster has one entry per vehicle certificate, in the order of the certificates, and every vehicle certificate is in the roster;
- no certificate of the package is on the exclusion list;
- every certificate's validity covers the mission length of the mission plan;
- every designated gateway is a USV or the command ship (AS21);
- the GCS certificate has role 3 and its mission id equals the computed mission manifest hash;
- the vehicle's own CertId is in the roster, and the public keys generated from its seeds equal those of its certificate.

RSD-CMC-05a is verified by static check (S): the provisioning step refuses to emit a package in which one build tag maps to vehicles of two root classes, and `tools/check_static.py` runs the same check on the reference package.

## 6. Policy set and mission plan

Both are a fixed sequence of sections. Every section of Tables 6.1 and 6.2 is present exactly once, in ascending section type, so there is no section count (K14):

| Field | Width | Marker | Rationale |
|---|---|---|---|
| per section: section type | 1 | proposal codes | Must equal the next type of the table; any other value is malformed. |
| per section: length | 4 | proposal | u32 (K7 as amended for items). |
| per section: body | length | | Defined by the owner named in the tables. |

**Policy version hash** (the "policy hash" of the record header and the "policy version" of the digest, `encodings.md` Sections 4.1 and 4.3) = SHA-384(`"TULPAR/1/policy-version"` ‖ body of the policy set item). The hashes π and ρ of V13.2 Section 4 are SHA-384 over the body of the decision-policy section and of the fusion-parameter section, with the labels `"TULPAR/1/policy-pi"` and `"TULPAR/1/policy-rho"`. All three are derived, not transmitted.

**Table 6.1. Policy set sections (V13.2 Table 7.5: "Decision policy, channel tables, fusion parameters").**

| Code | Section | Content defined by |
|---|---|---|
| 1 | Decision policy | M-SEC owner (Berkan Mursal) |
| 2 | Channel tables | M-OBS owner (Berkan Mursal) |
| 3 | Fusion parameters (a, b, c of RSD-OBS-01e) | M-OBS owner (Berkan Mursal) |
| 4 | Attestation appraisal policy (V13.3 C07: "the appraisal policy is part of the policy set") | M-CRY owner (Özgür Can Güngör) |

**Table 6.2. Mission plan sections.** Sections 1 to 3 are proposed here, because the RSD and the HOTL package already fix their content and the HOTL work and the harness need them; the others are defined by their owners.

| Code | Section | Layout (proposal) |
|---|---|---|
| 1 | Mission parameters | Mission length in windows (u32); window length in ms (u32; 5000 in the reference configuration, RSD Section 3.2: "Time is divided into 5 s windows"). |
| 2 | Designated gateways | Roster bitmap (K10). RSD-HOT-04c; HL-07. |
| 3 | Consoles | Count (u8, 1 or 2), console ids (u8, strictly ascending), lead console id (u8, one of them), lead takeover time (u16 s). HL-30: "Primary console at headquarters; an optional console on the command ship; equal authority; a lead console named by the mission plan." HL-13: the other console "takes the lead when the lead console has been Lost for longer than the time set in the mission plan". The console id is the console part of CommandId (`encodings.md`, Section 3). |
| 4 | Sectors and operating area | M-MIS owner (Berra Senem Mıynat) |
| 5 | Tasks and predicted contact times | M-MIS owner |
| 6 | Agent shadow map and profile limits | M-MIS owner |
| 7 | Standing orders, rally points and separation plan | M-MIS owner; the LSC owner (Çağlar Mesci) for the separation plan |

Until an owner defines a section, the reference package carries it with length 0 and decoders accept only length 0 for it. Defining it later is a schema change (RSD-CMC-02c).

## 7. Keys outside the roster (simulation)

`crypto.md`, Section 5.4 derives vehicle keys from the node seed. The package also needs keys that belong to no roster node, and an attestation key per vehicle. Proposal, in the same style (HKDF-SHA-384, empty salt; input key material u32 run seed ‖ u64 run number, or the node seed where stated):

| Value | Label |
|---|---|
| Root ML-DSA-87 seed (32 B) | `"TULPAR/1/hq-root-keygen"` |
| Operator k ML-DSA-87 seed (32 B) | `"TULPAR/1/operator-keygen"` ‖ u8 k |
| GCS ML-DSA-87 seed (32 B), ML-KEM-1024 seed (64 B) | `"TULPAR/1/gcs-ml-dsa-87-keygen"`, `"TULPAR/1/gcs-ml-kem-1024-keygen"` |
| Discovery key (48 B), swarm key e0 (32 B) | `"TULPAR/1/discovery-key"`, `"TULPAR/1/swarm-key-e0"` |
| Vehicle attestation seed (32 B) | node seed; `"TULPAR/1/attestation-keygen"` |

These rows are part of `crypto.md`, Section 5.4, whose approval lies with Çağlar Mesci.

## 8. RSD findings

| No | Kind | RSD text (verbatim) | Reason | Proposed correction |
|---|---|---|---|---|
| P1 | Omission | RSD-CRY-02b: "The key provider shall refuse to sign the record types reserved for headquarters: roster, certificate, policy set and exclusion list." | The mission plan and the build references are also signed only by the root (V13.2 Table 7.5; V13.3 C07). | "...reserved for headquarters: certificate, roster, policy set, mission plan, build references and exclusion list." |
| P2 | Omission | Table 4.26 title: "Records and formats relied on by the requirements." | RSD-HOT-06c relies on operator certificates, RSD-HOT-05d and RSD-CMC-04a on vehicle certificates, and RSD-ORG-05 on the package, but Table 4.26 has no row for them (compare `encodings.md`, F13). | Add rows: "Vehicle certificate \| Role "vehicle", ML-DSA-87, ML-KEM-1024 and attestation public keys, validity, headquarters root signature \| RSD-HOT-05d, RSD-CMC-04a"; "Operator certificate \| Role "operator", operator id, ML-DSA-87 public key, validity, headquarters root signature \| RSD-HOT-06c"; "Provisioning package \| Root certificate, roster, vehicle and operator certificates, policy set, mission plan, build references, exclusion list, discovery key, swarm key of epoch e0; GCS service certificate \| RSD-ORG-05". |
| P3 | Ambiguous | RSD-ORG-05a acceptance: "Inspection of the provisioning-script output: one package per mission, with every item signed." | The discovery key, the initial swarm key and the vehicle's own keys are confidential and unsigned in the architecture (V13.2 Table 7.5); they are covered by the hashes of RSD-ORG-05b and RSD-ORG-05c instead. | "...one package per mission, with every public item signed by the headquarters root and every confidential item covered by the mission manifest hash or the device envelope hash." |

## 9. Departures from the architecture

| No | Architecture | This proposal | Reason |
|---|---|---|---|
| D1 | V13.2 Section 7.2: a signing-key certificate and a separate ML-KEM certificate per vehicle. | One vehicle certificate with the signing, ML-KEM and attestation public keys. | One 8-byte identity per vehicle (Section 2). |
| D2 | V13.2 Section 7.6: the manifest hash covers "all certificates". | It covers all certificates except the GCS service certificate, which the device envelope hash covers. | The GCS certificate carries the mission id (Section 5). The RSD only says "the shared part of the package". |
| D3 | V13.2 Table 7.5: rank number as a roster field. | Derived from the roster position. | K14; the bitmaps of K10 use the same positions. |
| D4 | V13.2 Section 7.6: the device envelope hash covers "the vehicle's own private keys and their sealing". | It covers the key seeds, the runtime seed and the hash of the GCS certificate. | Seeds have one encoding; the GCS hash closes the gap of D2. |

## 10. Decisions needing approval

| No | Decision | Proposal |
|---|---|---|
| R1 | One certificate layout for all roles; one certificate per vehicle | Yes (Section 2, D1) |
| R2 | CertId derivation | First 8 bytes of a labelled SHA-384 without the signature (Section 2) |
| R3 | Item types taken from the reserved record-type range 0xE0 to 0xEF | Yes (Table 1.1; `encodings.md` Section 4.1) |
| R4 | GCS service certificate outside the manifest hash, inside the device envelope hash | Yes (Section 5, D2, D4) |
| R5 | Sections for policy set and mission plan; mission-plan sections 1 to 3 proposed here, the rest left to the owners | Yes (Section 6) |
| R6 | Bounds: roster 20, operators 8, builds 3, measurements 4, exclusion list 1024, consoles 2 | As listed |
| R7 | Seeds of the keys outside the roster and of the attestation key | Section 7 |
| R8 | u32 length prefix for package items and their sections (amends K7) | Yes (`encodings.md` Section 2) |

## 11. Tests after approval

The acceptance criterion of TULPAR-481 asks for a round trip and the rejection of a wrongly sized input for each format, with the RSD identifier in the test name:

- `RSD-ORG-05a` round trip of every item and of the shared part; a package with one changed byte in any signed item fails its signature check;
- `RSD-ORG-05a` rejection of each item cut by one byte and extended by one byte (K11);
- `RSD-ORG-05c` the same package gives the same mission manifest hash in every vehicle; one altered item gives another; another GCS certificate gives another device envelope hash;
- `RSD-CMC-05a` a roster that maps one build tag to two root classes is refused by the provisioning step and by the static check;
- with later work: `RSD-CRY-02b` the provider refuses a record type in 0xE0 to 0xEF (key provider, RSD-CRY-02); `RSD-HOT-06c` a command signature by a non-operator certificate is not counted (command handling).
