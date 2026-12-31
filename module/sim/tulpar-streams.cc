/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-streams.h"

#include "ns3/abort.h"
#include "ns3/internet-stack-helper.h"
#include "ns3/olsr-helper.h"
#include "ns3/wifi-helper.h"
#include "ns3/yans-wifi-channel.h"

#include <algorithm>

namespace ns3
{
namespace tulpar
{

const std::vector<StreamRange>&
GetStreamRanges()
{
    static const std::vector<StreamRange> ranges{
        {"Channel", 0, 999},
        {"Wi-Fi", 1000, 9999},
        {"OLSR", 10000, 19999},
        {"IP stack", 20000, 20999},
        {"Agents", 21000, 21999},
    };
    return ranges;
}

std::vector<std::string>
CheckStreams(const std::vector<StreamRange>& ranges,
             const std::vector<StreamAssignment>& assignments)
{
    std::vector<std::string> problems;
    for (auto a = ranges.begin(); a != ranges.end(); ++a)
    {
        for (auto b = std::next(a); b != ranges.end(); ++b)
        {
            if (a->first <= b->last && b->first <= a->last)
            {
                problems.push_back("the stream ranges of " + a->component + " and " + b->component +
                                   " overlap");
            }
        }
    }
    for (const auto& used : assignments)
    {
        const auto range = std::find_if(ranges.begin(), ranges.end(), [&used](const auto& r) {
            return r.component == used.component;
        });
        if (range == ranges.end())
        {
            problems.push_back(used.component + " has no stream range");
        }
        else if (used.first < range->first || used.first + used.count - 1 > range->last)
        {
            problems.push_back(used.component + " leaves its stream range");
        }
    }
    return problems;
}

std::vector<StreamAssignment>
AssignRandomStreams(const NodeContainer& nodes, const NetDeviceContainer& devices)
{
    const auto channel = DynamicCast<YansWifiChannel>(devices.Get(0)->GetChannel());
    NS_ABORT_MSG_UNLESS(channel, "the devices share no Yans Wi-Fi channel");

    std::vector<StreamAssignment> assignments;
    const auto assign = [&assignments](const std::string& component, const auto& assignFrom) {
        const auto& ranges = GetStreamRanges();
        const auto range = std::find_if(ranges.begin(), ranges.end(), [&component](const auto& r) {
            return r.component == component;
        });
        assignments.push_back({component, range->first, assignFrom(range->first)});
    };
    assign("Channel", [&](int64_t first) { return channel->AssignStreams(first); });
    assign("Wi-Fi", [&](int64_t first) { return WifiHelper::AssignStreams(devices, first); });
    assign("OLSR", [&](int64_t first) { return OlsrHelper().AssignStreams(nodes, first); });
    assign("IP stack",
           [&](int64_t first) { return InternetStackHelper().AssignStreams(nodes, first); });
    assign("Agents", [&](int64_t) { return static_cast<int64_t>(nodes.GetN()); });

    for (const auto& problem : CheckStreams(GetStreamRanges(), assignments))
    {
        NS_ABORT_MSG("RSD-EXP-10b: " << problem);
    }
    return assignments;
}

} // namespace tulpar
} // namespace ns3
