/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "../common/tulpar-time.h"

#include "ns3/test.h"

#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar-tests
 * RSD-EVS-01d movement events are rounded up to the whole millisecond.
 */
class TulparTimeRoundingTestCase : public TestCase
{
  public:
    TulparTimeRoundingTestCase()
        : TestCase("RSD-EVS-01d movement events are rounded up to the whole millisecond")
    {
    }

  private:
    void DoRun() override
    {
        NS_TEST_EXPECT_MSG_EQ(ToMsRoundedUp(MicroSeconds(1737622500)), 1737623U, "28:57.6225");
        NS_TEST_EXPECT_MSG_EQ(ToMsRoundedUp(Seconds(1737.6225)), 1737623U, "computed arrival");
        NS_TEST_EXPECT_MSG_EQ(ToMsRoundedUp(MilliSeconds(1737623)), 1737623U, "whole millisecond");
        NS_TEST_EXPECT_MSG_EQ(ToMsRoundedUp(NanoSeconds(1)), 1U, "1 ns");
        NS_TEST_EXPECT_MSG_EQ(ToMsRoundedUp(Time(0)), 0U, "start of the run");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-01e reception times are rounded down before the boundary comparison.
 */
class TulparTimeReceptionTestCase : public TestCase
{
  public:
    TulparTimeReceptionTestCase()
        : TestCase("RSD-EVS-01e reception times are rounded down before the boundary comparison")
    {
    }

  private:
    void DoRun() override
    {
        const uint64_t before = ToMsRoundedDown(NanoSeconds(4999999600));
        const uint64_t after = ToMsRoundedDown(NanoSeconds(5000000400));
        NS_TEST_EXPECT_MSG_EQ(before, 4999U, "4 999.9996 ms");
        NS_TEST_EXPECT_MSG_EQ(after, 5000U, "5 000.0004 ms");
        NS_TEST_EXPECT_MSG_EQ(CommandStepMs(before), 5000U, "step of the first reception");
        NS_TEST_EXPECT_MSG_EQ(CommandStepMs(after), 10000U, "step of the second reception");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-02a a record at a window boundary belongs to the following window.
 */
class TulparTimeWindowTestCase : public TestCase
{
  public:
    TulparTimeWindowTestCase()
        : TestCase("RSD-EVS-02a a record at a window boundary belongs to the following window")
    {
    }

  private:
    void DoRun() override
    {
        NS_TEST_EXPECT_MSG_EQ(WindowOf(0), 0U, "0 ms");
        NS_TEST_EXPECT_MSG_EQ(WindowOf(4999), 0U, "4999 ms");
        NS_TEST_EXPECT_MSG_EQ(WindowOf(5000), 1U, "5000 ms");
        NS_TEST_EXPECT_MSG_EQ(WindowOf(5001), 1U, "5001 ms");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-02b window 186 is bundled at 15:35 and evaluated at 15:40.
 */
class TulparTimeEvaluationTestCase : public TestCase
{
  public:
    TulparTimeEvaluationTestCase()
        : TestCase("RSD-EVS-02b window 186 is bundled at 15:35 and evaluated at 15:40")
    {
    }

  private:
    void DoRun() override
    {
        NS_TEST_EXPECT_MSG_EQ(BundleTimeMs(186), 935000U, "15:35");
        NS_TEST_EXPECT_MSG_EQ(EvaluationTimeMs(186), 940000U, "15:40");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-02c RSD-EVS-02d record received at the evaluation boundary waits one step.
 */
class TulparTimeSnapshotTestCase : public TestCase
{
  public:
    TulparTimeSnapshotTestCase()
        : TestCase(
              "RSD-EVS-02c RSD-EVS-02d record received at the evaluation boundary waits one step")
    {
    }

  private:
    void DoRun() override
    {
        NS_TEST_EXPECT_MSG_EQ(IsInEvidenceSnapshot(0, 9999, 0), true, "received at 9999 ms");
        NS_TEST_EXPECT_MSG_EQ(IsInEvidenceSnapshot(0, 10000, 0), false, "received at 10 000 ms");
        NS_TEST_EXPECT_MSG_EQ(IsInEvidenceSnapshot(0, 10000, 1), true, "evaluated at 15 000 ms");
        NS_TEST_EXPECT_MSG_EQ(IsInEvidenceSnapshot(5000, 5001, 0), false, "record of window 1");
        // The first evaluated window and the snapshot rule agree around every kind of boundary.
        for (uint64_t event : {0, 4999, 5000, 5001, 850000, 1799999})
        {
            for (uint64_t delay : {0, 1, 4999, 5000, 5001, 9999, 10000, 10001, 50000})
            {
                const uint64_t reception = event + delay;
                std::optional<uint64_t> first;
                for (uint64_t k = 0; k < WINDOW_COUNT && !first; ++k)
                {
                    first =
                        IsInEvidenceSnapshot(event, reception, k) ? std::optional(k) : std::nullopt;
                }
                NS_TEST_EXPECT_MSG_EQ((FirstEvaluatedWindow(event, reception) == first),
                                      true,
                                      "event " << event << " received " << reception);
                NS_TEST_EXPECT_MSG_EQ(IsLateRecord(event, reception),
                                      (reception >= EvaluationTimeMs(WindowOf(event))),
                                      "late: event " << event << " received " << reception);
            }
        }
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-02e record received after the evaluation of its window is late.
 */
class TulparTimeLateTestCase : public TestCase
{
  public:
    TulparTimeLateTestCase()
        : TestCase("RSD-EVS-02e record received after the evaluation of its window is late")
    {
    }

  private:
    void DoRun() override
    {
        const uint64_t event = 170 * WINDOW_MS;
        NS_TEST_EXPECT_MSG_EQ(IsLateRecord(event, 859999), false, "before 14:20");
        NS_TEST_EXPECT_MSG_EQ(IsLateRecord(event, 860000), true, "at 14:20");
        NS_TEST_EXPECT_MSG_EQ(IsLateRecord(event, 900000), true, "at 15:00");
        NS_TEST_EXPECT_MSG_EQ(FirstEvaluatedWindow(event, 900000).value(), 179U, "at 15:05");
        const uint64_t never = std::numeric_limits<uint64_t>::max();
        NS_TEST_EXPECT_MSG_EQ(IsLateRecord(never, 900000), false, "largest event time");
        NS_TEST_EXPECT_MSG_EQ(FirstEvaluatedWindow(never, 900000).has_value(),
                              false,
                              "largest event time is never evaluated");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-02f window 359 is evaluated exactly once at 30:05.
 */
class TulparTimeDrainTestCase : public TestCase
{
  public:
    TulparTimeDrainTestCase()
        : TestCase("RSD-EVS-02f window 359 is evaluated exactly once at 30:05")
    {
    }

  private:
    void DoRun() override
    {
        std::vector<uint64_t> windows;
        for (uint64_t t = 0; t <= RUN_END_MS + 2 * WINDOW_MS; ++t)
        {
            if (const auto window = WindowEvaluatedAt(t))
            {
                NS_TEST_EXPECT_MSG_EQ(t, EvaluationTimeMs(*window), "time of the evaluation");
                windows.push_back(*window);
            }
        }
        NS_TEST_ASSERT_MSG_EQ(windows.size(), 360U, "number of evaluations");
        for (uint64_t k = 0; k < windows.size(); ++k)
        {
            NS_TEST_EXPECT_MSG_EQ(windows[k], k, "each window once and in order");
        }
        NS_TEST_EXPECT_MSG_EQ(EvaluationTimeMs(359), 1805000U, "30:05");
        NS_TEST_EXPECT_MSG_EQ(IsInDrain(1799999), false, "before 30:00");
        NS_TEST_EXPECT_MSG_EQ(IsInDrain(1800000), true, "30:00");
        NS_TEST_EXPECT_MSG_EQ(IsInDrain(1804999), true, "before 30:05");
        NS_TEST_EXPECT_MSG_EQ(IsInDrain(1805000), false, "30:05");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-02g RSD-HTL-04a command is applied at the next step boundary.
 */
class TulparTimeCommandTestCase : public TestCase
{
  public:
    TulparTimeCommandTestCase()
        : TestCase("RSD-EVS-02g RSD-HTL-04a command is applied at the next step boundary")
    {
    }

  private:
    void DoRun() override
    {
        NS_TEST_EXPECT_MSG_EQ(CommandStepMs(1620270), 1625000U, "received at 27:00.27");
        NS_TEST_EXPECT_MSG_EQ(CommandStepMs(1624999), 1625000U, "received at 27:04.999");
        NS_TEST_EXPECT_MSG_EQ(CommandStepMs(1625000), 1630000U, "received at 27:05.000");
    }
};

/**
 * @ingroup tulpar-tests
 * Tests of logical time, windows and evaluation times.
 */
class TulparTimeTestSuite : public TestSuite
{
  public:
    TulparTimeTestSuite()
        : TestSuite("tulpar-time", Type::UNIT)
    {
        AddTestCase(new TulparTimeRoundingTestCase, Duration::QUICK);
        AddTestCase(new TulparTimeReceptionTestCase, Duration::QUICK);
        AddTestCase(new TulparTimeWindowTestCase, Duration::QUICK);
        AddTestCase(new TulparTimeEvaluationTestCase, Duration::QUICK);
        AddTestCase(new TulparTimeSnapshotTestCase, Duration::QUICK);
        AddTestCase(new TulparTimeLateTestCase, Duration::QUICK);
        AddTestCase(new TulparTimeDrainTestCase, Duration::QUICK);
        AddTestCase(new TulparTimeCommandTestCase, Duration::QUICK);
    }
};

/// Static instance of the logical time suite.
static TulparTimeTestSuite g_tulparTimeTestSuite;

} // namespace tulpar
} // namespace ns3
