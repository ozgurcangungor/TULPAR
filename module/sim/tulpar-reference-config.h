/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_REFERENCE_CONFIG_H
#define TULPAR_REFERENCE_CONFIG_H

#include <cstdint>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar
 * Vehicle type of a roster entry.
 */
enum class VehicleType : uint8_t
{
    UAV,         ///< unmanned aerial vehicle
    USV,         ///< unmanned surface vehicle
    COMMAND_SHIP ///< optional command ship (RSD Section 1.4)
};

/**
 * @ingroup tulpar
 * Group membership of a roster entry (RSD-ORG-01).
 */
enum class Group : uint8_t
{
    A,   ///< group A
    B,   ///< group B
    C,   ///< group C
    NONE ///< no group; the command ship (RSD-ORG-01c)
};

/**
 * @ingroup tulpar
 * Sensor profile of a roster entry: one of the three root classes, no sensor that
 * fusion counts, or not yet assigned.
 */
enum class SensorProfile : uint8_t
{
    EO_X,      ///< root class EO-X
    IR_Y,      ///< root class IR-Y
    RADAR_Z,   ///< root class radar-Z
    NONE,      ///< no sensor that fusion counts (RSD-ORG-01d)
    UNASSIGNED ///< the mission configuration does not state the profile of this vehicle
};

/**
 * @ingroup tulpar
 * Agent build of a roster entry (RSD-CMC-05b).
 */
enum class AgentBuild : uint8_t
{
    E,         ///< build E, EO-X vehicles
    I,         ///< build I, IR-Y vehicles and the command ship
    R,         ///< build R, radar-Z vehicles
    UNASSIGNED ///< follows the sensor profile, which is not yet assigned
};

/**
 * @ingroup tulpar
 * One entry of the mission roster.
 */
struct RosterEntry
{
    std::string name;     ///< roster name, for example "UAV-1"
    uint32_t rank{0};     ///< rank number (RSD Section 1.4, reference fleet)
    VehicleType type;     ///< vehicle type
    Group group;          ///< group membership
    SensorProfile sensor; ///< sensor profile
    AgentBuild build;     ///< agent build
    bool gateway{false};  ///< designated gateway named in the mission plan
};

/**
 * @ingroup tulpar
 * Mission configuration (RSD Table 1.4): roster, operating area, sectors, mission
 * length and designated gateways.
 *
 * This header belongs to the simulation harness (M-SIM). Agent code must not
 * include it (tools/check_static.py, RSD-SIM-02a).
 */
struct MissionConfig
{
    std::string area;                      ///< operating area
    std::vector<std::string> land;         ///< land in the operating area besides the main island
    uint32_t sectors{0};                   ///< number of search sectors
    std::vector<std::string> groupSectors; ///< sector of group A, B and C, in that order
    std::string commandShipStation;        ///< station of the command ship, when present
    uint32_t durationS{0};                 ///< mission length in seconds
    std::vector<RosterEntry> roster;       ///< fixed roster of the mission
};

/**
 * @ingroup tulpar
 * Result of a configuration check.
 */
enum class CheckResult : uint8_t
{
    PASS,      ///< the configuration meets the requirement
    FAIL,      ///< the configuration violates the requirement
    INCOMPLETE ///< the configuration lacks information that the check needs
};

/**
 * @ingroup tulpar
 * Reference configuration of RSD Section 1.4 and Table 1.4: twelve UAVs and seven
 * USVs in groups A, B and C, three sectors around Marmara Island, 30 minutes,
 * designated gateways USV-1, USV-3 and USV-6.
 *
 * The roster follows the reference fleet of RSD Section 1.4: in every group the
 * first two UAVs carry EO-X, the other two IR-Y, and every USV radar-Z. Rank
 * numbers are UAV-1 to UAV-12 = 1-12, USV-1 to USV-7 = 13-19 and the command
 * ship = 20. Each vehicle runs the build of its sensor profile (RSD-CMC-05b), so
 * the three gateway USVs share build R (LIM-45). The command ship belongs to no
 * group, carries no sensor that fusion counts and runs build I (RSD-ORG-01c,
 * RSD-ORG-01d). The coastline (AS7, 1 km land mask) is ReferenceLandMask() in
 * tulpar-land-mask.h.
 *
 * @param withCommandShip true to include the optional command ship
 * @return the reference mission configuration
 */
MissionConfig ReferenceMissionConfig(bool withCommandShip);

/**
 * @ingroup tulpar
 * Names of the designated gateways, in roster order.
 *
 * @param config mission configuration
 * @return gateway names
 */
std::vector<std::string> GatewayNames(const MissionConfig& config);

/**
 * @ingroup tulpar
 * RSD-ORG-01a: the roster assigns group A = {UAV-1 to UAV-4, USV-1, USV-2}, group
 * B = {UAV-5 to UAV-8, USV-3 to USV-5} and group C = {UAV-9 to UAV-12, USV-6,
 * USV-7}, and no other vehicle. Any other assignment fails.
 *
 * @param config mission configuration
 * @return PASS or FAIL
 */
CheckResult CheckReferenceGroups(const MissionConfig& config);

/**
 * @ingroup tulpar
 * RSD-ORG-01b: each group includes at least one vehicle with EO-X, one with IR-Y
 * and one with radar-Z.
 *
 * @param config mission configuration
 * @return PASS if every group has all three root classes; FAIL if a group lacks a
 *         class and none of its profiles is UNASSIGNED; INCOMPLETE otherwise
 */
CheckResult CheckGroupComposition(const MissionConfig& config);

/**
 * @ingroup tulpar
 * RSD-CMC-05b: every vehicle carries a build tag, and the build follows the
 * sensor profile: E for EO-X, I for IR-Y and the command ship, R for radar-Z.
 *
 * @param config mission configuration
 * @return PASS if every build matches; FAIL if a build is set and differs from
 *         its profile; INCOMPLETE if a profile or build is UNASSIGNED
 */
CheckResult CheckBuilds(const MissionConfig& config);

/**
 * @ingroup tulpar
 * RSD Section 1.4: the rank numbers of the reference fleet are UAV-1 to UAV-12 =
 * 1-12, USV-1 to USV-7 = 13-19 and the command ship = 20.
 *
 * @param config mission configuration
 * @return PASS or FAIL
 */
CheckResult CheckReferenceRanks(const MissionConfig& config);

/**
 * @ingroup tulpar
 * RSD-ORG-01c: the command ship belongs to no group.
 *
 * @param config mission configuration
 * @return PASS or FAIL
 */
CheckResult CheckCommandShipGroup(const MissionConfig& config);

/**
 * @ingroup tulpar
 * RSD-ORG-01d, roster part: the command ship's roster entry has no sensor profile
 * that fusion counts.
 *
 * @param config mission configuration
 * @return PASS or FAIL
 */
CheckResult CheckCommandShipSensor(const MissionConfig& config);

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_REFERENCE_CONFIG_H
