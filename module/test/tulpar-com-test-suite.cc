/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-hop-retry.h"
#include "tulpar-mesh-core.h"

#include "ns3/nstime.h"
#include "ns3/simulator.h"
#include "ns3/test.h"

#include <array>
#include <cstddef>
#include <vector>

namespace ns3::tulpar
{

/** Rejects replayed and out-of-order link-state advertisements per origin. */
class TulparLinkStateSequenceTestCase : public TestCase
{
  public:
    TulparLinkStateSequenceTestCase()
        : TestCase("RSD-NET-02e reject older and equal link-state sequences")
    {
    }

  private:
    void DoRun() override
    {
        MeshCore mesh(0);
        const MeshCore::LinkStateOrigin first{1, 0, 0, 0, 0, 0, 0, 42};
        const MeshCore::LinkStateOrigin second{2, 0, 0, 0, 0, 0, 0, 42};

        Check(mesh, first, 4, true, "First record is accepted");
        Check(mesh, first, 4, false, "Repeated record is rejected");
        Check(mesh, first, 1, false, "Reordered record is rejected");
        Check(mesh, second, 0, true, "A different origin has independent history");
        Check(mesh, first, 9, true, "Newer record is accepted");
        Check(mesh, first, 4, false, "The previous accepted record is now old");
        Check(mesh, first, 8, false, "An unseen but older sequence is rejected");
        Check(mesh, first, 9, false, "Rejection preserves the latest accepted sequence");
        Check(mesh, second, 1, true, "Newer records are accepted independently");
    }

    void Check(MeshCore& mesh,
               const MeshCore::LinkStateOrigin& origin,
               uint32_t sequence,
               bool expected,
               const char* message)
    {
        const bool accepted = mesh.AcceptLinkStateSequence(origin, sequence);
        NS_TEST_EXPECT_MSG_EQ(accepted, expected, message);
    }
};

/** Checks retransmission spacing and failure when all acknowledgments are suppressed. */
class TulparHopRetryTimeoutTestCase : public TestCase
{
  public:
    /** Register the retry timing and failure test case. */
    TulparHopRetryTimeoutTestCase()
        : TestCase("RSD-NET-01e retry three times at 15 ms intervals then report hop failure")
    {
    }

  private:
    /** Run a hop with every acknowledgment suppressed. */
    void DoRun() override
    {
        std::vector<Time> sends;
        std::vector<Time> failures;
        HopRetry retry([&] { sends.push_back(Simulator::Now()); },
                       [&] { failures.push_back(Simulator::Now()); });

        Simulator::Schedule(MilliSeconds(5), &HopRetry::Start, &retry);
        Simulator::Run();

        const std::array expected{MilliSeconds(5),
                                  MilliSeconds(20),
                                  MilliSeconds(35),
                                  MilliSeconds(50)};
        NS_TEST_ASSERT_MSG_EQ(sends.size(), expected.size(), "Wrong number of send attempts");
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            NS_TEST_EXPECT_MSG_EQ(sends[i], expected[i], "Wrong send time");
        }
        NS_TEST_ASSERT_MSG_EQ(failures.size(), 1U, "Expected one failure notification");
        NS_TEST_EXPECT_MSG_EQ(failures.front(), MilliSeconds(65), "Wrong failure time");
    }

    /** Reset simulator state after the test. */
    void DoTeardown() override
    {
        Simulator::Destroy();
    }
};

/** Checks that a valid acknowledgment cancels an armed retry after a retransmission. */
class TulparHopRetryAckTestCase : public TestCase
{
  public:
    /** Register the acknowledgment cancellation test case. */
    TulparHopRetryAckTestCase()
        : TestCase("RSD-NET-01e acknowledgment cancels further attempts and hop failure")
    {
    }

  private:
    /** Acknowledge the frame after one retry and check that sends cease. */
    void DoRun() override
    {
        unsigned int sends = 0;
        unsigned int failures = 0;
        HopRetry retry([&] { ++sends; }, [&] { ++failures; });

        retry.Start();
        Simulator::Schedule(MilliSeconds(20), &HopRetry::Acknowledge, &retry);
        Simulator::Run();

        NS_TEST_EXPECT_MSG_EQ(sends, 2U, "Expected the first attempt and one retransmission");
        NS_TEST_EXPECT_MSG_EQ(failures, 0U, "Acknowledged hop reported as failed");
    }

    /** Reset simulator state after the test. */
    void DoTeardown() override
    {
        Simulator::Destroy();
    }
};

/** Registers the M-COM unit tests. */
class TulparComTestSuite : public TestSuite
{
  public:
    /** Register the suite and its test cases. */
    TulparComTestSuite()
        : TestSuite("tulpar-com", Type::UNIT)
    {
        AddTestCase(new TulparLinkStateSequenceTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryTimeoutTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryAckTestCase, Duration::QUICK);
    }
};

static TulparComTestSuite g_tulparComTestSuite;

} // namespace ns3::tulpar
