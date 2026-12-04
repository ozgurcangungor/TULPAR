/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-bundle-queue.h"
#include "tulpar-del.h"
#include "tulpar-tdp-ack.h"

#include "ns3/simulator.h"
#include "ns3/test.h"

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <utility>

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

/** Checks canonical TDP ACK bytes, session authentication, and counter allocation. */
class TulparTdpAckRoundTripTestCase : public TestCase
{
  public:
    /** Register the end-to-end authentication test. */
    TulparTdpAckRoundTripTestCase()
        : TestCase("RSD-CRY-01c RSD-CRY-01g TDP ACK canonical bytes and counter exhaustion")
    {
    }

  private:
    /** Check both wire limits, range coalescing, and separate IVs for repeated ACK content. */
    void DoRun() override
    {
        const crypto::Bytes key(crypto::kAesGcmKeySize, 0x33);
        const TdpAckSession session{key, 7, true};
        constexpr auto lastSequence = (std::uint64_t{1} << 40) - 1;
        constexpr std::uint64_t firstCounter = 0x0102030405060708ULL;
        std::uint64_t next = firstCounter;
        const auto allocate = [&]() -> std::optional<std::uint64_t> { return next++; };
        const TdpAck fields{0x12,
                            7,
                            {{10, 11}, {12, 14}, {lastSequence, lastSequence}},
                            TdpAckCode::Accepted};
        // AES-GCM tag independently calculated with the .NET implementation for the ACK IV.
        constexpr std::array<std::uint8_t, 52> expected{
            0x12, 0,    0,    0,    0,    7,    2,    0,    0,    0,    0,    10,   0,
            0,    0,    0,    14,   0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
            0xFF, 1,    1,    2,    3,    4,    5,    6,    7,    8,    0x77, 0x7f, 0x16,
            0xd0, 0x8b, 0x28, 0x29, 0x23, 0xa1, 0x2c, 0xc6, 0x96, 0xdc, 0x8d, 0x06, 0x76,
        };
        const auto first = SealTdpAck(fields, session, allocate);
        NS_TEST_ASSERT_MSG_EQ(first.has_value(), true, "Could not seal ACK fixture");
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(*first, expected), true, "Noncanonical ACK bytes");
        const auto decoded = OpenTdpAck(*first, session, std::nullopt);
        NS_TEST_ASSERT_MSG_EQ(decoded.has_value(), true, "Canonical ACK was not authenticated");
        const TdpAck canonical{0x12,
                               7,
                               {{10, 14}, {lastSequence, lastSequence}},
                               TdpAckCode::Accepted};
        NS_TEST_EXPECT_MSG_EQ((decoded->fields == canonical), true, "Wrong decoded receipt fields");
        NS_TEST_EXPECT_MSG_EQ(decoded->counter, firstCounter, "Wrong acknowledgment counter");

        const auto second = SealTdpAck(fields, session, allocate);
        NS_TEST_ASSERT_MSG_EQ(second.has_value(), true, "Could not seal a second acknowledgment");
        NS_TEST_EXPECT_MSG_EQ(
            std::ranges::equal(std::span(*first).last<16>(), std::span(*second).last<16>()),
            false,
            "Repeated receipt reused its tag despite the new counter");
        const auto advanced = OpenTdpAck(*second, session, decoded->counter);
        NS_TEST_ASSERT_MSG_EQ(advanced.has_value(), true, "Could not authenticate the next ACK");
        NS_TEST_EXPECT_MSG_EQ(advanced->counter, (firstCounter + 1), "Counter did not advance");
        NS_TEST_EXPECT_MSG_EQ(OpenTdpAck(*first, session, advanced->counter).has_value(),
                              false,
                              "Accepted an older authenticated ACK");

        TdpAck full{0, 0, {}, TdpAckCode::RejectedPolicy};
        for (std::uint64_t i = 0; i < 32; ++i)
        {
            full.selective.push_back({1 + 2 * i, 1 + 2 * i});
        }
        const auto largest = SealTdpAck(full, session, allocate);
        NS_TEST_ASSERT_MSG_EQ(largest.has_value(), true, "Maximum range count rejected");
        NS_TEST_EXPECT_MSG_EQ(largest->size(), 352U, "Wrong largest receipt size");
        const auto decodedFull = OpenTdpAck(*largest, session, advanced->counter);
        NS_TEST_EXPECT_MSG_EQ((decodedFull && decodedFull->fields == full),
                              true,
                              "Maximum round trip");

        std::optional<std::uint64_t> lastCounter = std::numeric_limits<std::uint64_t>::max();
        const auto allocateLast = [&] { return std::exchange(lastCounter, std::nullopt); };
        const TdpAck empty{0, 0, {}, TdpAckCode::Arrived};
        const auto last = SealTdpAck(empty, session, allocateLast);
        NS_TEST_ASSERT_MSG_EQ(last.has_value(), true, "Last counter was not usable");
        NS_TEST_EXPECT_MSG_EQ(last->size(), 32U, "Wrong empty-prefix ACK size");
        const auto opened = OpenTdpAck(*last, session, std::nullopt);
        NS_TEST_EXPECT_MSG_EQ((opened && opened->fields == empty &&
                               opened->counter == std::numeric_limits<std::uint64_t>::max()),
                              true,
                              "Largest counter or empty prefix did not round trip");
        NS_TEST_EXPECT_MSG_EQ(SealTdpAck(empty, session, allocateLast).has_value(),
                              false,
                              "Counter exhaustion produced another frame");
    }
};

/** Checks ACK integrity, replay rejection and canonical fields even under a valid tag. */
class TulparInvalidTdpAckTestCase : public TestCase
{
  public:
    /** Register the malformed input and authentication test. */
    TulparInvalidTdpAckTestCase()
        : TestCase("RSD-CRY-01c RSD-CRY-01g reject malformed or replayed TDP ACKs")
    {
    }

  private:
    /** Check malformed producer inputs, wire sizes, replay, and authenticated malformed ranges. */
    void DoRun() override
    {
        const crypto::Bytes key(crypto::kAesGcmKeySize, 0x44);
        const TdpAckSession session{key, 7, true};
        std::uint64_t next = 0;
        const auto allocate = [&]() -> std::optional<std::uint64_t> { return next++; };
        const TdpAck fields{2, 4, {{10, 11}, {15, 16}}, TdpAckCode::RejectedUnauthorized};
        const auto reply = SealTdpAck(fields, session, allocate);
        NS_TEST_ASSERT_MSG_EQ(reply.has_value(), true, "Could not build the reference receipt");
        const auto valid = OpenTdpAck(*reply, session, std::nullopt);
        NS_TEST_ASSERT_MSG_EQ((valid && valid->fields == fields && valid->counter == 0),
                              true,
                              "Reference receipt with counter zero did not authenticate");
        NS_TEST_EXPECT_MSG_EQ(OpenTdpAck(*reply, session, 0).has_value(), false, "Replay accepted");

        const auto rejected = [&](crypto::ByteView body) {
            NS_TEST_EXPECT_MSG_EQ(OpenTdpAck(body, session, std::nullopt).has_value(),
                                  false,
                                  "Accepted a malformed or unverified ACK");
        };
        rejected(crypto::ByteView(*reply).first(31));
        rejected(crypto::ByteView(*reply).first(reply->size() - 1));
        auto changed = *reply;
        changed.push_back(0);
        rejected(changed);
        for (const auto offset : {0U, 20U, 35U, 51U})
        {
            changed = *reply;
            changed[offset] ^= 1;
            rejected(changed);
        }
        changed = *reply;
        changed[6] = 33;
        rejected(changed);
        auto otherSession = session;
        otherSession.fromResponder = false;
        NS_TEST_EXPECT_MSG_EQ(OpenTdpAck(*reply, otherSession, std::nullopt).has_value(),
                              false,
                              "Wrong direction accepted");
        otherSession = session;
        otherSession.acknowledgingPosition = 8;
        NS_TEST_EXPECT_MSG_EQ(OpenTdpAck(*reply, otherSession, std::nullopt).has_value(),
                              false,
                              "Wrong acknowledging endpoint accepted");
        const crypto::Bytes wrongKey(crypto::kAesGcmKeySize, 0x55);
        otherSession = session;
        otherSession.key = wrongKey;
        NS_TEST_EXPECT_MSG_EQ(OpenTdpAck(*reply, otherSession, std::nullopt).has_value(),
                              false,
                              "Wrong directional key accepted");

        // Authenticate malformed layouts as the fixture sender to exercise parsing beyond tags.
        for (const auto& [offset, byte] : std::array{
                 std::array{16U, 9U},  // Reversed first range.
                 std::array{21U, 4U},  // Unsorted second range, inside the cumulative prefix.
                 std::array{21U, 11U}, // Overlapping second range.
                 std::array{21U, 12U}, // Adjacent second range must have been coalesced.
                 std::array{26U, 14U}, // Reversed second range.
                 std::array{27U, 5U},  // Undefined disposition.
             })
        {
            changed = *reply;
            changed[offset] = static_cast<std::uint8_t>(byte);
            const auto aad = std::span(changed).first(36);
            // Use a fresh counter for each signed reference frame, including malformed ones.
            changed[35] = static_cast<std::uint8_t>(next++);
            const std::array<std::uint8_t, 12> iv{3, 1, 0, 7, 0, 0, 0, 0, 0, 0, 0, changed[35]};
            const auto tag = crypto::Aes256GcmSeal(key, iv, aad, {});
            NS_TEST_ASSERT_MSG_EQ(tag.has_value(),
                                  true,
                                  "Could not authenticate malformed fixture");
            std::ranges::copy(*tag, changed.begin() + 36);
            rejected(changed);
        }

        const auto before = next;
        auto malformed = fields;
        malformed.selective = {{15, 16}, {10, 11}};
        NS_TEST_EXPECT_MSG_EQ(SealTdpAck(malformed, session, allocate).has_value(),
                              false,
                              "Unsorted outbound ranges accepted");
        malformed = fields;
        malformed.cumulative = std::uint64_t{1} << 40;
        NS_TEST_EXPECT_MSG_EQ(SealTdpAck(malformed, session, allocate).has_value(),
                              false,
                              "Out-of-range cumulative sequence wrapped");
        malformed = fields;
        malformed.selective.clear();
        for (std::uint64_t i = 0; i < 33; ++i)
        {
            malformed.selective.push_back({5 + 2 * i, 5 + 2 * i});
        }
        NS_TEST_EXPECT_MSG_EQ(SealTdpAck(malformed, session, allocate).has_value(),
                              false,
                              "Oversized selective acknowledgment list accepted");
        NS_TEST_EXPECT_MSG_EQ(next, before, "Invalid input consumed a counter");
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
        AddTestCase(new TulparDeliveryExpiryTestCase(DeliveryLifetime::State::Retrying),
                    Duration::QUICK);
        AddTestCase(new TulparTdpAckRoundTripTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidTdpAckTestCase, Duration::QUICK);
        AddTestCase(new TulparDeliveryExpiryTestCase(DeliveryLifetime::State::Bundled),
                    Duration::QUICK);
        AddTestCase(new TulparDeliveredBeforeExpiryTestCase, Duration::QUICK);
    }
};

static TulparDelTestSuite g_tulparDelTestSuite; ///< Static instance of the suite.

} // namespace ns3::tulpar
