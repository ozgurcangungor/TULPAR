# TULPAR sea channel and agent radio

**Status:** Approved by Özgür Can Güngör.
**Issues:** TULPAR-490 (implementation in M-SIM), TULPAR-257 (RSD-NET-01b, the 32 km test).

## 1. Sources

- RSD: the "Radio and channel" paragraph of Section 2, RSD-NET-01b, RSD-NET-01c, AS6, AS7, AS8, LIM-08, LIM-09 and LIM-14.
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
| D3 | Section 5.2: a 9 µs slot, unicast failing beyond about 1.35 km | The 20 µs slot of ns-3 for 802.11n at 2.4 GHz; unicast fails beyond about 3 km | Measured (Section 3). The broadcast-only overlay is still required. LIM-14 is about 5 slots at 32 km, not 12. Table 4.29 was calculated without stating the slot; E1 measures the real shares. |
| D4 | Section 2.5: range table of 19 km UAV–UAV and 32 km UAV–USV | 32.7 km for both | The 19 km came from the interference pattern of the predecessor model, which D1 leaves out. |

## 5. Later, only if an experiment needs it

Fading can be added with ns-3's `NakagamiPropagationLossModel` as a sensitivity factor. It would make links near the edge random, and M16 would then record honest links beyond the range as impossible (AS8), so it is not part of the reference channel.
