# Network and delivery formats (TULPAR-480)

**Status:** Approved by Özgür Can Güngör.

These tables cover the six formats in V13.2 Appendix C, Table C.3. Apply K1–K14 from [encodings.md](encodings.md#2-canonical-encoding-rules) and the IV rules in [crypto.md](crypto.md#56-aes-256-gcm-iv-rule-rsd-cry-01g). The tables give wire order. A field with zero body bytes is derived from its framing. Rows marked **Proposal** are decisions of this document.

## Hop acknowledgment

| Field | Body bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| Acknowledged message ID | 8 | u64, 0–2^64−1 in the original sender's namespace | Table C.3 and encodings §4.4. The hop session identifies the sender. | Keying by the ACK frame's own message ID loses the original reference. |
| Acknowledged fragment count | 1 | u8, 1–255 fragments | **Proposal.** Copy the count from the acknowledged data frame and require equality with the outstanding message. The ACK frame's own fragment count describes the ACK itself. | Inference from bitmap length leaves up to eight possible counts. |
| Fragment bitmap | 1–32 | ceil(count/8) bytes, index 0 is the high bit of the first byte | **Proposal.** Require at least one bit set. Unused low bits in the last byte are zero. Bit i acknowledges original fragment i. | A fixed 32 B bitmap adds overhead to single-fragment messages. |
| Hop tag | 0 | 16-byte GcmTag from the overlay header | Table C.3 and encodings §4.4. | A body tag duplicates the header field. |
| ACK frame counter | 0 | u64 from the ACK's overlay header | Encodings §4.4 and crypto §5.6. | A body counter duplicates the IV input. |

The body occupies 10–41 B. RSD-NET-01d limits hop ACKs to C1 and C2. RSD-NET-01e sets a 15 ms timeout and at most three retransmissions.

## Telemetry

| Field | Body bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| Position | 12 | Common Position, local ENU, three i32 in centimeters | Encodings §3. | Separate latitude, longitude and altitude fields would duplicate the common type. |
| Velocity | 6 | Three u16 in ENU order, 0.01 m/s per step with bias 32,768. Decode each as (q − 32,768) / 100 m/s, from −327.68 to +327.67 m/s. | **Proposal.** Round and saturate under K3–K4. | Three i32 increase size and add a signed non-position type to K2. |
| Remaining energy | 1 | u8, 0–100 percent, whole percentage points | Encodings S17 and RSD Table 3.2. **Proposal** for width. | Per-mille precision uses 2 B. |
| Own safety flags | 1 | u8 bitmap numbered from the low bit. Bit 0 = local Safe mode, bit 1 = low energy, bit 2 = degraded own position fix. Bits 3–7 are zero. | **Proposal.** Flags report states already obtained locally. Thresholds follow their owning modules. | Separate u8 per flag uses 3 B. |
| MAC recipient set | B = ceil(N/8), 1–3 | K10 roster bitmap, 0–N−1 recipients, N in 1–20, sender bit and padding bits zero | **Proposal.** A set bit denotes one receiving hop-key neighbor. | Per-MAC NodeId adds 8 B for every recipient. |
| Reserved padding | 130−B | 127–129 zero bytes | **Proposal.** The fixed telemetry portion is 150 B including the roster bitmap, per RSD Table 4.29. | A packed body would change the stated 150 B payload profile. |
| Per-neighbor MAC | 8×n | First 8 B of HMAC-SHA-384 per set bit, increasing roster position | RSD Table 4.29 and crypto §5.6. Keyed with the telemetry MAC key toward the receiver (crypto §5.4). **Proposal** for MAC input and association. | Explicit recipient IDs repeat the bitmap. |
| Per-sender counter | 0 | u64 from the overlay header | Encodings §4.4, K14 and crypto §5.6. | A second encrypted counter adds 8 B and an equality check. |
| Swarm-key tag | 0 | 16-byte GcmTag from the overlay header | Encodings §4.4 and crypto §5.6. | A body tag duplicates overlay framing. |

The MAC input is the K12 label `TULPAR/1/telemetry-mac`, followed by the overlay header before its tag, the 150 B plaintext and the recipient's NodeId. The bitmap is part of that plaintext. The encrypted body is 150–302 B. The ordinary period is 1 s and the J1 period is 5 s (RSD Table 4.29 and RSD-JAM-01d). The LSC's fixed-format position input remains governed by RSD-SAF-02b and MD19.

## TDP data header

| Field | Bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| Source and destination | 8 each | Two distinct vehicle NodeIds | Encodings §3 and Table C.3. | Roster indices would change the identity representation. |
| Flow | 1 | u8, 0–255 within an endpoint pair | Table C.3 and crypto §5.6. | A larger ID would change the IV layout. |
| Sequence | 5 | Big-endian u40, 1–2^40−1 per flow | Table C.3 and crypto §5.6. **Proposal** to start at 1, leaving cumulative ACK value 0 for the empty prefix. | Starting at 0 requires a separate empty-prefix indicator. |
| Attempt | 2 | u16, 0–65,535 | Table C.3 and crypto §5.6. Reject overflow before serialization. | Wrapping would repeat an IV. |
| Class | 1 | u8, 1 = C1 and 2 = C2 | **Proposal** under K9 for the reliable TDP classes in RSD Table 3.2. | Encoding the broad traffic-class enumeration would admit classes outside TDP. |
| Creation window | 4 | Common Window, u32 window index from mission start | Table C.3 and encodings §3. | A second time field would enlarge the header. |
| Lifetime | 4 | u32 milliseconds, 1–4,294,967,295 | **Proposal.** TDP wire expiry is the start of the creation window plus this duration. Encode the application deadline minus the window start, rounded down to whole milliseconds. Reject an out-of-range duration. The source keeps the original local deadline. | u16 seconds has coarser resolution and a much shorter range. |
| Source route | 1+8×n | u8 count, then 1–19 distinct roster NodeIds in traversal order, excluding source and ending at destination | **Proposal.** K5 and the 20-node mission scope. Route order is semantic. | A roster bitmap loses the traversal order. |
| Hop limit | 1 | u8, 1–(n − route pointer) on a transmitted hop | **Proposal.** Decrement on forwarding and stop at zero. | A larger field adds bytes without extending a 19-hop path. |
| Route pointer | 1 | u8, 0–n−1, index of the receiving hop in the route | **Proposal.** Increment on forwarding. Reject mismatches with the receiving and sending hop IDs. | NodeId in each frame repeats the route entry. |

The immutable fields through the source route form the end-to-end associated data. The hop tag covers the mutable hop limit and pointer. The end-to-end IV uses the crypto §5.6 prefix and the eight bytes flow, sequence and attempt. Neither the IV nor the hop tag is carried again in this header.

## End-to-end acknowledgment

| Field | Bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| Flow | 1 | u8, 0–255, in the TDP endpoint context | Table C.3. | A second flow identifier would be ambiguous. |
| Cumulative sequence | 5 | u40, 0–2^40−1, inclusive. 0 means no contiguous acknowledgment yet. | **Proposal** for the empty prefix. Width follows the TDP sequence. | A K8 presence flag adds a byte. |
| Selective acknowledgment ranges | 1+10×n | u8 count 0–32, then inclusive u40 start and end for each range | **Proposal.** Require start > cumulative, start ≤ end, ascending nonoverlapping and nonadjacent ranges. Merge adjacent ranges before encoding. Use checked comparisons at the upper bound. | An unbounded bitmap can grow with sequence gaps. |
| Code | 1 | u8, 0 = ARRIVED, 1 = ACCEPTED, 2 = rejected malformed, 3 = rejected unauthorized, 4 = rejected by application policy | **Proposal** under K9. The rejection reason is contained in the code. | Free-form text makes rejection parsing variable-length. |
| Acknowledgment counter | 8 | Clear u64, strictly increasing under the directional key, reject exhaustion | Crypto §5.6. Covers a distinct IV for each acknowledgment. | Using cumulative sequence as a counter can repeat an IV. |
| End-to-end tag | 16 | Common GcmTag over the ACK fields, including the clear counter | Table C.3 and crypto §5.6. | The enclosing hop tag authenticates only the current hop. |

A separate GCS service-key receipt controls release of copies retained for headquarters. HL-44, HL-12 and RSD-HOT-05f require the mission, the evidence BundleId and the GCS window.

## PERSISTED list and proof

| Field | Bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| Message origin | 8 | Vehicle NodeId whose overlay IDs are listed | **Proposal.** The signed record origin is the node reporting storage. Scope each list to one sender because message IDs are per sender. | Mixing senders in a list requires a separate NodeId per entry. |
| Message identifiers | 1+8×n | u8 count, 1–128 u64 IDs in strictly increasing order, no duplicates | Table C.3 and K5–K6. **Proposal** for the bound. Split larger lists. | A u16 count allows a much larger allocation. |
| Message Merkle root | 48 | Hash48, computed from the ordered message IDs in this list | **Proposal.** Use the tree algorithm from encodings §4.2, with leaf input `TULPAR/1/persisted-id` followed by the message origin and the u64 identifier. The enclosing signed evidence bundle supplies its own record Merkle root. | Reusing the evidence tree root would prove inclusion of the list record and leave individual message proofs undefined. |
| Inclusion proof | 0 in list, 67+48×d in a proof reply | RecordId (48), origin (8), ID (8), leaf index u8, leaf count u8, depth u8, d sibling Hash48 values. Count 1–128, index 0–count−1, d 0–7. | **Proposal.** Match the RecordId, origin and count to the authenticated list. Derive sibling side and exact depth from index and count using the tree's lone-node promotion rule. | A proof attached to every list adds bytes when nobody requests it. |

## Sealed bundle for a disconnected destination

| Field | Bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| DTN bundle identity | 16 | Source vehicle NodeId (8) followed by creation SimTime (8), 0–2^63−1 ns | Table C.3 gives the pair. **Proposal** to use encodings §3 and assign distinct creation times per source. Simultaneous creations use successive simulation ticks within the original message deadline. | An additional sequence changes the identity tuple. |
| Lifetime | 4 | u32 milliseconds, 1–4,294,967,295, relative to the encoded creation time | **Proposal.** Same unit and range as TDP. Check expiry addition and preserve the original deadline when allocating an identity. | u16 seconds loses precision and range. |
| Class | 1 | Same C1/C2 u8 enumeration as the TDP header | **Proposal.** Give shared classes one encoding. | A separate class mapping invites inconsistent validation. |
| Destination set | B = ceil(N/8), 1–3 | K10 roster bitmap, exactly one set bit for a destination other than the source | **Proposal.** One envelope for one recipient enforces RSD-NET-05e's static recipient key and fresh key per bundle. A send to several recipients uses separate DTN identities. | Multiple recipients in one envelope require a separate key wrapping construction. |
| Encapsulation ciphertext | 1,568 | Common MlKemCiphertext for the selected destination's static key | RSD-NET-05e, encodings §3 and crypto §5.6. | Sharing a key among destinations would change the recipient-specific guarantee. |
| Ciphertext length and sealed content | 2+L | u16 length, then L ciphertext bytes, 1–59,298 | **Proposal.** K7. The bound holds the complete envelope at or below 65,535 B even with a 3 B recipient bitmap. | A u32 length adds overhead and requires a separate larger limit. |
| Content tag | 16 | Common GcmTag | Crypto §5.6. **Proposal** for AAD consisting of `TULPAR/1/dtn-aad` followed by the wire fields through ciphertext length. | Omitting the clear header from the tag's coverage weakens binding to the envelope. |
| Source signature | 4,627 | ML-DSA-87 Signature | RSD-NET-05e and encodings §3. **Proposal** to sign `TULPAR/1/dtn-bundle` followed by all preceding envelope bytes in wire order. | Signing only a subset leaves envelope fields outside source authentication. |

The evidence **BundleId** remains the 48 B SHA-384 content identifier of the signed evidence bundle header (encodings §3 and HL-12). GCS receipts and evidence references use that identifier. DTN storage and retry identify the sealed delivery by its 16 B source-and-time pair.

## Acceptance checks

Each codec needs canonical byte vectors, a round trip and rejection of invalid lengths, counts and trailing bytes. Include first and last bitmap bits, header-only derived fields, both velocity extrema, route pointer and expiry checks, an exhausted attempt or ACK counter, unsorted SACK ranges, a proof with a wrong message origin, and a DTN envelope with the wrong destination key or an altered signature. The layouts here specify these checks for implementation.
