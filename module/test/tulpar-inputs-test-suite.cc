/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/test.h"
#include "ns3/tulpar-json-schema.h"
#include "ns3/tulpar-json.h"
#include "ns3/tulpar-observation-input.h"
#include "ns3/tulpar-scenario-input.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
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
 * RSD-EXP-13a: the reference scenario holds the roster, area, plan and opportunities of RSD
 * Section 1.4 and Section 3.11.
 */
class ReferenceScenarioTestCase : public TestCase
{
  public:
    ReferenceScenarioTestCase()
        : TestCase("RSD-EXP-13a the reference scenario follows Section 1.4 and Section 3.11")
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
    }
};

/**
 * RSD-EXP-01c: the agent-facing schemas have no field for the experiment type or an expected
 * outcome, and every object refuses fields that the schema does not name.
 */
class AgentFacingSchemaTestCase : public TestCase
{
  public:
    AgentFacingSchemaTestCase()
        : TestCase("RSD-EXP-01c the agent-facing schemas hold no experiment type or outcome")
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
        AddTestCase(new ExpectedResultTestCase, Duration::QUICK);
        AddTestCase(new AgentFacingSchemaTestCase, Duration::QUICK);
        AddTestCase(new ReferenceScenarioTestCase, Duration::QUICK);
    }
};

static TulparInputsTestSuite g_tulparInputsTestSuite; ///< registers the suite

} // namespace tulpar
} // namespace ns3
