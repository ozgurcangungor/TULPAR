/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-bundle-queue.h"
#include "tulpar-del.h"

#include "ns3/simulator.h"
#include "ns3/test.h"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

/**
 * @ingroup tulpar-tests
 * RSD-NET-05f: proofs and revocations precede C2 by deadline, then C1.
 */
class TulparBundleQueuePriorityTestCase : public TestCase
{
  public:
    TulparBundleQueuePriorityTestCase()
        : TestCase("RSD-NET-05f mixed bundle queue transmission order")
    {
    }

  private:
    void DoRun() override
    {
        using namespace std::chrono_literals;
        BundleQueue queue;
        queue.Enqueue({BundleKind::C1, 2ns, {1}});
        queue.Enqueue({BundleKind::C2, 10ns, {2}});
        queue.Enqueue({BundleKind::Revocation, 5ns, {3}});
        queue.Enqueue({BundleKind::C2, 4ns, {4}});
        queue.Enqueue({BundleKind::Proof, 7ns, {5}});
        queue.Enqueue({BundleKind::C2, 4ns, {6}});
        queue.Enqueue({BundleKind::C1, 1ns, {7}});

        for (const auto expected : {3U, 5U, 4U, 6U, 2U, 1U, 7U})
        {
            const auto next = queue.Dequeue();
            NS_TEST_ASSERT_MSG_EQ(next.has_value(), true, "Expected a queued bundle");
            NS_TEST_ASSERT_MSG_EQ(next->bytes.size(), 1U, "Expected the original bundle bytes");
            NS_TEST_EXPECT_MSG_EQ(static_cast<unsigned>(next->bytes.front()),
                                  expected,
                                  "Unexpected bundle transmission order");
        }
        const auto empty = queue.Dequeue();
        NS_TEST_EXPECT_MSG_EQ(empty.has_value(), false, "Expected an empty queue");
    }
};

/** Checks the application notice and state transition at the exact expiry time. */
class TulparDeliveryExpiryTestCase : public TestCase
{
  public:
    explicit TulparDeliveryExpiryTestCase(DeliveryLifetime::State initial)
        : TestCase(initial == DeliveryLifetime::State::Retrying
                       ? "RSD-NET-05c retrying delivery expires"
                       : "RSD-NET-05c bundled delivery expires"),
          m_initial(initial)
    {
    }

  private:
    void DoRun() override
    {
        using State = DeliveryLifetime::State;
        const auto lifetime = MilliSeconds(10);
        std::optional<Time> notifiedAt;
        unsigned notices = 0;
        DeliveryLifetime delivery(m_initial, lifetime, [&] {
            notifiedAt = Simulator::Now();
            ++notices;
        });

        Simulator::Schedule(MilliSeconds(9), [&] {
            NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == m_initial), true, "Expired too early");
            NS_TEST_EXPECT_MSG_EQ(notices, 0U, "Reported before lifetime end");
        });
        Simulator::Schedule(MilliSeconds(11), [&] { delivery.MarkDelivered(); });
        Simulator::Run();

        NS_TEST_ASSERT_MSG_EQ(notifiedAt.has_value(), true, "Missing undeliverable notice");
        NS_TEST_EXPECT_MSG_EQ(*notifiedAt, lifetime, "Incorrect expiry time");
        NS_TEST_EXPECT_MSG_EQ(notices, 1U, "Notice was sent more than once");
        NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == State::Undeliverable),
                              true,
                              "Late completion changed the delivery result");
    }

    void DoTeardown() override
    {
        Simulator::Destroy();
    }

    DeliveryLifetime::State m_initial;
};

/** Checks that a completed delivery cancels expiry and produces no notice. */
class TulparDeliveredBeforeExpiryTestCase : public TestCase
{
  public:
    TulparDeliveredBeforeExpiryTestCase()
        : TestCase("RSD-NET-05c completed delivery cancels expiry")
    {
    }

  private:
    void DoRun() override
    {
        using State = DeliveryLifetime::State;
        unsigned notices = 0;
        DeliveryLifetime delivery(State::Retrying, MilliSeconds(10), [&] { ++notices; });
        Simulator::Schedule(MilliSeconds(9), [&] { delivery.MarkDelivered(); });
        Simulator::Schedule(MilliSeconds(11), [] {});
        Simulator::Run();

        NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == State::Delivered), true, "Not delivered");
        NS_TEST_EXPECT_MSG_EQ(notices, 0U, "Completed delivery generated an expiry notice");
    }

    void DoTeardown() override
    {
        Simulator::Destroy();
    }
};

/** Checks that an absent destination holds the original C1 or C2 bundle locally. */
class TulparDisconnectedBundleTestCase : public TestCase
{
  public:
    explicit TulparDisconnectedBundleTestCase(BundleKind kind)
        : TestCase(kind == BundleKind::C1 ? "RSD-NET-05a hold C1 until destination appears"
                                          : "RSD-NET-05a hold C2 until destination appears"),
          m_kind(kind)
    {
    }

  private:
    void DoRun() override
    {
        using namespace std::chrono_literals;
        using State = DeliveryLifetime::State;
        unsigned notices = 0;
        DeliveryLifetime delivery(State::Queued, MilliSeconds(10), [&] { ++notices; });
        QueuedBundle bundle{m_kind, 8ms, {12, 34}};

        const bool heldWhilePresent =
            delivery.HoldBundleIfDestinationAbsent(true, std::move(bundle));
        NS_TEST_EXPECT_MSG_EQ(heldWhilePresent, false, "A reachable destination must stay queued");
        const bool heldWhileAbsent =
            delivery.HoldBundleIfDestinationAbsent(false, std::move(bundle));
        NS_TEST_ASSERT_MSG_EQ(heldWhileAbsent, true, "An absent destination must hold the bundle");
        NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == State::Bundled), true, "Not bundled");
        const bool replaced = delivery.HoldBundleIfDestinationAbsent(false, {m_kind, 9ms, {99}});
        NS_TEST_EXPECT_MSG_EQ(replaced, false, "An existing bundle must remain in storage");

        Simulator::Schedule(MilliSeconds(4), [&] {
            const auto released = delivery.ReleaseBundleIfDestinationPresent(false);
            NS_TEST_EXPECT_MSG_EQ(released.has_value(),
                                  false,
                                  "Released before destination appeared");
            NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == State::Bundled),
                                  true,
                                  "Lost bundled state");
            NS_TEST_EXPECT_MSG_EQ(notices, 0U, "Reported expiry while the message was still live");
        });
        Simulator::Schedule(MilliSeconds(7), [&] {
            const auto released = delivery.ReleaseBundleIfDestinationPresent(true);
            NS_TEST_ASSERT_MSG_EQ(released.has_value(), true, "Bundle missing on reconnection");
            NS_TEST_EXPECT_MSG_EQ((released->kind == m_kind), true, "Traffic class changed");
            NS_TEST_EXPECT_MSG_EQ((released->deadline == 8ms), true, "Queue deadline changed");
            const std::vector<std::uint8_t> original{12, 34};
            NS_TEST_EXPECT_MSG_EQ((released->bytes == original), true, "Bundle bytes changed");
            NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == State::Queued), true, "Not queued again");
            const auto duplicate = delivery.ReleaseBundleIfDestinationPresent(true);
            NS_TEST_EXPECT_MSG_EQ(duplicate.has_value(), false, "Bundle was released twice");
        });
        Simulator::Run();
        NS_TEST_EXPECT_MSG_EQ(notices, 1U, "The original lifetime must still apply after release");
    }

    void DoTeardown() override
    {
        Simulator::Destroy();
    }

    BundleKind m_kind;
};

/** Checks that reconnection at the expiry boundary is too late to retrieve the held bundle. */
class TulparDisconnectedBundleExpiryTestCase : public TestCase
{
  public:
    TulparDisconnectedBundleExpiryTestCase()
        : TestCase("RSD-NET-05a release of a held bundle stops at lifetime expiry")
    {
    }

  private:
    void DoRun() override
    {
        using namespace std::chrono_literals;
        using State = DeliveryLifetime::State;
        const auto lifetime = MilliSeconds(10);
        std::optional<DeliveryLifetime> delivery;
        unsigned notices = 0;

        // Schedule reconnection first to exercise expiry before the scheduled expiry callback.
        Simulator::Schedule(lifetime, [&] {
            const auto released = delivery->ReleaseBundleIfDestinationPresent(true);
            NS_TEST_EXPECT_MSG_EQ(released.has_value(), false, "Released at the expired deadline");
            NS_TEST_EXPECT_MSG_EQ((delivery->GetState() == State::Undeliverable),
                                  true,
                                  "The held delivery did not expire");
            NS_TEST_EXPECT_MSG_EQ(notices, 1U, "Missing application notice at expiry");
        });
        delivery.emplace(State::Queued, lifetime, [&] { ++notices; });
        const bool held =
            delivery->HoldBundleIfDestinationAbsent(false, {BundleKind::C2, 8ms, {1}});
        NS_TEST_ASSERT_MSG_EQ(held, true, "Expected the bundle in source storage");
        Simulator::Run();

        const auto releasedLate = delivery->ReleaseBundleIfDestinationPresent(true);
        NS_TEST_EXPECT_MSG_EQ(releasedLate.has_value(), false, "An expired bundle was released");
        NS_TEST_EXPECT_MSG_EQ(notices, 1U, "Expiry notice was sent more than once");
    }

    void DoTeardown() override
    {
        Simulator::Destroy();
    }
};

class TulparDelTestSuite : public TestSuite
{
  public:
    TulparDelTestSuite()
        : TestSuite("tulpar-del", Type::UNIT)
    {
        AddTestCase(new TulparBundleQueuePriorityTestCase, Duration::QUICK);
        AddTestCase(new TulparDeliveryExpiryTestCase(DeliveryLifetime::State::Retrying),
                    Duration::QUICK);
        AddTestCase(new TulparDeliveryExpiryTestCase(DeliveryLifetime::State::Bundled),
                    Duration::QUICK);
        AddTestCase(new TulparDeliveredBeforeExpiryTestCase, Duration::QUICK);
        AddTestCase(new TulparDisconnectedBundleTestCase(BundleKind::C1), Duration::QUICK);
        AddTestCase(new TulparDisconnectedBundleTestCase(BundleKind::C2), Duration::QUICK);
        AddTestCase(new TulparDisconnectedBundleExpiryTestCase, Duration::QUICK);
    }
};

static TulparDelTestSuite g_tulparDelTestSuite; ///< Static instance of the suite.

} // namespace ns3::tulpar
