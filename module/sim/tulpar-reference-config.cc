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
 * Add one vehicle of the reference configuration to a roster.
 *
 * @param roster roster to extend
 * @param name vehicle name
 * @param type vehicle type
 * @param group group membership
 */
void
AddVehicle(std::vector<RosterEntry>& roster, const std::string& name, VehicleType type, Group group)
{
    RosterEntry entry;
    entry.name = name;
    entry.type = type;
    entry.group = group;
    entry.gateway = REFERENCE_GATEWAYS.count(name) > 0;
    if (entry.gateway)
    {
        // RSD-CMC-05b and LIM-45: the three gateway USVs share build R (radar-Z).
        entry.sensor = SensorProfile::RADAR_Z;
        entry.build = AgentBuild::R;
    }
    else
    {
        entry.sensor = SensorProfile::UNASSIGNED;
        entry.build = AgentBuild::UNASSIGNED;
    }
    roster.push_back(entry);
}

} // namespace

MissionConfig
ReferenceMissionConfig(bool withCommandShip)
{
    MissionConfig config;
    config.area = "Marmara Island";
    config.sectors = 3;
    config.durationS = 30 * 60;
    const std::map<std::string, Group> groups = ReferenceGroups();
    for (int i = 1; i <= 12; ++i)
    {
        const std::string name = "UAV-" + std::to_string(i);
        AddVehicle(config.roster, name, VehicleType::UAV, groups.at(name));
    }
    for (int i = 1; i <= 7; ++i)
    {
        const std::string name = "USV-" + std::to_string(i);
        AddVehicle(config.roster, name, VehicleType::USV, groups.at(name));
    }
    if (withCommandShip)
    {
        RosterEntry ship;
        ship.name = COMMAND_SHIP_NAME;
        ship.type = VehicleType::COMMAND_SHIP;
        ship.group = Group::NONE;
        ship.sensor = SensorProfile::NONE;
        ship.build = AgentBuild::I;
        config.roster.push_back(ship);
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
