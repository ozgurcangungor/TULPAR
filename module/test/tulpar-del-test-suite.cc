/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-bundle-queue.h"
#include "tulpar-corrupted-copy-fact.h"
#include "tulpar-del.h"

#include "ns3/simulator.h"
#include "ns3/test.h"

#include <algorithm>
#include <array>
#include <limits>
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

/** Checks canonical corrupted-copy bodies and the shared hash coverage. */
class TulparCorruptedCopyFactTestCase : public TestCase
{
  public:
    /** Register the I3 record body and hash acceptance test. */
    TulparCorruptedCopyFactTestCase()
        : TestCase("RSD-SEC-05a I3 corrupted-copy fact round trip and stable copy hash")
    {
    }

  private:
    /** Check byte vectors, forwarding, and the maximum valid path. */
    void DoRun() override
    {
        constexpr std::array roster{TdpCopyNodeId{1}, TdpCopyNodeId{2}, TdpCopyNodeId{3}};
        constexpr std::array<std::uint8_t, 52> tdpHeader{
            1, 0, 0, 0, 0, 0, 0,  0, 3, 0, 0, 0, 0, 0, 0, 0, 0x4D, 1, 2, 3, 4, 5, 0x11, 0x22, 2, 0,
            0, 0, 2, 0, 0, 0, 17, 2, 2, 0, 0, 0, 0, 0, 0, 0, 3,    0, 0, 0, 0, 0, 0,    0,    2, 0,
        };
        constexpr std::array<std::uint8_t, 18> protectedCopy{
            0x41,
            0x42,
            0,
            1,
            2,
            3,
            4,
            5,
            6,
            7,
            8,
            9,
            10,
            11,
            12,
            13,
            14,
            15,
        };
        // SHA-384 calculated independently over the domain, 50 immutable bytes, and protected copy.
        constexpr TdpCopyHash expectedHash{
            0x7a, 0xfe, 0xe4, 0x6c, 0x49, 0x08, 0xeb, 0x46, 0x26, 0x0e, 0x74, 0x4b,
            0xe4, 0xfc, 0xeb, 0x93, 0x84, 0x1c, 0x77, 0x08, 0x67, 0x83, 0x9b, 0x72,
            0xae, 0x0f, 0xf5, 0x52, 0xbb, 0xbb, 0x1d, 0xad, 0x5e, 0x83, 0xe3, 0x3c,
            0x13, 0x97, 0x99, 0x6e, 0x08, 0xb9, 0x89, 0x2b, 0x4e, 0xab, 0x8c, 0x36,
        };
        const auto aad = std::span(tdpHeader).first<50>();
        const auto hash = HashTdpCopy(aad, protectedCopy);
        NS_TEST_ASSERT_MSG_EQ((hash == expectedHash), true, "Noncanonical protected copy hash");
        auto forwarded = tdpHeader;
        --forwarded[50];
        ++forwarded[51];
        NS_TEST_EXPECT_MSG_EQ(
            (HashTdpCopy(std::span(forwarded).first<50>(), protectedCopy) == hash),
            true,
            "Hop-only fields changed the copy hash");
        forwarded[23] ^= 1;
        NS_TEST_EXPECT_MSG_EQ(
            (HashTdpCopy(std::span(forwarded).first<50>(), protectedCopy) == hash),
            false,
            "Different attempt reused the copy hash");
        for (const auto offset : {0U, 17U})
        {
            auto corrupted = protectedCopy;
            corrupted[offset] ^= 1;
            NS_TEST_EXPECT_MSG_EQ((HashTdpCopy(aad, corrupted) == hash),
                                  false,
                                  "Changed ciphertext or tag reused the copy hash");
        }

        const CorruptedCopyContext context{roster[2], roster};
        const CorruptedCopyFact fact{{roster[0], 0x4D, 0x0102030405ULL, 0x1122},
                                     *hash,
                                     roster[1],
                                     {roster[1], roster[2]},
                                     1,
                                     1};
        constexpr std::array<std::uint8_t, 16> attemptBytes{
            1,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0x4D,
            1,
            2,
            3,
            4,
            5,
            0x11,
            0x22,
        };
        constexpr std::array<std::uint8_t, 27> pathBytes{
            2, 0, 0, 0, 0, 0, 0, 0, 2, 2, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 1, 1,
        };
        std::array<std::uint8_t, 91> expected{};
        auto position = std::ranges::copy(attemptBytes, expected.begin()).out;
        position = std::ranges::copy(expectedHash, position).out;
        std::ranges::copy(pathBytes, position);
        const auto wire = EncodeCorruptedCopyFact(fact, context);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not encode a valid received path");
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(*wire, expected), true, "Incorrect I3 body bytes");
        NS_TEST_EXPECT_MSG_EQ((DecodeCorruptedCopyFact(*wire, context) == fact),
                              true,
                              "Corrupted-copy body did not round trip");

        std::array<TdpCopyNodeId, 20> fleet{};
        for (std::size_t i = 0; i < fleet.size(); ++i)
        {
            fleet[i][0] = static_cast<std::uint8_t>(i + 1);
        }
        auto longest = fact;
        longest.route.assign(fleet.begin() + 1, fleet.end());
        longest.routePointer = 18;
        longest.sendingHop = fleet[18];
        longest.attempt.sequence = (std::uint64_t{1} << 40) - 1;
        longest.attempt.attempt = std::numeric_limits<std::uint16_t>::max();
        const CorruptedCopyContext finalHop{fleet.back(), fleet};
        const auto maxWire = EncodeCorruptedCopyFact(longest, finalHop);
        NS_TEST_ASSERT_MSG_EQ(maxWire.has_value(), true, "Maximum path rejected");
        NS_TEST_EXPECT_MSG_EQ(maxWire->size(), 227U, "Wrong maximum path size");
        NS_TEST_EXPECT_MSG_EQ((DecodeCorruptedCopyFact(*maxWire, finalHop) == longest),
                              true,
                              "Maximum path did not round trip");
    }
};

/** Checks that malformed facts cannot supply inconsistent attempt path evidence. */
class TulparInvalidCorruptedCopyFactTestCase : public TestCase
{
  public:
    /** Register malformed wire and attempt rejection. */
    TulparInvalidCorruptedCopyFactTestCase()
        : TestCase("RSD-SEC-05a I3 reject malformed corrupted-copy paths and attempts")
    {
    }

  private:
    /** Reject sizes, route mismatches and overflow, and accept one direct hop. */
    void DoRun() override
    {
        constexpr std::array roster{TdpCopyNodeId{1}, TdpCopyNodeId{2}, TdpCopyNodeId{3}};
        const CorruptedCopyContext context{roster[2], roster};
        const CorruptedCopyFact fact{{roster[0], 0, 1, 0},
                                     {},
                                     roster[1],
                                     {roster[1], roster[2]},
                                     1,
                                     1};
        const auto wire = EncodeCorruptedCopyFact(fact, context);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not create reference fact");
        const auto reject = [&](crypto::ByteView changed) {
            NS_TEST_EXPECT_MSG_EQ(DecodeCorruptedCopyFact(changed, context).has_value(),
                                  false,
                                  "Accepted malformed I3 record body");
        };
        reject(crypto::ByteView(*wire).first(72));
        reject(crypto::ByteView(*wire).first(wire->size() - 1));
        auto changed = *wire;
        changed.push_back(0);
        reject(changed);
        for (const auto& [offset, byte] : std::array{
                 std::array{0U, 4U},   // Source absent from the roster.
                 std::array{13U, 0U},  // Zero attempt sequence.
                 std::array{64U, 1U},  // Claimed previous hop differs from the route.
                 std::array{72U, 0U},  // No hops.
                 std::array{72U, 20U}, // Too many hops.
                 std::array{73U, 1U},  // Route repeats the original source.
                 std::array{73U, 3U},  // Repeated vehicle in the path.
                 std::array{73U, 4U},  // Unrecognized previous hop.
                 std::array{89U, 0U},  // Expired hop limit.
                 std::array{89U, 2U},  // Hop limit exceeds remaining route.
                 std::array{90U, 2U},  // Out-of-bounds pointer.
                 std::array{90U, 0U},  // Pointer points to another reporter.
             })
        {
            changed = *wire;
            changed[offset] = static_cast<std::uint8_t>(byte);
            reject(changed);
        }
        auto bad = fact;
        bad.attempt.attempt = 65536;
        NS_TEST_EXPECT_MSG_EQ(EncodeCorruptedCopyFact(bad, context).has_value(),
                              false,
                              "Attempt wrapped while encoding as u16");
        bad = fact;
        bad.attempt.sequence = std::uint64_t{1} << 40;
        NS_TEST_EXPECT_MSG_EQ(EncodeCorruptedCopyFact(bad, context).has_value(),
                              false,
                              "Sequence wrapped while encoding as u40");
        bad = fact;
        bad.route.front() = roster[2];
        bad.sendingHop = roster[2];
        NS_TEST_EXPECT_MSG_EQ(EncodeCorruptedCopyFact(bad, context).has_value(),
                              false,
                              "A matching sending hop did not make a repeated route valid");

        auto direct = fact;
        direct.route = {roster[2]};
        direct.routePointer = 0;
        direct.sendingHop = roster[0];
        const auto minimum = EncodeCorruptedCopyFact(direct, context);
        NS_TEST_ASSERT_MSG_EQ(minimum.has_value(), true, "Direct path rejected");
        NS_TEST_EXPECT_MSG_EQ(minimum->size(), 83U, "Wrong direct path length");
        NS_TEST_EXPECT_MSG_EQ((DecodeCorruptedCopyFact(*minimum, context) == direct),
                              true,
                              "Single-hop path did not round trip");

        constexpr std::array<std::uint8_t, 1> prefix{1};
        constexpr std::array<std::uint8_t, 16> tag{};
        NS_TEST_EXPECT_MSG_EQ(HashTdpCopy({}, tag).has_value(), false, "Missing immutable prefix");
        NS_TEST_EXPECT_MSG_EQ(HashTdpCopy(prefix, std::span(tag).first<15>()).has_value(),
                              false,
                              "Missing complete end-to-end tag");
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
        AddTestCase(new TulparCorruptedCopyFactTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidCorruptedCopyFactTestCase, Duration::QUICK);
    }
};

static TulparDelTestSuite g_tulparDelTestSuite; ///< Static instance of the suite.

} // namespace ns3::tulpar
