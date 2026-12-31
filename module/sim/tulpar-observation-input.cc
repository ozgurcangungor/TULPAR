/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-observation-input.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <tuple>

namespace ns3
{
namespace tulpar
{

namespace
{

/**
 * Index the objects of a list by an identifier.
 * @param list the list
 * @param name member name of the identifier
 * @return the objects by identifier
 */
std::map<std::string, const JsonValue*>
Index(const JsonValue& list, const std::string& name)
{
    std::map<std::string, const JsonValue*> index;
    for (const JsonValue& element : list.GetElements())
    {
        index[element.At(name).GetString()] = &element;
    }
    return index;
}

/**
 * Check the observations against the scenario.
 * @param rows the observations, one per line
 * @param scenario the scenario
 * @param add called with the error, the line, the member and the detail of each problem
 */
void
CheckRows(
    const std::vector<JsonValue>& rows,
    const JsonValue& scenario,
    const std::function<void(ConfigError, uint32_t, const std::string&, const std::string&)>& add)
{
    const auto platforms = Index(scenario.At("platforms"), "platformId");
    const auto claims = Index(scenario.At("claims"), "claimId");
    const int64_t missionEndMs = scenario.At("missionEndMs").GetInteger();
    std::set<std::string> ids;
    std::tuple<int64_t, std::string, std::string> previous{-1, "", ""};
    uint32_t line = 0;
    for (const JsonValue& row : rows)
    {
        ++line;
        const int64_t time = row.At("eventTimeMs").GetInteger();
        const std::string& id = row.At("observationId").GetString();
        const std::string& platformId = row.At("platformId").GetString();
        const std::string& claimId = row.At("claimId").GetString();
        if (!ids.insert(id).second)
        {
            add(ConfigError::DuplicateId, line, "observationId", id);
        }
        if (time >= missionEndMs)
        {
            add(ConfigError::OutOfRange, line, "eventTimeMs", "not before the end of the mission");
        }
        const auto platform = platforms.find(platformId);
        if (platform == platforms.end())
        {
            add(ConfigError::UnknownReference, line, "platformId", platformId);
        }
        else if (!(platform->second->At("profileId") == row.At("profileId")))
        {
            add(ConfigError::UnknownReference, line, "profileId", "not the platform's profile");
        }
        const auto claim = claims.find(claimId);
        if (claim == claims.end())
        {
            add(ConfigError::UnknownReference, line, "claimId", claimId);
        }
        else
        {
            if (!(claim->second->At("contactId") == row.At("contactId")))
            {
                add(ConfigError::UnknownReference, line, "contactId", "not the claim's contact");
            }
            const bool existence = claim->second->At("kind").GetString() == "Exists";
            const std::string permitted = existence ? "DNU" : "TOU";
            if (!permitted.contains(row.At("modeledOutcome").GetString()))
            {
                add(ConfigError::BadSchema, line, "modeledOutcome", "one of " + permitted);
            }
        }
        const std::tuple<int64_t, std::string, std::string> key{time, platformId, claimId};
        if (key == previous)
        {
            add(ConfigError::DuplicateId, line, "claimId", "second outcome of one source");
        }
        else if (key < previous)
        {
            add(ConfigError::OutOfRange, line, "eventTimeMs", "not ordered by time, source, claim");
        }
        previous = std::max(previous, key);
    }
}

} // namespace

ObservationInput
ReadObservations(const JsonSchema& schema,
                 const JsonValue& scenario,
                 std::string_view text,
                 const std::string& file)
{
    ObservationInput input;
    uint32_t line = 0;
    while (!text.empty())
    {
        const std::string_view row = text.substr(0, text.find('\n'));
        text.remove_prefix(std::min(row.size() + 1, text.size()));
        ++line;
        std::string error;
        JsonValue& value = input.rows.emplace_back();
        if (!JsonValue::Parse(row, value, error))
        {
            input.problems.push_back({ConfigError::BadSchema, file, line, "", error});
            continue;
        }
        const std::vector<ConfigProblem> problems = schema.Check(value, file, line);
        input.problems.insert(input.problems.end(), problems.begin(), problems.end());
    }
    if (input.problems.empty())
    {
        CheckRows(input.rows,
                  scenario,
                  [&](ConfigError error,
                      uint32_t at,
                      const std::string& member,
                      const std::string& detail) {
                      input.problems.push_back({error, file, at, "/" + member, detail});
                  });
    }
    return input;
}

} // namespace tulpar
} // namespace ns3
