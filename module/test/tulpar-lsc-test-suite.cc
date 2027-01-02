/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-lsc.h"

#include "ns3/nstime.h"
#include "ns3/simulator.h"
#include "ns3/test.h"
#include "ns3/tulpar-json-schema.h"
#include "ns3/tulpar-json.h"
#include "ns3/tulpar-scenario-input.h"

#include <cmath>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Event sink that keeps the text form of the events.
class LineSink : public EventSink
{
  public:
    void Record(const Event& event) override
    {
        std::string line = event.type;
        for (const auto& [key, value] : event.fields)
        {
            line += " " + key + "=" + value;
        }
        lines.push_back(line);
    }

    std::vector<std::string> lines; ///< type and fields of the events, in order
};

/**
 * Map with the area and the land of RSD Section 1.4 and one zone.
 * @param avoidsLand true for a USV
 * @param zone the zone, active in [1000, 2000) ms
 * @return the map
 */
SafetyMap
MakeMap(bool avoidsLand, SafetyRegion zone = {700, 800, 700, 800})
{
    return {avoidsLand, {0, 1000, 0, 1000}, {400, 600, 400, 600}, {{zone, 1000, 2000}}};
}

/**
 * Request of the platform P for a segment.
 * @param start start position
 * @param end end position
 * @param startMs start time in ms
 * @param endMs end time in ms
 * @return the request
 */
ExecutionRequest
MakeRequest(LocalPosition start, LocalPosition end, uint64_t startMs = 0, uint64_t endMs = 500)
{
    return {"R-1", "P", start, end, startMs, endMs};
}

/**
 * Decide one request.
 * @param map the map of the module
 * @param request the request
 * @return the reason of the refusal, or "Accepted"
 */
std::string
Decide(const SafetyMap& map, const ExecutionRequest& request)
{
    LineSink sink;
    const LscModule lsc({0, "P"}, sink, map);
    const auto decision = lsc.Decide(request);
    return decision.IsAccepted() ? "Accepted" : ToString(*decision.refusal);
}

} // namespace

/**
 * @ingroup tulpar-tests
 * Missing, non-finite and inconsistent values.
 */
class MalformedRequestTestCase : public TestCase
{
  public:
    MalformedRequestTestCase()
        : TestCase("RSD-LSC-01a RSD-LSC-01d a request without one of its values is Malformed")
    {
    }

  private:
    void DoRun() override
    {
        // A time before the start of the run cannot be expressed (RSD-EVS-01a).
        static_assert(std::is_same_v<decltype(ExecutionRequest::startMs), std::optional<uint64_t>>);
        static_assert(std::is_same_v<decltype(ExecutionRequest::endMs), std::optional<uint64_t>>);
        static_assert(std::is_same_v<decltype(SafetyDecision::timeMs), const uint64_t>);
        const auto valid = MakeRequest({100, 100}, {100, 200});
        NS_TEST_ASSERT_MSG_EQ(Decide(MakeMap(true), valid), "Accepted", "valid request");

        const double nan = std::numeric_limits<double>::quiet_NaN();
        const double inf = std::numeric_limits<double>::infinity();
        const std::vector<std::pair<std::string, std::function<void(ExecutionRequest&)>>> defects{
            {"no requestId", [](auto& r) { r.requestId.clear(); }},
            {"no platform", [](auto& r) { r.platformId.clear(); }},
            {"another platform", [](auto& r) { r.platformId = "Q"; }},
            {"no start position", [](auto& r) { r.start = {}; }},
            {"no end position", [](auto& r) { r.end = {}; }},
            {"no start time", [](auto& r) { r.startMs.reset(); }},
            {"no end time", [](auto& r) { r.endMs.reset(); }},
            {"start x not a number", [nan](auto& r) { r.start.xM = nan; }},
            {"start y infinite", [inf](auto& r) { r.start.yM = inf; }},
            {"end x infinite", [inf](auto& r) { r.end.xM = -inf; }},
            {"end y not a number", [nan](auto& r) { r.end.yM = nan; }},
            {"end before start", [](auto& r) { r.endMs = *r.startMs - 1; }},
        };
        for (const auto& [name, change] : defects)
        {
            auto request = valid;
            request.startMs = 100;
            change(request);
            NS_TEST_EXPECT_MSG_EQ(Decide(MakeMap(true), request), "Malformed", name);
        }
    }
};

/**
 * @ingroup tulpar-tests
 * Limits of the area.
 */
class AreaTestCase : public TestCase
{
  public:
    AreaTestCase()
        : TestCase("RSD-LSC-02a the boundary of the area belongs to it")
    {
    }

  private:
    void DoRun() override
    {
        const auto map = MakeMap(false);
        const std::vector<std::pair<LocalPosition, std::string>> ends{
            {{1000, 500}, "Accepted"},
            {{0, 500}, "Accepted"},
            {{500, 0}, "Accepted"},
            {{500, 1000}, "Accepted"},
            {{1000, 1000}, "Accepted"},
            {{1000.001, 500}, "OutsideArea"},
            {{-0.001, 500}, "OutsideArea"},
            {{500, -0.001}, "OutsideArea"},
            {{500, 1000.001}, "OutsideArea"},
        };
        for (const auto& [end, expected] : ends)
        {
            NS_TEST_EXPECT_MSG_EQ(Decide(map, MakeRequest({500, 500}, end)), expected, "end");
            NS_TEST_EXPECT_MSG_EQ(Decide(map, MakeRequest(end, {500, 500})), expected, "start");
        }
        NS_TEST_EXPECT_MSG_EQ(Decide(SafetyMap{}, MakeRequest({500, 500}, {500, 600})),
                              "OutsideArea",
                              "a map that is not configured refuses every movement");
    }
};

/**
 * @ingroup tulpar-tests
 * Segments near the land square.
 */
class LandTestCase : public TestCase
{
  public:
    LandTestCase()
        : TestCase("RSD-LSC-01b RSD-LSC-02b a USV segment that touches the land is refused")
    {
    }

  private:
    void DoRun() override
    {
        struct Segment
        {
            std::string name;
            LocalPosition start;
            LocalPosition end;
            std::string expected;
        };

        const std::vector<Segment> segments{
            {"the middle crosses the land", {300, 500}, {700, 500}, "OnLand"},
            {"a diagonal crosses the land", {350, 350}, {650, 650}, "OnLand"},
            {"touches a corner", {350, 450}, {450, 350}, "OnLand"},
            {"passes a corner", {350, 449}, {449, 350}, "Accepted"},
            {"runs along an edge", {400, 300}, {400, 700}, "OnLand"},
            {"runs beside an edge", {399.999, 300}, {399.999, 700}, "Accepted"},
            {"ends on an edge", {500, 300}, {500, 400}, "OnLand"},
            {"ends before an edge", {500, 300}, {500, 399.999}, "Accepted"},
            {"lies on the land", {450, 450}, {550, 550}, "OnLand"},
            {"does not leave its position at sea", {300, 300}, {300, 300}, "Accepted"},
        };
        for (const auto& s : segments)
        {
            NS_TEST_EXPECT_MSG_EQ(Decide(MakeMap(true), MakeRequest(s.start, s.end)),
                                  s.expected,
                                  "USV " + s.name);
            NS_TEST_EXPECT_MSG_EQ(Decide(MakeMap(true), MakeRequest(s.end, s.start)),
                                  s.expected,
                                  "USV reversed " + s.name);
            NS_TEST_EXPECT_MSG_EQ(Decide(MakeMap(false), MakeRequest(s.start, s.end)),
                                  "Accepted",
                                  "UAV " + s.name);
        }
    }
};

/**
 * @ingroup tulpar-tests
 * One reason per refusal, in the order of the RSD.
 */
class ReasonOrderTestCase : public TestCase
{
  public:
    ReasonOrderTestCase()
        : TestCase("RSD-LSC-01c a refusal has the first reason that applies")
    {
    }

  private:
    void DoRun() override
    {
        // The zone overlaps the land, so that one segment can meet both.
        const auto map = MakeMap(true, {550, 800, 550, 800});
        const LocalPosition sea{700, 300};
        const LocalPosition zone{700, 700};
        const LocalPosition both{580, 580};
        const LocalPosition outside{1100, 700};

        NS_TEST_EXPECT_MSG_EQ(Decide(map, MakeRequest(sea, {800, 300}, 1500, 1400)),
                              "Malformed",
                              "only Malformed");
        NS_TEST_EXPECT_MSG_EQ(Decide(map, MakeRequest(sea, {1100, 300}, 1500, 1600)),
                              "OutsideArea",
                              "only OutsideArea");
        NS_TEST_EXPECT_MSG_EQ(Decide(map, MakeRequest(sea, {500, 450}, 0, 500)),
                              "OnLand",
                              "only OnLand");
        NS_TEST_EXPECT_MSG_EQ(Decide(map, MakeRequest(sea, zone, 1500, 1600)),
                              "RestrictedZone",
                              "only RestrictedZone");

        NS_TEST_EXPECT_MSG_EQ(Decide(map, MakeRequest(both, outside, 1500, 1400)),
                              "Malformed",
                              "all four");
        NS_TEST_EXPECT_MSG_EQ(Decide(map, MakeRequest(zone, outside, 1500, 1600)),
                              "OutsideArea",
                              "outside the area and in an active zone");
        NS_TEST_EXPECT_MSG_EQ(Decide(map, MakeRequest(both, zone, 1500, 1600)),
                              "OnLand",
                              "on land and in an active zone");
    }
};

/**
 * @ingroup tulpar-tests
 * Movement interval and active interval.
 */
class ZoneTimeTestCase : public TestCase
{
  public:
    ZoneTimeTestCase()
        : TestCase("RSD-LSC-01b RSD-LSC-02c a zone refuses a segment only while it is active")
    {
    }

  private:
    void DoRun() override
    {
        const std::vector<std::tuple<uint64_t, uint64_t, std::string>> intervals{
            {0, 999, "Accepted"},
            {0, 1000, "RestrictedZone"},
            {500, 2500, "RestrictedZone"},
            {1000, 1000, "RestrictedZone"},
            {1999, 2500, "RestrictedZone"},
            {2000, 2500, "Accepted"},
        };
        for (const auto& [startMs, endMs, expected] : intervals)
        {
            // Both end points are outside the zone; the middle of the segment crosses it.
            const auto request = MakeRequest({650, 750}, {850, 750}, startMs, endMs);
            const auto name = std::to_string(startMs) + " to " + std::to_string(endMs);
            NS_TEST_EXPECT_MSG_EQ(Decide(MakeMap(true), request), expected, "USV " + name);
            NS_TEST_EXPECT_MSG_EQ(Decide(MakeMap(false), request), expected, "UAV " + name);
        }
        NS_TEST_EXPECT_MSG_EQ(
            Decide(MakeMap(true), MakeRequest({650, 850}, {850, 850}, 1500, 1600)),
            "Accepted",
            "a segment beside the active zone");
    }
};

/**
 * @ingroup tulpar-tests
 * Return of USV-7 with the area, the land and the zone of the reference scenario (RSD Section
 * 3.11.6).
 */
class ReferenceReturnTestCase : public TestCase
{
  public:
    ReferenceReturnTestCase()
        : TestCase("RSD-LSC-02c RSD-LSC-02d RSD-LSC-03d RSD-LSC-04a the Return of USV-7 is refused "
                   "11 times and accepted at 28:00")
    {
    }

  private:
    /**
     * Read a file of the reference inputs.
     * @param name path below module/sim/inputs
     * @return its text
     */
    static std::string ReadInput(const std::string& name)
    {
        std::ifstream file(std::string(TULPAR_INPUT_DIR) + "/" + name, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    /**
     * Convert a region of the scenario.
     * @param region the region
     * @return the same region for M-LSC
     */
    static SafetyRegion ToRegion(const JsonValue& region)
    {
        return {region.At("xMinM").GetNumber(),
                region.At("xMaxM").GetNumber(),
                region.At("yMinM").GetNumber(),
                region.At("yMaxM").GetNumber()};
    }

    void DoRun() override
    {
        static_assert(!std::is_copy_assignable_v<SafetyDecision>, "a decision is immutable");

        JsonSchema schema;
        std::string error;
        NS_TEST_ASSERT_MSG_EQ(schema.Load(ReadInput("schema/scenario.schema.json"), error),
                              true,
                              error);
        const auto input =
            ReadScenario(schema, ReadInput("reference/scenario.json"), "scenario.json");
        NS_TEST_ASSERT_MSG_EQ(input.problems.size(), 0, "the reference scenario is valid");

        SafetyMap map{true,
                      ToRegion(input.scenario.At("areaM")),
                      ToRegion(input.scenario.At("landM")),
                      {}};
        for (const auto& zone : input.scenario.At("zones").GetElements())
        {
            map.zones.push_back({ToRegion(zone.At("regionM")),
                                 static_cast<uint64_t>(zone.At("activeFromMs").GetInteger()),
                                 static_cast<uint64_t>(zone.At("activeToMs").GetInteger())});
        }

        LineSink sink;
        const LscModule lsc({18, "USV-7"}, sink, map);
        const LocalPosition from{850, 350};
        const LocalPosition to{500, 50};
        const double travelMs = std::hypot(to.xM - from.xM, to.yM - from.yM) / 8 * 1000;
        std::vector<uint64_t> decided;
        uint64_t arrivalMs = 0;
        // The request is repeated at every 5 s step from 27:05 until it is accepted (RSD-MSN-05c).
        std::function<void()> step = [&] {
            const auto nowMs = static_cast<uint64_t>(Simulator::Now().GetMilliSeconds());
            const ExecutionRequest request{"RETURN-USV-7-" + std::to_string(nowMs),
                                           "USV-7",
                                           from,
                                           to,
                                           nowMs,
                                           static_cast<uint64_t>(std::ceil(nowMs + travelMs))};
            const auto decision = lsc.Decide(request);
            decided.push_back(decision.timeMs);
            if (decision.IsAccepted())
            {
                arrivalMs = *request.endMs;
            }
            else
            {
                Simulator::Schedule(Seconds(5), step);
            }
        };
        Simulator::Schedule(Seconds(27 * 60 + 5), step);
        Simulator::Stop(Seconds(30 * 60));
        Simulator::Run();
        Simulator::Destroy();

        NS_TEST_ASSERT_MSG_EQ(decided.size(), 12, "11 refusals and one acceptance");
        NS_TEST_ASSERT_MSG_EQ(sink.lines.size(), 12, "one record for each decision");
        for (std::size_t i = 0; i < decided.size(); ++i)
        {
            const uint64_t timeMs = 1625000 + 5000 * i;
            NS_TEST_EXPECT_MSG_EQ(decided[i], timeMs, "time of decision " + std::to_string(i));
            NS_TEST_EXPECT_MSG_EQ(sink.lines[i],
                                  "SAFETY_DECISION request=RETURN-USV-7-" + std::to_string(timeMs) +
                                      (i < 11 ? " result=Refused reason=RestrictedZone"
                                              : " result=Accepted reason=None"),
                                  "record of decision " + std::to_string(i));
        }
        NS_TEST_EXPECT_MSG_EQ(decided.back(), 1680000, "accepted at 28:00");
        NS_TEST_EXPECT_MSG_EQ(arrivalMs, 1737623, "arrival at 28:57.623");
    }
};

/**
 * @ingroup tulpar-tests
 * Tests of M-LSC (RSD unit test U-17).
 */
class TulparLscTestSuite : public TestSuite
{
  public:
    TulparLscTestSuite()
        : TestSuite("tulpar-lsc", Type::UNIT)
    {
        AddTestCase(new MalformedRequestTestCase, Duration::QUICK);
        AddTestCase(new AreaTestCase, Duration::QUICK);
        AddTestCase(new LandTestCase, Duration::QUICK);
        AddTestCase(new ReasonOrderTestCase, Duration::QUICK);
        AddTestCase(new ZoneTimeTestCase, Duration::QUICK);
        AddTestCase(new ReferenceReturnTestCase, Duration::QUICK);
    }
};

static TulparLscTestSuite g_tulparLscTestSuite; ///< registers the suite

} // namespace tulpar
} // namespace ns3
