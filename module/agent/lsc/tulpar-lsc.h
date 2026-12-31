/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_LSC_H
#define TULPAR_LSC_H

#include "tulpar-agent-module.h"
#include "tulpar-safety.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar
 * Axis-parallel rectangle of the local frame, in meters. Its boundary belongs to it.
 */
struct SafetyRegion
{
    double xMinM{0}; ///< western edge
    double xMaxM{0}; ///< eastern edge
    double yMinM{0}; ///< southern edge
    double yMaxM{0}; ///< northern edge
};

/**
 * @ingroup tulpar
 * Restricted zone that is active in [activeFromMs, activeToMs) (RSD-LSC-02c).
 */
struct RestrictedZone
{
    SafetyRegion region;      ///< the zone
    uint64_t activeFromMs{0}; ///< first logical time in ms at which it is active
    uint64_t activeToMs{0};   ///< first logical time in ms at which it is no longer active
};

/**
 * @ingroup tulpar
 * What M-LSC knows about the platform and its surroundings, configured from the scenario (RSD
 * Table 4.25, I25). A map that is not configured has an empty area, so every movement is refused.
 */
struct SafetyMap
{
    bool avoidsLand{true};             ///< true for a USV, false for a UAV
    SafetyRegion area;                 ///< the operating area
    SafetyRegion land;                 ///< the land square
    std::vector<RestrictedZone> zones; ///< the timed restricted zones
};

/**
 * @ingroup tulpar
 * M-LSC, local safety controller (RSD Section 4.8). Decides whether the own platform may execute a
 * straight movement segment. Its only input at run time is the execution request; it links no
 * agent module and no record decoder (MD19).
 */
class LscModule : public AgentModule
{
  public:
    /**
     * Constructor.
     *
     * @param self identity of the vehicle that runs the module
     * @param sink event sink of the run
     * @param map area, land and zones that the segments are checked against
     */
    LscModule(VehicleIdentity self, EventSink& sink, SafetyMap map);

    std::string Code() const override;
    void Start() override;

    /**
     * Decide an execution request (RSD Table 4.25, I14) and record the decision (RSD-LSC-04a). A
     * refusal is an ordinary result (RSD-LSC-03d).
     *
     * @param request the request
     * @return the acceptance, or the refusal with its reason (I17)
     */
    SafetyDecision Decide(const ExecutionRequest& request) const;

  private:
    /**
     * Check a request in the order of RSD-LSC-01c.
     *
     * @param request the request
     * @return the first reason that applies; empty if none does
     */
    std::optional<RefusalReason> Check(const ExecutionRequest& request) const;

    const SafetyMap m_map; ///< area, land and zones
};

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_LSC_H
