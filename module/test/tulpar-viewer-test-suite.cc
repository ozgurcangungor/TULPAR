/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "../examples/simdis-i01/replay-dataset.h"
#include "../examples/simdis-i01/replay-json.h"
#include "../examples/simdis-i01/replay-view.h"

#include "ns3/test.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ns3
{
namespace tulpar
{

namespace
{

using namespace tulpar_viewer;

const std::string RUN_ID(96, 'a');   ///< RunId of the tests
const std::string POLICY(96, 'b');   ///< PolicyId of the tests
const std::string RECORD_1(96, 'c'); ///< a RecordId
const std::string RECORD_2(96, 'd'); ///< another RecordId
constexpr uint64_t END_MS = 1805000; ///< end of the reference run

/// A valid manifest with the fields that the viewer reads.
const std::string MANIFEST =
    "{\"schemaVersion\": 1, \"runId\": \"" + RUN_ID +
    "\", \"lifeCycleResult\": \"Completed\", \"timeBoundsMs\": {\"start\": 0, \"end\": 1805000}, "
    "\"coordinates\": {\"x\": \"East\", \"y\": \"North\", \"unit\": \"m\"}, \"display\": "
    "{\"datum\": \"WGS 84\", \"originLatitudeDeg\": 40.6, \"originLongitudeDeg\": 27.6}}";

/**
 * @param path a file
 * @return its bytes
 */
std::string
Read(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// @return the scenario of the reference run
std::string
Scenario()
{
    return Read(std::filesystem::path(TULPAR_INPUT_DIR) / "reference/scenario.json");
}

/**
 * @param sequence sequence number
 * @param timeMs logical time
 * @param type event type
 * @param identities further members of the envelope, each with a comma at its end
 * @param payload the payload
 * @param references the content of reason_refs
 * @return one line of events.jsonl
 */
std::string
Line(uint64_t sequence,
     uint64_t timeMs,
     const std::string& type,
     const std::string& identities,
     const std::string& payload = "{}",
     const std::string& references = "")
{
    return "{\"schema_version\": 1, \"run_id\": \"" + RUN_ID +
           "\", \"sequence\": " + std::to_string(sequence) +
           ", \"sim_time\": " + std::to_string(timeMs) + ", \"event_type\": \"" + type + "\", " +
           identities + "\"reason_refs\": [" + references + "], \"payload\": " + payload + "}\n";
}

/**
 * @param sequence sequence number
 * @param timeMs logical time
 * @param platform the platform
 * @param xMm position to the east
 * @return a position sample
 */
std::string
Sample(uint64_t sequence, uint64_t timeMs, const std::string& platform, int64_t xMm)
{
    return Line(sequence,
                timeMs,
                "PlatformSample",
                "\"platform_id\": \"" + platform + "\", ",
                "{\"xMm\": " + std::to_string(xMm) +
                    ", \"yMm\": 0, \"heightMm\": 0, \"headingMdeg\": 0}");
}

/**
 * @param sequence sequence number
 * @param timeMs logical time
 * @param observer the observer
 * @param subject the subject
 * @param state recorded state
 * @param references the content of reason_refs
 * @return an assessment
 */
std::string
Assessment(uint64_t sequence,
           uint64_t timeMs,
           const std::string& observer,
           const std::string& subject,
           const std::string& state,
           const std::string& references = "")
{
    return Line(sequence,
                timeMs,
                "LocalSecurityAssessment",
                "\"observer_id\": \"" + observer + "\", \"subject_id\": \"" + subject +
                    "\", \"policy_version\": \"" + POLICY + "\", ",
                "{\"state\": \"" + state + "\"}",
                references);
}

/// @return the events of the tests
std::string
Events()
{
    return Sample(1, 0, "UAV-4", 60000) + Sample(2, 0, "UAV-11", 0) +
           Assessment(3, 0, "UAV-4", "UAV-11", "Trusted") +
           Assessment(4, 0, "UAV-12", "UAV-11", "Trusted") + Sample(5, 1000, "UAV-4", 61000) +
           Line(6, 10000, "MissionOutcome", "\"platform_id\": \"UAV-4\", ", "{\"n\": 1}") +
           Line(7, 10000, "MissionOutcome", "\"platform_id\": \"UAV-4\", ", "{\"n\": 2}") +
           Line(8,
                850000,
                "ObservationEvaluation",
                "\"observer_id\": \"UAV-4\", \"policy_version\": \"" + POLICY + "\", ",
                "{\"sum\": 8832}") +
           Assessment(9,
                      940000,
                      "UAV-4",
                      "UAV-11",
                      "Quarantined",
                      "\"" + RECORD_1 + "\", \"" + RECORD_2 + "\", 8") +
           Line(10,
                1200000,
                "HistoryCorrection",
                "\"observer_id\": \"UAV-4\", ",
                "{\"correctedSequence\": 8, \"window\": 169, \"field\": \"sum\", "
                "\"previousValue\": 8832, \"correctedValue\": 11776}") +
           Line(11,
                1625000,
                "OperatorOutcome",
                "\"platform_id\": \"USV-7\", ",
                "{\"result\": \"REJECTED\"}") +
           Sample(12, 1805000, "UAV-4", 62000);
}

/**
 * @param manifest text of manifest.json
 * @param scenario text of scenario.json
 * @param events text of events.jsonl
 * @return the load error, or "" if the dataset is valid
 */
std::string
LoadProblem(const std::string& manifest, const std::string& scenario, const std::string& events)
{
    try
    {
        ParseDataset(manifest, scenario, events);
        return "";
    }
    catch (const LoadError& error)
    {
        return error.what();
    }
}

/**
 * @param text a text
 * @param from a part that occurs in it
 * @param to its replacement
 * @return the text with the first occurrence replaced
 */
std::string
Replace(std::string text, const std::string& from, const std::string& to)
{
    return text.replace(text.find(from), from.size(), to);
}

/**
 * The displayed state of every panel as text.
 * @param view the view
 * @param selection the selection
 * @return the state
 */
std::string
Project(const ReplayView& view, const Selection& selection)
{
    std::string text;
    for (const char* platform : {"UAV-4", "UAV-11", "UAV-12"})
    {
        const auto* sample = view.FindSample(platform, selection.timeMs);
        text += std::string(platform) + " " + (sample ? sample->payload.ToText() : "none") + "\n";
    }
    for (const auto& row : view.GetSecurityRows(selection))
    {
        text += row.subjectId + " " + row.status +
                (row.assessment.event ? row.assessment.event->payload.ToText() : "") + "\n";
    }
    for (const auto& row : view.GetEventRows(selection))
    {
        text += std::to_string(row.event->sequence) + " " + row.label + row.corrected.value_or("") +
                "\n";
    }
    return text;
}

} // namespace

/// Values, escapes and errors of the JSON reader.
class ViewerJsonTestCase : public TestCase
{
  public:
    ViewerJsonTestCase()
        : TestCase("RSD-VIS-09c the viewer reads JSON strictly and shows values unchanged")
    {
    }

  private:
    void DoRun() override
    {
        const std::vector<std::pair<std::string, std::string>> values{
            {R"( {"a": [1, -2.50, true, null], "b": {"c": "x"}} )",
             R"({"a": [1, -2.50, true, null], "b": {"c": "x"}})"},
            {R"("\u0130HA \ud83d\ude00 \"\\\/\n")", "\u0130HA \U0001F600 \"\\/\n"},
            {R"(["a\"\n"])", R"(["a\"\u000a"])"},
            {"9223372036854775807", "9223372036854775807"},
            {"1e3", "1e3"},
            {"[]", "[]"},
            {"{}", "{}"},
        };
        for (const auto& [text, expected] : values)
        {
            NS_TEST_EXPECT_MSG_EQ(Json::Parse(text).ToText(), expected, text);
        }
        const std::vector<std::string> invalid{"",
                                               "{",
                                               "[1,]",
                                               "{\"a\": 1,}",
                                               "{\"a\": 1, \"a\": 2}",
                                               "1 2",
                                               "01",
                                               "1.",
                                               "-",
                                               "+1",
                                               "9223372036854775808",
                                               "1e999",
                                               "nul",
                                               "\"a",
                                               "\"\n\"",
                                               "\"\\x\"",
                                               "\"\\u12g4\"",
                                               "\"\\ud800\"",
                                               "\"\xFF\"",
                                               "\"\xC0\x80\"",
                                               std::string(100, '[') + std::string(100, ']')};
        for (const std::string& text : invalid)
        {
            bool refused = false;
            try
            {
                Json::Parse(text);
            }
            catch (const LoadError&)
            {
                refused = true;
            }
            NS_TEST_EXPECT_MSG_EQ(refused, true, "accepted: " + text);
        }
    }
};

/// Invalid datasets and their diagnostics.
class ViewerLoadTestCase : public TestCase
{
  public:
    ViewerLoadTestCase()
        : TestCase("RSD-VIS-02c RSD-VIS-02d RSD-VIS-02e RSD-VIS-02f RSD-VIS-02g RSD-VIS-05c "
                   "RSD-VIS-05d RSD-VIS-09a RSD-VIS-09c R-03 R-05 R-08 an invalid dataset is "
                   "refused with its line")
    {
    }

  private:
    void DoRun() override
    {
        const std::string scenario = Scenario();
        const std::string events = Events();
        NS_TEST_ASSERT_MSG_EQ(LoadProblem(MANIFEST, scenario, events), "", "valid dataset");

        // R-08 and the other files.
        const auto expectFile = [&](const std::string& manifest,
                                    const std::string& scenarioText,
                                    const std::string& expected) {
            NS_TEST_EXPECT_MSG_EQ(LoadProblem(manifest, scenarioText, events), expected, expected);
        };
        expectFile("", scenario, "manifest.json: invalid JSON at byte 0: expected a value");
        expectFile(Replace(MANIFEST, "\"schemaVersion\": 1", "\"schemaVersion\": 2"),
                   scenario,
                   "manifest.json: unsupported schema version 2");
        expectFile(Replace(MANIFEST, "Completed", "Failed"),
                   scenario,
                   "manifest.json: field lifeCycleResult is Failed instead of Completed");
        expectFile(Replace(MANIFEST, "\"originLatitudeDeg\": 40.6, ", ""),
                   scenario,
                   "manifest.json: field originLatitudeDeg is missing or no number");
        expectFile(MANIFEST,
                   Replace(scenario, "\"platformId\": \"UAV-2\"", "\"platformId\": \"UAV-1\""),
                   "scenario.json: platform UAV-1 is declared twice");
        expectFile(MANIFEST, "{\"schemaVersion\": 1}", "scenario.json: missing field platforms");

        // One changed line of events.jsonl.
        const std::vector<std::pair<std::string, std::string>> lines{
            {Replace(Sample(13, END_MS, "UAV-4", 0),
                     "\"schema_version\": 1",
                     "\"schema_version\": 2"),
             "unsupported schema version 2"},
            {Replace(Sample(13, END_MS, "UAV-4", 0), RUN_ID, POLICY),
             "run identity: run_id differs from the manifest"},
            {Sample(12, END_MS, "UAV-4", 0), "sequence does not increase"},
            {Sample(13, END_MS - 1, "UAV-4", 0), "sim_time decreases"},
            {Sample(13, END_MS + 1, "UAV-4", 0), "sim_time is after the end of the run"},
            {Sample(13, END_MS, "UAV-99", 0), "platform_id names the undeclared platform UAV-99"},
            {Line(13, END_MS, "PlatformSample", "\"platform_id\": \"\", "),
             "field platform_id is empty"},
            {Line(13, END_MS, "PlatformSample", ""), "missing field platform_id"},
            {Line(13, END_MS, "PlatformSample", "\"platform_id\": \"UAV-4\", "),
             "missing field xMm"},
            {Replace(Sample(13, END_MS, "UAV-4", 0),
                     "\"headingMdeg\": 0",
                     "\"headingMdeg\": 360000"),
             "field headingMdeg is out of range: 360000"},
            {Replace(Sample(13, END_MS, "UAV-4", 0), "\"xMm\": 0", "\"xMm\": 0.5"),
             "field xMm has the wrong type"},
            {Line(13, END_MS, "Radar", ""), "unknown event type Radar"},
            {Line(13, END_MS, "Diagnostic", "\"color\": 1, "), "unknown field color"},
            {Replace(Line(13, END_MS, "Diagnostic", ""), ", \"payload\": {}", ""),
             "missing field payload"},
            {Line(13, END_MS, "ObservationEvaluation", ""), "missing field policy_version"},
            {Line(13,
                  END_MS,
                  "LocalSecurityAssessment",
                  "\"observer_id\": \"UAV-4\", \"policy_version\": \"p\", "),
             "missing field subject_id"},
            {Assessment(13, END_MS, "UAV-4", "UAV-99", "Trusted"),
             "subject_id names the undeclared platform UAV-99"},
            {Assessment(13, END_MS, "UAV-4", "UAV-5", "Trusted", "\"x\""),
             "reason_refs names no record and no earlier decision: x"},
            {Assessment(13, END_MS, "UAV-4", "UAV-5", "Trusted", "13"),
             "reason_refs names no record and no earlier decision: 13"},
            {Assessment(13, END_MS, "UAV-4", "UAV-5", "Trusted", "1"),
             "reason_refs names no record and no earlier decision: 1"},
            {Line(13,
                  END_MS,
                  "SafetyDecision",
                  "\"policy_version\": \"p\", ",
                  "{\"requestId\": \"R\", \"result\": \"Refused\", \"reason\": \"Weather\"}"),
             "unknown refusal reason"},
            {Line(13, END_MS, "HistoryCorrection", ""), "missing field correctedSequence"},
            {Line(13,
                  END_MS,
                  "HistoryCorrection",
                  "",
                  "{\"correctedSequence\": 13, \"window\": 1, \"previousValue\": 1, "
                  "\"correctedValue\": 2}"),
             "correctedSequence names no earlier event"},
            {Line(13,
                  END_MS,
                  "HistoryCorrection",
                  "",
                  "{\"correctedSequence\": 8, \"window\": 1, \"previousValue\": 1, "
                  "\"correctedValue\": 2}"),
             "missing field field"},
            {Line(13, END_MS, "ChannelStateChange", ""), "missing field policy_version"},
            {"\n", "invalid JSON at byte 0: expected a value"},
        };
        for (const auto& [line, expected] : lines)
        {
            NS_TEST_EXPECT_MSG_EQ(LoadProblem(MANIFEST, scenario, events + line),
                                  "events.jsonl:13: " + expected,
                                  line);
        }
        // RSD-KEY-09c: an assessment of a test subject, based on a change of a channel.
        NS_TEST_EXPECT_MSG_EQ(
            LoadProblem(MANIFEST,
                        scenario,
                        events +
                            Line(13,
                                 END_MS,
                                 "ChannelStateChange",
                                 "\"observer_id\": \"UAV-4\", \"policy_version\": \"p\", ") +
                            Assessment(14, END_MS, "UAV-4", "TEST-S4", "Quarantined", "13")),
            "",
            "test subject");
        NS_TEST_EXPECT_MSG_EQ(LoadProblem(MANIFEST, scenario, ""),
                              "events.jsonl: the file has no event",
                              "no events");
    }
};

/// Files of a dataset on the disk.
class ViewerFileTestCase : public TestCase
{
  public:
    ViewerFileTestCase()
        : TestCase("RSD-VIS-05d RSD-VIS-09a R-08 a missing file is reported and no file changes")
    {
    }

  private:
    void DoRun() override
    {
        const std::filesystem::path root = CreateTempDirFilename("");
        std::filesystem::create_directories(root);
        const std::vector<std::pair<std::string, std::string>> files{{"manifest.json", MANIFEST},
                                                                     {"scenario.json", Scenario()},
                                                                     {"events.jsonl", Events()}};
        for (std::size_t i = 0; i < files.size(); ++i)
        {
            NS_TEST_EXPECT_MSG_EQ(Load(root),
                                  files[i].first + ": the file cannot be read",
                                  "missing file");
            std::ofstream(root / files[i].first, std::ios::binary) << files[i].second;
        }
        NS_TEST_EXPECT_MSG_EQ(Load(root), "", "complete dataset");
        std::ofstream(root / "events.jsonl", std::ios::binary) << "{\n";
        NS_TEST_EXPECT_MSG_NE(Load(root), "", "invalid events");
        NS_TEST_EXPECT_MSG_EQ(Read(root / "events.jsonl"), "{\n", "events changed");
        NS_TEST_EXPECT_MSG_EQ(Read(root / "manifest.json"), MANIFEST, "manifest changed");
        NS_TEST_EXPECT_MSG_EQ(std::distance(std::filesystem::directory_iterator(root), {}),
                              3,
                              "number of files");
    }

    /**
     * @param directory the dataset
     * @return the load error, or ""
     */
    static std::string Load(const std::filesystem::path& directory)
    {
        try
        {
            LoadDataset(directory);
            return "";
        }
        catch (const LoadError& error)
        {
            return error.what();
        }
    }
};

/// Seeks, observers, corrections and recorded values.
class ViewerProjectionTestCase : public TestCase
{
  public:
    ViewerProjectionTestCase()
        : TestCase("RSD-VIS-06a RSD-VIS-06b RSD-VIS-06c RSD-VIS-07a RSD-VIS-07b RSD-VIS-07c "
                   "RSD-VIS-09b RSD-VIS-10b RSD-VIS-10c R-01 R-02 R-04 R-06 the view shows the "
                   "recorded state")
    {
    }

  private:
    void DoRun() override
    {
        const ReplayDataset dataset = ParseDataset(MANIFEST, Scenario(), Events());
        const ReplayView view(dataset);

        // R-01 and R-04: two events at 10 000 ms.
        const auto count = [&](uint64_t timeMs) {
            return view.GetEventRows({timeMs, "UAV-4"}, {"MissionOutcome"}).size();
        };
        NS_TEST_EXPECT_MSG_EQ(count(9999), 0, "before the event");
        const auto outcomes = view.GetEventRows({10000, "UAV-4"}, {"MissionOutcome"});
        NS_TEST_ASSERT_MSG_EQ(outcomes.size(), 2, "at the event");
        NS_TEST_EXPECT_MSG_EQ(outcomes[0].event->sequence, 6, "first of the equal times");
        NS_TEST_EXPECT_MSG_EQ(outcomes[1].event->sequence, 7, "second of the equal times");

        // R-02: the result does not depend on earlier seeks.
        for (const uint64_t timeMs : {END_MS, uint64_t{960000}, uint64_t{0}, uint64_t{960000}})
        {
            NS_TEST_EXPECT_MSG_EQ(Project(view, {timeMs, "UAV-4"}),
                                  Project(ReplayView(dataset), {timeMs, "UAV-4"}),
                                  "seek to " + std::to_string(timeMs));
        }
        NS_TEST_EXPECT_MSG_EQ(view.FindSample("UAV-4", 999)->sequence, 1, "sample before 1 s");
        NS_TEST_EXPECT_MSG_EQ(view.FindSample("UAV-4", 1000)->sequence, 5, "sample at 1 s");
        NS_TEST_EXPECT_MSG_EQ((view.FindSample("UAV-5", END_MS) == nullptr), true, "no sample");

        // R-06: two observers at 16:00.
        const auto row = [&](const std::string& observer, const std::string& subject) {
            for (const auto& r : view.GetSecurityRows({960000, observer}))
            {
                if (r.subjectId == subject)
                {
                    return r.status + (r.assessment.event ? r.assessment.event->payload.ToText()
                                                          : std::string());
                }
            }
            return std::string("no row");
        };
        NS_TEST_EXPECT_MSG_EQ(view.GetSecurityRows({960000, "UAV-4"}).size(), 19, "rows");
        NS_TEST_EXPECT_MSG_EQ(row("UAV-4", "UAV-11"), "{\"state\": \"Quarantined\"}", "UAV-4");
        NS_TEST_EXPECT_MSG_EQ(row("UAV-12", "UAV-11"), "{\"state\": \"Trusted\"}", "UAV-12");
        NS_TEST_EXPECT_MSG_EQ(row("UAV-4", "UAV-4"), "Self / Not assessed", "own row");
        NS_TEST_EXPECT_MSG_EQ(row("UAV-5", "UAV-11"), "Not available", "no assessment");
        NS_TEST_EXPECT_MSG_EQ(row("UAV-12", "UAV-4"), "Not available", "no assessment of UAV-4");

        // The references and the policy are those of the recorded event.
        const auto rows = view.GetSecurityRows({940000, "UAV-4"});
        const auto quarantined = std::find_if(rows.begin(), rows.end(), [](const auto& r) {
            return r.subjectId == "UAV-11";
        });
        NS_TEST_ASSERT_MSG_EQ((quarantined != rows.end() && quarantined->assessment.event),
                              true,
                              "assessment of UAV-11");
        const ReplayEvent& decision = *quarantined->assessment.event;
        NS_TEST_EXPECT_MSG_EQ(decision.policyVersion, POLICY, "policy");
        NS_TEST_EXPECT_MSG_EQ(decision.timeMs, 940000, "time");
        NS_TEST_ASSERT_MSG_EQ(decision.reasonRefs.size(), 3, "references");
        NS_TEST_EXPECT_MSG_EQ(decision.reasonRefs[0].ToText(), RECORD_1, "first record");
        NS_TEST_EXPECT_MSG_EQ(decision.reasonRefs[1].ToText(), RECORD_2, "second record");
        NS_TEST_EXPECT_MSG_EQ(decision.reasonRefs[2].ToText(), "8", "decision");

        // The correction appears labeled at its own time and changes only the retrospective view.
        const auto corrections = [&](uint64_t timeMs) {
            return view.GetEventRows({timeMs, "UAV-4"}, {"HistoryCorrection"});
        };
        NS_TEST_EXPECT_MSG_EQ(corrections(1199999).size(), 0, "before the correction");
        NS_TEST_ASSERT_MSG_EQ(corrections(1200000).size(), 1, "at the correction");
        NS_TEST_EXPECT_MSG_EQ(corrections(1200000)[0].label, "Correction of event 8", "label");
        const auto evaluation = [&](const Selection& selection) {
            return view.GetEventRows(selection, {"ObservationEvaluation"}).at(0);
        };
        const Selection execution{END_MS, "UAV-4"};
        const Selection retrospective{850000, "UAV-4", HistoryMode::Retrospective};
        NS_TEST_EXPECT_MSG_EQ(evaluation(execution).label, "", "execution-time event");
        NS_TEST_EXPECT_MSG_EQ(evaluation(execution).corrected.has_value(), false, "default view");
        NS_TEST_EXPECT_MSG_EQ(evaluation(retrospective).corrected.value_or(""),
                              "sum: 11776 from window 169",
                              "value");
        NS_TEST_EXPECT_MSG_EQ(evaluation(retrospective).event->payload.ToText(),
                              "{\"sum\": 8832}",
                              "the recorded value stays");
        NS_TEST_EXPECT_MSG_EQ(ToLabel(Selection{}.mode), "Execution-time view", "default");
        NS_TEST_EXPECT_MSG_EQ(ToLabel(HistoryMode::Retrospective),
                              "Retrospective view: later corrections included",
                              "label of the retrospective view");

        // A rejected command is data.
        const auto commands = view.GetEventRows(execution, {"OperatorOutcome"});
        NS_TEST_ASSERT_MSG_EQ(commands.size(), 1, "command");
        NS_TEST_EXPECT_MSG_EQ(commands[0].event->payload.ToText(),
                              "{\"result\": \"REJECTED\"}",
                              "rejected command");
        NS_TEST_EXPECT_MSG_EQ(view.GetEventRows(execution).size(), 8, "events without samples");

        const auto platform = std::find_if(dataset.platforms.begin(),
                                           dataset.platforms.end(),
                                           [](const auto& p) { return p.platformId == "UAV-6"; });
        NS_TEST_ASSERT_MSG_EQ((platform != dataset.platforms.end()), true, "UAV-6");
        NS_TEST_EXPECT_MSG_EQ(platform->groupId, "B", "home group");
        NS_TEST_EXPECT_MSG_EQ(platform->profileId, "EO-X", "sensor profile");
        NS_TEST_EXPECT_MSG_EQ(platform->buildClass, "R", "build class");
    }
};

/**
 * Write the sample dataset of scripts/make_sample_dataset.py.
 * @param root a directory that does not exist
 * @return the directory
 */
std::filesystem::path
MakeSample(const std::filesystem::path& root)
{
    const std::filesystem::path inputs(TULPAR_INPUT_DIR);
    const std::string command =
        "python3 " + (inputs / "../../../scripts/make_sample_dataset.py").string() +
        " --scenario " + (inputs / "reference/scenario.json").string() + " --out " + root.string();
    if (std::system(command.c_str()) != 0)
    {
        throw std::runtime_error("the sample dataset was not written");
    }
    return root;
}

/// The sample dataset of scripts/make_sample_dataset.py.
class ViewerSampleTestCase : public TestCase
{
  public:
    ViewerSampleTestCase()
        : TestCase("RSD-VIS-02a, RSD-VIS-05b, RSD-VIS-06a, RSD-VIS-08d, RSD-VIS-10a, "
                   "RSD-VIS-10c: the sample dataset")
    {
    }

  private:
    void DoRun() override
    {
        const ReplayDataset dataset = LoadDataset(MakeSample(CreateTempDirFilename("sample")));
        const ReplayView view(dataset);
        const auto getRow = [&view](uint64_t timeMs, const char* observer, const char* subject) {
            const auto rows = view.GetSecurityRows({timeMs, observer});
            const auto row = std::find_if(rows.begin(), rows.end(), [subject](const auto& entry) {
                return entry.subjectId == subject;
            });
            return row == rows.end() ? SecurityRow{} : *row;
        };

        // RSD-VIS-06a, R-06: two observers with different views of UAV-11 at 16:00.
        NS_TEST_EXPECT_MSG_EQ(ToStatusText(getRow(960000, "UAV-4", "UAV-11")),
                              "state: Trusted",
                              "view of UAV-4");
        NS_TEST_EXPECT_MSG_EQ(ToStatusText(getRow(960000, "UAV-12", "UAV-11")),
                              "state: Quarantined",
                              "view of UAV-12");
        // RSD-VIS-08d: the quarantined platform keeps its position in the scene.
        const ReplayEvent* sample = view.FindSample("UAV-11", 960000);
        NS_TEST_EXPECT_MSG_EQ((sample && sample->timeMs == 960000), true, "sample of UAV-11");

        // RSD-VIS-10c: UAV-5's view of USV-4 at 08:15 with its two references.
        const SecurityRow usv4 = getRow(495000, "UAV-5", "USV-4");
        NS_TEST_EXPECT_MSG_EQ(ToStatusText(usv4), "state: Restricted", "view of UAV-5");
        NS_TEST_ASSERT_MSG_NE(usv4.assessment.event, nullptr, "assessment of USV-4");
        NS_TEST_EXPECT_MSG_EQ(usv4.assessment.event->timeMs, 495000, "logical time");
        NS_TEST_EXPECT_MSG_EQ(usv4.assessment.event->reasonRefs.size(), 2, "references");

        // RSD-VIS-10a: the outcomes shown at 24:30 are the recorded ones.
        std::vector<const ReplayEvent*> recorded;
        for (const ReplayEvent& event : dataset.events)
        {
            if (event.type == "MissionOutcome" && event.timeMs <= 1470000)
            {
                recorded.push_back(&event);
            }
        }
        const auto outcomes = view.GetEventRows({1470000, "UAV-4"}, {"MissionOutcome"});
        NS_TEST_EXPECT_MSG_EQ(recorded.size(), 24, "22 initial states and two changes");
        NS_TEST_ASSERT_MSG_EQ(outcomes.size(), recorded.size(), "outcomes that are shown");
        for (std::size_t i = 0; i < outcomes.size(); ++i)
        {
            NS_TEST_EXPECT_MSG_EQ(outcomes[i].event, recorded[i], "outcome " << i);
        }

        // The regions of the scene come from scenario.json.
        NS_TEST_EXPECT_MSG_EQ(dataset.area.xMaxM, 1000.0, "area");
        NS_TEST_EXPECT_MSG_EQ(dataset.land.yMinM, 400.0, "land");
        NS_TEST_ASSERT_MSG_EQ(dataset.zones.size(), 1, "zones");
        NS_TEST_EXPECT_MSG_EQ(dataset.zones[0].zoneId, "Z1", "zone");
        NS_TEST_EXPECT_MSG_EQ(dataset.zones[0].fromMs, 1590000, "start of the zone");
        NS_TEST_EXPECT_MSG_EQ(dataset.zones[0].region.xMinM, 600.0, "western edge of the zone");
    }
};

/// Claims, guest requests and connectivity of the sample dataset.
class ViewerPanelTestCase : public TestCase
{
  public:
    ViewerPanelTestCase()
        : TestCase("RSD-VIS-10d RSD-VIS-10e RSD-VIS-10f the panels show the last recorded values")
    {
    }

  private:
    void DoRun() override
    {
        const ReplayDataset dataset = LoadDataset(MakeSample(CreateTempDirFilename("sample")));
        const ReplayView view(dataset);

        // RSD-VIS-10d: UAV-4's view of Exists(K4) at 22:35.
        std::string claim;
        for (const auto& row : view.GetCurrentRows({1355000, "UAV-4"},
                                                   {"ObservationEvaluation", "BacklogUpdate"},
                                                   {"claimId"}))
        {
            const Json* id = row.event->payload.Find("claimId");
            if (row.event->observerId == "UAV-4" && id && id->ToText() == "K4.exists")
            {
                claim += row.event->type + " " + ToFieldText(row.event->payload) + "\n";
            }
        }
        NS_TEST_EXPECT_MSG_EQ(claim,
                              "ObservationEvaluation claimId: K4.exists, window: 36, "
                              "status: Reported, sum: 2944, positiveSum: 2944, "
                              "negativeSum: 0, positiveRoots: 1, "
                              "negativeRoots: 0, positiveModalities: 1, negativeModalities: 0, "
                              "roots: [Radar-Z/R 2944]\n"
                              "BacklogUpdate claimId: K4.exists, episodeId: 1, need: Pending, "
                              "budget: 1, opportunityId: OPP-V2\n",
                              "Exists(K4) at 22:35");

        // RSD-VIS-10e: both opportunities with the states of host and guest.
        const auto getGuests = [&view](uint64_t timeMs) {
            std::string text;
            for (const auto& row :
                 view.GetCurrentRows({timeMs, "UAV-4"}, {"GuestOutcome"}, {"opportunityId"}))
            {
                text += row.event->observerId + " " + ToFieldText(row.event->payload) + "\n";
            }
            return text;
        };
        NS_TEST_EXPECT_MSG_EQ(getGuests(1444999), "", "before the first SUPPORT");
        NS_TEST_EXPECT_MSG_EQ(getGuests(1445000),
                              "UAV-9 requestId: OP-1.2, opportunityId: OPP-G1, state: Accepted\n"
                              "UAV-3 requestId: OP-1.2, opportunityId: OPP-G1, state: Proposed\n",
                              "host and guest differ at 24:05");
        NS_TEST_EXPECT_MSG_EQ(getGuests(1805000),
                              "UAV-9 requestId: OP-1.2, opportunityId: OPP-G1, state: Ended, "
                              "reason: ParticipationCompleted\n"
                              "UAV-3 requestId: OP-1.2, opportunityId: OPP-G1, state: Ended, "
                              "reason: ParticipationCompleted\n"
                              "USV-1 requestId: OP-1.5, opportunityId: OPP-G2, state: Declined, "
                              "reason: PermissionDeclined\n"
                              "USV-4 requestId: OP-1.5, opportunityId: OPP-G2, state: Declined, "
                              "reason: PermissionDeclined\n",
                              "end of the run");

        // RSD-VIS-10f: SATCOM symbol and two views with different labels.
        NS_TEST_EXPECT_MSG_EQ(view.GetNetworkView({1530000, "UAV-4"}, "UAV-4").satcom,
                              "Unavailable",
                              "SATCOM at 25:30");
        NS_TEST_EXPECT_MSG_EQ(view.GetNetworkView({1562500, "UAV-4"}, "UAV-4").satcom,
                              "Available",
                              "SATCOM at 26:02.5");
        NS_TEST_EXPECT_MSG_EQ((PHYSICAL_LABEL != LOGICAL_LABEL), true, "labels");
        const NetworkView network = view.GetNetworkView({960000, "UAV-4"}, "UAV-9");
        NS_TEST_ASSERT_MSG_EQ(network.logical.size(), 1, "connectivity class of UAV-9");
        NS_TEST_EXPECT_MSG_EQ(ToFieldText(network.logical[0].event->payload),
                              "view: Logical, state: Partial",
                              "UAV-9 during the partition");
        std::string closed;
        for (const auto& row : network.physical)
        {
            const bool isClosed = row.event->payload.Find("state")->ToText() == "Closed";
            closed += isClosed ? row.event->platformId : "";
        }
        NS_TEST_EXPECT_MSG_EQ(network.physical.size(), 6, "links of UAV-9");
        NS_TEST_EXPECT_MSG_EQ(closed, "UAV-2", "the closed bridge of UAV-9");
    }
};

/// Events that belong together by their fields: link views, corrections and command results.
class ViewerGroupTestCase : public TestCase
{
  public:
    ViewerGroupTestCase()
        : TestCase("RSD-VIS-07c RSD-VIS-10f RSD-COM-09a RSD-HTL-08a link views, corrected fields "
                   "and command layers stay apart")
    {
    }

  private:
    void DoRun() override
    {
        const auto link = [](uint64_t sequence, uint64_t timeMs, const std::string& payload) {
            return Line(sequence,
                        timeMs,
                        "ConnectivityLog",
                        "\"platform_id\": \"UAV-4\", ",
                        payload);
        };
        const auto correction = [](uint64_t sequence, int window, const char* field, int value) {
            return Line(sequence,
                        3000,
                        "HistoryCorrection",
                        "\"observer_id\": \"UAV-4\", ",
                        "{\"correctedSequence\": 5, \"window\": " + std::to_string(window) +
                            ", \"field\": \"" + field +
                            "\", \"previousValue\": null, \"correctedValue\": " +
                            std::to_string(value) + "}");
        };
        const auto result = [](uint64_t sequence, const char* layer, const char* text) {
            return Line(sequence,
                        4000,
                        "OperatorOutcome",
                        "\"platform_id\": \"UAV-5\", \"observer_id\": \"SUP-EP\", ",
                        std::string("{\"commandId\": \"OP-1.1\", \"layer\": \"") + layer +
                            "\", \"result\": \"" + text + "\"}");
        };
        const std::string events =
            link(1, 0, R"({"view": "Physical", "peerId": "UAV-1", "state": "Open"})") +
            link(2, 0, R"({"view": "Logical", "state": "Connected"})") +
            link(3, 1000, R"({"view": "Peer", "peerId": "UAV-1", "freshness": "Fresh"})") +
            link(4, 2000, R"({"view": "Peer", "peerId": "UAV-1", "freshness": "Stale"})") +
            Line(5,
                 2000,
                 "ObservationEvaluation",
                 "\"observer_id\": \"UAV-4\", \"policy_version\": \"" + POLICY + "\", ",
                 R"({"claimId": "K1.exists", "sum": 2944, "positiveRoots": 1})") +
            correction(6, 12, "sum", 5888) + correction(7, 12, "positiveRoots", 2) +
            correction(8, 12, "sum", 8832) + correction(9, 13, "sum", 8832) +
            correction(10, 14, "sum", 11776) + result(11, "Delivery", "Queued") +
            result(12, "Delivery", "Submitted") + result(13, "Acceptance", "Admitted");
        const ReplayDataset dataset = ParseDataset(MANIFEST, Scenario(), events);
        const ReplayView view(dataset);

        // An observation of a peer replaces neither the link to it nor the connectivity class.
        const NetworkView network = view.GetNetworkView({END_MS, "UAV-4"}, "UAV-4");
        NS_TEST_ASSERT_MSG_EQ(network.physical.size(), 1, "physical links");
        NS_TEST_ASSERT_MSG_EQ(network.logical.size(), 1, "connectivity class");
        NS_TEST_ASSERT_MSG_EQ(network.peers.size(), 1, "observed peers");
        NS_TEST_EXPECT_MSG_EQ(network.physical[0].event->sequence, 1, "physical link");
        NS_TEST_EXPECT_MSG_EQ(network.logical[0].event->sequence, 2, "class");
        NS_TEST_EXPECT_MSG_EQ(network.peers[0].event->sequence, 4, "last observation");
        NS_TEST_EXPECT_MSG_EQ((PEER_LABEL != LOGICAL_LABEL && PEER_LABEL != PHYSICAL_LABEL),
                              true,
                              "labels");

        // Every corrected field is shown with its last value in each window. The corrected event
        // may be older than the window, so the window stands beside the value.
        const auto rows = view.GetEventRows({2000, "UAV-4", HistoryMode::Retrospective},
                                            {"ObservationEvaluation"});
        NS_TEST_ASSERT_MSG_EQ(rows.size(), 1, "evaluation");
        NS_TEST_EXPECT_MSG_EQ(rows[0].corrected.value_or(""),
                              "positiveRoots: 2 from window 12, sum: 8832 from window 12, 11776 "
                              "from window 14",
                              "corrected fields");

        // The last result of each layer.
        std::string results;
        for (const auto& row :
             view.GetCurrentRows({END_MS, "UAV-4"}, {"OperatorOutcome"}, {"commandId", "layer"}))
        {
            results += ToFieldText(row.event->payload) + "\n";
        }
        NS_TEST_EXPECT_MSG_EQ(results,
                              "commandId: OP-1.1, layer: Delivery, result: Submitted\n"
                              "commandId: OP-1.1, layer: Acceptance, result: Admitted\n",
                              "layers");
    }
};

/// The replay checks of RSD Section 6 on the sample dataset, as gate G2 requires.
class ViewerReplayChecksTestCase : public TestCase
{
  public:
    ViewerReplayChecksTestCase()
        : TestCase("RSD-VIS-07a, RSD-VIS-09a: replay checks R-01 to R-08 on the sample dataset")
    {
    }

  private:
    /**
     * @param dataset a dataset
     * @param timeMs a logical time
     * @param observerId an observer
     * @return everything that the scene and the panels show, as text
     */
    static std::string Project(const ReplayDataset& dataset,
                               uint64_t timeMs,
                               const std::string& observerId)
    {
        const ReplayView view(dataset);
        std::string text;
        for (const PlatformInfo& platform : dataset.platforms)
        {
            const ReplayEvent* sample = view.FindSample(platform.platformId, timeMs);
            text += platform.platformId + " " + (sample ? ToFieldText(sample->payload) : "") + "\n";
        }
        for (const SecurityRow& row : view.GetSecurityRows({timeMs, observerId}))
        {
            text += row.subjectId + " " + ToStatusText(row) + "\n";
        }
        for (const EventRow& row : view.GetEventRows({timeMs, observerId}, {}))
        {
            text += std::to_string(row.event->sequence) + " " + row.label + "\n";
        }
        return text;
    }

    void DoRun() override
    {
        const std::filesystem::path root = MakeSample(CreateTempDirFilename("sample"));
        const std::string manifest = Read(root / "manifest.json");
        const std::string scenario = Read(root / "scenario.json");
        const std::string events = Read(root / "events.jsonl");
        const ReplayDataset dataset = LoadDataset(root);
        const ReplayView view(dataset);
        const auto count = [&view](uint64_t timeMs, const char* type) {
            return view.GetEventRows({timeMs, "UAV-4"}, {type}).size();
        };

        // R-01: the event of 23:00 is absent one millisecond earlier.
        NS_TEST_EXPECT_MSG_EQ(count(1379999, "OperatorInput"), 0, "R-01 before the event");
        NS_TEST_EXPECT_MSG_EQ(count(1380000, "OperatorInput"), 1, "R-01 at the event");

        // R-02: a seek to the end and back shows what a newly opened dataset shows.
        PlaybackCursor cursor(dataset.endMs);
        cursor.Seek(dataset.endMs);
        const std::string last = Project(dataset, cursor.GetTimeMs(), "UAV-5");
        cursor.Seek(495000);
        const std::string back = Project(dataset, cursor.GetTimeMs(), "UAV-5");
        NS_TEST_EXPECT_MSG_EQ((back == Project(LoadDataset(root), 495000, "UAV-5")), true, "R-02");
        NS_TEST_EXPECT_MSG_EQ((back != last), true, "R-02 the end differs");

        // R-03, R-05 and R-08: a changed file is refused.
        NS_TEST_EXPECT_MSG_EQ(
            LoadProblem(Replace(manifest, dataset.runId, RUN_ID), scenario, events),
            "events.jsonl:1: run identity: run_id differs from the manifest",
            "R-03");
        NS_TEST_EXPECT_MSG_EQ(
            LoadProblem(
                manifest,
                scenario,
                Replace(events, "\"platform_id\": \"UAV-1\"", "\"platform_id\": \"UAV-99\"")),
            "events.jsonl:1: platform_id names the undeclared platform UAV-99",
            "R-05");
        NS_TEST_EXPECT_MSG_EQ(LoadProblem("", scenario, events),
                              "manifest.json: invalid JSON at byte 0: expected a value",
                              "R-08");

        // R-04: the two outcomes of 24:30 stand in sequence order at each seek, after the 22
        // initial states.
        for (int i = 0; i < 2; ++i)
        {
            const auto rows = view.GetEventRows({1470000, "UAV-4"}, {"MissionOutcome"});
            NS_TEST_ASSERT_MSG_EQ(rows.size(), 24, "R-04 number of events");
            const ReplayEvent& first = *rows[22].event;
            const ReplayEvent& second = *rows[23].event;
            NS_TEST_EXPECT_MSG_EQ(first.timeMs, 1470000, "R-04 time");
            NS_TEST_EXPECT_MSG_EQ(first.timeMs, second.timeMs, "R-04 equal times");
            NS_TEST_EXPECT_MSG_LT(first.sequence, second.sequence, "R-04 order");
        }

        // R-06: another observer changes the projection only.
        NS_TEST_EXPECT_MSG_EQ(
            (Project(dataset, 960000, "UAV-4") != Project(dataset, 960000, "UAV-12")),
            true,
            "R-06");

        // R-07: pause and resume move only the cursor.
        cursor.Play();
        cursor.Advance(1000.0);
        cursor.Pause();
        cursor.Advance(1000.0);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetTimeMs(), 496000, "R-07 pause");
        cursor.Play();
        cursor.Advance(1000.0);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetTimeMs(), 497000, "R-07 resume");

        NS_TEST_EXPECT_MSG_EQ((Read(root / "manifest.json") == manifest &&
                               Read(root / "scenario.json") == scenario &&
                               Read(root / "events.jsonl") == events),
                              true,
                              "the files are unchanged");
    }
};

/// Playback controls.
class ViewerCursorTestCase : public TestCase
{
  public:
    ViewerCursorTestCase()
        : TestCase("RSD-VIS-07d R-07 the playback controls change only the cursor")
    {
    }

  private:
    void DoRun() override
    {
        PlaybackCursor cursor(10000);
        cursor.Advance(500);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetTimeMs(), 0, "paused at the start");
        cursor.Play();
        cursor.Advance(500);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetTimeMs(), 500, "play");
        cursor.Pause();
        cursor.Advance(500);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetTimeMs(), 500, "pause");
        cursor.SetSpeed(0);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetSpeed(), 1, "speed 0 is refused");
        cursor.SetSpeed(4);
        cursor.Play();
        cursor.Advance(500);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetTimeMs(), 2500, "speed 4");
        cursor.Seek(9000);
        NS_TEST_EXPECT_MSG_EQ(cursor.IsPlaying(), true, "seek during the playback");
        cursor.Advance(5000);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetTimeMs(), 10000, "end of the run");
        NS_TEST_EXPECT_MSG_EQ(cursor.IsPlaying(), false, "stopped at the end");
        cursor.Play();
        NS_TEST_EXPECT_MSG_EQ(cursor.IsPlaying(), false, "nothing to play after the end");
        cursor.Seek(0);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetTimeMs(), 0, "rewind");
        cursor.Seek(20000);
        NS_TEST_EXPECT_MSG_EQ(cursor.GetTimeMs(), 10000, "seek after the end");

        NS_TEST_EXPECT_MSG_EQ(ToTimeText(0), "00:00.000", "start");
        NS_TEST_EXPECT_MSG_EQ(ToTimeText(1737623), "28:57.623", "arrival of USV-7");
    }
};

/// Visibility of the display layers.
class ViewerLayerTestCase : public TestCase
{
  public:
    ViewerLayerTestCase()
        : TestCase("RSD-VIS-10g hiding a display layer changes no other layer")
    {
    }

  private:
    void DoRun() override
    {
        constexpr std::array LAYERS{SceneLayer::Regions, SceneLayer::Markers, SceneLayer::Sensors};
        LayerSelection layers;
        for (const SceneLayer hidden : LAYERS)
        {
            layers.SetShown(hidden, false);
            for (const SceneLayer layer : LAYERS)
            {
                NS_TEST_EXPECT_MSG_EQ(layers.IsShown(layer),
                                      layer != hidden,
                                      "one layer is hidden");
            }
            layers.SetShown(hidden, true);
            for (const SceneLayer layer : LAYERS)
            {
                NS_TEST_EXPECT_MSG_EQ(layers.IsShown(layer), true, "every layer is shown again");
            }
        }
    }
};

/**
 * @ingroup tulpar-tests
 * Tests of the viewer code that needs no SIMDIS SDK (RSD unit test U-18 and replay checks R-01 to
 * R-08).
 */
class TulparViewerTestSuite : public TestSuite
{
  public:
    TulparViewerTestSuite()
        : TestSuite("tulpar-viewer", Type::UNIT)
    {
        AddTestCase(new ViewerJsonTestCase, Duration::QUICK);
        AddTestCase(new ViewerLoadTestCase, Duration::QUICK);
        AddTestCase(new ViewerFileTestCase, Duration::QUICK);
        AddTestCase(new ViewerProjectionTestCase, Duration::QUICK);
        AddTestCase(new ViewerSampleTestCase, Duration::QUICK);
        AddTestCase(new ViewerPanelTestCase, Duration::QUICK);
        AddTestCase(new ViewerGroupTestCase, Duration::QUICK);
        AddTestCase(new ViewerReplayChecksTestCase, Duration::QUICK);
        AddTestCase(new ViewerCursorTestCase, Duration::QUICK);
        AddTestCase(new ViewerLayerTestCase, Duration::QUICK);
    }
};

static TulparViewerTestSuite g_tulparViewerTestSuite; ///< registers the suite

} // namespace tulpar
} // namespace ns3
