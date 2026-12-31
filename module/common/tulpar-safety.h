/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_SAFETY_H
#define TULPAR_SAFETY_H

#include <cstdint>
#include <limits>
#include <optional>
#include <string>

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar
 * Position in the local east-north-up frame, in meters. A coordinate that is not set is not
 * finite.
 */
struct LocalPosition
{
    double xM{std::numeric_limits<double>::quiet_NaN()}; ///< east
    double yM{std::numeric_limits<double>::quiet_NaN()}; ///< north
};

/**
 * @ingroup tulpar
 * Execution request from M-MIS to M-LSC for one straight movement segment (RSD Table 4.25, I14,
 * RSD-LSC-01a). A value that is not set makes the request Malformed (RSD-LSC-01d).
 */
struct ExecutionRequest
{
    std::string requestId;           ///< identifier of the request
    std::string platformId;          ///< the platform that is to move
    LocalPosition start;             ///< start position of the segment
    LocalPosition end;               ///< end position of the segment
    std::optional<uint64_t> startMs; ///< start of the movement, logical time in ms
    std::optional<uint64_t> endMs;   ///< arrival, logical time in ms
};

/**
 * @ingroup tulpar
 * Refusal reasons of M-LSC (RSD Section 4.19), in the order in which they are checked
 * (RSD-LSC-01c).
 */
enum class RefusalReason : uint8_t
{
    MALFORMED,
    OUTSIDE_AREA,
    ON_LAND,
    RESTRICTED_ZONE,
};

/**
 * Name of a refusal reason in the RSD.
 *
 * @param reason the reason
 * @return its name
 */
inline std::string
ToString(RefusalReason reason)
{
    switch (reason)
    {
    case RefusalReason::MALFORMED:
        return "Malformed";
    case RefusalReason::OUTSIDE_AREA:
        return "OutsideArea";
    case RefusalReason::ON_LAND:
        return "OnLand";
    case RefusalReason::RESTRICTED_ZONE:
        return "RestrictedZone";
    }
    return "";
}

/**
 * @ingroup tulpar
 * Reply of M-LSC to an execution request (RSD Table 4.25, I17). It cannot be changed after the
 * decision (RSD-LSC-04a).
 */
struct SafetyDecision
{
    const std::string requestId;                ///< the request that was decided
    const uint64_t timeMs;                      ///< logical time of the decision in ms
    const std::optional<RefusalReason> refusal; ///< the only reason; empty if accepted

    /**
     * Result of the decision.
     *
     * @return true if the movement may be executed
     */
    bool IsAccepted() const
    {
        return !refusal;
    }
};

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_SAFETY_H
