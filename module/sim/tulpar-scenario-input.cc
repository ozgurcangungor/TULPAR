/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-scenario-input.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Length of a logical window in ms (RSD-EVS-01).
constexpr int64_t WINDOW_LENGTH_MS = 5000;

/// Cross-checks of one scenario that satisfies its schema.
class ScenarioChecker
{
  public:
    /**
     * @param scenario the scenario
     * @param file name of the file
     */
    ScenarioChecker(const JsonValue& scenario, const std::string& file)
        : m_scenario(scenario),
          m_file(file),
          m_missionEndMs(scenario.At("missionEndMs").GetInteger()),
          m_planEndMs(scenario.At("planEndMs").GetInteger())
    {
    }

    /// @return the problems of the scenario
    std::vector<ConfigProblem> Run()
    {
        CheckIdentifiers();
        CheckGeometry();
        CheckTimes();
        CheckPlatforms();
        CheckClaims();
        CheckOpportunities();
        CheckTasks();
        return m_problems;
    }

  private:
    /// Function called with one element of a list and its JSON pointer.
    using Visitor = std::function<void(const JsonValue&, const std::string&)>;

    /**
     * Add a problem.
     * @param error the error
     * @param path JSON pointer to the value
     * @param detail what is wrong
     */
    void Add(ConfigError error, const std::string& path, const std::string& detail)
    {
        m_problems.push_back({error, m_file, m_scenario.FindLine(path), path, detail});
    }

    /**
     * Visit the elements of a list of the scenario.
     * @param list name of the list
     * @param visit called for each element
     */
    void ForEach(const std::string& list, const Visitor& visit) const
    {
        const auto& elements = m_scenario.At(list).GetElements();
        for (std::size_t i = 0; i < elements.size(); ++i)
        {
            visit(elements[i], "/" + list + "/" + std::to_string(i));
        }
    }

    /**
     * Record an identifier.
     * @param ids the identifiers that share one name space
     * @param id the identifier
     * @param path JSON pointer to it
     */
    void AddId(std::set<std::string>& ids, const JsonValue& id, const std::string& path)
    {
        if (!ids.insert(id.GetString()).second)
        {
            Add(ConfigError::DuplicateId, path, id.GetString());
        }
    }

    /**
     * Check a reference.
     * @param ids the identifiers that exist
     * @param object the object that holds the reference
     * @param name member name of the reference
     * @param path JSON pointer to the object
     * @return true if the identifier exists
     */
    bool Refer(const std::set<std::string>& ids,
               const JsonValue& object,
               const std::string& name,
               const std::string& path)
    {
        const std::string& id = object.At(name).GetString();
        if (!ids.contains(id))
        {
            Add(ConfigError::UnknownReference, path + "/" + name, id);
            return false;
        }
        return true;
    }

    /**
     * Check that an interval is not empty and ends in time.
     * @param object the object that holds the interval
     * @param start member name of the start
     * @param end member name of the end, which the interval excludes
     * @param latest latest permitted end
     * @param path JSON pointer to the object
     */
    void CheckInterval(const JsonValue& object,
                       const std::string& start,
                       const std::string& end,
                       int64_t latest,
                       const std::string& path)
    {
        if (object.At(start).GetInteger() >= object.At(end).GetInteger())
        {
            Add(ConfigError::OutOfRange, path + "/" + end, "the end is not after the start");
        }
        if (object.At(end).GetInteger() > latest)
        {
            Add(ConfigError::OutOfRange, path + "/" + end, "after the end of the mission or plan");
        }
    }

    /**
     * Check that a point lies in the area, whose limits belong to it (RSD-LSC-02a).
     * @param point an object with the members xM and yM
     * @param path JSON pointer to the point
     */
    void CheckPoint(const JsonValue& point, const std::string& path)
    {
        const JsonValue& area = m_scenario.At("areaM");
        const int64_t x = point.At("xM").GetInteger();
        const int64_t y = point.At("yM").GetInteger();
        if (x < area.At("xMinM").GetInteger() || x > area.At("xMaxM").GetInteger() ||
            y < area.At("yMinM").GetInteger() || y > area.At("yMaxM").GetInteger())
        {
            Add(ConfigError::OutOfRange, path, "position outside the area");
        }
    }

    /**
     * Check that a rectangle is not empty and lies in the area.
     * @param rectangle the rectangle
     * @param path JSON pointer to it
     */
    void CheckRectangle(const JsonValue& rectangle, const std::string& path)
    {
        const JsonValue& area = m_scenario.At("areaM");
        for (const std::string axis : {"x", "y"})
        {
            const int64_t low = rectangle.At(axis + "MinM").GetInteger();
            const int64_t high = rectangle.At(axis + "MaxM").GetInteger();
            if (low >= high || low < area.At(axis + "MinM").GetInteger() ||
                high > area.At(axis + "MaxM").GetInteger())
            {
                Add(ConfigError::OutOfRange, path, "rectangle empty or outside the area");
                return;
            }
        }
    }

    /// Every identifier is unique among the identifiers of its kind.
    void CheckIdentifiers()
    {
        const auto collect =
            [this](const std::string& list, const std::string& name, std::set<std::string>& ids) {
                ForEach(list, [&](const JsonValue& element, const std::string& path) {
                    AddId(ids, element.At(name), path + "/" + name);
                });
            };
        std::set<std::string> zones;
        std::set<std::string> kinds;
        collect("groups", "groupId", m_groups);
        collect("platforms", "platformId", m_platforms);
        collect("contacts", "contactId", m_contacts);
        collect("claims", "claimId", m_claims);
        collect("tasks", "taskId", m_tasks);
        collect("zones", "zoneId", zones);
        collect("motion", "kind", kinds);
        std::set<std::string> opportunities;
        collect("verificationOpportunities", "opportunityId", opportunities);
        collect("guestOpportunities", "opportunityId", opportunities);
        std::set<std::string> identities = m_platforms;
        AddId(identities, m_scenario.At("supervisionEndpointId"), "/supervisionEndpointId");
        for (const std::string list : {"operatorIds", "ungroupedVehicleIds"})
        {
            ForEach(list, [&](const JsonValue& id, const std::string& path) {
                AddId(identities, id, path);
            });
        }
        ForEach("platforms", [&](const JsonValue& platform, const std::string& path) {
            Refer(kinds, platform, "kind", path);
        });
    }

    /// Every region and every position lies in the area.
    void CheckGeometry()
    {
        CheckRectangle(m_scenario.At("areaM"), "/areaM");
        CheckRectangle(m_scenario.At("landM"), "/landM");
        for (const std::string list : {"zones", "groups"})
        {
            ForEach(list, [this](const JsonValue& element, const std::string& path) {
                CheckRectangle(element.At("regionM"), path + "/regionM");
            });
        }
        ForEach("groups", [this](const JsonValue& group, const std::string& path) {
            CheckPoint(group.At("centerM"), path + "/centerM");
        });
        ForEach("platforms", [this](const JsonValue& platform, const std::string& path) {
            CheckPoint(platform.At("startM"), path + "/startM");
            CheckPoint(platform.At("returnM"), path + "/returnM");
        });
        ForEach("contacts", [this](const JsonValue& contact, const std::string& path) {
            CheckPoint(contact.At("positionM"), path + "/positionM");
        });
    }

    /// The plan ends within the mission, which ends at a window boundary, and so do the zones.
    void CheckTimes()
    {
        if (m_planEndMs > m_missionEndMs)
        {
            Add(ConfigError::OutOfRange, "/planEndMs", "after the end of the mission");
        }
        if (m_missionEndMs == 0 || m_missionEndMs % WINDOW_LENGTH_MS != 0)
        {
            Add(ConfigError::OutOfRange, "/missionEndMs", "not the end of a window");
        }
        ForEach("zones", [this](const JsonValue& zone, const std::string& path) {
            CheckInterval(zone, "activeFromMs", "activeToMs", m_missionEndMs, path);
        });
    }

    /// Every platform belongs to a group.
    void CheckPlatforms()
    {
        ForEach("platforms", [this](const JsonValue& platform, const std::string& path) {
            Refer(m_groups, platform, "groupId", path);
            m_groupOf[platform.At("platformId").GetString()] = platform.At("groupId").GetString();
        });
    }

    /// Every claim refers to a contact, and a type claim to a contact with a reported type.
    void CheckClaims()
    {
        std::set<std::string> typed;
        ForEach("contacts", [&](const JsonValue& contact, const std::string&) {
            if (contact.Find("reportedType"))
            {
                typed.insert(contact.At("contactId").GetString());
            }
        });
        std::set<std::string> statements;
        ForEach("claims", [&](const JsonValue& claim, const std::string& path) {
            const std::string& contact = claim.At("contactId").GetString();
            const std::string& kind = claim.At("kind").GetString();
            if (!Refer(m_contacts, claim, "contactId", path))
            {
                return;
            }
            if (kind == "TypeIs" && !typed.contains(contact))
            {
                Add(ConfigError::MissingField, path, contact + " has no reportedType");
            }
            if (!statements.insert(kind + " " + contact).second)
            {
                Add(ConfigError::DuplicateId, path, kind + " of " + contact);
            }
        });
    }

    /// Every opportunity names existing participants and lies within the plan (RSD-FUS-12a).
    void CheckOpportunities()
    {
        ForEach("verificationOpportunities", [this](const JsonValue& o, const std::string& path) {
            Refer(m_claims, o, "claimId", path);
            Refer(m_platforms, o, "platformId", path);
            const int64_t first = o.At("firstWindow").GetInteger();
            const int64_t last = o.At("lastWindow").GetInteger();
            if (first > last || (last + 1) * WINDOW_LENGTH_MS > m_planEndMs)
            {
                Add(ConfigError::OutOfRange, path + "/lastWindow", "not within the plan");
            }
        });
        ForEach("guestOpportunities", [this](const JsonValue& o, const std::string& path) {
            CheckInterval(o, "startMs", "endMs", m_planEndMs, path);
            CheckPoint(o.At("meetingPointM"), path + "/meetingPointM");
            Refer(m_groups, o, "targetGroupId", path);
            Refer(m_platforms, o, "guestId", path);
            if (Refer(m_platforms, o, "hostId", path) &&
                m_groupOf.at(o.At("hostId").GetString()) != o.At("targetGroupId").GetString())
            {
                Add(ConfigError::UnknownReference, path + "/hostId", "not in the target group");
            }
            m_guest[o.At("opportunityId").GetString()] = &o;
        });
    }

    /// Every task is executable as planned and follows only its own predecessor (RSD-MSN-01c).
    void CheckTasks()
    {
        std::map<std::string, std::string> previous;
        std::set<std::string> offered;
        ForEach("tasks", [&](const JsonValue& task, const std::string& path) {
            CheckInterval(task, "earliestStartMs", "latestEndMs", m_planEndMs, path);
            CheckWaypoints(task, path);
            const std::string& platform = task.At("platformId").GetString();
            if (Refer(m_platforms, task, "platformId", path) &&
                m_groupOf.at(platform) != task.At("groupId").GetString())
            {
                Add(ConfigError::UnknownReference, path + "/groupId", "not the platform's group");
            }
            std::vector<std::string> expected;
            const JsonValue* opportunity = task.Find("opportunityId");
            if (task.At("taskType").GetString() == "Guest")
            {
                CheckGuestTask(task, path, offered);
            }
            else
            {
                if (opportunity)
                {
                    Add(ConfigError::BadSchema, path + "/opportunityId", "not a guest task");
                }
                if (const auto before = previous.find(platform); before != previous.end())
                {
                    expected.push_back(before->second);
                }
                previous[platform] = task.At("taskId").GetString();
            }
            std::vector<std::string> prerequisites;
            for (const JsonValue& id : task.At("prerequisiteTaskIds").GetElements())
            {
                prerequisites.push_back(id.GetString());
            }
            if (prerequisites != expected)
            {
                Add(ConfigError::UnknownReference,
                    path + "/prerequisiteTaskIds",
                    expected.empty() ? "no prerequisite permitted"
                                     : expected.front() + " expected");
            }
        });
        ForEach("guestOpportunities", [&](const JsonValue& o, const std::string& path) {
            if (!offered.contains(o.At("opportunityId").GetString()))
            {
                Add(ConfigError::UnknownReference, path, "no guest task");
            }
        });
    }

    /**
     * Check the positions of a task and the order of its waits.
     * @param task the task
     * @param path JSON pointer to it
     */
    void CheckWaypoints(const JsonValue& task, const std::string& path)
    {
        int64_t earliest = task.At("earliestStartMs").GetInteger();
        const auto& waypoints = task.At("waypoints").GetElements();
        for (std::size_t i = 0; i < waypoints.size(); ++i)
        {
            const std::string at = path + "/waypoints/" + std::to_string(i);
            const int64_t wait = waypoints[i].At("waitUntilMs").GetInteger();
            CheckPoint(waypoints[i], at);
            if (wait < earliest || wait > task.At("latestEndMs").GetInteger())
            {
                Add(ConfigError::OutOfRange, at + "/waitUntilMs", "not within the task");
            }
            earliest = std::max(earliest, wait);
        }
    }

    /**
     * Check a guest task against its opportunity (RSD-MSN-08f).
     * @param task the task
     * @param path JSON pointer to it
     * @param offered opportunities that already have a guest task
     */
    void CheckGuestTask(const JsonValue& task,
                        const std::string& path,
                        std::set<std::string>& offered)
    {
        const JsonValue* id = task.Find("opportunityId");
        if (!id)
        {
            Add(ConfigError::MissingField, path + "/opportunityId", "field missing");
            return;
        }
        const auto found = m_guest.find(id->GetString());
        if (found == m_guest.end())
        {
            Add(ConfigError::UnknownReference, path + "/opportunityId", id->GetString());
            return;
        }
        AddId(offered, *id, path + "/opportunityId");
        const JsonValue& opportunity = *found->second;
        if (!(task.At("platformId") == opportunity.At("guestId")))
        {
            Add(ConfigError::UnknownReference, path + "/platformId", "not the guest");
        }
        if (task.At("earliestStartMs").GetInteger() < opportunity.At("startMs").GetInteger() ||
            task.At("latestEndMs").GetInteger() > opportunity.At("endMs").GetInteger())
        {
            Add(ConfigError::OutOfRange, path, "not within the opportunity window");
        }
        const JsonValue& last = task.At("waypoints").GetElements().back();
        const JsonValue& meeting = opportunity.At("meetingPointM");
        if (!(last.At("xM") == meeting.At("xM")) || !(last.At("yM") == meeting.At("yM")))
        {
            Add(ConfigError::OutOfRange, path + "/waypoints", "not at the meeting point");
        }
    }

    const JsonValue& m_scenario;                     ///< the scenario
    std::string m_file;                              ///< name of the file
    int64_t m_missionEndMs;                          ///< end of the mission
    int64_t m_planEndMs;                             ///< end of the plan
    std::set<std::string> m_groups;                  ///< group identifiers
    std::set<std::string> m_platforms;               ///< platform identifiers
    std::set<std::string> m_contacts;                ///< contact identifiers
    std::set<std::string> m_claims;                  ///< claim identifiers
    std::set<std::string> m_tasks;                   ///< task identifiers
    std::map<std::string, std::string> m_groupOf;    ///< group of each platform
    std::map<std::string, const JsonValue*> m_guest; ///< guest opportunities
    std::vector<ConfigProblem> m_problems;           ///< problems found so far
};

} // namespace

ScenarioInput
ReadScenario(const JsonSchema& schema, std::string_view text, const std::string& file)
{
    ScenarioInput input;
    std::string error;
    if (!JsonValue::Parse(text, input.scenario, error))
    {
        input.problems.push_back({ConfigError::BadSchema, file, 0, "", error});
        return input;
    }
    input.problems = schema.Check(input.scenario, file);
    if (input.problems.empty())
    {
        input.problems = ScenarioChecker(input.scenario, file).Run();
    }
    return input;
}

} // namespace tulpar
} // namespace ns3
