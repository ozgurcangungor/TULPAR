# TULPAR sea channel and agent radio

**Status:** Approved by Özgür Can Güngör.
**Issues:** TULPAR-490 (implementation in M-SIM), TULPAR-257 (RSD-NET-01b, the 32 km test), TULPAR-479 (channel budget, Section 6).

## 1. Sources

- RSD: the "Radio and channel" paragraph of Section 2, RSD-NET-01b, RSD-NET-01c, AS6, AS7, AS8, LIM-08, LIM-09 and LIM-14; for Section 6, Section 4.10 and Table 4.29.
- V13.2 Section 2.5: *"IEEE 802.11n ad hoc on channel 6 of the 2.4 GHz band (2437 MHz, 20 MHz), fixed rate HtMcs0 (6.5 Mbit/s), 30 dBm transmit power and 5 dBi omnidirectional antennas, which gives 35 dBm EIRP."* And: *"Each İDA carries two antennas on one mast (8 m and 6.5 m) and receives on the stronger; İHA fly at 150 m."*
- V13.2 Table 14.2: the island shadow is a loss model that blocks every link whose line of sight crosses land (AS7).

V13.2 is not part of this repository. The values above are quoted here so that the repository holds their source.

## 2. Model and parameters

| Item | Value | Source or reason |
|---|---|---|
| Loss model | `ns3::TwoRayGroundPropagationLossModel`, `Frequency` 2.437e9 | Section 4, D1 |
| Island shadow | Loss model that blocks a link whose line of sight crosses the land mask; added with `AddPropagationLoss` | AS7. The losses are deterministic and add in dB, so the order in the chain does not change the result. |
| Delay | `ns3::ConstantSpeedPropagationDelayModel` | Propagation delay is part of LIM-14 |
| Standard, channel | 802.11n ad hoc, channel 6 (2437 MHz, 20 MHz) | V13.2 Section 2.5 |
| Rate | `DataMode` = `NonUnicastMode` = HtMcs0 | RSD-NET-01c |
| Transmit power | `TxPowerStart` = `TxPowerEnd` = 30 dBm | V13.2 Section 2.5 |
| Antenna gain | `TxGain` = `RxGain` = 5 dBi | V13.2 Section 2.5 |
| Preamble detection | `ThresholdPreambleDetectionModel`, `MinimumRssi` = -95 dBm, `Threshold` = 4 dB (default) | Below the noise floor, so the 4 dB SNR threshold decides. The ns-3 default of -82 dBm would end every link at about 12.3 km. |
| Noise figure | `RxNoiseFigure` = 6.5 dB | Calibration (AS8): the value that gives links from a UAV the architecture's 32 km. With the ns-3 default of 7 dB the range is 30.8 km. |
| Antenna height | The node's z coordinate: UAV 150 m, USV 8 m | V13.2 Section 2.5. A node at z = 0 receives nothing under this model. |
| Slot | 20 µs, the ns-3 value for 802.11n in the 2.4 GHz band (ad hoc, no short slot) | D3 |

## 3. Ranges

The ranges come from the SNR threshold, so they are sharp: a link exists or it does not.

| Link | Range | Limited by |
|---|---|---|
| UAV–UAV | 32.7 km | Free-space part of the model (the two-ray crossover is beyond 1000 km) |
| UAV–USV | 32.7 km | Free-space part (crossover at about 122 km) |
| USV–USV | 14.6 km | Fourth-power part beyond the crossover at about 6.5 km |

Measured on 2 December 2026 with a two-node probe on ns-3.49 (broadcast HtMcs0 frames of 150 and 1400 bytes, 100 frames per point). The probe is not in the repository; TULPAR-490 repeats these checks in CI.

| Setting | Distance | Frames received |
|---|---|---|
| UAV (150 m)–USV (8 m) | 32.5 km | 100/100 |
| UAV (150 m)–USV (8 m) | 33 km | 0/100 |
| UAV (150 m)–UAV (150 m) | 32.5 km / 33 km | 100/100 / 0/100 |
| USV (8 m)–USV (8 m) | 14 km / 15 km | 100/100 / 0/100 |
| Friis, the radio above, ns-3 default receiver (-82 dBm, 7 dB) | 12 km / 13 km | 100/100 / 0/100 |
| Unicast with MAC acknowledgements, UAV–UAV | 2.9 km / 3.1 km | 50/50 / 7/50 (acknowledgements time out) |

A range cut-off (`RangePropagationLossModel`) is not used. It measures the slant distance, so a UAV at 150 m and a USV 32 km away horizontally are 32 000.3 m apart, and a cut-off at 32 km would drop the pair of the RSD-NET-01b test.

## 4. Departures from the architecture

| No | V13.2 | Here | Reason |
|---|---|---|---|
| D1 | Section 2.5: the sea channel of the predecessor design, two-ray over a curved earth with Fresnel reflection, roughness and Rician fading | The two-ray ground model of ns-3, without curvature, Fresnel reflection, roughness or fading | The model is standard and deterministic and needs no invented parameters. The predecessor's parameters are not available. Curvature does not bind inside the ranges above: the radio horizon is 23 km for two 8 m antennas, 62 km for 150 m and 8 m, and 101 km for two UAVs. The RSD needs no fading or sea-state dependence of the channel (LIM-08). |
| D2 | Section 2.5: two USV antennas at 8 m and 6.5 m, receiving on the stronger | One antenna at 8 m | Under this model the higher antenna is never weaker, so the second one changes nothing. |
| D3 | Section 5.2: a 9 µs slot, unicast failing beyond about 1.35 km | The 20 µs slot of ns-3 for 802.11n at 2.4 GHz; unicast fails beyond about 3 km | Measured (Section 3). The broadcast-only overlay is still required. LIM-14 is about 5 slots at 32 km, not 12. Table 4.29 of the RSD is calculated with this slot (Section 6); E1 measures the real shares. |
| D4 | Section 2.5: range table of 19 km UAV–UAV and 32 km UAV–USV | 32.7 km for both | The 19 km came from the interference pattern of the predecessor model, which D1 leaves out. |

## 5. Later, only if an experiment needs it

Fading can be added with ns-3's `NakagamiPropagationLossModel` as a sensitivity factor. It would make links near the edge random, and M16 would then record honest links beyond the range as impossible (AS8), so it is not part of the reference channel.

## 6. Airtime and the channel budget

RSD Table 4.29 (Section 4.10) is calculated from the airtime of each broadcast frame under the configuration of Section 2 (TULPAR-479). The airtime of a frame with a PSDU of L bytes is

t(L) = 36 µs + 6 µs + 4 µs × ceil((22 + 8L) / 26) + 220 µs.

| Term | Value | Source |
|---|---|---|
| Preamble | 36 µs, HT-mixed format with one HT-LTF | ns-3.49 `HtPhy`, one spatial stream |
| Signal extension | 6 µs in the 2.4 GHz band | ns-3.49 `WifiPhy::CalculateTxDuration` (checked below) |
| Data symbols | 4 µs each with the 800 ns guard interval; 26 data bits per symbol at HtMcs0, after 16 service and 6 tail bits | HT PHY of IEEE 802.11 |
| PSDU | Message content + 52 B overlay header + 28 B IPv4 and UDP + 38 B MAC (QoS data header 26 B, frame check sequence 4 B, LLC/SNAP 8 B). An LSC beacon carries only the 38 B MAC part. | `encodings.md`, Section 4.4. `WifiMacHelper` of ns-3.49 enables QoS for every standard from 802.11n on, so data frames carry the QoS header. |
| Channel access | AIFS of AC_BE (SIFS 10 µs + 3 slots of 20 µs) and the mean back-off of 7.5 slots (CWmin 15): 220 µs | Default EDCA parameters of ns-3.49 `WifiMac`; slot of Section 2 |

Group-addressed frames get no MAC acknowledgment and no MAC retransmission, so no acknowledgment time is counted.

**Check against ns-3.** On 9 December 2026, `WifiPhy::CalculateTxDuration` of ns-3.49 (HtMcs0, HT-mixed, 20 MHz, 800 ns, 2.4 GHz) gave the PHY part of t(L) for every PSDU length the budget uses: 1914 µs for 1518 B (a fragment with 1400 B of content), 1278 µs for 1000 B, 678 µs for 512 B (digest), 566 µs for 420 B (telemetry), 218 µs for 138 B (HELLO), 206 µs for 128 B (hop acknowledgment) and 122 µs for 62 B (LSC beacon). The probe is not in the repository.

**Rows.** Sizes are those of `encodings.md` and `network-delivery-formats.md`; a message longer than 1400 B is sent as fragments of at most 1400 B of content (RSD-NET-01f).

| Traffic | Frames | Share |
|---|---|---|
| Telemetry | 20 per s; 302 B (150 B and 19 MACs of 8 B) | 1.57 % |
| HELLO | 10 per s; 20 B body | 0.44 % |
| Hop handshakes | 190 per 600 s; HS1 1600 B, HS2 10 951 B, HS3 9351 B (2, 8 and 7 fragments) | 1.07 % |
| Bundles | 4 per s; 5500 B (4 fragments) | 3.37 % |
| Pull repair | 20 % of the bundle airtime | 0.67 % |
| Digests | 4 per s; 394 B | 0.36 % |
| C1/C2 and hop acknowledgments | Per 5 s, 2 flows × 3 hops: a 600 B message and a 10 B acknowledgment body | 0.19 % |
| Group Status Summary | 3 components × 4 copies × 10 hops per 30 s; 7515 B (6 fragments) | 4.69 % |
| Operator commands | 20 per 60 s; 9390 B, the largest two-signature command (7 fragments) | 0.48 % |
| LSC beacons | 20 per s; 24 B raw frame | 0.68 % |
| Total |  | 13.52 % |
| Evidence plane; control plane |  | 4.40 %; 1.51 % |

Derived values in Section 4.10 of the RSD: a frame with 1400 B of content takes 2134 µs, so R_eff = 1400 × 8 bit / 2134 µs ≈ 5.25 Mbit/s. The G3 proof of `encodings.md`, Section 4.9 (10 478 B, 8 fragments) sent by 20 nodes takes about 324 ms. The free part of the evidence-plane cap is 10 % − 4.40 % = 5.60 %, so T_drain ≈ 13.2 MB × 8 / (0.056 × 5.25 Mbit/s) ≈ 359 s.

The calculation leaves out collisions, hidden terminals, the late carrier sense at long range (LIM-14) and the actual back-off draws; E1 measures the real shares. RSD v1.1 used the basis of V13.2 (a 32 B overlay header, 36 B of MAC overhead, DIFS 34 µs and a 9 µs slot). That basis reproduces its telemetry, HELLO, bundle and pull shares, and its handshake and C1/C2 shares within 0.01 percentage points; the same basis does not reproduce its digest, Group Status Summary, operator-command and LSC-beacon shares.
