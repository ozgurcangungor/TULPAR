/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_STREAMS_H
#define TULPAR_STREAMS_H

#include "tulpar-result-manifest.h"

#include "ns3/net-device-container.h"
#include "ns3/node-container.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// Random streams that are reserved for one component (RSD-EXP-10b).
struct StreamRange
{
    std::string component; ///< name of the component
    int64_t first{0};      ///< first stream of the range
    int64_t last{0};       ///< last stream of the range
};

/// @return the stream ranges of RSD-EXP-10b
const std::vector<StreamRange>& GetStreamRanges();

/**
 * Check that the ranges do not overlap and that every component stays inside its own range.
 * @param ranges the reserved ranges
 * @param assignments the assigned streams
 * @return the problems; empty if the run may start
 */
std::vector<std::string> CheckStreams(const std::vector<StreamRange>& ranges,
                                      const std::vector<StreamAssignment>& assignments);

/**
 * Assign the random streams of the channel, the Wi-Fi devices, OLSR and the IP stack, and reserve
 * one stream for each agent. The run stops if CheckStreams finds a problem.
 * @param nodes the agent nodes with their network stack, in type and PlatformId order
 * @param devices the Wi-Fi device of each node, in the same order; all on one channel
 * @return the assignment of every component, in the order of GetStreamRanges
 */
std::vector<StreamAssignment> AssignRandomStreams(const NodeContainer& nodes,
                                                  const NetDeviceContainer& devices);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_STREAMS_H */
