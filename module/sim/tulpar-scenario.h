/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_SCENARIO_H
#define TULPAR_SCENARIO_H

#include "ns3/net-device-container.h"
#include "ns3/node-container.h"
#include "ns3/ptr.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

class LandMask;

/**
 * @ingroup tulpar
 * Configuration of one run of the Phase 0 skeleton scenario.
 *
 * This header belongs to the simulation harness (M-SIM). Agent code must not
 * include it (tools/check_static.py, RSD-SIM-02a).
 */
struct ScenarioConfig
{
    uint32_t seed{1};             ///< run seed (RSD-SIM-01c)
    uint64_t run{1};              ///< run number; separates the MRG32k3a substreams
    double durationS{60.0};       ///< mission duration in seconds
    std::string attacker{"none"}; ///< hidden attacker label: a vehicle name or "none"
};

/**
 * @ingroup tulpar
 * Rates read back from the remote station manager of one agent's Wi-Fi station.
 */
struct StationRates
{
    std::string dataMode;       ///< DataMode attribute (RSD-NET-01c)
    std::string nonUnicastMode; ///< NonUnicastMode attribute (RSD-NET-01c)
};

/**
 * @ingroup tulpar
 * Outputs of one run.
 */
struct RunResult
{
    std::string eventLog;       ///< agent event log, one event per line
    std::string groundTruthLog; ///< ground-truth log written by the harness only
    uint64_t events{0};         ///< number of agent events
    uint64_t tx{0};             ///< number of beacons sent
    uint64_t rx{0};             ///< number of beacons received
    uint64_t traceHash{0};      ///< 64-bit hash of the agent event log
    /// Rates of every agent Wi-Fi station, one entry per station
    std::vector<StationRates> stationRates;
};

/**
 * @ingroup tulpar
 * Install the agent radio and the open-sea channel on every node (TULPAR-490).
 *
 * 802.11n ad hoc on channel 6 (2437 MHz, 20 MHz) at HtMcs0 for data and non-unicast frames
 * (RSD-NET-01c), 30 dBm transmit power, 5 dBi transmit and receive gain, 6.5 dB noise figure and
 * a -95 dBm preamble-detection floor. All nodes share one channel with two-ray ground loss at
 * 2437 MHz and constant-speed delay; no range cut-off is added, so the range comes from the
 * propagation model (AS8). The antenna height is the node's z coordinate: a node at z = 0 is
 * never heard, so a USV sits at 8 m and a UAV at its flight altitude.
 *
 * At 2437 MHz the two-ray crossover distance 4 pi h1 h2 / lambda is 122.6 km for a UAV at 150 m
 * and a USV at 8 m, so UAV links stay in the free-space region up to their range of about
 * 32.6 km and the UAV altitude does not change it. USV-USV links (8 m and 8 m, crossover 6.5 km)
 * fall off with the fourth power of distance and end at about 14.6 km.
 *
 * @param nodes the agent nodes, each with a mobility model
 * @return one Wi-Fi device per node, in node order
 */
NetDeviceContainer InstallAgentRadio(const NodeContainer& nodes);

/**
 * @ingroup tulpar
 * Install the agent radio of InstallAgentRadio(const NodeContainer&) on a channel that the land
 * blocks (AS7, TULPAR-156): the island shadow (IslandShadowLossModel, sim/tulpar-land-mask.h)
 * is chained after the two-ray ground loss, so a link whose straight path between the two
 * antennas meets a land cell of the mask is cut. Node positions are in the local frame of the
 * mask.
 *
 * @param nodes the agent nodes, each with a mobility model
 * @param landMask land mask of the operating area, for example ReferenceLandMask()
 * @return one Wi-Fi device per node, in node order
 */
NetDeviceContainer InstallAgentRadio(const NodeContainer& nodes, const Ptr<LandMask>& landMask);

/**
 * @ingroup tulpar
 * Run the Phase 0 skeleton scenario: UAV-1 and USV-1 with all eight agent modules,
 * an 802.11n ad hoc channel and the skeleton neighbor beacon.
 *
 * The function resets the random number generator, the stream counter and the
 * name registry, runs the simulation and destroys it, so that two calls with the
 * same configuration in one process produce identical results.
 *
 * @param config run configuration
 * @return the run outputs
 */
RunResult RunScenario(const ScenarioConfig& config);

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_SCENARIO_H
