/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-mesh-core.h"

#include "ns3/test.h"

namespace ns3::tulpar
{

/** Checks that graph eligibility requires two current, independent confirmations. */
class TulparConfirmedLinkTestCase : public TestCase
{
  public:
    TulparConfirmedLinkTestCase()
        : TestCase("RSD-NET-02b require fresh confirmed neighbors at both ends")
    {
    }

  private:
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

class TulparComTestSuite : public TestSuite
{
  public:
    TulparComTestSuite()
        : TestSuite("tulpar-com", Type::UNIT)
    {
        AddTestCase(new TulparConfirmedLinkTestCase, Duration::QUICK);
        AddTestCase(new TulparLinkStateSequenceTestCase, Duration::QUICK);
    }
};

static TulparComTestSuite g_tulparComTestSuite;

} // namespace ns3::tulpar
