/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/test.h"
#include "ns3/tulpar-harness-input.h"
#include "ns3/tulpar-json-schema.h"
#include "ns3/tulpar-json.h"
#include "ns3/tulpar-observation-input.h"
#include "ns3/tulpar-scenario-input.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Name of the scenario file in the problems.
const std::string SCENARIO = "scenario.json";

/**
 * Read an input file of the repository.
 * @param name path below module/sim/inputs
 * @return its text; empty if the file cannot be read
 */
std::string
ReadInput(const std::string& name)
{
    std::ifstream file(std::string(TULPAR_INPUT_DIR) + "/" + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/**
 * Validate a scenario text against the schema of the repository.
 * @param text the scenario
 * @return the problems, one per line
 */
std::string
CheckText(const std::string& text)
{
    JsonSchema schema;
    std::string error;
    if (!schema.Load(ReadInput("schema/scenario.schema.json"), error))
    {
        return "schema: " + error;
    }
    std::string problems;
    for (const ConfigProblem& problem : ReadScenario(schema, text, SCENARIO).problems)
    {
        problems += problem.ToText() + "\n";
    }
    return problems;
}

/// One change of the reference scenario and the problem it causes.
struct Change
{
    std::string from;    ///< text that occurs once in the reference scenario
    std::string to;      ///< its replacement
    std::string problem; ///< path and error of the expected problem
    int64_t line{0};     ///< line of the problem; 0 means the line of the change
};

} // namespace

/**
 * Base of the cases that change the reference scenario.
 */
class ScenarioChangeTestCase : public TestCase
{
  public:
    using TestCase::TestCase;

  protected:
    /**
     * Apply each change alone and expect exactly its problem.
     * @param changes the changes
     */
    void CheckChanges(const std::vector<Change>& changes)
    {
        const std::string reference = ReadInput("reference/scenario.json");
        for (const Change& change : changes)
        {
            const std::size_t at = reference.find(change.from);
            NS_TEST_ASSERT_MSG_NE(at, std::string::npos, "text not found: " << change.from);
            NS_TEST_ASSERT_MSG_EQ(reference.find(change.from, at + 1),
                                  std::string::npos,
                                  "text not unique: " << change.from);
            const int64_t line =
                change.line > 0 ? change.line
                                : std::count(reference.begin(), reference.begin() + at, '\n') + 1;
            std::string text = reference;
            text.replace(at, change.from.size(), change.to);
            const std::string problems = CheckText(text);
            NS_TEST_EXPECT_MSG_EQ(problems.starts_with(SCENARIO + ":" + std::to_string(line) +
                                                       ": " + change.problem + ": "),
                                  true,
                                  change.to << " gives " << problems);
            NS_TEST_EXPECT_MSG_EQ(std::ranges::count(problems, '\n'),
                                  1,
                                  change.to << " gives " << problems);
        }
    }
};

/**
 * RSD-EXP-13b: the reference scenario satisfies its schema, and a missing field is refused.
 */
class ScenarioSchemaTestCase : public ScenarioChangeTestCase
{
  public:
    ScenarioSchemaTestCase()
        : ScenarioChangeTestCase("RSD-EXP-13b a file with a missing field gives MissingField")
    {
    }

  private:
    void DoRun() override
    {
        NS_TEST_EXPECT_MSG_EQ(CheckText(ReadInput("reference/scenario.json")), "", "refused");
        CheckChanges({
            {R"("planEndMs": 1710000,)", "", "/planEndMs: MissingField", 1},
            {R"({"platformId": "UAV-1", )", "{", "/platforms/0/platformId: MissingField"},
            {R"("claimId": "K1.type", )", "", "/claims/1/claimId: MissingField"},
            {R"("planEndMs": 1710000)", R"("planEndMs": "28:30")", "/planEndMs: BadSchema"},
            {R"("planEndMs": 1710000)", R"("planEndMs": 1710000.0)", "/planEndMs: BadSchema"},
            {R"("planEndMs": 1710000)", R"("planEndMs": -1)", "/planEndMs: OutOfRange"},
            {R"("schemaVersion": 1)", R"("schemaVersion": 2)", "/schemaVersion: BadSchema"},
        });
        NS_TEST_EXPECT_MSG_EQ(CheckText("{").starts_with("scenario.json: /: BadSchema"),
                              true,
                              "incomplete text accepted");
    }
};

/**
 * RSD-EXP-13f: a field intended only for expected results causes rejection.
 */
class ExpectedResultTestCase : public ScenarioChangeTestCase
{
  public:
    ExpectedResultTestCase()
        : ScenarioChangeTestCase("RSD-EXP-13f an expected-status field gives BadSchema")
    {
    }

  private:
    void DoRun() override
    {
        CheckChanges({
            {R"("schemaVersion": 1,)",
             R"("schemaVersion": 1, "expectedStatus": "Confirmed",)",
             "/expectedStatus: BadSchema"},
            {R"({"claimId": "K1.exists", )",
             R"({"claimId": "K1.exists", "expectedStatus": "Confirmed", )",
             "/claims/0/expectedStatus: BadSchema"},
            {R"({"contactId": "K3", )",
             R"({"contactId": "K3", "exists": false, )",
             "/contacts/2/exists: BadSchema"},
            {R"({"platformId": "USV-4", )",
             R"({"platformId": "USV-4", "experimentType": "S6", )",
             "/platforms/11/experimentType: BadSchema"},
        });
    }
};

/**
 * RSD-EXP-13c: identifiers, times and scopes are checked against each other.
 */
class ScenarioReferenceTestCase : public ScenarioChangeTestCase
{
  public:
    ScenarioReferenceTestCase()
        : ScenarioChangeTestCase("RSD-EXP-13c identifiers, times and scopes of the scenario agree")
    {
    }

  private:
    void DoRun() override
    {
        CheckChanges({
            {R"({"claimId": "K7.exists")",
             R"({"claimId": "K6.exists")",
             "/claims/9/claimId: DuplicateId"},
            {R"({"taskId": "T.UAV-2.1")",
             R"({"taskId": "T.UAV-1.1")",
             "/tasks/1/taskId: DuplicateId"},
            {R"(["OP-1", "OP-2"])", R"(["OP-1", "UAV-4"])", "/operatorIds/1: DuplicateId"},
            {R"("claimId": "K7.exists", "contactId": "K7")",
             R"("claimId": "K7.exists", "contactId": "K8")",
             "/claims/9/contactId: UnknownReference"},
            {R"({"taskId": "T.UAV-1.1", "platformId": "UAV-1")",
             R"({"taskId": "T.UAV-1.1", "platformId": "UAV-20")",
             "/tasks/0/platformId: UnknownReference"},
            {R"("OPP-V2", "claimId": "K4.exists")",
             R"("OPP-V2", "claimId": "K9.exists")",
             "/verificationOpportunities/1/claimId: UnknownReference"},
            {R"("prerequisiteTaskIds": ["T.UAV-8.1"])",
             R"("prerequisiteTaskIds": ["T.UAV-99.1"])",
             "/tasks/10/prerequisiteTaskIds: UnknownReference"},
            {R"("prerequisiteTaskIds": ["T.UAV-8.1"])",
             R"("prerequisiteTaskIds": ["T.UAV-7.1"])",
             "/tasks/10/prerequisiteTaskIds: UnknownReference"},
            {R"("hostId": "UAV-9")",
             R"("hostId": "UAV-8")",
             "/guestOpportunities/0/hostId: UnknownReference"},
            {R"("claimId": "K7.exists", "contactId": "K7", "kind": "Exists")",
             R"("claimId": "K7.type", "contactId": "K7", "kind": "TypeIs")",
             "/claims/9: MissingField"},
            {R"("missionEndMs": 1800000)",
             R"("missionEndMs": 1802500)",
             "/missionEndMs: OutOfRange"},
            {R"("activeToMs": 1680000)",
             R"("activeToMs": 1590000)",
             "/zones/0/activeToMs: OutOfRange"},
            {R"("firstWindow": 288, "lastWindow": 299)",
             R"("firstWindow": 288, "lastWindow": 342)",
             "/verificationOpportunities/2/lastWindow: OutOfRange"},
            {R"("waypoints": [{"xM": 850, "yM": 350)",
             R"("waypoints": [{"xM": 1001, "yM": 350)",
             "/tasks/19/waypoints/0: OutOfRange"},
            {R"("waypoints": [{"xM": 400, "yM": 200)",
             R"("waypoints": [{"xM": 400, "yM": 201)",
             "/tasks/20/waypoints: OutOfRange"},
        });
    }
};

/**
 * RSD-EXP-03d and RSD-EXP-13a: the reference scenario holds the roster, area, plan and
 * opportunities of RSD Section 1.4 and Section 3.11.
 */
class ReferenceScenarioTestCase : public TestCase
{
  public:
    ReferenceScenarioTestCase()
        : TestCase("RSD-EXP-03d RSD-EXP-13a the reference scenario follows Section 1.4 and "
                   "Section 3.11")
    {
    }

  private:
    /// One platform of RSD Table 1.2.
    struct Member
    {
        std::string id;      ///< PlatformId
        std::string profile; ///< sensor profile
        std::string build;   ///< build class
    };

    /// One group of RSD Table 1.2 with its center.
    struct Group
    {
        std::string id;              ///< group
        int64_t x;                   ///< east position of the center in m
        int64_t y;                   ///< north position of the center in m
        std::vector<Member> members; ///< UAVs first, each kind in ascending number
    };

    void DoRun() override
    {
        JsonValue scenario;
        std::string error;
        NS_TEST_ASSERT_MSG_EQ(
            JsonValue::Parse(ReadInput("reference/scenario.json"), scenario, error),
            true,
            error);
        const std::vector<Group> groups{{"A",
                                         100,
                                         900,
                                         {{"UAV-1", "EO-X", "E"},
                                          {"UAV-2", "EO-X", "I"},
                                          {"UAV-3", "IR-Y", "I"},
                                          {"UAV-4", "IR-Y", "R"},
                                          {"USV-1", "Radar-Z", "R"},
                                          {"USV-2", "Radar-Z", "E"}}},
                                        {"B",
                                         900,
                                         900,
                                         {{"UAV-5", "EO-X", "I"},
                                          {"UAV-6", "EO-X", "R"},
                                          {"UAV-7", "IR-Y", "R"},
                                          {"UAV-8", "IR-Y", "E"},
                                          {"USV-3", "Radar-Z", "E"},
                                          {"USV-4", "Radar-Z", "I"},
                                          {"USV-5", "Radar-Z", "R"}}},
                                        {"C",
                                         500,
                                         50,
                                         {{"UAV-9", "EO-X", "R"},
                                          {"UAV-10", "EO-X", "E"},
                                          {"UAV-11", "IR-Y", "E"},
                                          {"UAV-12", "IR-Y", "I"},
                                          {"USV-6", "Radar-Z", "I"},
                                          {"USV-7", "Radar-Z", "R"}}}};
        const auto& platforms = scenario.At("platforms").GetElements();
        const auto& tasks = scenario.At("tasks").GetElements();
        NS_TEST_ASSERT_MSG_EQ(platforms.size(), 19, "wrong number of platforms");
        NS_TEST_ASSERT_MSG_EQ(tasks.size(), 22, "wrong number of tasks");

        std::map<std::string, const JsonValue*> firstTask;
        for (const JsonValue& task : tasks)
        {
            if (task.At("taskType").GetString() == "Own")
            {
                firstTask.try_emplace(task.At("platformId").GetString(), &task);
            }
        }
        std::size_t next = 0;
        for (const Group& group : groups)
        {
            for (std::size_t j = 0; j < group.members.size(); ++j)
            {
                const Member& member = group.members[j];
                const JsonValue& platform = platforms[next++];
                const int64_t x = group.x + 20 * (static_cast<int64_t>(j) - 5);
                NS_TEST_EXPECT_MSG_EQ(platform.At("platformId").GetString(), member.id, "roster");
                NS_TEST_EXPECT_MSG_EQ(platform.At("groupId").GetString(), group.id, member.id);
                NS_TEST_EXPECT_MSG_EQ(platform.At("kind").GetString(), member.id.substr(0, 3), "");
                NS_TEST_EXPECT_MSG_EQ(platform.At("profileId").GetString(), member.profile, "");
                NS_TEST_EXPECT_MSG_EQ(platform.At("buildClass").GetString(), member.build, "");
                NS_TEST_EXPECT_MSG_EQ(platform.At("startM").At("xM").GetInteger(), x, member.id);
                NS_TEST_EXPECT_MSG_EQ(platform.At("startM").At("yM").GetInteger(), group.y, "");
                NS_TEST_EXPECT_MSG_EQ((platform.At("startM") == platform.At("returnM")), true, "");

                const JsonValue& task = *firstTask.at(member.id);
                const JsonValue& goal = task.At("waypoints").GetElements().front();
                const bool far = member.id == "USV-7";
                NS_TEST_EXPECT_MSG_EQ(goal.At("xM").GetInteger(), (far ? 850 : x), member.id);
                NS_TEST_EXPECT_MSG_EQ(goal.At("yM").GetInteger(),
                                      (far ? 350 : group.y + 100),
                                      member.id);
                NS_TEST_EXPECT_MSG_EQ(goal.At("waitUntilMs").GetInteger(),
                                      (member.id == "UAV-8" ? 1470000 : 1710000),
                                      member.id);
            }
        }
        const JsonValue& second = tasks[10];
        NS_TEST_EXPECT_MSG_EQ(second.At("platformId").GetString(), "UAV-8", "second task");
        NS_TEST_EXPECT_MSG_EQ(second.At("earliestStartMs").GetInteger(), 1470000, "second task");
        NS_TEST_EXPECT_MSG_EQ(second.At("waypoints").GetElements().front().At("xM").GetInteger(),
                              960,
                              "second task");
        CheckTables(scenario);
    }

    /**
     * Compare the area, the zone, the contacts of RSD Table 3.4 and the opportunities of RSD Table
     * 3.5, which are written here as JSON.
     * @param scenario the reference scenario
     */
    void CheckTables(const JsonValue& scenario)
    {
        const std::map<std::string, std::string> tables{
            {"areaM", R"({"xMinM": 0, "xMaxM": 1000, "yMinM": 0, "yMaxM": 1000})"},
            {"landM", R"({"xMinM": 400, "xMaxM": 600, "yMinM": 400, "yMaxM": 600})"},
            {"zones", R"([{"zoneId": "Z1", "activeFromMs": 1590000, "activeToMs": 1680000,
                "regionM": {"xMinM": 600, "xMaxM": 750, "yMinM": 100, "yMaxM": 250}}])"},
            {"planEndMs", "1710000"},
            {"missionEndMs", "1800000"},
            {"verificationOpportunities", R"([
                {"opportunityId": "OPP-V1", "claimId": "K4.exists", "platformId": "UAV-2",
                 "firstWindow": 240, "lastWindow": 251},
                {"opportunityId": "OPP-V2", "claimId": "K4.exists", "platformId": "UAV-4",
                 "firstWindow": 258, "lastWindow": 269},
                {"opportunityId": "OPP-V3", "claimId": "K4.exists", "platformId": "UAV-1",
                 "firstWindow": 288, "lastWindow": 299}])"},
            {"guestOpportunities", R"([
                {"opportunityId": "OPP-G1", "hostId": "UAV-9", "guestId": "UAV-3",
                 "targetGroupId": "C", "startMs": 1440000, "endMs": 1590000,
                 "maxParticipationMs": 120000, "meetingPointM": {"xM": 400, "yM": 200}},
                {"opportunityId": "OPP-G2", "hostId": "USV-1", "guestId": "USV-4",
                 "targetGroupId": "A", "startMs": 1620000, "endMs": 1680000,
                 "maxParticipationMs": 120000, "meetingPointM": {"xM": 380, "yM": 980}}])"}};
        for (const auto& [name, text] : tables)
        {
            JsonValue expected;
            std::string error;
            NS_TEST_ASSERT_MSG_EQ(JsonValue::Parse(text, expected, error), true, error);
            NS_TEST_EXPECT_MSG_EQ((scenario.At(name) == expected), true, name);
        }
        const std::vector<std::pair<int64_t, int64_t>> positions{{220, 720},
                                                                 {800, 720},
                                                                 {700, 650},
                                                                 {150, 650},
                                                                 {250, 200},
                                                                 {300, 450},
                                                                 {150, 300}};
        const auto& contacts = scenario.At("contacts").GetElements();
        NS_TEST_ASSERT_MSG_EQ(contacts.size(), positions.size(), "wrong number of contacts");
        for (std::size_t i = 0; i < contacts.size(); ++i)
        {
            const std::string id = "K" + std::to_string(i + 1);
            const JsonValue& position = contacts[i].At("positionM");
            NS_TEST_EXPECT_MSG_EQ(contacts[i].At("contactId").GetString(), id, "contact");
            NS_TEST_EXPECT_MSG_EQ(position.At("xM").GetInteger(), positions[i].first, id);
            NS_TEST_EXPECT_MSG_EQ(position.At("yM").GetInteger(), positions[i].second, id);
        }
    }
};

/**
 * RSD-EXP-01c and RSD-EXP-03b: the agent-facing schemas have no field for the experiment type, an
 * expected outcome or a state, and every object refuses fields that the schema does not name.
 */
class AgentFacingSchemaTestCase : public TestCase
{
  public:
    AgentFacingSchemaTestCase()
        : TestCase("RSD-EXP-01c RSD-EXP-03b the agent-facing schemas hold no experiment type, "
                   "outcome or state")
    {
    }

  private:
    void DoRun() override
    {
        for (const std::string name : {"scenario", "observation"})
        {
            JsonSchema schema;
            std::string error;
            NS_TEST_ASSERT_MSG_EQ(schema.Load(ReadInput("schema/" + name + ".schema.json"), error),
                                  true,
                                  error);
            m_objects = 0;
            Visit(schema.GetDocument(), "");
            NS_TEST_EXPECT_MSG_GT(m_objects, 0, "no object visited in " << name);
        }
    }

    /**
     * Check a schema and its parts.
     * @param schema the schema
     * @param path JSON pointer to it
     */
    void Visit(const JsonValue& schema, const std::string& path)
    {
        if (schema.Find("properties"))
        {
            ++m_objects;
            NS_TEST_EXPECT_MSG_NE(schema.Find("additionalProperties"),
                                  nullptr,
                                  path << " accepts unknown fields");
        }
        for (const std::string part : {"properties", "$defs"})
        {
            if (const JsonValue* members = schema.Find(part))
            {
                for (const auto& [name, inner] : members->GetMembers())
                {
                    std::string lower = name;
                    std::ranges::transform(lower, lower.begin(), [](unsigned char c) {
                        return static_cast<char>(std::tolower(c));
                    });
                    for (const std::string word : {"expect",
                                                   "truth",
                                                   "status",
                                                   "state",
                                                   "outcome",
                                                   "experiment",
                                                   "attack",
                                                   "oracle",
                                                   "verdict"})
                    {
                        // The outcome that a sensor reports, not an expected one (RSD Table 4.26).
                        const bool reported = name == "modeledOutcome";
                        NS_TEST_EXPECT_MSG_EQ((lower.contains(word) && !reported),
                                              false,
                                              path << "/" << name);
                    }
                    Visit(inner, path + "/" + name);
                }
            }
        }
        if (const JsonValue* items = schema.Find("items"))
        {
            Visit(*items, path + "/items");
        }
    }

    uint32_t m_objects{0}; ///< object schemas visited
};

/**
 * RSD-EXP-13c: an error of observations.jsonl is reported with the file and the line.
 */
class ObservationLineTestCase : public TestCase
{
  public:
    ObservationLineTestCase()
        : TestCase("RSD-EXP-13c an error of observations.jsonl names the file and the line")
    {
    }

  private:
    /**
     * Validate an observation file against the reference scenario.
     * @param text the text of the file
     * @return the problems, one per line
     */
    std::string CheckObservations(const std::string& text)
    {
        JsonSchema scenarioSchema;
        JsonSchema rowSchema;
        std::string error;
        if (!scenarioSchema.Load(ReadInput("schema/scenario.schema.json"), error) ||
            !rowSchema.Load(ReadInput("schema/observation.schema.json"), error))
        {
            return "schema: " + error;
        }
        const ScenarioInput input =
            ReadScenario(scenarioSchema, ReadInput("reference/scenario.json"), SCENARIO);
        const ObservationInput observations =
            ReadObservations(rowSchema, input.scenario, text, "observations.jsonl");
        m_rows = observations.rows.size();
        std::string problems;
        for (const ConfigProblem& problem : observations.problems)
        {
            problems += problem.ToText() + "\n";
        }
        return problems;
    }

    void DoRun() override
    {
        const std::string reference = ReadInput("reference/observations.jsonl");
        NS_TEST_ASSERT_MSG_EQ(CheckObservations(reference), "", "reference file refused");
        NS_TEST_EXPECT_MSG_EQ(m_rows, 850, "wrong number of observations");

        const std::string first = reference.substr(0, reference.find('\n') + 1);
        const std::string second =
            reference.substr(first.size(), reference.find('\n', first.size()) + 1 - first.size());
        const std::vector<Change> changes{
            {R"("eventTimeMs": 60000)", R"("eventTimeMs": 1800000)", "/eventTimeMs: OutOfRange"},
            {R"("eventTimeMs": 60000)", R"("eventTimeMs": 55000)", "/eventTimeMs: OutOfRange"},
            {R"("eventTimeMs": 60000, )", "", "/eventTimeMs: MissingField"},
            {R"("platformId": "UAV-2")",
             R"("platformId": "UAV-20")",
             "/platformId: UnknownReference"},
            {R"("claimId": "K1.type")", R"("claimId": "K9.type")", "/claimId: UnknownReference"},
            {R"("contactId": "K1")", R"("contactId": "K2")", "/contactId: UnknownReference"},
            {R"("profileId": "EO-X")", R"("profileId": "IR-Y")", "/profileId: UnknownReference"},
            {R"("modeledOutcome": "T")", R"("modeledOutcome": "D")", "/modeledOutcome: BadSchema"},
            {R"("modeledOutcome": "T")", R"("modeledOutcome": "X")", "/modeledOutcome: BadSchema"},
            {R"("modeledOutcome": "T")",
             R"("modeledOutcome": "T", "expectedStatus": "Confirmed")",
             "/expectedStatus: BadSchema"},
            {R"("observationId": "K1.12.UAV-2.type")",
             R"("observationId": "K1.12.UAV-2.exists")",
             "/observationId: DuplicateId"},
            {"}", "", "/: BadSchema"},
        };
        for (const Change& change : changes)
        {
            std::string line = second;
            const std::size_t at = line.find(change.from);
            NS_TEST_ASSERT_MSG_NE(at, std::string::npos, "text not found: " << change.from);
            line.replace(at, change.from.size(), change.to);
            const std::string problems = CheckObservations(first + line);
            NS_TEST_EXPECT_MSG_EQ(
                problems.starts_with("observations.jsonl:2: " + change.problem + ": "),
                true,
                change.to << " gives " << problems);
            NS_TEST_EXPECT_MSG_EQ(std::ranges::count(problems, '\n'), 1, problems);
        }
        NS_TEST_EXPECT_MSG_EQ(
            CheckObservations(first + "\n" + second).starts_with("observations.jsonl:2: /: BadSc"),
            true,
            "empty line accepted");
    }

    std::size_t m_rows{0}; ///< observations read by the last check
};

/**
 * Base of the cases that use harness.json with the reference scenario and observations.
 */
class HarnessTestCase : public TestCase
{
  public:
    using TestCase::TestCase;

  protected:
    /**
     * Validate a harness text.
     * @param text the text of the file
     * @return the problems, one per line
     */
    std::string CheckHarness(const std::string& text)
    {
        JsonSchema schemas[3];
        const std::string names[3]{"scenario", "observation", "harness"};
        std::string error;
        for (std::size_t i = 0; i < 3; ++i)
        {
            if (!schemas[i].Load(ReadInput("schema/" + names[i] + ".schema.json"), error))
            {
                return "schema: " + error;
            }
        }
        const ScenarioInput scenario =
            ReadScenario(schemas[0], ReadInput("reference/scenario.json"), SCENARIO);
        m_observations = ReadObservations(schemas[1],
                                          scenario.scenario,
                                          ReadInput("reference/observations.jsonl"),
                                          "observations.jsonl")
                             .rows;
        const HarnessInput input =
            ReadHarness(schemas[2], scenario.scenario, m_observations, text, "harness.json");
        m_harness = input.harness;
        std::string problems;
        for (const ConfigProblem& problem : input.problems)
        {
            problems += problem.ToText() + "\n";
        }
        return problems;
    }

    std::vector<JsonValue> m_observations; ///< the reference observations
    JsonValue m_harness;                   ///< the harness configuration read last
};

/**
 * RSD-EXP-13b and RSD-EXP-13c: harness.json satisfies its schema and agrees with the other files.
 */
class HarnessReferenceTestCase : public HarnessTestCase
{
  public:
    HarnessReferenceTestCase()
        : HarnessTestCase("RSD-EXP-13b RSD-EXP-13c harness.json agrees with the other files")
    {
    }

  private:
    void DoRun() override
    {
        const std::string reference = ReadInput("reference/harness.json");
        NS_TEST_ASSERT_MSG_EQ(CheckHarness(reference), "", "reference file refused");
        const std::vector<Change> changes{
            {R"("oneWayDelayMs": 270, )", "", "/satcom/oneWayDelayMs: MissingField"},
            {R"("scenarioId": "reference")",
             R"("scenarioId": "small")",
             "/scenarioId: UnknownReference"},
            {R"("findingId": "F.096.b")",
             R"("findingId": "F.096.a")",
             "/scriptedFindings/1/findingId: DuplicateId"},
            {R"("findingId": "F.096.a", )",
             R"("findingId": "F.096.a", "verifiedAs": "Unsupported", )",
             "/scriptedFindings/0/verifiedAs: BadSchema"},
            {R"(["UAV-1", "UAV-3"])", R"(["UAV-2", "UAV-1"])", "/links/1: DuplicateId"},
            {R"(["UAV-1", "UAV-3"])", R"(["UAV-1", "UAV-1"])", "/links/1/1: BadSchema"},
            {R"("atMs": 842500)", R"("atMs": 840000)", "/linkChanges/0/atMs: OutOfRange"},
            {R"("atMs": 1052500)", R"("atMs": 892500)", "/linkChanges/3/atMs: OutOfRange"},
            {R"({"atMs": 1052500, "state": "Open", "links": [["UAV-2", "UAV-9"])",
             R"({"atMs": 1052500, "state": "Open", "links": [["UAV-3", "UAV-9"])",
             "/linkChanges/3/links/0: UnknownReference"},
            {R"({"atMs": 1052500, "state": "Open", "links": [["UAV-2", "UAV-9"])",
             R"({"atMs": 1052500, "state": "Open", "links": [["UAV-1", "UAV-5"])",
             "/linkChanges/3/links/0: OutOfRange"},
            {R"("platformIds": ["UAV-1", "UAV-2", )",
             R"("platformIds": ["UAV-1", )",
             "/satcom/platformIds: MissingField"},
            {R"({"atMs": 1562500, "state": "Available"})",
             R"({"atMs": 1562500, "state": "Unavailable"})",
             "/satcom/changes/1/state: OutOfRange"},
            {R"("accusedChannelId": "UAV-2.EO")",
             R"("accusedChannelId": "UAV-1.EO")",
             "/scriptedFindings/0/accusedChannelId: UnknownReference"},
            {R"("K3.67.USV-5.exists")",
             R"("K3.99.USV-5.exists")",
             "/scriptedFindings/19/observationIds/4: UnknownReference"},
            {R"("K3.67.USV-5.exists")",
             R"("K3.66.USV-5.exists")",
             "/scriptedFindings/19/observationIds/4: UnknownReference"},
            {R"("window": 96)", R"("window": 12)", "/scriptedFindings/0/window: OutOfRange"},
            {R"("signerId": "TEST-S4")",
             R"("signerId": "TEST-S6")",
             "/signedFixtures/1/signerId: UnknownReference"},
            {R"("window": 257)", R"("window": 258)", "/signedFixtures/2/atMs: OutOfRange"},
        };
        for (const Change& change : changes)
        {
            const std::size_t at = reference.find(change.from);
            NS_TEST_ASSERT_MSG_NE(at, std::string::npos, "text not found: " << change.from);
            NS_TEST_ASSERT_MSG_EQ(reference.find(change.from, at + 1),
                                  std::string::npos,
                                  "text not unique: " << change.from);
            const auto line = std::count(reference.begin(), reference.begin() + at, '\n') + 1;
            std::string text = reference;
            text.replace(at, change.from.size(), change.to);
            const std::string problems = CheckHarness(text);
            NS_TEST_EXPECT_MSG_EQ(problems.starts_with("harness.json:" + std::to_string(line) +
                                                       ": " + change.problem + ": "),
                                  true,
                                  change.to << " gives " << problems);
            NS_TEST_EXPECT_MSG_EQ(std::ranges::count(problems, '\n'),
                                  1,
                                  change.to << " gives " << problems);
        }
    }
};

/**
 * RSD-EXP-13d, RSD-EXP-02d and RSD-EXP-03c: the link table, its changes and the SATCOM outage of
 * RSD Section 3.11.5. Every change is 2.5 s away from the window boundaries. The graph properties
 * of RSD Table 3.9 are computed from the table and not read from it.
 */
class HarnessLinkTestCase : public HarnessTestCase
{
  public:
    HarnessLinkTestCase()
        : HarnessTestCase("RSD-EXP-13d RSD-EXP-02d RSD-EXP-03c the links and outages follow "
                          "Section 3.11.5")
    {
    }

  private:
    /// Properties of a link graph in the order of RSD Table 3.9.
    using Properties = std::array<uint32_t, 4>;

    /**
     * Compute the properties of the graph of the open links by breadth-first search.
     * @return connected pairs, reachable directed pairs, those that need more than one hop and the
     * longest shortest path
     */
    Properties GetProperties() const
    {
        std::map<std::string, std::vector<std::string>> neighbors;
        for (const auto& [a, b] : m_open)
        {
            neighbors[a].push_back(b);
            neighbors[b].push_back(a);
        }
        Properties result{static_cast<uint32_t>(m_open.size()), 0, 0, 0};
        for (const auto& entry : neighbors)
        {
            std::map<std::string, uint32_t> hops{{entry.first, 0}};
            std::vector<std::string> queue{entry.first};
            for (std::size_t i = 0; i < queue.size(); ++i)
            {
                const std::string at = queue[i];
                for (const std::string& next : neighbors.at(at))
                {
                    if (hops.try_emplace(next, hops.at(at) + 1).second)
                    {
                        queue.push_back(next);
                    }
                }
            }
            for (const auto& [platform, distance] : hops)
            {
                result[1] += distance > 0 ? 1 : 0;
                result[2] += distance > 1 ? 1 : 0;
                result[3] = std::max(result[3], distance);
            }
        }
        return result;
    }

    /**
     * Apply a change of the link table.
     * @param links the links
     * @param open true to open them
     */
    void Apply(const JsonValue& links, bool open)
    {
        for (const JsonValue& link : links.GetElements())
        {
            const std::pair<std::string, std::string> pair{link.GetElements()[0].GetString(),
                                                           link.GetElements()[1].GetString()};
            if (open)
            {
                m_open.insert(pair);
            }
            else
            {
                m_open.erase(pair);
            }
        }
    }

    void DoRun() override
    {
        NS_TEST_ASSERT_MSG_EQ(CheckHarness(ReadInput("reference/harness.json")), "", "refused");
        const JsonValue& channel = m_harness.At("channel");
        NS_TEST_EXPECT_MSG_EQ(channel.At("bandGhz").GetNumber(), 2.4, "band");
        NS_TEST_EXPECT_MSG_EQ(channel.At("channelWidthMhz").GetInteger(), 20, "channel width");
        NS_TEST_EXPECT_MSG_EQ(channel.At("txPowerDbm").GetInteger(), 30, "transmit power");
        NS_TEST_EXPECT_MSG_EQ(channel.At("antennaGainDbi").GetInteger(), 5, "antenna gain");
        NS_TEST_EXPECT_MSG_EQ(channel.At("unicastMode").GetString(), "HtMcs0", "unicast rate");
        NS_TEST_EXPECT_MSG_EQ(channel.At("broadcastRateMbps").GetInteger(), 6, "broadcast rate");
        NS_TEST_EXPECT_MSG_EQ(channel.At("connectedLossDb").GetInteger(), 80, "connected loss");
        NS_TEST_EXPECT_MSG_EQ(channel.At("otherLossDb").GetInteger(), 200, "other loss");

        const Properties normal{54, 342, 234, 3};
        const Properties usv2Isolated{49, 306, 208, 3};
        const Properties groupCSeparated{52, 186, 82, 3};
        const std::vector<std::pair<int64_t, Properties>> expected{{842500, usv2Isolated},
                                                                   {897500, normal},
                                                                   {902500, groupCSeparated},
                                                                   {1052500, normal}};
        Apply(m_harness.At("links"), true);
        NS_TEST_EXPECT_MSG_EQ((GetProperties() == normal), true, "normal configuration");
        const auto& changes = m_harness.At("linkChanges").GetElements();
        NS_TEST_ASSERT_MSG_EQ(changes.size(), expected.size(), "wrong number of changes");
        for (std::size_t i = 0; i < changes.size(); ++i)
        {
            Apply(changes[i].At("links"), changes[i].At("state").GetString() == "Open");
            NS_TEST_EXPECT_MSG_EQ(changes[i].At("atMs").GetInteger(), expected[i].first, "time");
            NS_TEST_EXPECT_MSG_EQ((GetProperties() == expected[i].second),
                                  true,
                                  "links from " << expected[i].first << " ms");
        }

        const JsonValue& satcom = m_harness.At("satcom");
        NS_TEST_EXPECT_MSG_EQ(satcom.At("oneWayDelayMs").GetInteger(), 270, "SATCOM delay");
        NS_TEST_EXPECT_MSG_EQ(satcom.At("rateKbps").GetInteger(), 2000, "SATCOM rate");
        NS_TEST_EXPECT_MSG_EQ(satcom.At("platformIds").GetElements().size(), 19, "SATCOM links");
        const auto& outage = satcom.At("changes").GetElements();
        NS_TEST_ASSERT_MSG_EQ(outage.size(), 2, "SATCOM changes");
        NS_TEST_EXPECT_MSG_EQ(outage[0].At("atMs").GetInteger(), 1502500, "outage start");
        NS_TEST_EXPECT_MSG_EQ(outage[1].At("atMs").GetInteger(), 1562500, "outage end");
        for (const auto* list : {&changes, &outage})
        {
            for (const JsonValue& change : *list)
            {
                NS_TEST_EXPECT_MSG_EQ(change.At("atMs").GetInteger() % 5000,
                                      2500,
                                      "distance to the window boundary");
            }
        }
    }

    std::set<std::pair<std::string, std::string>> m_open; ///< open links
};

/**
 * RSD-EXP-01a and RSD-EXP-13d: the fixture catalog of RSD Table 3.6 and the findings of RSD Table
 * 3.7.
 */
class HarnessFixtureTestCase : public HarnessTestCase
{
  public:
    HarnessFixtureTestCase()
        : HarnessTestCase("RSD-EXP-01a RSD-EXP-13d the fixtures follow Tables 3.6 and 3.7")
    {
    }

  private:
    void DoRun() override
    {
        NS_TEST_ASSERT_MSG_EQ(CheckHarness(ReadInput("reference/harness.json")), "", "refused");
        std::string catalog;
        for (const JsonValue& type : m_harness.At("experimentTypes").GetElements())
        {
            catalog += type.At("experimentType").GetString() + " " +
                       type.At("evaluatedThrough").GetString() + " " +
                       type.At("representedBy").GetString() + "\n";
        }
        NS_TEST_EXPECT_MSG_EQ(catalog,
                              "S1 F1 Observations\nS2 F2 ScriptedFindings\nS3 F3 SignedFixtures\n"
                              "S4 F3 SignedFixtures\nS5 F3 SignedFixtures\nS6 F2 ScriptedFindings\n"
                              "S7 Delivery LinkChanges\n",
                              "fixture catalog");

        // Window, accused channel, claim and cited window of each finding of USV-4.
        std::vector<std::tuple<int64_t, std::string, std::string, int64_t>> expected{
            {96, "UAV-2.EO", "K1.exists", 12},
            {97, "UAV-3.IR", "K1.exists", 13},
            {117, "UAV-5.EO", "K2.exists", 24},
            {118, "UAV-7.IR", "K2.exists", 25},
            {150, "USV-1.Radar", "K1.exists", 30},
            {151, "USV-5.Radar", "K2.exists", 31}};
        for (int64_t i = 0; i < 8; ++i)
        {
            expected.emplace_back(105 + i, "UAV-6.EO", "K2.exists", 60 + i);
            expected.emplace_back(138 + i, "UAV-6.EO", "K3.exists", 60 + i);
        }
        std::ranges::sort(expected);
        std::map<std::pair<std::string, int64_t>, std::set<std::string>> observed;
        for (const JsonValue& row : m_observations)
        {
            observed[{row.At("claimId").GetString(), row.At("eventTimeMs").GetInteger() / 5000}]
                .insert(row.At("observationId").GetString());
        }
        std::set<std::string> cited;
        const auto& findings = m_harness.At("scriptedFindings").GetElements();
        NS_TEST_ASSERT_MSG_EQ(findings.size(), expected.size(), "wrong number of findings");
        for (std::size_t i = 0; i < findings.size(); ++i)
        {
            const JsonValue& finding = findings[i];
            const std::string& claim = finding.At("claimId").GetString();
            const int64_t claimWindow = finding.At("claimWindow").GetInteger();
            const std::string& id = finding.At("findingId").GetString();
            const bool matches =
                expected[i] == std::tuple(finding.At("window").GetInteger(),
                                          finding.At("accusedChannelId").GetString(),
                                          claim,
                                          claimWindow);
            NS_TEST_EXPECT_MSG_EQ(matches, true, id);
            NS_TEST_EXPECT_MSG_EQ(finding.At("issuerId").GetString(), "USV-4", id);
            std::set<std::string> references;
            for (const JsonValue& reference : finding.At("observationIds").GetElements())
            {
                references.insert(reference.GetString());
            }
            const bool sufficient = references == observed.at({claim, claimWindow});
            NS_TEST_EXPECT_MSG_EQ(sufficient, true, id << " does not cite every observation");
            cited.insert(references.begin(), references.end());
        }
        NS_TEST_EXPECT_MSG_EQ(cited.size(), 90, "distinct cited observations");

        std::string fixtures;
        for (const JsonValue& fixture : m_harness.At("signedFixtures").GetElements())
        {
            fixtures +=
                fixture.At("experimentType").GetString() + " " + fixture.At("content").GetString() +
                " " + fixture.At("signerId").GetString() + " " +
                std::to_string(fixture.At("window").GetInteger()) + " " +
                std::to_string(fixture.At("atMs").GetInteger()) + " " +
                fixture.At("delivery").GetString() + " " + fixture.At("nodeId").GetString() + "\n";
        }
        NS_TEST_EXPECT_MSG_EQ(fixtures,
                              "S3 EquivocatingBundle UAV-11 186 935000 Broadcast UAV-11\n"
                              "S4 ForbiddenType TEST-S4 233 1170000 Direct UAV-4\n"
                              "S5 MalformedRecord TEST-S5 257 1290000 Direct UAV-4\n",
                              "signed fixtures");
    }
};

/**
 * RSD-EXP-13a to RSD-EXP-13c: the files of the small scenario of RSD Section 5.1. It has four
 * platforms of the reference scenario in a chain, lasts 120 s and has one contact that all four
 * observe.
 */
class SmallScenarioTestCase : public TestCase
{
  public:
    SmallScenarioTestCase()
        : TestCase("RSD-EXP-13a RSD-EXP-13b RSD-EXP-13c the small scenario follows Section 5.1")
    {
    }

  private:
    void DoRun() override
    {
        JsonSchema schemas[3];
        const std::string names[3]{"scenario", "observation", "harness"};
        std::string error;
        for (std::size_t i = 0; i < 3; ++i)
        {
            NS_TEST_ASSERT_MSG_EQ(
                schemas[i].Load(ReadInput("schema/" + names[i] + ".schema.json"), error),
                true,
                error);
        }
        const ScenarioInput reference =
            ReadScenario(schemas[0], ReadInput("reference/scenario.json"), SCENARIO);
        const ScenarioInput small =
            ReadScenario(schemas[0], ReadInput("small/scenario.json"), SCENARIO);
        NS_TEST_ASSERT_MSG_EQ(small.problems.empty(), true, "scenario.json refused");
        const ObservationInput observations =
            ReadObservations(schemas[1],
                             small.scenario,
                             ReadInput("small/observations.jsonl"),
                             "observations.jsonl");
        NS_TEST_ASSERT_MSG_EQ(observations.problems.empty(), true, "observations.jsonl refused");
        const HarnessInput harness = ReadHarness(schemas[2],
                                                 small.scenario,
                                                 observations.rows,
                                                 ReadInput("small/harness.json"),
                                                 "harness.json");
        NS_TEST_ASSERT_MSG_EQ(harness.problems.empty(), true, "harness.json refused");

        NS_TEST_EXPECT_MSG_EQ(small.scenario.At("missionEndMs").GetInteger(), 120000, "duration");
        NS_TEST_EXPECT_MSG_EQ(small.scenario.At("contacts").GetElements().size(), 1, "contacts");
        std::string platforms;
        for (const JsonValue& platform : small.scenario.At("platforms").GetElements())
        {
            platforms += platform.At("platformId").GetString() + " " +
                         platform.At("groupId").GetString() + "\n";
            NS_TEST_EXPECT_MSG_EQ(
                std::ranges::count(reference.scenario.At("platforms").GetElements(), platform),
                1,
                platform.At("platformId").GetString() << " differs from the reference scenario");
        }
        NS_TEST_EXPECT_MSG_EQ(platforms, "UAV-1 A\nUAV-2 A\nUAV-5 B\nUSV-3 B\n", "platforms");
        std::string links;
        for (const JsonValue& link : harness.harness.At("links").GetElements())
        {
            links +=
                link.GetElements()[0].GetString() + " " + link.GetElements()[1].GetString() + "\n";
        }
        NS_TEST_EXPECT_MSG_EQ(links, "UAV-1 UAV-2\nUAV-2 UAV-5\nUAV-5 USV-3\n", "chain");
        std::map<int64_t, std::set<std::string>> observers;
        for (const JsonValue& row : observations.rows)
        {
            observers[row.At("eventTimeMs").GetInteger()].insert(row.At("platformId").GetString());
        }
        NS_TEST_EXPECT_MSG_EQ(observers.size(), 12, "observed windows");
        for (const auto& [time, ids] : observers)
        {
            NS_TEST_EXPECT_MSG_EQ(ids.size(), 4, "observers at " << time << " ms");
        }
    }
};

/**
 * RSD-VIS-02a, RSD-VIS-02b, RSD-VIS-02d and RSD-VIS-02f: M-SIM reads the same replay schema and the
 * same files as scripts/test_check_replay.py.
 */
class ReplaySchemaTestCase : public TestCase
{
  public:
    ReplaySchemaTestCase()
        : TestCase("RSD-VIS-02a RSD-VIS-02b RSD-VIS-02d RSD-VIS-02f the replay schema in M-SIM")
    {
    }

  private:
    /**
     * Check every line of a file against the envelope and the entry of its event type.
     * @param name name of the file
     * @return the problems, one per line
     */
    std::string CheckEvents(const std::string& name)
    {
        std::string problems;
        std::istringstream lines(ReadInput("../../test/replay/" + name));
        std::string line;
        for (uint32_t number = 1; std::getline(lines, line); ++number)
        {
            JsonValue event;
            std::string error;
            if (!JsonValue::Parse(line, event, error))
            {
                return name + ": " + error;
            }
            std::vector<ConfigProblem> found = m_schema.Check(event, name, number);
            if (found.empty())
            {
                const std::string& type = event.At("event_type").GetString();
                m_types.insert(type);
                found = m_schema.CheckDefinition(type, event, name, number);
            }
            for (const ConfigProblem& problem : found)
            {
                problems += problem.ToText() + "\n";
            }
        }
        return problems;
    }

    void DoRun() override
    {
        std::string error;
        NS_TEST_ASSERT_MSG_EQ(m_schema.Load(ReadInput("schema/replay-event.schema.json"), error),
                              true,
                              error);
        NS_TEST_EXPECT_MSG_EQ(CheckEvents("events.jsonl"), "", "sample refused");
        NS_TEST_EXPECT_MSG_EQ(m_types.size(), 14, "event types in the sample");
        const std::string unknown = CheckEvents("unknown-type.jsonl");
        NS_TEST_EXPECT_MSG_EQ(unknown.starts_with("unknown-type.jsonl:3: /event_type: BadSchema: "),
                              true,
                              unknown);
        const std::string missing = CheckEvents("missing-field.jsonl");
        NS_TEST_EXPECT_MSG_EQ(
            missing.starts_with("missing-field.jsonl:2: /policy_version: MissingField: "),
            true,
            missing);
        NS_TEST_EXPECT_MSG_EQ(std::ranges::count(unknown + missing, '\n'), 2, unknown + missing);
    }

    JsonSchema m_schema;           ///< the replay schema
    std::set<std::string> m_types; ///< event types of the valid lines
};

/**
 * RSD-EXP-13b: the parser and the schema checker refuse what they cannot check.
 */
class StrictInputTestCase : public TestCase
{
  public:
    StrictInputTestCase()
        : TestCase("RSD-EXP-13b malformed text and unsupported schema keywords are refused")
    {
    }

  private:
    void DoRun() override
    {
        JsonValue value;
        std::string error;
        const std::vector<std::string> invalid{"",
                                               "{",
                                               "[1,]",
                                               "{\"a\":1,}",
                                               "{\"a\":1,\"a\":1}",
                                               "{a:1}",
                                               "1 2",
                                               "01",
                                               "-",
                                               "1.",
                                               "1e",
                                               ".5",
                                               "+1",
                                               "nul",
                                               "NaN",
                                               "\"a",
                                               "\"\x01\"",
                                               "\"\\x\"",
                                               "\"\\u12\"",
                                               "\"\\uD800\"",
                                               "\"\\uDC00\"",
                                               "\"\xC0\x80\"",
                                               "\"\xED\xA0\x80\"",
                                               "\"\xFF\"",
                                               "9223372036854775808",
                                               "1e999",
                                               std::string(100, '[') + std::string(100, ']')};
        for (const std::string& text : invalid)
        {
            NS_TEST_EXPECT_MSG_EQ(JsonValue::Parse(text, value, error), false, "accepted " << text);
            NS_TEST_EXPECT_MSG_EQ(error.empty(), false, "no reason for " << text);
        }
        NS_TEST_ASSERT_MSG_EQ(
            JsonValue::Parse(
                R"( {"a": [9223372036854775807, -1.5e1, true, false, null], "b": "\u00e7\uD83D\uDE00\n"} )",
                value,
                error),
            true,
            error);
        const auto& a = value.At("a").GetElements();
        NS_TEST_EXPECT_MSG_EQ(a[0].GetInteger(), INT64_MAX, "integer changed");
        NS_TEST_EXPECT_MSG_EQ(a[1].GetNumber(), -15.0, "real number changed");
        NS_TEST_EXPECT_MSG_EQ(a[2].GetBoolean(), true, "true changed");
        NS_TEST_EXPECT_MSG_EQ(a[3].GetBoolean(), false, "false changed");
        NS_TEST_EXPECT_MSG_EQ((a[4].GetType() == JsonValue::Type::Null), true, "null changed");
        NS_TEST_EXPECT_MSG_EQ(value.At("b").GetString(),
                              "\xC3\xA7\xF0\x9F\x98\x80\n",
                              "escapes changed");

        JsonSchema schema;
        for (const std::string text : {R"({"oneOf": []})",
                                       R"({"type": "text"})",
                                       R"({"additionalProperties": true})",
                                       R"({"$ref": "#/$defs/none"})",
                                       R"({"pattern": "("})",
                                       R"({"properties": {"a": {"minimun": 1}}})",
                                       R"([])"})
        {
            NS_TEST_EXPECT_MSG_EQ(schema.Load(text, error), false, "accepted " << text);
        }
        NS_TEST_ASSERT_MSG_EQ(
            schema.Load(R"({"type": "array", "minItems": 1, "maxItems": 2, "uniqueItems": true,
                            "items": {"type": "number", "exclusiveMinimum": 0,
                                      "exclusiveMaximum": 1}})",
                        error),
            true,
            error);
        const std::map<std::string, std::string> cases{
            {"[0.5]", ""},
            {"[]", "f:7: /: BadSchema: wrong number of elements"},
            {"[0.1, 0.2, 0.3]", "f:7: /: BadSchema: wrong number of elements"},
            {"[0.5, 0.5]", "f:7: /1: BadSchema: repeated element"},
            {"[0]", "f:7: /0: OutOfRange: number outside its limits"},
            {"[1]", "f:7: /0: OutOfRange: number outside its limits"},
            {"[\"1\"]", "f:7: /0: BadSchema: number expected"},
            {"{}", "f:7: /: BadSchema: array expected"}};
        for (const auto& [text, expected] : cases)
        {
            NS_TEST_ASSERT_MSG_EQ(JsonValue::Parse(text, value, error), true, error);
            const std::vector<ConfigProblem> problems = schema.Check(value, "f", 7);
            NS_TEST_EXPECT_MSG_EQ((problems.empty() ? "" : problems.front().ToText()),
                                  expected,
                                  text);
        }
    }
};

/**
 * Test suite of the run inputs of M-SIM.
 */
class TulparInputsTestSuite : public TestSuite
{
  public:
    TulparInputsTestSuite()
        : TestSuite("tulpar-inputs", Type::UNIT)
    {
        AddTestCase(new StrictInputTestCase, Duration::QUICK);
        AddTestCase(new ScenarioSchemaTestCase, Duration::QUICK);
        AddTestCase(new ScenarioReferenceTestCase, Duration::QUICK);
        AddTestCase(new ObservationLineTestCase, Duration::QUICK);
        AddTestCase(new HarnessReferenceTestCase, Duration::QUICK);
        AddTestCase(new HarnessLinkTestCase, Duration::QUICK);
        AddTestCase(new HarnessFixtureTestCase, Duration::QUICK);
        AddTestCase(new SmallScenarioTestCase, Duration::QUICK);
        AddTestCase(new ReplaySchemaTestCase, Duration::QUICK);
        AddTestCase(new ExpectedResultTestCase, Duration::QUICK);
        AddTestCase(new AgentFacingSchemaTestCase, Duration::QUICK);
        AddTestCase(new ReferenceScenarioTestCase, Duration::QUICK);
    }
};

static TulparInputsTestSuite g_tulparInputsTestSuite; ///< registers the suite

} // namespace tulpar
} // namespace ns3
