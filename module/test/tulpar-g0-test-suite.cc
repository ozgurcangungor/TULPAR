/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "../common/tulpar-event.h"

#include "ns3/test.h"
#include "ns3/tulpar-scenario.h"

#include <string>
#include <type_traits>
#include <vector>

using namespace ns3;
using namespace ns3::tulpar;

/**
 * @defgroup tulpar-tests TULPAR tests
 * @ingroup tulpar
 * @ingroup tests
 */

/**
 * @ingroup tulpar-tests
 * RSD-SIM-01d: two runs of the same configuration with the same seed give
 * identical event logs and trace hashes.
 */
class TulparSameSeedTestCase : public TestCase
{
  public:
    TulparSameSeedTestCase()
        : TestCase("RSD-SIM-01d same seed gives identical event logs")
    {
    }

  private:
    void DoRun() override
    {
        ScenarioConfig config;
        config.seed = 7;
        config.run = 3;
        config.durationS = 30;
        RunResult a = RunScenario(config);
        RunResult b = RunScenario(config);
        NS_TEST_ASSERT_MSG_GT(a.tx, 0, "the scenario sent no beacon");
        NS_TEST_ASSERT_MSG_GT(a.rx, 0, "the scenario received no beacon");
        NS_TEST_ASSERT_MSG_EQ(a.traceHash, b.traceHash, "trace hashes differ");
        NS_TEST_ASSERT_MSG_EQ((a.eventLog == b.eventLog), true, "event logs differ");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-NET-01c: every agent's Wi-Fi station sends unicast and non-unicast frames at HtMcs0.
 */
class TulparStationRatesTestCase : public TestCase
{
  public:
    TulparStationRatesTestCase()
        : TestCase("RSD-NET-01c every station has DataMode and NonUnicastMode HtMcs0")
    {
    }

  private:
    void DoRun() override
    {
        ScenarioConfig config;
        config.durationS = 1;
        const RunResult result = RunScenario(config);
        NS_TEST_ASSERT_MSG_EQ(result.stationRates.size(), 2U, "expected one station per vehicle");
        for (const auto& rates : result.stationRates)
        {
            NS_TEST_EXPECT_MSG_EQ(rates.dataMode, "HtMcs0", "DataMode is not HtMcs0");
            NS_TEST_EXPECT_MSG_EQ(rates.nonUnicastMode, "HtMcs0", "NonUnicastMode is not HtMcs0");
        }
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-SIM-01c: changing either the seed or the run number selects another
 * random stream and changes the event log.
 */
class TulparRandomStreamTestCase : public TestCase
{
  public:
    TulparRandomStreamTestCase()
        : TestCase("RSD-SIM-01c seed and run number select the random streams")
    {
    }

  private:
    void DoRun() override
    {
        ScenarioConfig config;
        config.durationS = 30;
        config.seed = 11;
        config.run = 1;
        const RunResult baseline = RunScenario(config);
        config.run = 2;
        const RunResult differentRun = RunScenario(config);
        NS_TEST_ASSERT_MSG_NE(baseline.traceHash, differentRun.traceHash, "run number ignored");
        config.run = 1;
        config.seed = 12;
        const RunResult differentSeed = RunScenario(config);
        NS_TEST_ASSERT_MSG_NE(baseline.traceHash, differentSeed.traceHash, "run seed ignored");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-SIM-02b (hidden-label part): runs that differ only in the hidden attacker
 * label give identical agent event logs, while the ground-truth logs differ.
 */
class TulparHiddenLabelTestCase : public TestCase
{
  public:
    TulparHiddenLabelTestCase()
        : TestCase("RSD-SIM-02b hidden attacker label changes no agent event")
    {
    }

  private:
    void DoRun() override
    {
        ScenarioConfig config;
        config.durationS = 30;
        config.attacker = "none";
        RunResult a = RunScenario(config);
        config.attacker = "UAV-1";
        RunResult b = RunScenario(config);
        NS_TEST_ASSERT_MSG_EQ((a.groundTruthLog != b.groundTruthLog),
                              true,
                              "the label did not reach the ground truth");
        NS_TEST_ASSERT_MSG_EQ(a.traceHash, b.traceHash, "the hidden label changed agent events");
        NS_TEST_ASSERT_MSG_EQ((a.eventLog == b.eventLog), true, "event logs differ");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-01a: event times are unsigned 64-bit integers in milliseconds from the start of the
 * run. The ground-truth log ends 1 ms after the mission, which fixes the unit.
 */
class TulparMillisecondTimeTestCase : public TestCase
{
  public:
    TulparMillisecondTimeTestCase()
        : TestCase("RSD-EVS-01a event times are unsigned 64-bit milliseconds")
    {
    }

  private:
    void DoRun() override
    {
        static_assert(std::is_same_v<decltype(Event::timeMs), uint64_t>);
        ScenarioConfig config;
        config.durationS = 30;
        const RunResult result = RunScenario(config);

        std::istringstream lines(result.eventLog);
        std::string line;
        uint64_t last = 0;
        uint64_t count = 0;
        while (std::getline(lines, line))
        {
            NS_TEST_ASSERT_MSG_EQ(line.substr(0, 2), "t=", "event without a time");
            const auto end = line.find(' ');
            const std::string digits = line.substr(2, end - 2);
            NS_TEST_ASSERT_MSG_EQ((digits.find_first_not_of("0123456789") == std::string::npos),
                                  true,
                                  "time is not an unsigned integer: " << digits);
            const uint64_t time = std::stoull(digits);
            NS_TEST_ASSERT_MSG_GT_OR_EQ(time, last, "times decrease");
            last = time;
            ++count;
        }
        NS_TEST_ASSERT_MSG_EQ(count, result.events, "not every event was read");
        NS_TEST_ASSERT_MSG_GT(last, 1000U, "times are smaller than milliseconds");
        NS_TEST_ASSERT_MSG_LT_OR_EQ(last, 30000U, "times are larger than milliseconds");
        NS_TEST_ASSERT_MSG_EQ(
            (result.groundTruthLog.find("t=30001 gt=position") != std::string::npos),
            true,
            "ground-truth time is not in milliseconds");
    }
};

/**
 * @ingroup tulpar-tests
 * Gate G0 test suite.
 */
class TulparG0TestSuite : public TestSuite
{
  public:
    TulparG0TestSuite()
        : TestSuite("tulpar-g0", Type::UNIT)
    {
        AddTestCase(new TulparSameSeedTestCase, Duration::QUICK);
        AddTestCase(new TulparRandomStreamTestCase, Duration::QUICK);
        AddTestCase(new TulparHiddenLabelTestCase, Duration::QUICK);
        AddTestCase(new TulparStationRatesTestCase, Duration::QUICK);
        AddTestCase(new TulparMillisecondTimeTestCase, Duration::QUICK);
    }
};

static TulparG0TestSuite g_tulparG0TestSuite; ///< static instance of the suite
