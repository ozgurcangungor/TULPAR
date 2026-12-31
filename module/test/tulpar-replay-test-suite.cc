/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "../examples/simdis-i01/replay-coordinates.h"

#include "ns3/nstime.h"
#include "ns3/simulator.h"
#include "ns3/test.h"
#include "ns3/tulpar-json.h"
#include "ns3/tulpar-replay-log.h"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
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
        ScheduleSamples(REFERENCE_MS, [&log] {
            for (int i = 1; i <= 19; ++i)
            {
                log.Record(Sample(Simulator::Now().GetMilliSeconds(), "P-" + std::to_string(i)));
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
        NS_TEST_EXPECT_MSG_EQ(log.RecordState(Assessment(0, "UAV-6", "Normal")), 1, "initial");
        NS_TEST_EXPECT_MSG_EQ(log.RecordState(Assessment(0, "UAV-6", "Normal")), 0, "duplicate");
        NS_TEST_EXPECT_MSG_EQ(log.RecordState(Assessment(0, "USV-4", "Normal")), 2, "subject");
        NS_TEST_EXPECT_MSG_EQ(log.RecordState(Assessment(5000, "UAV-6", "Normal")), 0, "same");
        NS_TEST_EXPECT_MSG_EQ(log.RecordState(Assessment(10000, "UAV-6", "Limited")), 3, "change");
        NS_TEST_EXPECT_MSG_EQ(log.RecordState(Assessment(15000, "UAV-6", "Normal")), 4, "return");

        // Two claims have separate states although their identities are equal.
        ReplayEvent claim{.timeMs = 15000,
                          .type = "ObservationEvaluation",
                          .observerId = "UAV-4",
                          .policyVersion = POLICY};
        NS_TEST_EXPECT_MSG_EQ(log.RecordState(claim, "K1"), 5, "first claim");
        NS_TEST_EXPECT_MSG_EQ(log.RecordState(claim, "K2"), 6, "second claim");
        NS_TEST_EXPECT_MSG_EQ(log.RecordState(claim, "K1"), 0, "unchanged claim");

        // An input is no state: two equal ones are two events.
        const ReplayEvent input{.timeMs = 15000, .type = "OperatorInput"};
        NS_TEST_EXPECT_MSG_EQ(log.Record(input), 7, "first input");
        NS_TEST_EXPECT_MSG_EQ(log.Record(input), 8, "second input");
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
        const auto change = [&log](const std::string& state) {
            log.RecordState(Assessment(Simulator::Now().GetMilliSeconds(), "USV-4", state));
        };
        ScheduleSamples(endMs, [&log] {
            log.Record(Sample(Simulator::Now().GetMilliSeconds(), "UAV-4"));
        });
        Simulator::Schedule(MilliSeconds(495000), [&] { change("Restricted"); }); // 08:15.000
        Simulator::Schedule(MilliSeconds(495500), [&] { change("Normal"); });
        Simulator::Run();
        Simulator::Destroy();

        std::string order;
        int64_t sequence = 0;
        for (const JsonValue& event : Events(log))
        {
            NS_TEST_EXPECT_MSG_EQ(event.At("sequence").GetInteger(), ++sequence, "sequence");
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
     * @return a history correction
     */
    static ReplayEvent Correction(uint64_t corrected)
    {
        return {.timeMs = 2000,
                .type = "HistoryCorrection",
                .observerId = "UAV-4",
                .payload = "{\"correctedSequence\": " + std::to_string(corrected) +
                           R"(, "window": 0, "previousValue": 8832, "correctedValue": 11776})"};
    }

    void DoRun() override
    {
        ReplayLog log(m_schema, RUN_ID, 3000);
        log.Record(Sample(2000, "UAV-4"));
        log.Record(Assessment(2000, "USV-4", "Normal"));
        const std::string text = log.GetText();
        NS_TEST_EXPECT_MSG_EQ(
            text,
            "{\"schema_version\": 1, \"run_id\": \"" + RUN_ID +
                "\", \"sequence\": 1, \"sim_time\": 2000, \"event_type\": \"PlatformSample\", "
                "\"platform_id\": \"UAV-4\", \"reason_refs\": [], \"payload\": {\"xMm\": 1000, "
                "\"yMm\": -2000, \"heightMm\": 0, \"headingMdeg\": 0}}\n"
                "{\"schema_version\": 1, \"run_id\": \"" +
                RUN_ID +
                "\", \"sequence\": 2, \"sim_time\": 2000, \"event_type\": "
                "\"LocalSecurityAssessment\", \"observer_id\": \"UAV-4\", \"subject_id\": "
                "\"USV-4\", \"policy_version\": \"" +
                POLICY + "\", \"reason_refs\": [], \"payload\": {\"state\": \"Normal\"}}\n",
            "form of the lines");

        ReplayEvent noPolicy = Assessment(2000, "USV-4", "Normal");
        noPolicy.policyVersion = "";
        const ReplayEvent real{.timeMs = 2000, .type = "Diagnostic", .payload = R"({"a": [0.5]})"};
        const ReplayEvent open{.timeMs = 2000, .type = "Diagnostic", .payload = "{"};
        const ReplayEvent lines{.timeMs = 2000, .type = "Diagnostic", .payload = "{\n}"};
        const auto referring = [](const std::string& references) {
            ReplayEvent event = Assessment(2000, "USV-4", "Limited");
            event.reasonRefs = references;
            return event;
        };
        const std::vector<std::pair<ReplayEvent, std::string>> invalid{
            {{.timeMs = 2000, .type = "RecordAdmission"}, "/event_type"},
            {Sample(3000, ""), "/platform_id"},
            {noPolicy, "/policy_version"},
            {real, "no integer"},
            {open, "events.jsonl:3: "},
            {lines, "line break"},
            {Assessment(1999, "USV-4", "Limited"), "time 1999 ms"},
            {Assessment(3001, "USV-4", "Limited"), "time 3001 ms"},
            {Sample(2000, "UAV-5"), "after another event"},
            {Correction(3), "not earlier"},
            {referring("[1]"), "neither a record"}, // a position sample
            {referring("[3]"), "neither a record"}, // the event itself
            {referring("[null]"), "neither a record"},
            {referring(R"(["abc"])"), "/reason_refs/0"},
        };
        for (const auto& [event, reason] : invalid)
        {
            const std::string error = GetError(log, event);
            NS_TEST_EXPECT_MSG_NE(error.find(reason), std::string::npos, reason + ": " + error);
        }
        NS_TEST_EXPECT_MSG_EQ(log.GetText(), text, "a refused event changed the log");
        NS_TEST_EXPECT_MSG_EQ(log.Record(Correction(2)), 3, "sequence after the refusals");
        NS_TEST_EXPECT_MSG_EQ(log.Record(referring("[2, \"" + RUN_ID + "\"]")), 4, "references");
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
    }
};

static TulparReplayTestSuite g_tulparReplayTestSuite; ///< registers the suite

} // namespace tulpar
} // namespace ns3
