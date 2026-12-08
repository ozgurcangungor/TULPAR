/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-bundle-queue.h"
#include "tulpar-corrupted-copy-fact.h"
#include "tulpar-del.h"
#include "tulpar-persisted-list.h"
#include "tulpar-tdp-ack.h"
#include "tulpar-tdp-data-header.h"

// Use the shared Network Graph in the delivery reconnection test.
#include "tulpar-mesh-core.h"

#include "ns3/simulator.h"
#include "ns3/test.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <limits>
#include <numeric>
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
        const auto original = bundle.bytes;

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

/** Checks bundle admission when an expiry event is pending at the current time. */
class TulparExpiredBundleAdmissionTestCase : public TestCase
{
  public:
    /** Register the simultaneous admission and expiry case. */
    TulparExpiredBundleAdmissionTestCase()
        : TestCase("RSD-NET-05a refuse to store a bundle at lifetime expiry")
    {
    }

  private:
    /** Attempt storage first at the same timestamp as expiry. */
    void DoRun() override
    {
        using State = DeliveryLifetime::State;
        std::optional<DeliveryLifetime> delivery;
        QueuedBundle bundle{BundleKind::C1, std::chrono::nanoseconds{}, {12, 34}};
        const auto original = bundle.bytes;
        unsigned notices = 0;

        Simulator::ScheduleNow([&] {
            const bool held = delivery->HoldBundleIfDestinationAbsent(false, std::move(bundle));
            NS_TEST_EXPECT_MSG_EQ(held, false, "Stored a bundle whose lifetime had ended");
            NS_TEST_EXPECT_MSG_EQ((delivery->GetState() == State::Undeliverable),
                                  true,
                                  "Did not expire the queued delivery");
            NS_TEST_EXPECT_MSG_EQ((bundle.bytes == original), true, "Consumed the rejected bundle");
            NS_TEST_EXPECT_MSG_EQ(notices, 1U, "Missing expiry notification");
        });
        delivery.emplace(State::Queued, NanoSeconds(0), [&] { ++notices; });
        Simulator::Run();
        NS_TEST_EXPECT_MSG_EQ(notices, 1U, "Repeated the expiry notification");
        NS_TEST_EXPECT_MSG_EQ(delivery->ReleaseBundleIfDestinationPresent(true).has_value(),
                              false,
                              "Found a stored copy of an expired bundle");
    }

    /** Clear all remaining simulation events. */
    void DoTeardown() override
    {
        Simulator::Destroy();
    }
};

/** Checks the queued handoff when a route to the held destination becomes available. */
class TulparHeldBundleSourceRouteTestCase : public TestCase
{
  public:
    /** Register the reconnection and backpressure case. */
    TulparHeldBundleSourceRouteTestCase()
        : TestCase("RSD-NET-05b resume a held bundle over its destination source route")
    {
    }

  private:
    /** Decode the actual header at the first hop and verify the retained delivery metadata. */
    void DoRun() override
    {
        using namespace std::chrono_literals;
        using State = DeliveryLifetime::State;
        constexpr std::array roster{TdpNodeId{1}, TdpNodeId{2}, TdpNodeId{3}, TdpNodeId{4}};
        constexpr std::array route{roster[1], roster[2]};
        constexpr std::array wrongDestination{roster[1], roster[3]};
        constexpr std::array unknownHop{TdpNodeId{5}, roster[2]};
        const TdpDataHeader message{
            .source = roster[0],
            .destination = roster[2],
            .flow = 5,
            .sequence = 61,
            .attempt = 4,
            .kind = BundleKind::C2,
            .creationWindow = 3,
            .lifetimeMs = 10,
            .route = {},
        };
        QueuedBundle bundle{message.kind, 9ms, {12, 34, 56}};
        const auto originalBytes = bundle.bytes;
        unsigned notices = 0;
        DeliveryLifetime delivery(State::Queued, MilliSeconds(10), [&] { ++notices; });
        const bool held = delivery.HoldBundleIfDestinationAbsent(false, std::move(bundle));
        NS_TEST_ASSERT_MSG_EQ(held, true, "Could not hold the disconnected bundle");

        bool accept = false;
        bool sawQueued = false;
        bool sawOriginal = false;
        unsigned submissions = 0;
        std::optional<TdpDataHeader> received;
        const DeliveryLifetime::SourceRouteSubmitter submit = [&](auto wire, const auto& item) {
            ++submissions;
            sawQueued = delivery.GetState() == State::Queued;
            sawOriginal =
                item.kind == message.kind && item.deadline == 9ms && item.bytes == originalBytes;
            const auto decoded = DecodeTdpDataHeader(wire, roster, roster[0], roster[1]);
            received = decoded ? std::optional{decoded->header} : std::nullopt;
            return accept;
        };
        const auto missing = delivery.ResumeHeldBundleOnSourceRoute(message, {}, roster, submit);
        NS_TEST_EXPECT_MSG_EQ(missing, false, "Resumed while no route was available");
        const auto wrong =
            delivery.ResumeHeldBundleOnSourceRoute(message, wrongDestination, roster, submit);
        NS_TEST_EXPECT_MSG_EQ(wrong, false, "Released on a route to the wrong destination");
        const auto unknown =
            delivery.ResumeHeldBundleOnSourceRoute(message, unknownHop, roster, submit);
        NS_TEST_EXPECT_MSG_EQ(unknown, false, "Released on a route with an unknown hop");
        auto wrongClass = message;
        wrongClass.kind = BundleKind::C1;
        const auto mismatch =
            delivery.ResumeHeldBundleOnSourceRoute(wrongClass, route, roster, submit);
        NS_TEST_EXPECT_MSG_EQ(mismatch, false, "Changed the traffic class");
        NS_TEST_EXPECT_MSG_EQ(submissions, 0U, "An invalid route reached the sender");

        const auto rejected =
            delivery.ResumeHeldBundleOnSourceRoute(message, route, roster, submit);
        NS_TEST_EXPECT_MSG_EQ(rejected, false, "Ignored sender backpressure");
        NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == State::Bundled),
                              true,
                              "Lost the held state after rejection");

        // A failure raised before the sender takes the bundle.
        struct HandoffFailure
        {
        };

        bool caught = false;
        try
        {
            (void)delivery.ResumeHeldBundleOnSourceRoute(
                message,
                route,
                roster,
                [](auto, const auto&) -> bool { throw HandoffFailure{}; });
        }
        catch (const HandoffFailure&)
        {
            caught = true;
        }
        NS_TEST_EXPECT_MSG_EQ(caught, true, "Suppressed the sender exception");
        NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == State::Bundled),
                              true,
                              "Lost the held state after an exception");

        Simulator::Schedule(MilliSeconds(5), [&] {
            accept = true;
            const auto resumed =
                delivery.ResumeHeldBundleOnSourceRoute(message, route, roster, submit);
            NS_TEST_ASSERT_MSG_EQ(resumed, true, "Did not dispatch after the sender recovered");
            NS_TEST_EXPECT_MSG_EQ(sawQueued, true, "Sender was called before entering Queued");
            NS_TEST_EXPECT_MSG_EQ(sawOriginal, true, "Held bytes or deadline changed");
            auto expected = message;
            expected.route.assign(route.begin(), route.end());
            expected.hopLimit = 2;
            NS_TEST_EXPECT_MSG_EQ((received == expected), true, "Wrong canonical source route");
            NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == State::Queued),
                                  true,
                                  "A successful handoff did not stay queued");
            const auto duplicate =
                delivery.ResumeHeldBundleOnSourceRoute(message, route, roster, submit);
            NS_TEST_EXPECT_MSG_EQ(duplicate, false, "Resubmitted an already handed-off bundle");
            NS_TEST_EXPECT_MSG_EQ(submissions, 2U, "Unexpected number of sender invocations");
        });
        Simulator::Run();
        NS_TEST_EXPECT_MSG_EQ(notices, 1U, "The original lifetime did not apply after resumption");
    }

    /** Reset simulation state for the next case. */
    void DoTeardown() override
    {
        Simulator::Destroy();
    }
};

/** Checks that a recovered route at the lifetime boundary cannot dispatch a stale bundle. */
class TulparHeldBundleSourceRouteExpiryTestCase : public TestCase
{
  public:
    /** Register the same-time route and expiry case. */
    TulparHeldBundleSourceRouteExpiryTestCase()
        : TestCase("RSD-NET-05b reject a recovered source route at bundle expiry")
    {
    }

  private:
    /** Process reconnection before the scheduled expiry event at the same time. */
    void DoRun() override
    {
        using namespace std::chrono_literals;
        using State = DeliveryLifetime::State;
        constexpr std::array roster{TdpNodeId{1}, TdpNodeId{2}};
        constexpr std::array<TdpNodeId, 1> route{roster[1]};
        const TdpDataHeader message{
            .source = roster[0],
            .destination = roster[1],
            .sequence = 1,
            .lifetimeMs = 10,
            .route = {},
        };
        unsigned submissions = 0;
        unsigned notices = 0;
        std::optional<DeliveryLifetime> delivery;

        Simulator::Schedule(MilliSeconds(10), [&] {
            const auto sent = delivery->ResumeHeldBundleOnSourceRoute(message,
                                                                      route,
                                                                      roster,
                                                                      [&](auto, const auto&) {
                                                                          ++submissions;
                                                                          return true;
                                                                      });
            NS_TEST_EXPECT_MSG_EQ(sent, false, "Submitted at the expired deadline");
            NS_TEST_EXPECT_MSG_EQ((delivery->GetState() == State::Undeliverable),
                                  true,
                                  "Expiry did not take precedence");
        });
        delivery.emplace(State::Queued, MilliSeconds(10), [&] { ++notices; });
        const auto held =
            delivery->HoldBundleIfDestinationAbsent(false, {BundleKind::C1, 10ms, {12}});
        NS_TEST_ASSERT_MSG_EQ(held, true, "Could not hold the disconnected bundle");
        Simulator::Run();
        NS_TEST_EXPECT_MSG_EQ(submissions, 0U, "An expired bundle reached the sender");
        NS_TEST_EXPECT_MSG_EQ(notices, 1U, "Expiry posted other than one application notice");
    }

    /** Reset simulation state for the next case. */
    void DoTeardown() override
    {
        Simulator::Destroy();
    }
};

/** Checks graph reconnection through the M-COM and M-DEL source-route boundary. */
class TulparHeldBundleGraphReconnectionTestCase : public TestCase
{
  public:
    /** Register the graph-driven delivery case. */
    TulparHeldBundleGraphReconnectionTestCase()
        : TestCase("RSD-NET-05b resume held delivery after a reciprocal graph reconnection")
    {
    }

  private:
    /** Supply validated advertisements and decode the resumed TDP header at the first hop. */
    void DoRun() override
    {
        using namespace std::chrono_literals;
        using State = DeliveryLifetime::State;
        constexpr std::array roster{TdpNodeId{1}, TdpNodeId{2}, TdpNodeId{3}};
        constexpr std::array expectedPath{roster[1], roster[2]};
        constexpr std::array<std::uint8_t, 1> verifiedRecordFixture{1};
        MeshCore mesh(0);
        const auto advertise = [&](const TdpNodeId& origin,
                                   MeshCore::LinkStateNeighbors neighbors) {
            return mesh.RecordVerifiedLinkState(origin,
                                                1,
                                                std::move(neighbors),
                                                verifiedRecordFixture,
                                                [](auto) {});
        };
        NS_TEST_ASSERT_MSG_EQ(advertise(roster[0], {{roster[1], 20ms}}),
                              true,
                              "Source advertisement was rejected");
        NS_TEST_ASSERT_MSG_EQ(advertise(roster[1], {{roster[0], 20ms}, {roster[2], 20ms}}),
                              true,
                              "Relay advertisement was rejected");

        const TdpDataHeader message{
            .source = roster[0],
            .destination = roster[2],
            .sequence = 8,
            .kind = BundleKind::C2,
            .lifetimeMs = 20,
            .route = {},
        };
        QueuedBundle bundle{message.kind, 20ms, {11, 22}};
        const auto original = bundle.bytes;
        unsigned expired = 0;
        unsigned submissions = 0;
        DeliveryLifetime delivery(State::Queued, MilliSeconds(20), [&] { ++expired; });
        const auto held = delivery.HoldBundleIfDestinationAbsent(false, std::move(bundle));
        NS_TEST_ASSERT_MSG_EQ(held, true, "Disconnected bundle could not be held");
        const DeliveryLifetime::SourceRouteSubmitter submit = [&](auto wire, const auto& item) {
            ++submissions;
            const auto decoded = DecodeTdpDataHeader(wire, roster, roster[0], roster[1]);
            return delivery.GetState() == State::Queued && item.bytes == original && decoded &&
                   std::ranges::equal(decoded->header.route, expectedPath);
        };
        const auto resume = [&] {
            const auto now = MeshCore::LinkStateTime(Simulator::Now().GetNanoSeconds());
            const auto route = mesh.FindConfirmedPath(message.source, message.destination, now);
            return delivery.ResumeHeldBundleOnSourceRoute(message, route, roster, submit);
        };
        const auto disconnected = resume();
        NS_TEST_EXPECT_MSG_EQ(disconnected, false, "One-sided graph claim released the bundle");
        NS_TEST_EXPECT_MSG_EQ(submissions, 0U, "Submitted without a confirmed route");

        Simulator::Schedule(MilliSeconds(5), [&] {
            NS_TEST_ASSERT_MSG_EQ(advertise(roster[2], {{roster[1], 20ms}}),
                                  true,
                                  "Destination advertisement was rejected");
            const auto reconnected = resume();
            NS_TEST_ASSERT_MSG_EQ(reconnected, true, "Confirmed route did not resume the bundle");
            NS_TEST_EXPECT_MSG_EQ(submissions, 1U, "Expected one source-routed handoff");
            delivery.MarkDelivered();
        });
        Simulator::Run();
        NS_TEST_EXPECT_MSG_EQ((delivery.GetState() == State::Delivered),
                              true,
                              "The resumed delivery did not reach Delivered");
        NS_TEST_EXPECT_MSG_EQ(expired, 0U, "A completed delivery reported expiry");
    }

    /** Reset simulation state for subsequent cases. */
    void DoTeardown() override
    {
        Simulator::Destroy();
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
                 std::array{0U, 4U},  // Source absent from the roster.
                 std::array{13U, 0U}, // Zero attempt sequence.
                 std::array{64U, 1U}, // Claimed previous hop differs from the route.
                 std::array{72U, 0U}, // No hops.
                 std::array{73U, 3U}, // Repeated vehicle in the path.
                 std::array{89U, 0U}, // Expired hop limit.
                 std::array{89U, 2U}, // Hop limit exceeds remaining route.
                 std::array{90U, 2U}, // Out-of-bounds pointer.
                 std::array{90U, 0U}, // Pointer points to another reporter.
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

/** Reject a single invalid route member outside the receiving and sending hop positions. */
class TulparCorruptedCopyRouteMemberTestCase : public TestCase
{
  public:
    /** Register one named member restriction with its replacement identifier. */
    TulparCorruptedCopyRouteMemberTestCase(const char* name, std::uint8_t replacement)
        : TestCase(name),
          m_replacement(replacement)
    {
    }

  private:
    /** Replace only the final node, leaving the reporter, immediate sender and length intact. */
    void DoRun() override
    {
        constexpr std::array roster{TdpCopyNodeId{1},
                                    TdpCopyNodeId{2},
                                    TdpCopyNodeId{3},
                                    TdpCopyNodeId{4}};
        const CorruptedCopyContext context{roster[2], roster};
        const CorruptedCopyFact fact{{roster[0], 0, 1, 0},
                                     {},
                                     roster[1],
                                     {roster[1], roster[2], roster[3]},
                                     2,
                                     1};
        auto wire = EncodeCorruptedCopyFact(fact, context);
        NS_TEST_ASSERT_MSG_EQ((wire && DecodeCorruptedCopyFact(*wire, context) == fact),
                              true,
                              "Valid three-hop control did not decode");
        constexpr std::size_t finalNode = 89;
        (*wire)[finalNode] = m_replacement;
        NS_TEST_EXPECT_MSG_EQ(DecodeCorruptedCopyFact(*wire, context).has_value(),
                              false,
                              "Invalid final route member accepted");
    }

    std::uint8_t m_replacement; ///< Replacement vehicle ID's first byte.
};

/** Verify the count limit independently of membership and exact-length validation. */
class TulparCorruptedCopyRouteCountTestCase : public TestCase
{
  public:
    /** Register the correctly sized but over-range count case. */
    TulparCorruptedCopyRouteCountTestCase()
        : TestCase("RSD-SEC-05a I3 reject corrupted-copy count above 19 with matching length")
    {
    }

  private:
    /** Keep the exact body length for the count on the wire in each fixture. */
    void DoRun() override
    {
        constexpr std::size_t countOffset = 72;
        constexpr std::size_t fixedBytes = 75;
        constexpr std::size_t nodeBytes = 8;
        crypto::Bytes valid(fixedBytes + 19 * nodeBytes);
        valid[countOffset] = 19;
        NS_TEST_EXPECT_MSG_EQ((detail::ReadCorruptedCopyRouteCount(valid) == 19),
                              true,
                              "Could not read the count at the limit");

        // The count parser checks the fit before route membership; a valid roster cannot
        // supply a distinct 20th hop after the source, so test that wire limit here.
        auto oversized = valid;
        oversized.resize(fixedBytes + 20 * nodeBytes);
        oversized[countOffset] = 20;
        NS_TEST_EXPECT_MSG_EQ(detail::ReadCorruptedCopyRouteCount(oversized).has_value(),
                              false,
                              "Accepted a complete layout with too many hops");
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
        AddTestCase(new TulparPersistedListTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidPersistedListTestCase, Duration::QUICK);
        AddTestCase(new TulparDeliveredBeforeExpiryTestCase, Duration::QUICK);
        AddTestCase(new TulparDisconnectedBundleTestCase(BundleKind::C1), Duration::QUICK);
        AddTestCase(new TulparDisconnectedBundleTestCase(BundleKind::C2), Duration::QUICK);
        AddTestCase(new TulparDisconnectedBundleExpiryTestCase, Duration::QUICK);
        AddTestCase(new TulparExpiredBundleAdmissionTestCase, Duration::QUICK);
        AddTestCase(new TulparHeldBundleSourceRouteTestCase, Duration::QUICK);
        AddTestCase(new TulparHeldBundleSourceRouteExpiryTestCase, Duration::QUICK);
        AddTestCase(new TulparHeldBundleGraphReconnectionTestCase, Duration::QUICK);
        AddTestCase(new TulparTdpAckRoundTripTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidTdpAckTestCase, Duration::QUICK);
        AddTestCase(new TulparCorruptedCopyFactTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidCorruptedCopyFactTestCase, Duration::QUICK);
        AddTestCase(new TulparCorruptedCopyRouteMemberTestCase(
                        "RSD-SEC-05a I3 reject original source in corrupted-copy route",
                        1),
                    Duration::QUICK);
        AddTestCase(new TulparCorruptedCopyRouteMemberTestCase(
                        "RSD-SEC-05a I3 reject unknown hop in corrupted-copy route",
                        5),
                    Duration::QUICK);
        AddTestCase(new TulparCorruptedCopyRouteCountTestCase, Duration::QUICK);
    }
};

static TulparDelTestSuite g_tulparDelTestSuite; ///< Static instance of the suite.

} // namespace ns3::tulpar
