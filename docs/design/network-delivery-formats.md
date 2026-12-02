# Network and delivery formats (TULPAR-480)

This draft covers six formats from V13.2 Appendix C, Table C.3 and the GCS receipt rule in HL-44. Field widths follow [the common encodings](encodings.md#3-common-types), [the IV rules](crypto.md#56-aes-256-gcm-iv-rule-rsd-cry-01g), and [the RSD](../rsd/TULPAR_RSD.md). K1–K14 apply. The existing overlay header, HELLO, handshake, and LSA use `encodings.md` Sections 4.4–4.7. The tables below describe fields and widths, with wire order and unresolved widths awaiting review by the owners of the producing and consuming modules.

## Hop acknowledgment

| Field | Bytes | Rationale |
|---|---:|---|
| Acknowledged message ID | 8 | Identifies the reassembled message using the overlay's message ID type. The hop session and peer identify the acknowledgment's context. |
| Fragment bitmap | Open | Identifies acknowledged fragments of that message. Bitmap length, bit order, padding, and the way the receiver obtains the fragment count still need agreement. |
| Hop authentication tag | 16 | Uses the existing hop tag in the overlay framing. One tag covers the acknowledgment on that hop. |

RSD-NET-01d limits hop acknowledgments to C1 and C2 frames. RSD-NET-01e defines the 15 ms timeout and three retransmissions. The fragment and acknowledgment tests use the same message identifier and the existing session boundary.

## Telemetry

| Field | Bytes | Rationale |
|---|---:|---|
| Position | 12 | Common `Position` in local ENU coordinates. |
| Velocity | Open | Requires fixed-point component widths, units, and range. |
| Energy | Open | Requires a unit, width, and allowed range. |
| Safety flags | Open | Encodes the sender's own state. Flag assignments and reserved bits need agreement. |
| Per-sender counter | 8 | The existing overlay counter supplies the swarm-key IV value. The payload layout must agree on whether any copy appears inside the encrypted bytes under K14. |
| Per-neighbor MAC | 8 each | Truncated HMAC-SHA-384 under the corresponding hop key, as described in `crypto.md` Section 5.6. Neighbor association and ordering need agreement. |

RSD Table 4.29 budgets a 150-byte payload and one 8-byte MAC per receiving neighbor. The ordinary period is 1 s. Under J1 it is 5 s (RSD-JAM-01d). The swarm-key tag uses the overlay framing. The fixed-format position telemetry that the mission computer passes to the LSC is a separate interface governed by RSD-SAF-02b and MD19.

## TDP data header

| Field | Bytes | Rationale |
|---|---:|---|
| Source and destination | 8 each | Common `NodeId` values. |
| Flow | 1 | Matches the TDP IV value. |
| Sequence | 5 | Big-endian unsigned value used in the TDP IV. |
| Attempt | 2 | Big-endian unsigned value used in the TDP IV. |
| Class | 1 | K9 enumeration. The assigned codes need agreement. |
| Creation window | 4 | Common `Window`. |
| Lifetime | Open | Requires the width, time unit, and valid range. |
| Source route for this attempt | Open | Carries hop identities in traversal order. The count width and maximum hop count need agreement. |
| Hop limit and route pointer | Open | Mutable per-hop fields covered by the hop tag. The widths and valid index rules need agreement. |

The immutable fields through the source route are end-to-end associated data. Derive the IV as specified in `crypto.md` Section 5.6. The prefix contains the use, direction, and sender roster position. The remaining eight bytes are flow, sequence, and attempt in that order. Sequence values above `2^40 - 1` and attempt values above `65 535` are rejected before encoding. The decoder reconstructs the IV from the header and session context.

## End-to-end acknowledgment (ARRIVED / ACCEPTED)

| Field | Bytes | Rationale |
|---|---:|---|
| Flow | 1 | Uses the TDP flow identifier. |
| Cumulative sequence | 5 | Uses the TDP sequence domain. |
| Selective acknowledgment ranges | Open | Count width, range endpoint representation, sorting, and maximum count need agreement. |
| Code | 1 | K9 enumeration for acknowledgment outcomes. The rejection-reason encoding and code assignments need agreement. |
| Acknowledgment counter | 8 | Cleartext and authenticated by the end-to-end tag. It supplies the IV value in `crypto.md` Section 5.6. |
| End-to-end tag | 16 | Common `GcmTag`, distinct from the enclosing hop tag. |

For copies retained for headquarters, release requires the HL-44 receipt signed with the GCS service key. That receipt names the mission, record identifier, and GCS window (RSD-HOT-05f and HL-12). Its signed fields and validation follow the GCS receipt contract.

## PERSISTED list

| Field | Bytes | Rationale |
|---|---:|---|
| Message identifiers | 8 each plus count | Uses the overlay message ID type. Maximum count, ordering, and identifier scope within a signed bundle need agreement. |
| Merkle root | 48 | Common `Hash48`. Review must fix the committed leaves and whether this root is supplied by the enclosing signed bundle. |
| Inclusion proof | Open | Returned on request. Proof encoding, maximum depth, and its binding to the requested identifier need agreement. |

The list is carried in a signed bundle and used through I3, as listed in RSD Table 4.25. A receiver must verify the proof against the agreed root and the referenced message identifier.

## Sealed bundle for a disconnected destination

| Field | Bytes | Rationale |
|---|---:|---|
| Bundle identity | Open | The delivery identity uses source and creation time. Its representation needs agreement alongside the content-addressed `BundleId` used by signed evidence and GCS receipts. |
| Lifetime | Open | Shares the delivery lifetime semantics once specified. |
| Class | 1 | Uses the delivery class enumeration. |
| Destination set | Open | Encoding, count bound, and recipient mapping need agreement. |
| Encapsulation ciphertext | 1,568 | Common `MlKemCiphertext`. For the destination addressed by the sealed envelope, RSD-NET-05e requires encapsulation to that destination's static key and a fresh key per bundle. |
| Sealed content and tag | Content length plus 16 | The tag uses `GcmTag`. Ciphertext framing and the fields authenticated by the envelope need agreement. |
| Source signature | 4,627 | Common ML-DSA-87 `Signature`. Review must agree on its canonical signed bytes. |

## Acceptance checks after format approval

Each codec needs a canonical byte-vector test, an encode/decode round trip, and rejection of truncated, oversized, or trailing input (K5, K11, and RSD-CMC-01c). Hop ACK tests cover the fragment boundary and eligible frame classes (RSD-NET-01d). Telemetry tests cover the payload budget, per-neighbor MAC length, and the J1 period (RSD-JAM-01d). TDP and acknowledgment tests cover sequence and attempt bounds, authenticated counters, and IV uniqueness (RSD-CRY-01g). PERSISTED tests cover malformed counts and proof binding (I3). Sealed-bundle tests cover recipient-specific decryption, fresh per-bundle keys, and source signature verification (RSD-NET-05e). These checks are planned.
