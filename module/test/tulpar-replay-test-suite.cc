/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "../examples/simdis-i01/replay-coordinates.h"
#include "../examples/simdis-i01/replay-dataset.h"
#include "../examples/simdis-i01/replay-view.h"

#include "ns3/constant-velocity-mobility-model.h"
#include "ns3/nstime.h"
#include "ns3/simulator.h"
#include "ns3/test.h"
#include "ns3/tulpar-exporter.h"
#include "ns3/tulpar-json.h"
#include "ns3/tulpar-replay-log.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace ns3
{
namespace tulpar
{

namespace
{

const std::string RUN_ID(96, 'a');         ///< RunId of the tests
const std::string POLICY(96, 'b');         ///< PolicyId of the tests
constexpr uint64_t REFERENCE_MS = 1805000; ///< end of the reference run

/**
 * @param sequence a sequence number
 * @param event an event
 * @return the event with the number
 */
ReplayEvent
Numbered(uint64_t sequence, ReplayEvent event)
{
    event.sequence = sequence;
    return event;
}

/**
 * @param timeMs logical time
 * @param platform the platform
 * @return a position sample
 */
ReplayEvent
Sample(uint64_t timeMs, const std::string& platform)
{
    return {.timeMs = timeMs,
            .type = "PlatformSample",
            .platformId = platform,
            .payload = R"({"xMm": 1000, "yMm": -2000, "heightMm": 0, "headingMdeg": 0})"};
}

/**
 * @param timeMs logical time
 * @param subject the subject
 * @param state the security state
 * @return the assessment of UAV-4 about the subject
 */
ReplayEvent
Assessment(uint64_t timeMs, const std::string& subject, const std::string& state)
{
    return {.timeMs = timeMs,
            .type = "LocalSecurityAssessment",
            .observerId = "UAV-4",
            .subjectId = subject,
            .policyVersion = POLICY,
            .payload = "{\"state\": " + ToJsonString(state) + "}"};
}

/**
 * @param log a log
 * @return its events
 */
std::vector<JsonValue>
Events(const ReplayLog& log)
{
    std::vector<JsonValue> events;
    std::istringstream lines(log.GetText());
    std::string line;
    std::string error;
    while (std::getline(lines, line))
    {
        JsonValue::Parse(line, events.emplace_back(), error);
    }
    return events;
}

} // namespace

/// Base of the tests, with the replay schema.
class ReplayTestCase : public TestCase
{
  public:
    using TestCase::TestCase;

  protected:
    void DoSetup() override
    {
        std::ifstream file(TULPAR_INPUT_DIR "/schema/replay-event.schema.json", std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(file),
                               std::istreambuf_iterator<char>()};
        std::string error;
        NS_TEST_ASSERT_MSG_EQ(m_schema.Load(text, error), true, error);
    }

    JsonSchema m_schema; ///< the replay schema
};

/// RSD-VIS-04a: position samples at 1 Hz from 0 s to 1805 s for the 19 platforms of the fleet.
class SamplingTestCase : public ReplayTestCase
{
  public:
    SamplingTestCase()
        : ReplayTestCase("RSD-VIS-04a 1806 samples for each of 19 platforms")
    {
    }

  private:
    void DoRun() override
    {
        ReplayLog log(m_schema, RUN_ID, REFERENCE_MS);
        uint64_t sequence = 0;
        ScheduleSamples(REFERENCE_MS, [&] {
            for (int i = 1; i <= 19; ++i)
            {
                log.Record(
                    Numbered(sequence++,
                             Sample(Simulator::Now().GetMilliSeconds(), "P-" + std::to_string(i))));
            }
        });
        Simulator::Run();
        Simulator::Destroy();

        std::map<std::string, int64_t> count;
        bool regular = true;
        for (const JsonValue& event : Events(log))
        {
            int64_t& samples = count[event.At("platform_id").GetString()];
            regular = regular && event.At("sim_time").GetInteger() == samples * 1000;
            ++samples;
        }
        NS_TEST_EXPECT_MSG_EQ(count.size(), 19, "platforms");
        for (const auto& [platform, samples] : count)
        {
            NS_TEST_EXPECT_MSG_EQ(samples, 1806, platform);
        }
        NS_TEST_EXPECT_MSG_EQ(regular, true, "a sample is not on its second");
    }
};

/// RSD-VIS-04b: a state is written when it changes, and an initial state once.
class StateTestCase : public ReplayTestCase
{
  public:
    StateTestCase()
        : ReplayTestCase("RSD-VIS-04b a state is written once at 0 ms and then on every change")
    {
    }

  private:
    void DoRun() override
    {
        ReplayLog log(m_schema, RUN_ID, REFERENCE_MS);
        uint64_t sequence = 0;
        const auto record = [&](const ReplayEvent& event, const std::string& item = "") {
            return log.RecordState(Numbered(sequence++, event), item);
        };
        NS_TEST_EXPECT_MSG_EQ(record(Assessment(0, "UAV-6", "Trusted")), true, "initial");
        NS_TEST_EXPECT_MSG_EQ(record(Assessment(0, "UAV-6", "Trusted")), false, "duplicate");
        NS_TEST_EXPECT_MSG_EQ(record(Assessment(0, "USV-4", "Trusted")), true, "subject");
        NS_TEST_EXPECT_MSG_EQ(record(Assessment(5000, "UAV-6", "Trusted")), false, "same");
        NS_TEST_EXPECT_MSG_EQ(record(Assessment(10000, "UAV-6", "Watch")), true, "change");
        NS_TEST_EXPECT_MSG_EQ(record(Assessment(15000, "UAV-6", "Trusted")), true, "return");

        // Two links have separate states although their identities are equal.
        const auto link = [](const std::string& peer) {
            return ReplayEvent{.timeMs = 15000,
                               .type = "ConnectivityLog",
                               .platformId = "UAV-4",
                               .payload = R"({"view": "Physical", "peerId": )" +
                                          ToJsonString(peer) + R"(, "state": "Open"})"};
        };
        NS_TEST_EXPECT_MSG_EQ(record(link("UAV-1"), "UAV-1"), true, "first link");
        NS_TEST_EXPECT_MSG_EQ(record(link("UAV-2"), "UAV-2"), true, "second link");
        NS_TEST_EXPECT_MSG_EQ(record(link("UAV-1"), "UAV-1"), false, "unchanged link");

        // An input is no state: two equal ones are two events.
        const ReplayEvent input{.timeMs = 15000,
                                .type = "OperatorInput",
                                .payload =
                                    R"({"point": "DP1", "choice": "None", "scripted": true})"};
        log.Record(Numbered(sequence++, input));
        log.Record(Numbered(sequence++, input));

        // The events keep their numbers; those that were not written leave gaps.
        std::string numbers;
        for (const JsonValue& event : Events(log))
        {
            numbers += std::to_string(event.At("sequence").GetInteger()) + " ";
        }
        NS_TEST_EXPECT_MSG_EQ(numbers, "0 2 4 5 6 7 9 10 ", "sequence numbers");
    }
};

/// RSD-VIS-04c and RSD-VIS-02c: a change stands at its own time between the position samples.
class OrderTestCase : public ReplayTestCase
{
  public:
    OrderTestCase()
        : ReplayTestCase("RSD-VIS-04c RSD-VIS-02c a change stands between two position samples")
    {
    }

  private:
    void DoRun() override
    {
        const uint64_t endMs = 497000;
        ReplayLog log(m_schema, RUN_ID, endMs);
        uint64_t next = 0;
        const auto change = [&](const std::string& state) {
            log.RecordState(
                Numbered(next++, Assessment(Simulator::Now().GetMilliSeconds(), "USV-4", state)));
        };
        ScheduleSamples(endMs, [&] {
            log.Record(Numbered(next++, Sample(Simulator::Now().GetMilliSeconds(), "UAV-4")));
        });
        Simulator::Schedule(MilliSeconds(495000), [&] { change("Restricted"); }); // 08:15.000
        Simulator::Schedule(MilliSeconds(495500), [&] { change("Trusted"); });
        Simulator::Run();
        Simulator::Destroy();

        std::string order;
        int64_t sequence = 0;
        for (const JsonValue& event : Events(log))
        {
            NS_TEST_EXPECT_MSG_EQ(event.At("sequence").GetInteger(), sequence++, "sequence");
            const int64_t timeMs = event.At("sim_time").GetInteger();
            if (timeMs >= 495000)
            {
                order +=
                    event.At("event_type").GetString().substr(0, 1) + std::to_string(timeMs) + " ";
            }
        }
        NS_TEST_EXPECT_MSG_EQ(order, "P495000 L495000 L495500 P496000 P497000 ", "order");
    }
};

/// RSD-IFC-06a, RSD-VIS-02d to RSD-VIS-02g: the form of a line, and events that are refused.
class RefusalTestCase : public ReplayTestCase
{
  public:
    RefusalTestCase()
        : ReplayTestCase("RSD-IFC-06a RSD-EVS-13c RSD-VIS-02d RSD-VIS-02e RSD-VIS-02f RSD-VIS-02g "
                         "an invalid event is refused")
    {
    }

  private:
    /**
     * @param log a log
     * @param event an invalid event
     * @return the error, or nothing if the event was written
     */
    static std::string GetError(ReplayLog& log, const ReplayEvent& event)
    {
        try
        {
            log.Record(event);
        }
        catch (const std::invalid_argument& error)
        {
            return error.what();
        }
        return "";
    }

    /**
     * @param corrected sequence number of the corrected event
     * @param previous previous value
     * @return a history correction
     */
    static ReplayEvent Correction(uint64_t corrected, const std::string& previous = "8832")
    {
        return {.timeMs = 2000,
                .type = "HistoryCorrection",
                .observerId = "UAV-4",
                .payload = "{\"correctedSequence\": " + std::to_string(corrected) +
                           R"(, "window": 0, "field": "sum", "previousValue": )" + previous +
                           R"(, "correctedValue": 11776})"};
    }

    void DoRun() override
    {
        ReplayLog log(m_schema, RUN_ID, 3000);
        log.Record(Numbered(1, Sample(2000, "UAV-4")));
        log.Record(Numbered(5, Assessment(2000, "USV-4", "Trusted"))); // other events between them
        const std::string text = log.GetText();
        NS_TEST_EXPECT_MSG_EQ(
            text,
            "{\"schema_version\": 1, \"run_id\": \"" + RUN_ID +
                "\", \"sequence\": 1, \"sim_time\": 2000, \"event_type\": \"PlatformSample\", "
                "\"platform_id\": \"UAV-4\", \"reason_refs\": [], \"payload\": {\"xMm\": 1000, "
                "\"yMm\": -2000, \"heightMm\": 0, \"headingMdeg\": 0}}\n"
                "{\"schema_version\": 1, \"run_id\": \"" +
                RUN_ID +
                "\", \"sequence\": 5, \"sim_time\": 2000, \"event_type\": "
                "\"LocalSecurityAssessment\", \"observer_id\": \"UAV-4\", \"subject_id\": "
                "\"USV-4\", \"policy_version\": \"" +
                POLICY + "\", \"reason_refs\": [], \"payload\": {\"state\": \"Trusted\"}}\n",
            "form of the lines");

        ReplayEvent noPolicy = Assessment(2000, "USV-4", "Trusted");
        noPolicy.policyVersion = "";
        const ReplayEvent open{.timeMs = 2000, .type = "Diagnostic", .payload = "{"};
        const ReplayEvent lines{.timeMs = 2000, .type = "Diagnostic", .payload = "{\n}"};
        const auto referring = [](const std::string& references) {
            ReplayEvent event = Assessment(2000, "USV-4", "Watch");
            event.reasonRefs = references;
            return event;
        };
        const std::vector<std::pair<ReplayEvent, std::string>> invalid{
            {{.timeMs = 2000, .type = "RecordAdmission"}, "/event_type"},
            {Sample(3000, ""), "/platform_id"},
            {noPolicy, "/policy_version"},
            {Correction(5, "[0.5]"), "no integer"},
            {open, "events.jsonl:3: "},
            {lines, "line break"},
            {Assessment(1999, "USV-4", "Watch"), "time 1999 ms"},
            {Assessment(3001, "USV-4", "Watch"), "time 3001 ms"},
            {Sample(2000, "UAV-5"), "after another event"},
            {Correction(7), "not earlier"},         // the event itself
            {Correction(2), "not earlier"},         // not in this file
            {referring("[1]"), "neither a record"}, // a position sample
            {referring("[7]"), "neither a record"}, // the event itself
            {referring("[null]"), "neither a record"},
            {referring(R"(["abc"])"), "/reason_refs/0"},
        };
        for (const auto& [event, reason] : invalid)
        {
            const std::string error = GetError(log, Numbered(7, event));
            NS_TEST_EXPECT_MSG_NE(error.find(reason), std::string::npos, reason + ": " + error);
        }
        for (const uint64_t sequence : {4, 5})
        {
            const std::string error =
                GetError(log, Numbered(sequence, Assessment(2000, "USV-4", "Watch")));
            NS_TEST_EXPECT_MSG_NE(error.find("follows 5"), std::string::npos, error);
        }
        NS_TEST_EXPECT_MSG_EQ(log.GetText(), text, "a refused event changed the log");
        NS_TEST_EXPECT_MSG_EQ(GetError(log, Numbered(7, Correction(5))), "", "correction");
        NS_TEST_EXPECT_MSG_EQ(GetError(log, Numbered(8, referring("[5, \"" + RUN_ID + "\"]"))),
                              "",
                              "references");
    }
};

/// RSD-VIS-03: display coordinates of the viewer.
class CoordinatesTestCase : public TestCase
{
  public:
    CoordinatesTestCase()
        : TestCase("RSD-VIS-03a RSD-VIS-03b RSD-VIS-03c display coordinates of the viewer")
    {
    }

  private:
    void DoRun() override
    {
        using namespace tulpar_viewer;

        // Expected values: exact conversion of the tangent plane through geocentric coordinates.
        struct Example
        {
            int64_t xMm;         ///< to the east
            int64_t yMm;         ///< to the north
            double latitudeDeg;  ///< expected latitude
            double longitudeDeg; ///< expected longitude
            double toleranceDeg; ///< permitted difference
        };

        const GeodeticPosition origin{40.6, 27.6, 0.0}; // display origin of the reference scenario
        for (const Example& example :
             {Example{0, 0, 40.6, 27.6, 1e-12},
              Example{100000, 0, 40.5999999940, 27.6011814498, 1e-8},
              Example{0, 100000, 40.6009005261, 27.6000000000, 1e-8},
              Example{1000000, 1000000, 40.6090046506, 27.6118160839, 1e-5}})
        {
            const GeodeticPosition uav =
                ToGeodetic(origin, example.xMm, example.yMm, 150000, false);
            NS_TEST_EXPECT_MSG_EQ_TOL(uav.latitudeDeg,
                                      example.latitudeDeg,
                                      example.toleranceDeg,
                                      "latitude");
            NS_TEST_EXPECT_MSG_EQ_TOL(uav.longitudeDeg,
                                      example.longitudeDeg,
                                      example.toleranceDeg,
                                      "longitude");
            NS_TEST_EXPECT_MSG_EQ(uav.heightM, 150.0, "height of a UAV");
            NS_TEST_EXPECT_MSG_EQ(ToGeodetic(origin, example.xMm, example.yMm, 2000, true).heightM,
                                  0.0,
                                  "a USV is displayed at the sea surface");
        }

        for (const auto& [mm, text] : std::map<int64_t, std::string>{{380000, "380 m"},
                                                                     {0, "0 m"},
                                                                     {1050, "1.05 m"},
                                                                     {-500, "-0.5 m"},
                                                                     {12345, "12.345 m"}})
        {
            NS_TEST_EXPECT_MSG_EQ(ToMeterText(mm), text, "meters");
        }
    }
};

/// RSD-VIS-02g, RSD-VIS-03a: samples of the executed movement in whole millimeters, with heading.
class PlatformSamplerTestCase : public ReplayTestCase
{
  public:
    PlatformSamplerTestCase()
        : ReplayTestCase("RSD-VIS-02g RSD-VIS-03a RSD-VIS-04a position samples of moving platforms")
    {
    }

  private:
    void DoRun() override
    {
        const auto mobility = CreateObject<ConstantVelocityMobilityModel>();
        mobility->SetPosition(Vector(100.0, 200.0, 150.0));
        PlatformSampler sampler;
        sampler.Add("UAV-1", mobility);
        ReplayLog log(m_schema, RUN_ID, 6000);
        uint64_t sequence = 0;
        ScheduleSamples(6000, [&] { sampler.Record(log, [&] { return sequence++; }); });
        const std::vector<Vector> velocities{Vector(0.0, 25.0, 0.0),
                                             Vector(25.0, 0.0, 0.0),
                                             Vector(0.0, -8.0, 0.0),
                                             Vector(-1.0, 1.0, 0.0),
                                             Vector(0.0, 0.0, 0.0)};
        for (std::size_t i = 0; i < velocities.size(); ++i)
        {
            Simulator::Schedule(MilliSeconds(500 + 1000 * i),
                                [=] { mobility->SetVelocity(velocities[i]); });
        }
        Simulator::Run();
        Simulator::Destroy();

        std::string text;
        for (const JsonValue& event : Events(log))
        {
            const JsonValue& payload = event.At("payload");
            text += event.At("platform_id").GetString() + " " +
                    std::to_string(event.At("sim_time").GetInteger());
            for (const char* name : {"xMm", "yMm", "heightMm", "headingMdeg"})
            {
                text += " " + std::to_string(payload.At(name).GetInteger());
            }
            text += "\n";
        }
        NS_TEST_EXPECT_MSG_EQ(text,
                              "UAV-1 0 100000 200000 150000 0\n"
                              "UAV-1 1000 100000 212500 150000 0\n"
                              "UAV-1 2000 112500 225000 150000 90000\n"
                              "UAV-1 3000 125000 221000 150000 180000\n"
                              "UAV-1 4000 124500 217500 150000 315000\n"
                              "UAV-1 5000 124000 218000 150000 315000\n"
                              "UAV-1 6000 124000 218000 150000 315000\n",
                              "samples");
    }
};

/// RSD-VIS-01a, RSD-VIS-01c: files of the replay dataset.
class DatasetTestCase : public ReplayTestCase
{
  public:
    DatasetTestCase()
        : ReplayTestCase("RSD-VIS-01a RSD-VIS-01c a dataset has its files and the manifest last")
    {
    }

  private:
    /**
     * @param path a file
     * @return its bytes
     */
    static std::string Read(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    /**
     * @param directory a directory
     * @return the names of its files; empty if it does not exist
     */
    static std::set<std::string> Names(const std::filesystem::path& directory)
    {
        std::set<std::string> names;
        if (std::filesystem::exists(directory))
        {
            for (const auto& entry : std::filesystem::directory_iterator(directory))
            {
                names.insert(entry.path().filename().string());
            }
        }
        return names;
    }

    /**
     * @param directory the output directory
     * @param dataset the files
     * @param manifest the manifest
     * @return the error of the export, or "" if it succeeds
     */
    std::string Export(const std::filesystem::path& directory,
                       const ReplayDataset& dataset,
                       const std::string& manifest = "{}") const
    {
        try
        {
            ExportDataset(directory, m_scenarioSchema, dataset, manifest);
            return "";
        }
        catch (const std::runtime_error& error)
        {
            return error.what();
        }
    }

    void DoRun() override
    {
        const std::filesystem::path inputs(TULPAR_INPUT_DIR);
        std::string error;
        NS_TEST_ASSERT_MSG_EQ(
            m_scenarioSchema.Load(Read(inputs / "schema/scenario.schema.json"), error),
            true,
            error);
        ReplayLog log(m_schema, RUN_ID, 1000);
        log.Record(Sample(0, "UAV-1"));
        const ReplayDataset valid{Read(inputs / "reference/scenario.json"), log.GetText(), "{}"};
        const std::filesystem::path root = CreateTempDirFilename("");

        NS_TEST_ASSERT_MSG_EQ(Export(root / "valid", valid, "{\"schemaVersion\": 1}"), "", "valid");
        // The evaluator, which runs after M-SIM, adds test_results.json.
        const std::set<std::string> files{"events.jsonl",
                                          "manifest.json",
                                          "metrics.json",
                                          "scenario.json"};
        NS_TEST_EXPECT_MSG_EQ((Names(root / "valid") == files), true, "files of the dataset");
        NS_TEST_EXPECT_MSG_EQ(Read(root / "valid/scenario.json"), valid.scenario, "scenario");
        NS_TEST_EXPECT_MSG_EQ(Read(root / "valid/events.jsonl"), valid.events, "events");
        NS_TEST_EXPECT_MSG_EQ(Read(root / "valid/metrics.json"), valid.metrics, "metrics");
        NS_TEST_EXPECT_MSG_EQ(Read(root / "valid/manifest.json"),
                              "{\"schemaVersion\": 1}",
                              "manifest");
        NS_TEST_EXPECT_MSG_NE(Export(root / "valid", valid), "", "a dataset is not overwritten");

        ReplayDataset oracle = valid;
        oracle.scenario.insert(oracle.scenario.find('{') + 1, "\"oracle\": {},");
        NS_TEST_EXPECT_MSG_NE(Export(root / "oracle", oracle).find("/oracle"),
                              std::string::npos,
                              "a field of the oracle is refused");
        ReplayDataset metrics = valid;
        metrics.metrics = "{";
        NS_TEST_EXPECT_MSG_NE(Export(root / "metrics", metrics), "", "incomplete metrics");
        NS_TEST_EXPECT_MSG_NE(Export(root / "manifest", valid, ""), "", "empty manifest");
        for (const char* name : {"oracle", "metrics", "manifest"})
        {
            NS_TEST_EXPECT_MSG_EQ(Names(root / name).size(), 0, name);
        }

        // An event file that cannot be written interrupts the export.
        std::filesystem::create_directories(root);
        std::ofstream(root / "file") << "x";
        NS_TEST_EXPECT_MSG_EQ(ExportThrows(root / "file", valid), true, "no directory");
        NS_TEST_EXPECT_MSG_EQ(Read(root / "file"), "x", "the other file is unchanged");
    }

    /**
     * @param directory the output directory
     * @param dataset the files
     * @return true if the export ends with any exception
     */
    bool ExportThrows(const std::filesystem::path& directory, const ReplayDataset& dataset) const
    {
        try
        {
            ExportDataset(directory, m_scenarioSchema, dataset, "{}");
            return false;
        }
        catch (const std::exception&)
        {
            return true;
        }
    }

    JsonSchema m_scenarioSchema; ///< schema of scenario.json
};

/// I-06: what the viewer shows at a time is what the run recorded up to that time.
class ExecutedReplayTestCase : public ReplayTestCase
{
  public:
    ExecutedReplayTestCase()
        : ReplayTestCase("I-06 RSD-VIS-04c RSD-VIS-06a the viewer shows the recorded time, "
                         "identity and state of an executed run")
    {
    }

  private:
    static constexpr uint64_t END_MS = 10000; ///< end of the run

    /// An event of the run and the text that the viewer must show for its payload.
    struct Recorded
    {
        ReplayEvent event; ///< the event
        std::string shown; ///< its fields
    };

    /**
     * @param path a file below module/sim/inputs
     * @return its bytes
     */
    static std::string ReadInput(const std::string& path)
    {
        std::ifstream file(std::string(TULPAR_INPUT_DIR) + "/" + path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    /// @return the events of the run besides the position samples, in the order of their times
    static std::vector<Recorded> MakeEvents()
    {
        const auto assess =
            [](uint64_t timeMs, const std::string& observer, const std::string& state) {
                return Recorded{{.timeMs = timeMs,
                                 .type = "LocalSecurityAssessment",
                                 .observerId = observer,
                                 .subjectId = "UAV-11",
                                 .policyVersion = POLICY,
                                 .payload = R"({"state": ")" + state + R"("})"},
                                "state: " + state};
            };
        return {assess(0, "UAV-4", "Trusted"),
                assess(0, "UAV-12", "Trusted"),
                assess(5000, "UAV-12", "Quarantined"),
                {{.timeMs = 5400,
                  .type = "MissionOutcome",
                  .platformId = "USV-7",
                  .observerId = "USV-7",
                  .payload = R"({"taskId": "T.USV-7.1", "state": "Aborted", )"
                             R"("previousState": "Active", "reason": "Aborted"})"},
                 "taskId: T.USV-7.1, state: Aborted, previousState: Active, reason: Aborted"},
                {{.timeMs = 5400,
                  .type = "SafetyDecision",
                  .platformId = "USV-7",
                  .observerId = "USV-7",
                  .policyVersion = POLICY,
                  .payload = R"({"requestId": "Return.USV-7", "result": "Refused", )"
                             R"("reason": "RestrictedZone"})"},
                 "requestId: Return.USV-7, result: Refused, reason: RestrictedZone"},
                assess(8001, "UAV-4", "Watch")};
    }

    /**
     * Run two moving platforms and record the events.
     * @param recorded the events; each gets its sequence number
     * @param positions position of each platform in mm at every whole second, as the viewer
     * must show it
     * @return events.jsonl
     */
    std::string Run(std::vector<Recorded>& recorded,
                    std::map<std::string, std::vector<std::string>>& positions) const
    {
        ReplayLog log(m_schema, RUN_ID, END_MS);
        PlatformSampler sampler;
        std::map<std::string, Ptr<ConstantVelocityMobilityModel>> platforms;
        for (const auto& [id, start, velocity] :
             std::vector<std::tuple<std::string, Vector, Vector>>{
                 {"UAV-4", Vector(60.0, 900.0, 150.0), Vector(0.0, 25.0, 0.0)},
                 {"USV-7", Vector(500.0, 50.0, 0.0), Vector(8.0, 0.0, 0.0)}})
        {
            platforms[id] = CreateObject<ConstantVelocityMobilityModel>();
            platforms[id]->SetPosition(start);
            platforms[id]->SetVelocity(velocity);
            sampler.Add(id, platforms[id]);
        }
        // Events outside the replay catalog use every second number of eventlog.jsonl.
        uint64_t sequence = 0;
        const auto next = [&sequence] { return sequence += 2; };
        ScheduleSamples(END_MS, [&] {
            sampler.Record(log, next);
            for (const auto& [id, mobility] : platforms)
            {
                const Vector p = mobility->GetPosition();
                positions[id].push_back("xMm: " + std::to_string(std::llround(p.x * 1000)) +
                                        ", yMm: " + std::to_string(std::llround(p.y * 1000)));
            }
        });
        for (Recorded& entry : recorded)
        {
            Simulator::Schedule(MilliSeconds(entry.event.timeMs), [&log, &entry, next] {
                entry.event.sequence = next();
                log.Record(entry.event);
            });
        }
        // The platforms stop between two samples.
        Simulator::Schedule(MilliSeconds(4300), [&platforms] {
            for (const auto& [id, mobility] : platforms)
            {
                mobility->SetVelocity(Vector(0.0, 0.0, 0.0));
            }
        });
        Simulator::Run();
        Simulator::Destroy();
        return log.GetText();
    }

    void DoRun() override
    {
        std::vector<Recorded> recorded = MakeEvents();
        std::map<std::string, std::vector<std::string>> positions;
        const std::string events = Run(recorded, positions);
        JsonSchema scenarioSchema;
        std::string error;
        NS_TEST_ASSERT_MSG_EQ(scenarioSchema.Load(ReadInput("schema/scenario.schema.json"), error),
                              true,
                              error);
        const std::filesystem::path root = CreateTempDirFilename("executed");
        ExportDataset(root,
                      scenarioSchema,
                      {ReadInput("reference/scenario.json"), events, "{}"},
                      "{\"schemaVersion\": 1, \"runId\": \"" + RUN_ID +
                          "\", \"lifeCycleResult\": \"Completed\", \"timeBoundsMs\": {\"start\": "
                          "0, \"end\": " +
                          std::to_string(END_MS) +
                          "}, \"coordinates\": {\"x\": \"East\", \"y\": \"North\", \"unit\": "
                          "\"m\"}, \"display\": {\"datum\": \"WGS 84\", \"originLatitudeDeg\": "
                          "40.6, \"originLongitudeDeg\": 27.6}}");

        const auto dataset = tulpar_viewer::LoadDataset(root);
        const tulpar_viewer::ReplayView view(dataset);
        NS_TEST_EXPECT_MSG_EQ(dataset.runId, RUN_ID, "identity of the run");
        NS_TEST_EXPECT_MSG_EQ(dataset.endMs, END_MS, "end of the run");
        for (uint64_t timeMs = 0; timeMs <= END_MS; timeMs += 100)
        {
            CheckTime(view, timeMs, recorded, positions);
        }
        // One millisecond decides whether a change is shown.
        CheckTime(view, 4999, recorded, positions);
        CheckTime(view, 8001, recorded, positions);
    }

    /**
     * Compare what the viewer shows at a time with the run.
     * @param view the view of the exported dataset
     * @param timeMs the time
     * @param recorded the events of the run
     * @param positions positions of the run
     */
    void CheckTime(const tulpar_viewer::ReplayView& view,
                   uint64_t timeMs,
                   const std::vector<Recorded>& recorded,
                   const std::map<std::string, std::vector<std::string>>& positions)
    {
        const std::string at = " at " + std::to_string(timeMs) + " ms";
        for (const auto& [id, track] : positions)
        {
            const auto* sample = view.FindSample(id, timeMs);
            NS_TEST_ASSERT_MSG_NE(sample, nullptr, id << at);
            NS_TEST_EXPECT_MSG_EQ(sample->platformId, id, "identity" << at);
            NS_TEST_EXPECT_MSG_EQ(sample->timeMs, timeMs / 1000 * 1000, id << at);
            NS_TEST_EXPECT_MSG_EQ(
                tulpar_viewer::ToFieldText(sample->payload).find(track[timeMs / 1000]),
                0,
                "position of " << id << at);
        }

        std::map<std::string, std::string> states; // last state of UAV-11 for each observer
        std::vector<const Recorded*> past;
        for (const Recorded& entry : recorded)
        {
            if (entry.event.timeMs <= timeMs)
            {
                past.push_back(&entry);
                if (!entry.event.subjectId.empty())
                {
                    states[entry.event.observerId] = entry.shown;
                }
            }
        }
        for (const auto& [observer, state] : states)
        {
            for (const auto& row : view.GetSecurityRows({timeMs, observer}))
            {
                if (row.subjectId == "UAV-11")
                {
                    NS_TEST_EXPECT_MSG_EQ(tulpar_viewer::ToStatusText(row),
                                          state,
                                          "UAV-11 in the view of " << observer << at);
                }
            }
        }

        const auto rows = view.GetEventRows({timeMs, "UAV-4"});
        NS_TEST_ASSERT_MSG_EQ(rows.size(), past.size(), "number of events" << at);
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& shown = *rows[i].event;
            const ReplayEvent& event = past[i]->event;
            NS_TEST_EXPECT_MSG_EQ(shown.sequence, event.sequence, "sequence number" << at);
            NS_TEST_EXPECT_MSG_EQ(shown.timeMs, event.timeMs, "time of an event" << at);
            NS_TEST_EXPECT_MSG_EQ(shown.type, event.type, "type of an event" << at);
            NS_TEST_EXPECT_MSG_EQ(shown.platformId, event.platformId, "platform" << at);
            NS_TEST_EXPECT_MSG_EQ(shown.observerId, event.observerId, "observer" << at);
            NS_TEST_EXPECT_MSG_EQ(shown.subjectId, event.subjectId, "subject" << at);
            NS_TEST_EXPECT_MSG_EQ(tulpar_viewer::ToFieldText(shown.payload),
                                  past[i]->shown,
                                  "fields of an event" << at);
        }
    }
};

/**
 * Test suite of the replay log of M-SIM and of the viewer code that needs no SIMDIS SDK.
 */
class TulparReplayTestSuite : public TestSuite
{
  public:
    TulparReplayTestSuite()
        : TestSuite("tulpar-replay", Type::UNIT)
    {
        AddTestCase(new SamplingTestCase, Duration::QUICK);
        AddTestCase(new StateTestCase, Duration::QUICK);
        AddTestCase(new OrderTestCase, Duration::QUICK);
        AddTestCase(new RefusalTestCase, Duration::QUICK);
        AddTestCase(new CoordinatesTestCase, Duration::QUICK);
        AddTestCase(new PlatformSamplerTestCase, Duration::QUICK);
        AddTestCase(new DatasetTestCase, Duration::QUICK);
        AddTestCase(new ExecutedReplayTestCase, Duration::QUICK);
    }
};

static TulparReplayTestSuite g_tulparReplayTestSuite; ///< registers the suite

} // namespace tulpar
} // namespace ns3
