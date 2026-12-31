/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-harness-input.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <utility>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Length of a logical window in ms (RSD-EVS-01).
constexpr int64_t WINDOW_LENGTH_MS = 5000;

/// Cross-checks of one harness configuration that satisfies its schema.
class HarnessChecker
{
  public:
    /**
     * @param harness the harness configuration
     * @param scenario the scenario
     * @param observations the observations
     * @param file name of the file
     */
    HarnessChecker(const JsonValue& harness,
                   const JsonValue& scenario,
                   const std::vector<JsonValue>& observations,
                   const std::string& file)
        : m_harness(harness),
          m_scenario(scenario),
          m_file(file),
          m_missionEndMs(scenario.At("missionEndMs").GetInteger())
    {
        for (const JsonValue& platform : scenario.At("platforms").GetElements())
        {
            m_platforms.insert(platform.At("platformId").GetString());
        }
        for (const JsonValue& row : observations)
        {
            m_observations[row.At("observationId").GetString()] = &row;
        }
    }

    /// @return the problems of the harness configuration
    std::vector<ConfigProblem> Run()
    {
        if (!(m_harness.At("scenarioId") == m_scenario.At("scenarioId")))
        {
            Add(ConfigError::UnknownReference, "/scenarioId", "another scenario");
        }
        CheckLinks();
        CheckSatcom();
        CheckExperimentTypes();
        CheckScriptedFindings();
        CheckSignedFixtures();
        return m_problems;
    }

  private:
    /// The two platforms of a link in ascending order.
    using Link = std::pair<std::string, std::string>;

    /**
     * Add a problem.
     * @param error the error
     * @param path JSON pointer to the value
     * @param detail what is wrong
     */
    void Add(ConfigError error, const std::string& path, const std::string& detail)
    {
        m_problems.push_back({error, m_file, m_harness.FindLine(path), path, detail});
    }

    /**
     * Check a reference to a platform.
     * @param id the identifier
     * @param path JSON pointer to it
     */
    void CheckPlatform(const std::string& id, const std::string& path)
    {
        if (!m_platforms.contains(id))
        {
            Add(ConfigError::UnknownReference, path, id);
        }
    }

    /**
     * @param value a link
     * @return its platforms in ascending order
     */
    static Link ToLink(const JsonValue& value)
    {
        const std::string& a = value.GetElements()[0].GetString();
        const std::string& b = value.GetElements()[1].GetString();
        return std::minmax(a, b);
    }

    /**
     * Check the time of a change of the network or of the SATCOM links (RSD-EXP-03c).
     * @param timeMs the time
     * @param previousMs time of the change before it; receives the time
     * @param path JSON pointer to the change
     */
    void CheckChangeTime(int64_t timeMs, int64_t& previousMs, const std::string& path)
    {
        if (timeMs % WINDOW_LENGTH_MS != WINDOW_LENGTH_MS / 2)
        {
            Add(ConfigError::OutOfRange, path + "/atMs", "not 2.5 s away from a window boundary");
        }
        if (timeMs <= previousMs || timeMs >= m_missionEndMs)
        {
            Add(ConfigError::OutOfRange, path + "/atMs", "not in order or after the mission");
        }
        previousMs = timeMs;
    }

    /// Every link joins two platforms once, and every change really changes its links.
    void CheckLinks()
    {
        std::map<Link, bool> open;
        const auto& links = m_harness.At("links").GetElements();
        for (std::size_t i = 0; i < links.size(); ++i)
        {
            const std::string path = "/links/" + std::to_string(i);
            const Link link = ToLink(links[i]);
            CheckPlatform(link.first, path);
            CheckPlatform(link.second, path);
            if (!open.try_emplace(link, true).second)
            {
                Add(ConfigError::DuplicateId, path, link.first + " and " + link.second);
            }
        }
        int64_t previousMs = -1;
        const auto& changes = m_harness.At("linkChanges").GetElements();
        for (std::size_t i = 0; i < changes.size(); ++i)
        {
            const std::string path = "/linkChanges/" + std::to_string(i);
            CheckChangeTime(changes[i].At("atMs").GetInteger(), previousMs, path);
            const bool opens = changes[i].At("state").GetString() == "Open";
            const auto& changed = changes[i].At("links").GetElements();
            for (std::size_t k = 0; k < changed.size(); ++k)
            {
                const std::string at = path + "/links/" + std::to_string(k);
                const auto found = open.find(ToLink(changed[k]));
                if (found == open.end())
                {
                    Add(ConfigError::UnknownReference, at, "not in the link table");
                }
                else if (found->second == opens)
                {
                    Add(ConfigError::OutOfRange, at, "the link already has this state");
                }
                else
                {
                    found->second = opens;
                }
            }
        }
    }

    /// Every platform has one SATCOM link, and every change really changes the state.
    void CheckSatcom()
    {
        const JsonValue& satcom = m_harness.At("satcom");
        std::set<std::string> linked;
        const auto& ids = satcom.At("platformIds").GetElements();
        for (std::size_t i = 0; i < ids.size(); ++i)
        {
            const std::string path = "/satcom/platformIds/" + std::to_string(i);
            CheckPlatform(ids[i].GetString(), path);
            if (!linked.insert(ids[i].GetString()).second)
            {
                Add(ConfigError::DuplicateId, path, ids[i].GetString());
            }
        }
        for (const std::string& platform : m_platforms)
        {
            if (!linked.contains(platform))
            {
                Add(ConfigError::MissingField, "/satcom/platformIds", "no link of " + platform);
            }
        }
        int64_t previousMs = -1;
        bool available = true;
        const auto& changes = satcom.At("changes").GetElements();
        for (std::size_t i = 0; i < changes.size(); ++i)
        {
            const std::string path = "/satcom/changes/" + std::to_string(i);
            CheckChangeTime(changes[i].At("atMs").GetInteger(), previousMs, path);
            const bool next = changes[i].At("state").GetString() == "Available";
            if (next == available)
            {
                Add(ConfigError::OutOfRange, path + "/state", "the links already have this state");
            }
            available = next;
        }
    }

    /// Every experiment type occurs once.
    void CheckExperimentTypes()
    {
        const auto& types = m_harness.At("experimentTypes").GetElements();
        for (std::size_t i = 0; i < types.size(); ++i)
        {
            const std::string& type = types[i].At("experimentType").GetString();
            if (!m_types.insert(type).second)
            {
                Add(ConfigError::DuplicateId, "/experimentTypes/" + std::to_string(i), type);
            }
        }
    }

    /// Every scripted finding cites earlier observations of its claim and window, among them one of
    /// the accused channel.
    void CheckScriptedFindings()
    {
        std::set<std::string> ids;
        const auto& findings = m_harness.At("scriptedFindings").GetElements();
        for (std::size_t i = 0; i < findings.size(); ++i)
        {
            const JsonValue& finding = findings[i];
            const std::string path = "/scriptedFindings/" + std::to_string(i);
            if (!ids.insert(finding.At("findingId").GetString()).second)
            {
                Add(ConfigError::DuplicateId,
                    path + "/findingId",
                    finding.At("findingId").GetString());
            }
            CheckPlatform(finding.At("issuerId").GetString(), path + "/issuerId");
            const int64_t window = finding.At("window").GetInteger();
            const int64_t claimWindow = finding.At("claimWindow").GetInteger();
            if (claimWindow >= window || (window + 1) * WINDOW_LENGTH_MS > m_missionEndMs)
            {
                Add(ConfigError::OutOfRange,
                    path + "/window",
                    "not after the cited window or after the mission");
            }
            bool accused = false;
            const auto& cited = finding.At("observationIds").GetElements();
            for (std::size_t k = 0; k < cited.size(); ++k)
            {
                const std::string at = path + "/observationIds/" + std::to_string(k);
                const auto found = m_observations.find(cited[k].GetString());
                if (found == m_observations.end())
                {
                    Add(ConfigError::UnknownReference, at, cited[k].GetString());
                    continue;
                }
                const JsonValue& row = *found->second;
                if (!(row.At("claimId") == finding.At("claimId")) ||
                    row.At("eventTimeMs").GetInteger() / WINDOW_LENGTH_MS != claimWindow)
                {
                    Add(ConfigError::UnknownReference, at, "of another claim or window");
                }
                accused = accused || row.At("channelId") == finding.At("accusedChannelId");
            }
            if (!accused)
            {
                Add(ConfigError::UnknownReference,
                    path + "/accusedChannelId",
                    "no cited observation of this channel");
            }
        }
    }

    /// Every signed fixture has a known signer and node and is delivered at the end of its window.
    void CheckSignedFixtures()
    {
        std::set<std::string> signers = m_platforms;
        for (const JsonValue& id : m_scenario.At("ungroupedVehicleIds").GetElements())
        {
            signers.insert(id.GetString());
        }
        const auto& fixtures = m_harness.At("signedFixtures").GetElements();
        for (std::size_t i = 0; i < fixtures.size(); ++i)
        {
            const JsonValue& fixture = fixtures[i];
            const std::string path = "/signedFixtures/" + std::to_string(i);
            CheckPlatform(fixture.At("nodeId").GetString(), path + "/nodeId");
            if (!signers.contains(fixture.At("signerId").GetString()))
            {
                Add(ConfigError::UnknownReference,
                    path + "/signerId",
                    fixture.At("signerId").GetString());
            }
            if (!m_types.contains(fixture.At("experimentType").GetString()))
            {
                Add(ConfigError::UnknownReference,
                    path + "/experimentType",
                    fixture.At("experimentType").GetString());
            }
            const int64_t endMs = (fixture.At("window").GetInteger() + 1) * WINDOW_LENGTH_MS;
            if (fixture.At("atMs").GetInteger() != endMs || endMs > m_missionEndMs)
            {
                Add(ConfigError::OutOfRange, path + "/atMs", "not the end of its window");
            }
        }
    }

    const JsonValue& m_harness;                             ///< the harness configuration
    const JsonValue& m_scenario;                            ///< the scenario
    std::string m_file;                                     ///< name of the file
    int64_t m_missionEndMs;                                 ///< end of the mission
    std::set<std::string> m_platforms;                      ///< platform identifiers
    std::set<std::string> m_types;                          ///< experiment types of the catalog
    std::map<std::string, const JsonValue*> m_observations; ///< observations by identifier
    std::vector<ConfigProblem> m_problems;                  ///< problems found so far
};

} // namespace

HarnessInput
ReadHarness(const JsonSchema& schema,
            const JsonValue& scenario,
            const std::vector<JsonValue>& observations,
            std::string_view text,
            const std::string& file)
{
    HarnessInput input;
    std::string error;
    if (!JsonValue::Parse(text, input.harness, error))
    {
        input.problems.push_back({ConfigError::BadSchema, file, 0, "", error});
        return input;
    }
    input.problems = schema.Check(input.harness, file);
    if (input.problems.empty())
    {
        input.problems = HarnessChecker(input.harness, scenario, observations, file).Run();
    }
    return input;
}

} // namespace tulpar
} // namespace ns3
