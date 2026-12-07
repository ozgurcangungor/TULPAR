# Link and delivery record bodies (TULPAR-484)

**Status:** Approved by Özgür Can Güngör.

These tables cover V13.2 Appendix C, Table C.2. Apply [K1–K14](encodings.md#2-canonical-encoding-rules) and the [common record header](encodings.md#41-common-record-header-rsd-evd-02-rsd-evd-05-rsd-obs-03-v132-table-81). LSA and backhaul HELLO remain in encodings §§4.7 and 4.15. The tables give body wire order. Fields marked **Proposal** are decisions of this document.

## Common record type assignments

| Field | Body bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| Type discriminator | 0 | u8 from the common header. Proposed 0x31 = link-measurement fact, 0x32 = corrupted-copy fact, 0x33 = first-hop receipt. | **Proposal** for the shared registry under K9. These are vehicle record allocations outside the headquarters-reserved range. Use the allocated suite/schema identifier. | Repeating the discriminator in the body adds a second identity check. |

The allocating owners confirm the three codes together so that the same code cannot identify two layouts in one schema.

## Link-measurement fact

The signed I2 report uses the common header's origin as the measuring node.

| Field | Body bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| Neighbor | 8 | Vehicle NodeId, distinct from the measuring node | Encodings §3 and Table C.2. | A roster index changes the common identity representation. |
| Measurement window | 4 | u32 index, 0–2^32−1, of a 10 s interval from mission start | **Proposal.** RSD-NET-02a supplies the period. Compare the end of the measurement interval with the start of the envelope window in mission time, after checked conversion. It must end by that start. The two window indices use their own durations. | Deriving it from the envelope prevents later publication of an earlier window. |
| Frames sent and received | 16 | Four u32 frame counts ordered origin→neighbor TX, origin→neighbor RX, neighbor→origin TX, neighbor→origin RX. Each is 0–4,294,967,295. | **Proposal.** Table C.2 has both directions. Count distinct eligible transmissions in the same window and their successful receptions in that cohort. RX ≤ TX in each direction. Publish only known counts and reject overflow. | u16 can overflow at high frame rates. |
| ETX pair | 4 | Two u16 Q8.8 Etx values in the same direction order. Encoded 256–65,535, equivalent to 1–255.99609375 transmissions. | Encodings §3 with saturation at the upper bound. **Proposal.** When there were no successful receptions in a direction, use the saturated value and retain the underlying counts. | A second ETX scale would diverge from LSA. |
| Mean SNR of inbound frames | 1 or 3 | K8 presence flag u8, then u16 centidecibels with bias 32,768 when present. Decode (q−32,768)/100 dB, range −327.68 to +327.67 dB. | **Proposal.** Flag 0 means no sample and carries zero value bytes. Flag 1 carries the quantized mean in dB of the inbound samples. Round and saturate under K3–K4. | A reserved numeric sentinel would remove a valid code and depart from K8. |

Body length is 33 B without an SNR value and 35 B with one.

## Corrupted-copy fact

This signed I3 record identifies the received copy and the attempt that carried it. The body keeps the path that applied to that attempt. RSD-NET-03a governs the M-DEL evidence boundary. RSD-SEC-05a uses the source and the attempt's actual forwarders to derive the suspect set.

| Field | Body bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| Source | 8 | Original sender's vehicle NodeId | Table C.2. The common header origin is the reporting node. | A second reporting NodeId duplicates the envelope. |
| Flow, sequence, attempt | 1+5+2 | u8 0–255, u40 1–2^40−1, u16 0–65,535 | Table C.2, crypto §5.6 and the TDP data header proposal (TULPAR-480). | The evidence record sequence names a different object. |
| Hash of the received copy | 48 | Hash48 of the copy at receipt, with the coverage defined below | Table C.2 and K12. **Proposal** for byte coverage and label. | Hashing mutable hop metadata changes the hash during correct forwarding. |
| Sending hop | 8 | Immediate sender's vehicle NodeId | Table C.2. Require the NodeId to match the recorded route and pointer below. | Deriving it alone would lose the observed hop identity. |
| Attempt path header | 3+8×n, 11–155 | TDP source-route encoding (u8 count and 1–19 NodeIds), then u8 received hop limit and u8 route pointer | **Proposal.** Preserve the received path fields verbatim. Route entries are distinct, exclude source and end at destination. Pointer i is 0–n−1, limit is 1–(n−i), reporter is route[i], and sending hop is source for i=0 or route[i−1] otherwise. | Copying the whole TDP header repeats source, flow, sequence and attempt. |

The body is 75+8×n B. The path prefix before the receiving pointer identifies prior forwarders in this attempt. Links from later attempts do not change that prefix.

## First-hop receipt

The first forwarder signs the receipt for the copy received from the source. A direct delivery has no forwarder. For RSD-SEC-05b, the consumer binds the origin, source, flow, sequence and attempt to the expected route. It checks that the receipt origin is route[0] for that exact attempt before using the hash to clear the source.

| Field | Body bytes | Type, unit and accepted range | Source or proposal | Alternative |
|---|---:|---|---|---|
| Source | 8 | Original sender's vehicle NodeId | Table C.2. The first forwarder is the common header origin. | An extra first-forwarder NodeId repeats the signer identity. |
| Flow, sequence, attempt | 1+5+2 | u8 0–255, u40 1–2^40−1, u16 0–65,535 | Table C.2 and the TDP attempt identifier. | A local hop counter cannot identify the end-to-end attempt. |
| Hash of content received from the source | 48 | Hash48 with the same coverage as the corrupted-copy fact | Table C.2 and K12. **Proposal** for byte compatibility with the source's expected content hash. | Hashing plaintext prevents a forwarder that lacks the end-to-end key from producing the receipt. |
| First forwarder signature | 0 in body, 4,627 in standalone receipt trailer | Common ML-DSA-87 Signature, under the certificate of the common header origin | **Proposal.** Sign `TULPAR/1/first-hop-receipt` followed by the canonical common header and 64 B body. Verify the standalone signature even when a copy is carried inside a signed evidence bundle. | A bundle signature alone would require the enclosing evidence bundle to verify a receipt on its own. |

The standalone signature is produced by the first forwarder. The receipt is carried by the authenticated record-delivery path. Evidence ingestion uses the existing authorized signed-record boundary. The receipt adds no direct evidence writer to M-DEL.

## Copy hash coverage

The source, first forwarder and corrupted-copy reporter use the same rule. Hash SHA-384 over `TULPAR/1/tdp-copy`, then the immutable canonical TDP associated data through the source route, the end-to-end ciphertext bytes and its 16 B tag. Hash the received ciphertext and tag before any end-to-end processing or repair. The hop limit, route pointer, overlay header and hop tag are outside this coverage. The expected hash is specific to one attempt.

A receipt can be carried in a signed evidence bundle. That bundle's 48 B **BundleId** remains the evidence content identifier of encodings §3 and HL-12. The 16 B **DTN bundle identity** in the delivery-format proposal names a source and creation time. Neither replaces the source/flow/sequence/attempt reference in these records.

## Acceptance checks

Each body needs a canonical byte vector, a round trip and malformed-input rejection. Cover delayed measurement windows, both count directions and overflow, no-sample and bounded SNR, an inconsistent sending hop or pointer, and a receipt signed by a different forwarder or for a different attempt. Check equal copy hashes across legitimate hop forwarding and different hashes when protected bytes change.
