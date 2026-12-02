# Link and delivery record bodies (TULPAR-484)

This draft covers the link-measurement fact, corrupted-copy fact, and first-hop receipt from V13.2 Appendix C, Table C.2. The [common encoding rules](encodings.md#2-canonical-encoding-rules) and [record header](encodings.md#41-common-record-header-rsd-evd-02-rsd-evd-05-rsd-obs-03-v132-table-81) apply. Link-state advertisements and backhaul HELLO remain documented in `encodings.md` Sections 4.7 and 4.15. The producing and consuming modules must agree on the open widths, field order, signed bytes, and record type codes before codecs can use these layouts.

## Link-measurement fact

This signed I2 record passes link measurements from M-COM to M-EVS. The signer is the reporting node in the common record header.

| Field | Bytes | Rationale |
|---|---:|---|
| Neighbor | 8 | Common `NodeId` for the peer being measured. |
| Measurement window | 4 if carried separately | Uses common `Window`. Review must determine whether the measurement interval is the same as the envelope window. An equivalent value is derived under K14. |
| Frames sent and received | Open | Counts sent and received in both directions. Counter widths, direction order, and measurement boundary rules need agreement. |
| ETX pair | 2 each | Reuses the common `Etx` representation, with the two values ordered by measurement direction. |
| Mean SNR | Open | Requires a fixed-point dB scale, width, range, and a representation for a window with no samples. |

## Corrupted-copy fact

This I3 record identifies the received copy and the attempt that carried it. RSD-NET-03a and RSD Table 4.25 govern M-DEL's evidence boundary. RSD-SEC-05a requires the source and every forwarder from the attempt to be represented when the consumer derives the suspect set.

| Field | Bytes | Rationale |
|---|---:|---|
| Source | 8 | Original sender's `NodeId`. The common header names the reporting node. |
| Flow, sequence, attempt | 1 + 5 + 2 | Uses the delivery attempt's TDP identifier and range rules. |
| Hash of the received copy | 48 | Common `Hash48`. The byte coverage and domain label for the hash need agreement. |
| Sending hop | 8 | Uses the immediate sender's `NodeId` for this received copy. |
| Attempt path header | Open | Provides the forwarders on the attempted route. Review must determine which canonical header bytes are carried, index consistency, and the size bound. |

The path identifies the original attempt even when a newer attempt uses another route. The record body uses the delivery identifier rather than the common record sequence as the attempt reference.

## First-hop receipt

The first forwarder signs this receipt for the content received from the source. RSD-SEC-05b governs how the consumer uses a valid receipt showing a correct copy. Review must agree on the evidence ingestion path for this record and the binding between the signature, the first forwarder, and the referenced attempt.

| Field | Bytes | Rationale |
|---|---:|---|
| Source | 8 | Uses the original sender's `NodeId`. The envelope origin identifies the first forwarder that signs the receipt. |
| Flow, sequence, attempt | 1 + 5 + 2 | Uses the same TDP reference as the corrupted-copy fact. |
| Hash of content received from the source | 48 | Common `Hash48`. Its input must be comparable to the expected content under an agreed byte coverage and domain label. |
| Signature | 4,627 | Common ML-DSA-87 `Signature`, applied by the first forwarder under the signed-record contract. The final framing determines where the signature is carried. |

## Acceptance checks after format approval

Each body needs a canonical byte vector, an encode/decode round trip, and rejection of input with a wrong length, trailing bytes, or an out-of-range count (K5, K11, and RSD-CMC-01c). The link-measurement case checks direction and window binding for I2. The corrupted-copy case checks the source, attempt identity, and path used by the RSD-SEC-05a consumer. The first-hop case tests the signature binding to the first forwarder and rejects an altered content hash or attempt reference (RSD-SEC-05b). These checks are planned.
