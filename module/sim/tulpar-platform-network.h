/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_PLATFORM_NETWORK_H
#define TULPAR_PLATFORM_NETWORK_H

#include "tulpar-json.h"
#include "tulpar-result-manifest.h"

#include "ns3/net-device-container.h"
#include "ns3/node-container.h"

#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// The simulated network of the platforms of a run.
struct PlatformNetwork
{
    std::vector<std::string> platformIds; ///< PlatformId of each node, in type and PlatformId order
    NodeContainer nodes;                  ///< the nodes
    NetDeviceContainer devices;           ///< the Wi-Fi device of each node
    std::vector<StreamAssignment> streams; ///< random streams of every component (RSD-EXP-10c)
};

/**
 * Set up the network of a run from its input files: 802.11n ad hoc Wi-Fi with the channel profile
 * and the link table of harness.json, IPv4 and OLSR (RSD-COM-01a). Every platform stands at its
 * start position at the height of its kind. Set the seed and the run number before.
 *
 * A harness configuration with link changes or with another band than 2.4 GHz throws
 * std::invalid_argument, because the set-up does not support them.
 * @param scenario a scenario without problems
 * @param harness a harness configuration without problems for this scenario
 * @return the network
 */
PlatformNetwork SetUpPlatformNetwork(const JsonValue& scenario, const JsonValue& harness);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_PLATFORM_NETWORK_H */
