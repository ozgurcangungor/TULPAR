/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-reference-config.h"

#include <array>
#include <map>
#include <set>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Roster label of the optional command ship; the RSD names no identifier for it.
const std::string COMMAND_SHIP_NAME = "CommandShip";

/// Designated gateways of the reference configuration (RSD Table 1.4).
const std::set<std::string> REFERENCE_GATEWAYS = {"USV-1", "USV-3", "USV-6"};

/// Rank number of the command ship (RSD Section 1.4, reference fleet).
constexpr uint32_t COMMAND_SHIP_RANK = 20;

/**
 * Group of each vehicle of the reference configuration (RSD-ORG-01a).
 *
 * @return vehicle name to group
 */
std::map<std::string, Group>
ReferenceGroups()
{
    std::map<std::string, Group> groups;
    for (int i = 1; i <= 12; ++i)
    {
        groups["UAV-" + std::to_string(i)] = i <= 4 ? Group::A : (i <= 8 ? Group::B : Group::C);
    }
    for (int i = 1; i <= 7; ++i)
    {
        groups["USV-" + std::to_string(i)] = i <= 2 ? Group::A : (i <= 5 ? Group::B : Group::C);
    }
    return groups;
}

/**
 * Sensor profile of a UAV of the reference fleet (RSD Section 1.4): in every group
 * of four UAVs the first two carry EO-X and the other two IR-Y.
 *
 * @param index UAV number, 1 to 12
 * @return sensor profile
 */
SensorProfile
ReferenceUavSensor(int index)
{
    return (index - 1) % 4 < 2 ? SensorProfile::EO_X : SensorProfile::IR_Y;
}

/**
 * Build that a sensor profile runs (RSD-CMC-05b).
 *
 * @param sensor sensor profile
 * @param type vehicle type
 * @return build E, I or R, or UNASSIGNED when the profile is not assigned
 */
AgentBuild
BuildFor(SensorProfile sensor, VehicleType type)
{
    if (type == VehicleType::COMMAND_SHIP)
    {
        return AgentBuild::I;
    }
    switch (sensor)
    {
    case SensorProfile::EO_X:
        return AgentBuild::E;
    case SensorProfile::IR_Y:
        return AgentBuild::I;
    case SensorProfile::RADAR_Z:
        return AgentBuild::R;
    case SensorProfile::NONE:
    case SensorProfile::UNASSIGNED:
        break;
    }
    return AgentBuild::UNASSIGNED;
}

/**
 * Add one vehicle of the reference configuration to a roster.
 *
 * @param roster roster to extend
 * @param name vehicle name
 * @param rank rank number
 * @param type vehicle type
 * @param group group membership
 * @param sensor sensor profile
 */
void
AddVehicle(std::vector<RosterEntry>& roster,
           const std::string& name,
           uint32_t rank,
           VehicleType type,
           Group group,
           SensorProfile sensor)
{
    RosterEntry entry;
    entry.name = name;
    entry.rank = rank;
    entry.type = type;
    entry.group = group;
    entry.sensor = sensor;
    entry.build = BuildFor(sensor, type);
    entry.gateway = REFERENCE_GATEWAYS.count(name) > 0;
    roster.push_back(entry);
}

/**
 * Rank number of each vehicle of the reference fleet (RSD Section 1.4).
 *
 * @return vehicle name to rank number
 */
std::map<std::string, uint32_t>
ReferenceRanks()
{
    std::map<std::string, uint32_t> ranks;
    for (uint32_t i = 1; i <= 12; ++i)
    {
        ranks["UAV-" + std::to_string(i)] = i;
    }
    for (uint32_t i = 1; i <= 7; ++i)
    {
        ranks["USV-" + std::to_string(i)] = 12 + i;
    }
    return ranks;
}

} // namespace

MissionConfig
ReferenceMissionConfig(bool withCommandShip)
{
    MissionConfig config;
    // RSD Section 1.4, reference area.
    config.area = "Marmara Island, about 17 km east to west and 10 km north to south";
    config.land = {"Ekinlik", "Avsa", "Pasalimani", "northern tip of the Kapidag Peninsula"};
    config.sectors = 3;
    config.groupSectors = {"west and north-west of the island",
                           "north and north-east of the island",
                           "the south channel"};
    config.commandShipStation = "west of the island";
    config.durationS = 30 * 60;
    const std::map<std::string, Group> groups = ReferenceGroups();
    const std::map<std::string, uint32_t> ranks = ReferenceRanks();
    for (int i = 1; i <= 12; ++i)
    {
        const std::string name = "UAV-" + std::to_string(i);
        AddVehicle(config.roster,
                   name,
                   ranks.at(name),
                   VehicleType::UAV,
                   groups.at(name),
                   ReferenceUavSensor(i));
    }
    for (int i = 1; i <= 7; ++i)
    {
        const std::string name = "USV-" + std::to_string(i);
        AddVehicle(config.roster,
                   name,
                   ranks.at(name),
                   VehicleType::USV,
                   groups.at(name),
                   SensorProfile::RADAR_Z);
    }
    if (withCommandShip)
    {
        AddVehicle(config.roster,
                   COMMAND_SHIP_NAME,
                   COMMAND_SHIP_RANK,
                   VehicleType::COMMAND_SHIP,
                   Group::NONE,
                   SensorProfile::NONE);
    }
    return config;
}

std::vector<std::string>
GatewayNames(const MissionConfig& config)
{
    std::vector<std::string> names;
    for (const RosterEntry& entry : config.roster)
    {
        if (entry.gateway)
        {
            names.push_back(entry.name);
        }
    }
    return names;
}

CheckResult
CheckReferenceGroups(const MissionConfig& config)
{
    const std::map<std::string, Group> expected = ReferenceGroups();
    std::map<std::string, Group> actual;
    for (const RosterEntry& entry : config.roster)
    {
        if (entry.type == VehicleType::COMMAND_SHIP)
        {
            continue;
        }
        if (!actual.emplace(entry.name, entry.group).second)
        {
            return CheckResult::FAIL; // a vehicle appears twice
        }
    }
    return actual == expected ? CheckResult::PASS : CheckResult::FAIL;
}

CheckResult
CheckGroupComposition(const MissionConfig& config)
{
    bool incomplete = false;
    for (Group group : {Group::A, Group::B, Group::C})
    {
        std::array<bool, 3> present{false, false, false};
        bool unassigned = false;
        bool members = false;
        for (const RosterEntry& entry : config.roster)
        {
            if (entry.group != group)
            {
                continue;
            }
            members = true;
            switch (entry.sensor)
            {
            case SensorProfile::EO_X:
                present[0] = true;
                break;
            case SensorProfile::IR_Y:
                present[1] = true;
                break;
            case SensorProfile::RADAR_Z:
                present[2] = true;
                break;
            case SensorProfile::UNASSIGNED:
                unassigned = true;
                break;
            case SensorProfile::NONE:
                break;
            }
        }
        if (!members)
        {
            return CheckResult::FAIL;
        }
        if (present[0] && present[1] && present[2])
        {
            continue;
        }
        if (!unassigned)
        {
            return CheckResult::FAIL;
        }
        incomplete = true;
    }
    return incomplete ? CheckResult::INCOMPLETE : CheckResult::PASS;
}

CheckResult
CheckBuilds(const MissionConfig& config)
{
    bool incomplete = false;
    for (const RosterEntry& entry : config.roster)
    {
        const AgentBuild expected = BuildFor(entry.sensor, entry.type);
        if (expected == AgentBuild::UNASSIGNED || entry.build == AgentBuild::UNASSIGNED)
        {
            incomplete = true;
            continue;
        }
        if (entry.build != expected)
        {
            return CheckResult::FAIL;
        }
    }
    return incomplete ? CheckResult::INCOMPLETE : CheckResult::PASS;
}

CheckResult
CheckReferenceRanks(const MissionConfig& config)
{
    std::map<std::string, uint32_t> expected = ReferenceRanks();
    std::map<std::string, uint32_t> actual;
    for (const RosterEntry& entry : config.roster)
    {
        const std::string key =
            entry.type == VehicleType::COMMAND_SHIP ? COMMAND_SHIP_NAME : entry.name;
        if (!actual.emplace(key, entry.rank).second)
        {
            return CheckResult::FAIL; // a vehicle appears twice
        }
        if (entry.type == VehicleType::COMMAND_SHIP)
        {
            expected[COMMAND_SHIP_NAME] = COMMAND_SHIP_RANK;
        }
    }
    return actual == expected ? CheckResult::PASS : CheckResult::FAIL;
}

CheckResult
CheckCommandShipGroup(const MissionConfig& config)
{
    for (const RosterEntry& entry : config.roster)
    {
        if (entry.type == VehicleType::COMMAND_SHIP && entry.group != Group::NONE)
        {
            return CheckResult::FAIL;
        }
    }
    return CheckResult::PASS;
}

CheckResult
CheckCommandShipSensor(const MissionConfig& config)
{
    for (const RosterEntry& entry : config.roster)
    {
        if (entry.type == VehicleType::COMMAND_SHIP && entry.sensor != SensorProfile::NONE)
        {
            return CheckResult::FAIL;
        }
    }
    return CheckResult::PASS;
}

} // namespace tulpar
} // namespace ns3
