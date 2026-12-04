/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-bundle-queue.h"
#include "tulpar-del.h"
#include "tulpar-tdp-data-header.h"

#include "ns3/simulator.h"
#include "ns3/test.h"

#include <algorithm>
#include <array>
#include <chrono>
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

/** Checks wire bytes, per-attempt IV inputs and the immutable authentication prefix. */
class TulparTdpDataHeaderTestCase : public TestCase
{
  public:
    /** Register the canonical header test. */
    TulparTdpDataHeaderTestCase()
        : TestCase("RSD-CRY-01g TDP data header round trip and per-attempt IV input")
    {
    }

  private:
    /** Exercise two successive hops, a retry and the maximum representable header. */
    void DoRun() override
    {
        std::array<TdpNodeId, 20> roster{};
        for (std::size_t i = 0; i < roster.size(); ++i)
        {
            roster[i][0] = static_cast<std::uint8_t>(i + 1);
        }
        roster.front() = {1, 2, 3, 4, 5, 6, 7, 8};
        TdpDataHeader header{roster.front(),
                             roster.back(),
                             0xFF,
                             0x0102030405ULL,
                             0x1234,
                             BundleKind::C2,
                             0x01020304,
                             300,
                             {roster[1], roster.back()},
                             2,
                             0};
        constexpr std::array<std::uint8_t, 52> expected{
            1, 2, 3, 4, 5, 6, 7,  8, 20, 0, 0, 0, 0, 0, 0, 0, 0xFF, 1, 2, 3, 4, 5, 0x12, 0x34, 2, 1,
            2, 3, 4, 0, 0, 1, 44, 2, 2,  0, 0, 0, 0, 0, 0, 0, 20,   0, 0, 0, 0, 0, 0,    0,    2, 0,
        };
        const auto wire = EncodeTdpDataHeader(header, roster);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not encode the reference header");
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(*wire, expected), true, "Noncanonical wire bytes");
        const auto first = DecodeTdpDataHeader(*wire, roster, roster[0], roster[1]);
        NS_TEST_ASSERT_MSG_EQ(first.has_value(), true, "Could not decode the reference header");
        NS_TEST_EXPECT_MSG_EQ((first->header == header), true, "Header did not round trip");
        constexpr std::array<std::uint8_t, 8> ivValue{0xFF, 1, 2, 3, 4, 5, 0x12, 0x34};
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(first->ivValue, ivValue), true, "Wrong IV value");
        const auto expectedAad = std::span(expected).first<50>();
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(first->endToEndAad, expectedAad),
                              true,
                              "Wrong end-to-end associated data");

        ++header.routePointer;
        --header.hopLimit;
        const auto forwarded = EncodeTdpDataHeader(header, roster);
        NS_TEST_ASSERT_MSG_EQ(forwarded.has_value(), true, "Could not encode the second hop");
        const auto second = DecodeTdpDataHeader(*forwarded, roster, roster[1], roster.back());
        NS_TEST_ASSERT_MSG_EQ(second.has_value(), true, "Second hop rejected");
        NS_TEST_EXPECT_MSG_EQ((second->header == header), true, "Hop fields did not round trip");
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(second->endToEndAad, first->endToEndAad),
                              true,
                              "Forwarding changed the end-to-end associated data");
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(second->ivValue, first->ivValue),
                              true,
                              "Forwarding changed the attempt's IV value");

        ++header.attempt;
        const auto retry = EncodeTdpDataHeader(header, roster);
        NS_TEST_ASSERT_MSG_EQ(retry.has_value(), true, "Could not encode a retry");
        const auto retryHeader = DecodeTdpDataHeader(*retry, roster, roster[1], roster.back());
        NS_TEST_ASSERT_MSG_EQ(retryHeader.has_value(), true, "Retry header rejected");
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(retryHeader->ivValue, first->ivValue),
                              false,
                              "Different attempts reused the eight-byte IV value");

        header.route.assign(roster.begin() + 1, roster.end());
        header.routePointer = 0;
        header.hopLimit = 19;
        header.sequence = kTdpMaxSequence;
        header.attempt = std::numeric_limits<std::uint16_t>::max();
        header.kind = BundleKind::C1;
        header.creationWindow = std::numeric_limits<std::uint32_t>::max();
        header.lifetimeMs = std::numeric_limits<std::uint32_t>::max();
        const auto longest = EncodeTdpDataHeader(header, roster);
        NS_TEST_ASSERT_MSG_EQ(longest.has_value(), true, "Could not encode maximum header");
        NS_TEST_EXPECT_MSG_EQ(longest->size(), 188U, "Wrong maximum header length");
        const auto decoded = DecodeTdpDataHeader(*longest, roster, roster[0], roster[1]);
        NS_TEST_ASSERT_MSG_EQ(decoded.has_value(), true, "Maximum header rejected");
        NS_TEST_EXPECT_MSG_EQ((decoded->header == header),
                              true,
                              "Maximum header did not round trip");
    }
};

/** Checks TDP ingress limits, hop binding, and conversion of the wire expiry. */
class TulparInvalidTdpDataHeaderTestCase : public TestCase
{
  public:
    /** Register rejection tests for malformed headers and deadlines. */
    TulparInvalidTdpDataHeaderTestCase()
        : TestCase("RSD-CRY-01g RSD-NET-05c reject malformed TDP headers and lifetimes")
    {
    }

  private:
    /** Reject invalid wire lengths, route values, and inputs that would wrap a numeric field. */
    void DoRun() override
    {
        constexpr std::array roster{TdpNodeId{1}, TdpNodeId{2}, TdpNodeId{3}};
        const TdpDataHeader header{roster[0],
                                   roster[2],
                                   0,
                                   1,
                                   0,
                                   BundleKind::C1,
                                   0,
                                   1,
                                   {roster[1], roster[2]},
                                   2,
                                   0};
        const auto wire = EncodeTdpDataHeader(header, roster);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not encode reference header");
        const auto rejected = [&](std::span<const std::uint8_t> bytes) {
            NS_TEST_EXPECT_MSG_EQ(
                DecodeTdpDataHeader(bytes, roster, roster[0], roster[1]).has_value(),
                false,
                "Accepted malformed header");
        };
        rejected(std::span(*wire).first(33));
        rejected(std::span(*wire).first(wire->size() - 1));
        auto changed = *wire;
        changed.push_back(0);
        rejected(changed);
        constexpr std::array rejects{
            std::array{21U, 0U},  // Zero sequence.
            std::array{24U, 3U},  // Unsupported class.
            std::array{32U, 0U},  // Zero lifetime.
            std::array{33U, 0U},  // Empty route.
            std::array{33U, 20U}, // Excessive route count.
            std::array{34U, 1U},  // Route starts at source.
            std::array{34U, 3U},  // Repeated destination.
            std::array{34U, 4U},  // Neither hop nor roster member.
            std::array{42U, 2U},  // Route ends at the wrong node.
            std::array{50U, 0U},  // Exhausted hop limit.
            std::array{50U, 3U},  // Limit exceeds the remaining route.
            std::array{51U, 2U},  // Route pointer out of bounds.
        };
        for (const auto& [offset, byte] : rejects)
        {
            changed = *wire;
            changed[offset] = static_cast<std::uint8_t>(byte);
            rejected(changed);
        }
        NS_TEST_EXPECT_MSG_EQ(DecodeTdpDataHeader(*wire, roster, roster[2], roster[1]).has_value(),
                              false,
                              "Incorrect previous hop accepted");
        NS_TEST_EXPECT_MSG_EQ(DecodeTdpDataHeader(*wire, roster, roster[0], roster[2]).has_value(),
                              false,
                              "Incorrect local receiver accepted");

        auto outbound = header;
        outbound.attempt = 65536;
        NS_TEST_EXPECT_MSG_EQ(EncodeTdpDataHeader(outbound, roster).has_value(),
                              false,
                              "Attempt overflow wrapped to u16");
        outbound = header;
        outbound.sequence = kTdpMaxSequence + 1;
        NS_TEST_EXPECT_MSG_EQ(EncodeTdpDataHeader(outbound, roster).has_value(),
                              false,
                              "Sequence overflow wrapped to u40");
        outbound = header;
        outbound.route = {roster[2]};
        outbound.hopLimit = 1;
        const auto direct = EncodeTdpDataHeader(outbound, roster);
        NS_TEST_ASSERT_MSG_EQ(direct.has_value(), true, "One-hop header rejected");
        NS_TEST_EXPECT_MSG_EQ(direct->size(), 44U, "Wrong one-hop header size");
        const auto decoded = DecodeTdpDataHeader(*direct, roster, roster[0], roster[2]);
        NS_TEST_EXPECT_MSG_EQ((decoded && decoded->header == outbound), true, "One-hop round trip");

        using namespace std::chrono_literals;
        constexpr auto maxMs = std::numeric_limits<std::uint32_t>::max();
        constexpr std::chrono::milliseconds maxLifetime(maxMs);
        NS_TEST_EXPECT_MSG_EQ((MakeTdpLifetimeMs(5s, 5s + 1ms + 999us) == 1U),
                              true,
                              "Wire lifetime must round down");
        NS_TEST_EXPECT_MSG_EQ((TdpExpiry(5s, 1) == 5s + 1ms), true, "Wrong absolute wire expiry");
        NS_TEST_EXPECT_MSG_EQ(MakeTdpLifetimeMs(5s, 5s + 999us).has_value(),
                              false,
                              "Sub-ms lifetime");
        NS_TEST_EXPECT_MSG_EQ(MakeTdpLifetimeMs(5s, 4s).has_value(), false, "Negative lifetime");
        NS_TEST_EXPECT_MSG_EQ((MakeTdpLifetimeMs(5s, 5s + maxLifetime) == maxMs),
                              true,
                              "Maximum lifetime rejected");
        NS_TEST_EXPECT_MSG_EQ(MakeTdpLifetimeMs(5s, 5s + maxLifetime + 1ms).has_value(),
                              false,
                              "Oversized lifetime accepted");
        NS_TEST_EXPECT_MSG_EQ(TdpExpiry(std::chrono::nanoseconds::max() - 1ns, 1).has_value(),
                              false,
                              "Simulation expiry overflow accepted");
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

class TulparDelTestSuite : public TestSuite
{
  public:
    TulparDelTestSuite()
        : TestSuite("tulpar-del", Type::UNIT)
    {
        AddTestCase(new TulparBundleQueuePriorityTestCase, Duration::QUICK);
        AddTestCase(new TulparTdpDataHeaderTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidTdpDataHeaderTestCase, Duration::QUICK);
        AddTestCase(new TulparDeliveryExpiryTestCase(DeliveryLifetime::State::Retrying),
                    Duration::QUICK);
        AddTestCase(new TulparDeliveryExpiryTestCase(DeliveryLifetime::State::Bundled),
                    Duration::QUICK);
        AddTestCase(new TulparDeliveredBeforeExpiryTestCase, Duration::QUICK);
    }
};

static TulparDelTestSuite g_tulparDelTestSuite; ///< Static instance of the suite.

} // namespace ns3::tulpar
