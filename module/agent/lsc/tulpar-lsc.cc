/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-lsc.h"

#include "ns3/simulator.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ns3
{
namespace tulpar
{

namespace
{

/**
 * Whether a position lies in a region or on its boundary (RSD-LSC-02a).
 *
 * @param region the region
 * @param position the position
 * @return true if it does
 */
bool
Contains(const SafetyRegion& region, const LocalPosition& position)
{
    return position.xM >= region.xMinM && position.xM <= region.xMaxM &&
           position.yM >= region.yMinM && position.yM <= region.yMaxM;
}

/**
 * Whether a segment has a point in common with a region, its boundary included.
 *
 * @param region the region
 * @param a start of the segment
 * @param b end of the segment
 * @return true if it does
 */
bool
Touches(const SafetyRegion& region, const LocalPosition& a, const LocalPosition& b)
{
    if (std::max(a.xM, b.xM) < region.xMinM || std::min(a.xM, b.xM) > region.xMaxM ||
        std::max(a.yM, b.yM) < region.yMinM || std::min(a.yM, b.yM) > region.yMaxM)
    {
        return false;
    }
    // The bounding boxes meet, so the segment misses the region only if all four corners lie
    // strictly on one side of its line.
    const auto side = [&a, &b](double xM, double yM) {
        return (b.xM - a.xM) * (yM - a.yM) - (b.yM - a.yM) * (xM - a.xM);
    };
    const auto [low, high] = std::minmax({side(region.xMinM, region.yMinM),
                                          side(region.xMinM, region.yMaxM),
                                          side(region.xMaxM, region.yMinM),
                                          side(region.xMaxM, region.yMaxM)});
    return low <= 0 && high >= 0;
}

} // namespace

LscModule::LscModule(VehicleIdentity self, EventSink& sink, SafetyMap map)
    : AgentModule(std::move(self), sink),
      m_map(std::move(map))
{
}

std::string
LscModule::Code() const
{
    return "LSC";
}

void
LscModule::Start()
{
    Emit(MakeEvent("START"));
}

SafetyDecision
LscModule::Decide(const ExecutionRequest& request) const
{
    const SafetyDecision decision{request.requestId,
                                  Simulator::Now().GetMilliSeconds(),
                                  Check(request)};
    Emit(MakeEvent("SAFETY_DECISION")
             .With("request", decision.requestId)
             .With("result", decision.IsAccepted() ? "Accepted" : "Refused")
             .With("reason", decision.refusal ? ToString(*decision.refusal) : "None"));
    return decision;
}

std::optional<RefusalReason>
LscModule::Check(const ExecutionRequest& request) const
{
    const auto isFinite = [](const LocalPosition& position) {
        return std::isfinite(position.xM) && std::isfinite(position.yM);
    };
    if (request.requestId.empty() || request.platformId != m_self.name ||
        !isFinite(request.start) || !isFinite(request.end) || !request.startMs || !request.endMs ||
        *request.startMs < 0 || *request.endMs < *request.startMs)
    {
        return RefusalReason::MALFORMED;
    }
    // The area is convex: a segment lies in it exactly if both its end points do.
    if (!Contains(m_map.area, request.start) || !Contains(m_map.area, request.end))
    {
        return RefusalReason::OUTSIDE_AREA;
    }
    if (m_map.avoidsLand && Touches(m_map.land, request.start, request.end))
    {
        return RefusalReason::ON_LAND;
    }
    // The platform is at the end position at endMs, so that instant belongs to the movement.
    for (const auto& zone : m_map.zones)
    {
        if (*request.startMs < zone.activeToMs && *request.endMs >= zone.activeFromMs &&
            Touches(zone.region, request.start, request.end))
        {
            return RefusalReason::RESTRICTED_ZONE;
        }
    }
    return std::nullopt;
}

} // namespace tulpar
} // namespace ns3
