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

/** Checks that graph eligibility requires two current, independent confirmations. */
class TulparConfirmedLinkTestCase : public TestCase
{
  public:
    /** Register the direct-link eligibility case. */
    TulparConfirmedLinkTestCase()
        : TestCase("RSD-NET-02b require fresh confirmed neighbors at both ends")
    {
    }

  private:
    /** Exercise one-sided, reciprocal, expired and withdrawn advertisements. */
    void DoRun() override
    {
        using Time = MeshCore::LinkStateTime;
        MeshCore mesh(0);
        const MeshCore::LinkStateOrigin first{1, 0, 0, 0, 0, 0, 0, 42};
        const MeshCore::LinkStateOrigin second{2, 0, 0, 0, 0, 0, 0, 42};

        bool accepted = mesh.RecordVerifiedLinkState(first, 1, {{second, Time(20)}});
        NS_TEST_ASSERT_MSG_EQ(accepted, true, "First advertisement was not accepted");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, Time(1)),
                              false,
                              "A one-sided claim admitted a link");

        accepted = mesh.RecordVerifiedLinkState(second, 1, {{first, Time(10)}});
        NS_TEST_ASSERT_MSG_EQ(accepted, true, "Reverse advertisement was not accepted");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, Time(9)),
                              true,
                              "Two fresh claims did not admit a link");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(second, first, Time(9)),
                              true,
                              "An eligible link must be undirected");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, Time(10)),
                              false,
                              "A stale reverse claim admitted a link");

        accepted = mesh.RecordVerifiedLinkState(second, 2, {{first, Time(30)}});
        NS_TEST_ASSERT_MSG_EQ(accepted, true, "Newer reverse claim was not accepted");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, Time(11)),
                              true,
                              "Refreshing both current claims did not restore eligibility");

        accepted = mesh.RecordVerifiedLinkState(second, 3, {});
        NS_TEST_ASSERT_MSG_EQ(accepted, true, "A newer empty neighbor set was not accepted");
        accepted = mesh.RecordVerifiedLinkState(second, 2, {{first, Time(30)}});
        NS_TEST_EXPECT_MSG_EQ(accepted, false, "An older claim superseded the latest record");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, Time(11)),
                              false,
                              "A removed neighbor still admitted a link");
    }
};

/** Checks reachability through a relay while both hops have fresh reciprocal claims. */
class TulparConfirmedPathTestCase : public TestCase
{
  public:
    /** Register the multi-hop reachability case. */
    TulparConfirmedPathTestCase()
        : TestCase("RSD-NET-02b mesh paths use only fresh reciprocal links")
    {
    }

  private:
    /** Check relay reachability before and after the last hop expires. */
    void DoRun() override
    {
        using namespace std::chrono_literals;
        MeshCore mesh(0);
        const MeshCore::LinkStateOrigin source{1};
        const MeshCore::LinkStateOrigin relay{2};
        const MeshCore::LinkStateOrigin destination{3};

        NS_TEST_ASSERT_MSG_EQ(mesh.RecordVerifiedLinkState(source, 1, {{relay, 30ns}}),
                              true,
                              "Source advertisement was rejected");
        NS_TEST_ASSERT_MSG_EQ(
            mesh.RecordVerifiedLinkState(relay, 1, {{source, 30ns}, {destination, 30ns}}),
            true,
            "Relay advertisement was rejected");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedPath(source, destination, 1ns),
                              false,
                              "A destination with no advertisement was reachable");

        NS_TEST_ASSERT_MSG_EQ(mesh.RecordVerifiedLinkState(destination, 1, {}),
                              true,
                              "Empty destination advertisement was rejected");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedPath(source, destination, 1ns),
                              false,
                              "A one-sided final hop admitted a path");

        NS_TEST_ASSERT_MSG_EQ(mesh.RecordVerifiedLinkState(destination, 2, {{relay, 10ns}}),
                              true,
                              "Destination confirmation was rejected");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(source, destination, 9ns),
                              false,
                              "The indirect path created a direct edge");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedPath(source, destination, 9ns),
                              true,
                              "Two confirmed hops did not admit a path");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedPath(destination, source, 9ns),
                              true,
                              "A confirmed path was available in only one direction");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedPath(source, destination, 10ns),
                              false,
                              "The path survived expiry of the final hop");

        NS_TEST_ASSERT_MSG_EQ(mesh.RecordVerifiedLinkState(destination, 3, {{relay, 30ns}}),
                              true,
                              "Refreshed destination confirmation was rejected");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedPath(source, destination, 11ns),
                              true,
                              "The refreshed link did not restore the path");
    }
};

/** Rejects replayed and out-of-order link-state advertisements per origin. */
class TulparLinkStateSequenceTestCase : public TestCase
{
  public:
    /** Register the per-origin sequence admission case. */
    TulparLinkStateSequenceTestCase()
        : TestCase("RSD-NET-02e reject older and equal link-state sequences")
    {
    }

  private:
    /** Compare the sequence gate against new, repeated and reordered advertisements. */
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

    /**
     * Check admission for one sequence observation.
     * @param mesh Mesh core under test
     * @param origin Origin of the observed sequence
     * @param sequence Incoming sequence number
     * @param expected Expected admission decision
     * @param message Failure diagnostic
     */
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
        AddTestCase(new TulparConfirmedLinkTestCase, Duration::QUICK);
        AddTestCase(new TulparConfirmedPathTestCase, Duration::QUICK);
        AddTestCase(new TulparLinkStateSequenceTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryTimeoutTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryAckTestCase, Duration::QUICK);
    }
};

static TulparComTestSuite g_tulparComTestSuite;

} // namespace ns3::tulpar
