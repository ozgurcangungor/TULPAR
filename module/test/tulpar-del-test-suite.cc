/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-bundle-queue.h"
#include "tulpar-del.h"
#include "tulpar-persisted-list.h"

#include "ns3/simulator.h"
#include "ns3/test.h"

#include <array>
#include <limits>
#include <numeric>
#include <optional>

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

/** Checks canonical PERSISTED lists and message inclusion proofs (I3). */
class TulparPersistedListTestCase : public TestCase
{
  public:
    /** Register the round-trip test. */
    TulparPersistedListTestCase()
        : TestCase("RSD-NET-03a I3 PERSISTED list and proof canonical round trip")
    {
    }

  private:
    /** Check exact wire bytes, an odd tree, the singleton and the maximum depth. */
    void DoRun() override
    {
        constexpr PersistedOrigin origin{1, 2, 3, 4, 5, 6, 7, 8};
        constexpr PersistedRecordId record{0x42};
        constexpr std::array<std::uint64_t, 3> ids{
            0,
            0x1112131415161718ULL,
            std::numeric_limits<std::uint64_t>::max(),
        };
        constexpr std::array<std::uint8_t, 33> listPrefix{
            1,    2,    3,    4,    5,    6,    7,    8,    3,    0,    0,
            0,    0,    0,    0,    0,    0,    0x11, 0x12, 0x13, 0x14, 0x15,
            0x16, 0x17, 0x18, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        };
        // Independently calculated SHA-384 values for the first pair and root of this tree.
        constexpr PersistedHash firstPair{
            0x00, 0x15, 0xd6, 0x28, 0xb4, 0xd8, 0xf7, 0x22, 0xda, 0x29, 0xdd, 0xb9,
            0xf0, 0x06, 0x1f, 0xa4, 0x14, 0x29, 0x29, 0xfc, 0x80, 0x76, 0x2a, 0xd0,
            0x38, 0x9c, 0x39, 0x97, 0x7a, 0xc4, 0x12, 0x83, 0x8c, 0x58, 0x8c, 0xe1,
            0x10, 0xfa, 0x56, 0xda, 0x71, 0x9a, 0x56, 0x04, 0x93, 0x63, 0x80, 0xd3,
        };
        constexpr PersistedHash root{
            0x6b, 0x06, 0x5a, 0x72, 0xde, 0x3e, 0x42, 0xa1, 0x1d, 0x32, 0x81, 0xdf,
            0x42, 0xc9, 0x20, 0x67, 0x9c, 0x9d, 0xe1, 0x71, 0x26, 0xff, 0x97, 0xfa,
            0xf4, 0xed, 0x0c, 0x89, 0x84, 0xb6, 0xda, 0x13, 0x90, 0x82, 0x94, 0xe6,
            0x8c, 0x42, 0xa5, 0x4e, 0x82, 0x68, 0xd2, 0x63, 0x67, 0x8d, 0x92, 0x6a,
        };
        crypto::Bytes expected(listPrefix.begin(), listPrefix.end());
        expected.insert(expected.end(), root.begin(), root.end());
        const auto wire = EncodePersistedList(origin, ids);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not encode PERSISTED list");
        NS_TEST_EXPECT_MSG_EQ((*wire == expected), true, "Noncanonical PERSISTED body");
        const auto list = DecodePersistedList(*wire);
        NS_TEST_ASSERT_MSG_EQ(list.has_value(), true, "Could not decode PERSISTED body");
        NS_TEST_EXPECT_MSG_EQ((list->origin == origin &&
                               std::ranges::equal(list->messageIds, ids) && list->root == root),
                              true,
                              "List fields changed during round trip");
        const auto third = MakePersistedProof(record, *list, 2);
        NS_TEST_ASSERT_MSG_EQ(third.has_value(), true, "Could not prove the promoted leaf");
        const auto thirdWire = EncodePersistedProof(*third);
        NS_TEST_ASSERT_MSG_EQ(thirdWire.has_value(), true, "Could not encode proof for third leaf");
        crypto::Bytes expectedProof(record.begin(), record.end());
        expectedProof.insert(expectedProof.end(), origin.begin(), origin.end());
        expectedProof.insert(expectedProof.end(), 8, 0xFF);
        expectedProof.insert(expectedProof.end(), {2, 3, 1});
        expectedProof.insert(expectedProof.end(), firstPair.begin(), firstPair.end());
        NS_TEST_EXPECT_MSG_EQ((*thirdWire == expectedProof), true, "Noncanonical proof reply");

        std::array<std::uint64_t, 128> manyIds;
        std::iota(manyIds.begin(), manyIds.end(), std::uint64_t{0});
        for (const auto count : {1U, 3U, 65U, 128U})
        {
            const auto body = EncodePersistedList(origin, std::span(manyIds).first(count));
            NS_TEST_ASSERT_MSG_EQ(body.has_value(), true, "Valid list was rejected");
            const auto decoded = DecodePersistedList(*body);
            NS_TEST_ASSERT_MSG_EQ(decoded.has_value(), true, "Valid list did not decode");
            for (std::size_t index = 0; index < count; ++index)
            {
                const auto proof = MakePersistedProof(record, *decoded, index);
                NS_TEST_ASSERT_MSG_EQ(proof.has_value(), true, "Could not produce inclusion proof");
                const auto reply = EncodePersistedProof(*proof);
                NS_TEST_ASSERT_MSG_EQ(reply.has_value(), true, "Valid proof did not encode");
                const auto roundTrip = DecodePersistedProof(*reply);
                NS_TEST_ASSERT_MSG_EQ(roundTrip.has_value(), true, "Valid proof did not decode");
                NS_TEST_EXPECT_MSG_EQ(VerifyPersistedProof(record, *decoded, *roundTrip),
                                      true,
                                      "Decoded proof could not be verified");
                if (count == 1 || count == 128)
                {
                    NS_TEST_EXPECT_MSG_EQ(reply->size(),
                                          (count == 1 ? 67U : 403U),
                                          "Wrong proof size at a tree depth boundary");
                }
            }
        }
    }
};

/** Checks malformed PERSISTED bodies and proofs bound to the wrong context. */
class TulparInvalidPersistedListTestCase : public TestCase
{
  public:
    /** Register the rejection test. */
    TulparInvalidPersistedListTestCase()
        : TestCase("RSD-NET-03a I3 reject malformed PERSISTED lists and inclusion proofs")
    {
    }

  private:
    /** Test malformed lengths, counts, ordering, commitments and proof context. */
    void DoRun() override
    {
        constexpr PersistedOrigin origin{7};
        constexpr PersistedRecordId record{8};
        constexpr std::array<std::uint64_t, 3> ids{1, 2, 3};
        const auto wire = EncodePersistedList(origin, ids);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not prepare a list");
        NS_TEST_EXPECT_MSG_EQ(EncodePersistedList(origin, {}).has_value(), false, "Empty list");
        std::array<std::uint64_t, 129> tooMany{};
        std::iota(tooMany.begin(), tooMany.end(), std::uint64_t{0});
        NS_TEST_EXPECT_MSG_EQ(EncodePersistedList(origin, tooMany).has_value(), false, "129 IDs");
        NS_TEST_EXPECT_MSG_EQ(EncodePersistedList({}, ids).has_value(), false, "GCS origin");

        auto badList = *wire;
        badList.push_back(0);
        NS_TEST_EXPECT_MSG_EQ(DecodePersistedList(badList).has_value(),
                              false,
                              "Trailing list byte");
        for (const auto size : {0U, 8U, static_cast<unsigned>(wire->size() - 1)})
        {
            NS_TEST_EXPECT_MSG_EQ(
                DecodePersistedList(crypto::ByteView(*wire).first(size)).has_value(),
                false,
                "Truncated list");
        }
        for (const auto count : {0, 4, 129})
        {
            badList = *wire;
            badList[8] = count;
            NS_TEST_EXPECT_MSG_EQ(DecodePersistedList(badList).has_value(), false, "Invalid count");
        }
        for (const auto id : {0, 1})
        {
            badList = *wire;
            badList[24] = id;
            NS_TEST_EXPECT_MSG_EQ(DecodePersistedList(badList).has_value(), false, "Unordered IDs");
        }
        badList = *wire;
        badList.back() ^= 1;
        NS_TEST_EXPECT_MSG_EQ(DecodePersistedList(badList).has_value(), false, "Wrong list root");

        const auto list = DecodePersistedList(*wire);
        NS_TEST_ASSERT_MSG_EQ(list.has_value(), true, "Could not load the reference list");
        NS_TEST_EXPECT_MSG_EQ(MakePersistedProof(record, *list, 3).has_value(), false, "Bad index");
        const auto proof = MakePersistedProof(record, *list, 2);
        NS_TEST_ASSERT_MSG_EQ(proof.has_value(), true, "Could not prepare reference proof");
        const auto reply = EncodePersistedProof(*proof);
        NS_TEST_ASSERT_MSG_EQ(reply.has_value(), true, "Could not encode reference proof");
        const auto checkMalformed = [this](const crypto::Bytes& bytes) {
            NS_TEST_EXPECT_MSG_EQ(DecodePersistedProof(bytes).has_value(), false, "Invalid proof");
        };
        auto changedReply = *reply;
        changedReply.pop_back();
        checkMalformed(changedReply);
        changedReply = *reply;
        changedReply.push_back(0);
        checkMalformed(changedReply);
        changedReply = *reply;
        changedReply[64] = 3;
        checkMalformed(changedReply);
        changedReply = *reply;
        changedReply[65] = 129;
        checkMalformed(changedReply);
        changedReply = *reply;
        changedReply[66] = 2;
        changedReply.resize(67 + 2 * crypto::kSha384Size);
        checkMalformed(changedReply);

        // Correctly shaped proofs still require a matching authenticated list and valid path.
        for (const auto offset : {0U, 48U, 63U, 67U})
        {
            changedReply = *reply;
            changedReply[offset] ^= 1;
            const auto changed = DecodePersistedProof(changedReply);
            NS_TEST_ASSERT_MSG_EQ(changed.has_value(), true, "Context mutation changed shape");
            NS_TEST_EXPECT_MSG_EQ(VerifyPersistedProof(record, *list, *changed),
                                  false,
                                  "Accepted different record, origin, message ID or sibling");
        }
        auto changedProof = *proof;
        changedProof.leafCount = 4;
        changedProof.siblings.resize(2);
        NS_TEST_EXPECT_MSG_EQ(VerifyPersistedProof(record, *list, changedProof),
                              false,
                              "Accepted a proof for a different leaf count");
    }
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
        AddTestCase(new TulparPersistedListTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidPersistedListTestCase, Duration::QUICK);
        AddTestCase(new TulparDeliveredBeforeExpiryTestCase, Duration::QUICK);
    }
};

static TulparDelTestSuite g_tulparDelTestSuite; ///< Static instance of the suite.

} // namespace ns3::tulpar
