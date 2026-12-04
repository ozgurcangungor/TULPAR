/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-hop-retry.h"
#include "tulpar-mesh-core.h"
#include "tulpar-telemetry-body.h"

#include "ns3/nstime.h"
#include "ns3/simulator.h"
#include "ns3/test.h"

#include <array>
#include <cstddef>
#include <limits>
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

/** Verified roster, clear frame header and deterministic hop keys for telemetry tests. */
struct TelemetryFixture
{
    /** Build a broadcast from roster position 8 with the first and last vehicles as recipients. */
    TelemetryFixture()
    {
        for (std::size_t i = 0; i < roster.size(); ++i)
        {
            roster[i][0] = static_cast<std::uint8_t>(i + 1);
        }
        header[0] = 1;
        header[1] = 6;
        header[2] = roster[8][0];
        std::fill_n(header.begin() + 10, 8, 0xFF);
        header[25] = 42;
        header[33] = 65;
        header[35] = 1;
        hopKeys.front() = firstKey;
        hopKeys.back() = lastKey;
    }

    std::array<TelemetryNodeId, 20> roster{};         ///< Vehicle IDs in signed roster order.
    std::array<std::uint8_t, 36> header{};            ///< Clear broadcast prefix, without the tag.
    crypto::Bytes firstKey = crypto::Bytes(32, 0xA1); ///< Hop key for position 0.
    crypto::Bytes lastKey = crypto::Bytes(32, 0xB2);  ///< Hop key for position 19.
    std::array<crypto::ByteView, 20> hopKeys{};       ///< One optional key per roster position.
};

/** Checks the canonical own-state bytes and authenticated recipient ordering. */
class TulparTelemetryRoundTripTestCase : public TestCase
{
  public:
    /** Register the canonical round-trip check. */
    TulparTelemetryRoundTripTestCase()
        : TestCase("RSD-CRY-01d Table 4.29 telemetry round trip and recipient MACs")
    {
    }

  private:
    /** Exercise signed coordinates, both velocity extrema, and the available roster widths. */
    void DoRun() override
    {
        const TelemetryFixture fixture;
        constexpr TelemetryState state{
            {std::numeric_limits<std::int32_t>::min(),
             0x01020304,
             std::numeric_limits<std::int32_t>::max()},
            {std::numeric_limits<std::int16_t>::min(), 0, std::numeric_limits<std::int16_t>::max()},
            100,
            7,
        };
        const auto wire =
            EncodeTelemetryBody(state, fixture.roster, fixture.header, fixture.hopKeys);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not encode the reference telemetry");
        constexpr std::array<std::uint8_t, 23> payloadPrefix{
            0x80, 0, 0,    0, 1,    2,    3,   4, 0x7F, 0xFF, 0xFF, 0xFF,
            0,    0, 0x80, 0, 0xFF, 0xFF, 100, 7, 0x80, 0,    0x10,
        };
        // Independently calculated HMAC-SHA-384 truncations in roster order.
        constexpr std::array<std::uint8_t, 16> macs{
            0x26,
            0x14,
            0x9d,
            0x9b,
            0x67,
            0x43,
            0x5c,
            0x9e,
            0xa1,
            0x04,
            0x9f,
            0x38,
            0xfb,
            0x17,
            0xd5,
            0xbb,
        };
        crypto::Bytes expected(payloadPrefix.begin(), payloadPrefix.end());
        expected.resize(150);
        expected.insert(expected.end(), macs.begin(), macs.end());
        NS_TEST_EXPECT_MSG_EQ((*wire == expected), true, "Incorrect canonical body bytes or MACs");
        const auto first =
            VerifyTelemetryBody(*wire, fixture.roster, fixture.header, 0, fixture.firstKey);
        const auto last =
            VerifyTelemetryBody(*wire, fixture.roster, fixture.header, 19, fixture.lastKey);
        NS_TEST_EXPECT_MSG_EQ((first == state && last == state), true, "Receiver MAC failed");

        for (const auto size : {1U, 8U, 9U, 16U, 17U, 20U})
        {
            const auto roster = TelemetryRoster(fixture.roster).first(size);
            auto header = fixture.header;
            header[2] = roster.front()[0];
            std::vector<crypto::ByteView> hopKeys(size, fixture.firstKey);
            hopKeys.front() = {};
            const auto encoded = EncodeTelemetryBody(state, roster, header, hopKeys);
            NS_TEST_ASSERT_MSG_EQ(encoded.has_value(), true, "Valid roster size rejected");
            NS_TEST_EXPECT_MSG_EQ(encoded->size(), (150 + 8 * (size - 1)), "Invalid body length");
            const auto decoded = DecodeTelemetryBody(*encoded, roster, header);
            NS_TEST_ASSERT_MSG_EQ(decoded.has_value(), true, "Canonical body rejected");
            NS_TEST_EXPECT_MSG_EQ((decoded->state == state), true, "Changed own-state fields");
            NS_TEST_EXPECT_MSG_EQ(decoded->recipients.count(), (size - 1), "Wrong recipient count");
            NS_TEST_EXPECT_MSG_EQ(decoded->recipients.test(0), false, "Sender has a MAC");
            for (std::size_t i = 1; i < size; ++i)
            {
                const auto verified =
                    VerifyTelemetryBody(*encoded, roster, header, i, fixture.firstKey);
                NS_TEST_EXPECT_MSG_EQ((verified == state),
                                      true,
                                      "Incorrect MAC for roster position");
            }
        }
    }
};

/** Checks malformed telemetry and preserves separate receiver authentication. */
class TulparInvalidTelemetryTestCase : public TestCase
{
  public:
    /** Register rejection and binding checks. */
    TulparInvalidTelemetryTestCase()
        : TestCase("RSD-CRY-01d Table 4.29 reject malformed or unauthenticated telemetry")
    {
    }

  private:
    /** Exercise exact sizes, reserved bits, and MAC binding to header, state and recipient. */
    void DoRun() override
    {
        const TelemetryFixture fixture;
        const auto wire = EncodeTelemetryBody({}, fixture.roster, fixture.header, fixture.hopKeys);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not build telemetry fixture");
        const auto expectMalformed = [&](crypto::ByteView body) {
            const auto parsed = DecodeTelemetryBody(body, fixture.roster, fixture.header);
            NS_TEST_EXPECT_MSG_EQ(parsed.has_value(), false, "Accepted malformed telemetry body");
        };
        expectMalformed(crypto::ByteView(*wire).first(149));
        expectMalformed(crypto::ByteView(*wire).first(wire->size() - 1));
        auto changed = *wire;
        changed.push_back(0);
        expectMalformed(changed);
        for (auto [offset, value] : std::array{
                 std::array{18U, 101U}, // Energy range.
                 std::array{19U, 8U},   // Reserved safety bit.
                 std::array{21U, 128U}, // Sender bit at roster position 8.
                 std::array{22U, 17U},  // Unused low bitmap bit.
                 std::array{149U, 1U},  // Nonzero reserved padding.
             })
        {
            changed = *wire;
            changed[offset] = static_cast<std::uint8_t>(value);
            expectMalformed(changed);
        }

        auto header = fixture.header;
        header[2] = 0;
        const auto unknown = DecodeTelemetryBody(*wire, fixture.roster, header);
        NS_TEST_EXPECT_MSG_EQ(unknown.has_value(), false, "Accepted a sender outside the roster");
        const auto shortHeader =
            DecodeTelemetryBody(*wire, fixture.roster, crypto::ByteView(fixture.header).first(35));
        NS_TEST_EXPECT_MSG_EQ(shortHeader.has_value(), false, "Accepted a truncated header");
        auto keys = fixture.hopKeys;
        keys[8] = fixture.firstKey;
        const auto self = EncodeTelemetryBody({}, fixture.roster, fixture.header, keys);
        NS_TEST_EXPECT_MSG_EQ(self.has_value(), false, "Producer listed itself as recipient");
        keys[8] = {};
        keys[0] = crypto::ByteView(fixture.firstKey).first(31);
        const auto badKey = EncodeTelemetryBody({}, fixture.roster, fixture.header, keys);
        NS_TEST_EXPECT_MSG_EQ(badKey.has_value(), false, "Producer accepted a short hop key");

        const auto expectBadMac = [&](crypto::ByteView body,
                                      TelemetryRoster roster,
                                      crypto::ByteView prefix,
                                      std::size_t recipient,
                                      crypto::ByteView key) {
            const auto verified = VerifyTelemetryBody(body, roster, prefix, recipient, key);
            NS_TEST_EXPECT_MSG_EQ(verified.has_value(), false, "Accepted incorrect or absent MAC");
        };
        expectBadMac(*wire, fixture.roster, fixture.header, 0, fixture.lastKey);
        expectBadMac(*wire, fixture.roster, fixture.header, 1, fixture.firstKey);
        header = fixture.header;
        ++header[25];
        expectBadMac(*wire, fixture.roster, header, 0, fixture.firstKey);
        auto roster = fixture.roster;
        roster[0][0] = 21;
        expectBadMac(*wire, roster, fixture.header, 0, fixture.firstKey);
        for (const auto offset : {0U, 150U})
        {
            changed = *wire;
            changed[offset] ^= 1;
            expectBadMac(changed, fixture.roster, fixture.header, 0, fixture.firstKey);
        }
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
        AddTestCase(new TulparTelemetryRoundTripTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidTelemetryTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryAckTestCase, Duration::QUICK);
    }
};

static TulparComTestSuite g_tulparComTestSuite;

} // namespace ns3::tulpar
