/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-hop-retry.h"
#include "tulpar-link-measurement-fact.h"
#include "tulpar-mesh-core.h"
#include "tulpar-overlay-hop-ack.h"

#include "ns3/nstime.h"
#include "ns3/simulator.h"
#include "ns3/test.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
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

/** Verifies the canonical link-measurement body used by the I2 signed-record boundary. */
class TulparLinkMeasurementRoundTripTestCase : public TestCase
{
  public:
    /** Register the wire-byte and round-trip check. */
    TulparLinkMeasurementRoundTripTestCase()
        : TestCase("RSD-NET-02a I2 canonical link-measurement fact round trip")
    {
    }

  private:
    /** Check the two direction fields, completed windows and optional SNR. */
    void DoRun() override
    {
        constexpr std::array roster{
            LinkMeasurementNodeId{1},
            LinkMeasurementNodeId{0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18},
        };
        const LinkMeasurementContext context{roster[0], 6, roster};
        LinkMeasurementFact fact{roster[1], 2, {258, 128, 0x0204}, {259, 171, 0x0184}, -123};
        constexpr std::array<std::uint8_t, 35> expected{
            0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0, 0,   0, 2, 0, 0,    1, 2,    0,    0,
            0,    128,  0,    0,    1,    3,    0,    0,    0, 171, 2, 4, 1, 0x84, 1, 0x7F, 0x85,
        };
        const auto wire = EncodeLinkMeasurementFact(fact, context);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not encode a completed measurement");
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(*wire, expected), true, "Noncanonical I2 body");
        NS_TEST_EXPECT_MSG_EQ((DecodeLinkMeasurementFact(*wire, context) == fact),
                              true,
                              "Link-measurement fields did not round trip");
        const LinkMeasurementContext later{roster[0], 7, roster};
        NS_TEST_EXPECT_MSG_EQ((DecodeLinkMeasurementFact(*wire, later) == fact),
                              true,
                              "Later publication rejected an earlier measurement");

        for (const auto snr :
             {std::numeric_limits<std::int16_t>::min(), std::numeric_limits<std::int16_t>::max()})
        {
            fact.meanInboundSnrCentiDb = snr;
            const auto bound = EncodeLinkMeasurementFact(fact, context);
            NS_TEST_ASSERT_MSG_EQ(bound.has_value(), true, "Valid SNR bound rejected");
            NS_TEST_EXPECT_MSG_EQ((DecodeLinkMeasurementFact(*bound, context) == fact),
                                  true,
                                  "SNR bound did not round trip");
            const auto byte = snr < 0 ? 0U : 0xFFU;
            NS_TEST_EXPECT_MSG_EQ(static_cast<unsigned>((*bound)[33]), byte, "Wrong SNR high byte");
            NS_TEST_EXPECT_MSG_EQ(static_cast<unsigned>((*bound)[34]), byte, "Wrong SNR low byte");
        }

        constexpr auto maxCount = std::numeric_limits<std::uint32_t>::max();
        constexpr auto saturated = std::numeric_limits<std::uint16_t>::max();
        const LinkMeasurementContext finalWindow{roster[0], maxCount, roster};
        fact.measurementWindow = maxCount / 2 - 1;
        fact.outbound = {maxCount, maxCount, 256};
        fact.inbound = {maxCount, 0, saturated};
        fact.meanInboundSnrCentiDb.reset();
        const auto withoutSnr = EncodeLinkMeasurementFact(fact, finalWindow);
        NS_TEST_ASSERT_MSG_EQ(withoutSnr.has_value(), true, "Valid maximum counters rejected");
        NS_TEST_EXPECT_MSG_EQ(withoutSnr->size(), 33U, "Unexpected SNR bytes without a sample");
        NS_TEST_EXPECT_MSG_EQ((DecodeLinkMeasurementFact(*withoutSnr, finalWindow) == fact),
                              true,
                              "Missing sample or maximum counters did not round trip");
    }
};

/** Checks malformed I2 link-measurement facts before they reach the record boundary. */
class TulparInvalidLinkMeasurementTestCase : public TestCase
{
  public:
    /** Register the wire and range rejection check. */
    TulparInvalidLinkMeasurementTestCase()
        : TestCase("RSD-NET-02a I2 reject malformed link-measurement facts")
    {
    }

  private:
    /** Reject invalid context, sizes, counters, ETX, and the optional SNR encoding. */
    void DoRun() override
    {
        constexpr std::array roster{LinkMeasurementNodeId{1}, LinkMeasurementNodeId{2}};
        const LinkMeasurementContext context{roster[0], 6, roster};
        const LinkMeasurementFact fact{roster[1], 2, {3, 2, 384}, {5, 4, 320}, 0};
        const auto wire = EncodeLinkMeasurementFact(fact, context);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not make the reference body");
        const auto checkRejected = [&](std::span<const std::uint8_t> bytes) {
            NS_TEST_EXPECT_MSG_EQ(DecodeLinkMeasurementFact(bytes, context).has_value(),
                                  false,
                                  "Accepted malformed link-measurement body");
        };
        for (const auto size : {0U, 32U, 33U, 34U})
        {
            checkRejected(std::span(*wire).first(size));
        }
        auto changed = *wire;
        changed.push_back(0);
        checkRejected(changed);
        for (const auto& [offset, byte] : std::array{
                 std::array{0U, 1U},  // Measuring vehicle names itself.
                 std::array{0U, 3U},  // Unknown vehicle.
                 std::array{11U, 3U}, // Measurement ends after the record window starts.
                 std::array{19U, 4U}, // Outbound RX exceeds TX.
                 std::array{27U, 6U}, // Inbound RX exceeds TX.
                 std::array{27U, 0U}, // No inbound RX with unsaturated ETX.
                 std::array{28U, 0U}, // Outbound ETX below 1.0.
                 std::array{30U, 0U}, // Inbound ETX below 1.0.
                 std::array{32U, 0U}, // Absent SNR carries trailing bytes.
                 std::array{32U, 2U}, // Undefined presence flag.
             })
        {
            changed = *wire;
            changed[offset] = static_cast<std::uint8_t>(byte);
            checkRejected(changed);
        }
        const LinkMeasurementContext early{roster[0], 5, roster};
        NS_TEST_EXPECT_MSG_EQ(DecodeLinkMeasurementFact(*wire, early).has_value(),
                              false,
                              "Compared window indices instead of mission times");
        const LinkMeasurementContext unknownOrigin{{3}, 6, roster};
        NS_TEST_EXPECT_MSG_EQ(EncodeLinkMeasurementFact(fact, unknownOrigin).has_value(),
                              false,
                              "Unknown record origin encoded");

        auto overflow = fact;
        overflow.outbound.sent = std::uint64_t{1} << 32;
        NS_TEST_EXPECT_MSG_EQ(EncodeLinkMeasurementFact(overflow, context).has_value(),
                              false,
                              "Outbound TX overflow wrapped");
        overflow = fact;
        overflow.inbound.received = std::uint64_t{1} << 32;
        NS_TEST_EXPECT_MSG_EQ(EncodeLinkMeasurementFact(overflow, context).has_value(),
                              false,
                              "Inbound RX overflow wrapped");
        overflow = fact;
        constexpr auto largest = std::numeric_limits<std::uint32_t>::max();
        const LinkMeasurementContext finalWindow{roster[0], largest, roster};
        overflow.measurementWindow = largest / 2;
        NS_TEST_EXPECT_MSG_EQ(EncodeLinkMeasurementFact(overflow, finalWindow).has_value(),
                              false,
                              "Measurement extends past the maximum record window");
        overflow.measurementWindow = largest;
        NS_TEST_EXPECT_MSG_EQ(EncodeLinkMeasurementFact(overflow, finalWindow).has_value(),
                              false,
                              "Largest measurement window wrapped while converting to time");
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

/** Checks the canonical wire layout and every valid ACK fragment count. */
class TulparHopAckRoundTripTestCase : public TestCase
{
  public:
    /** Register the Hop ACK body layout test. */
    TulparHopAckRoundTripTestCase()
        : TestCase("RSD-NET-01d Hop ACK body matches canonical bytes and round-trips")
    {
    }

  private:
    /** Check a golden wire vector and the size boundaries for counts 1 through 255. */
    void DoRun() override
    {
        HopAckBody sample{0x0123456789ABCDEFULL, 9, {}};
        sample.acknowledged.set(0).set(7).set(8);
        const std::vector<std::uint8_t>
            golden{0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, 0x09, 0x81, 0x80};
        const auto encodedSample = EncodeHopAckBody(sample);
        NS_TEST_ASSERT_MSG_EQ(encodedSample.has_value(), true, "A valid Hop ACK failed to encode");
        NS_TEST_EXPECT_MSG_EQ((*encodedSample == golden), true, "Noncanonical Hop ACK bytes");
        const auto decodedSample = DecodeHopAckBody(golden);
        NS_TEST_ASSERT_MSG_EQ(decodedSample.has_value(), true, "The golden vector was rejected");
        NS_TEST_EXPECT_MSG_EQ((*decodedSample == sample), true, "Incorrect message or bitmap");

        for (unsigned count = 1; count <= 255; ++count)
        {
            const std::uint64_t messageId = count % 2 == 0 ? 0 : 0xFFFFFFFFFFFFFFFFULL;
            HopAckBody ack{messageId, static_cast<std::uint8_t>(count), {}};
            ack.acknowledged.set(0).set(count - 1);
            const auto encoded = EncodeHopAckBody(ack);
            NS_TEST_ASSERT_MSG_EQ(encoded.has_value(), true, "Valid fragment count was rejected");
            NS_TEST_EXPECT_MSG_EQ(encoded->size(),
                                  9U + (count + 7U) / 8U,
                                  "Bitmap was not encoded at its exact width");
            const auto decoded = DecodeHopAckBody(*encoded);
            NS_TEST_ASSERT_MSG_EQ(decoded.has_value(), true, "Canonical body did not decode");
            NS_TEST_EXPECT_MSG_EQ((*decoded == ack), true, "Round trip changed the ACK");
        }
    }
};

/** Checks that the encoder and decoder reject malformed acknowledgment bodies. */
class TulparHopAckMalformedBodyTestCase : public TestCase
{
  public:
    /** Register the wrong-size and noncanonical bitmap test. */
    TulparHopAckMalformedBodyTestCase()
        : TestCase("RSD-NET-01d reject malformed Hop ACK sizes and bitmaps")
    {
    }

  private:
    /** Reject truncated, trailing, zero-count, empty and out-of-range acknowledgments. */
    void DoRun() override
    {
        const std::vector<std::uint8_t> valid{0, 0, 0, 0, 0, 0, 0, 42, 9, 0x80, 0x80};
        for (std::size_t size = 0; size < valid.size(); ++size)
        {
            const auto decoded = DecodeHopAckBody({valid.data(), size});
            NS_TEST_EXPECT_MSG_EQ(decoded.has_value(), false, "Truncated body was accepted");
        }

        auto malformed = valid;
        malformed.push_back(0);
        CheckRejected(malformed, "Trailing byte was accepted");

        malformed = valid;
        malformed[8] = 0;
        malformed.pop_back();
        CheckRejected(malformed, "Zero fragment count was accepted");

        malformed = valid;
        malformed[8] = 17;
        CheckRejected(malformed, "Bitmap width did not agree with the fragment count");

        malformed = valid;
        malformed.back() = 0x81;
        CheckRejected(malformed, "Nonzero low padding bits were accepted");

        malformed = valid;
        malformed[9] = 0;
        malformed[10] = 0;
        CheckRejected(malformed, "Empty bitmap was accepted");

        HopAckBody invalid{42, 0, {}};
        invalid.acknowledged.set(0);
        NS_TEST_EXPECT_MSG_EQ(EncodeHopAckBody(invalid).has_value(), false, "Encoded count zero");
        invalid.fragmentCount = 1;
        invalid.acknowledged.set(1);
        NS_TEST_EXPECT_MSG_EQ(EncodeHopAckBody(invalid).has_value(),
                              false,
                              "Encoded index beyond the original fragment count");
        invalid.acknowledged.reset();
        NS_TEST_EXPECT_MSG_EQ(EncodeHopAckBody(invalid).has_value(), false, "Encoded an empty ACK");
    }

    /**
     * Check a single malformed vector against the decoder.
     * @param body Deliberately invalid input
     * @param diagnostic Failure message
     */
    void CheckRejected(const std::vector<std::uint8_t>& body, const char* diagnostic)
    {
        const auto decoded = DecodeHopAckBody(body);
        NS_TEST_EXPECT_MSG_EQ(decoded.has_value(), false, diagnostic);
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
        AddTestCase(new TulparLinkMeasurementRoundTripTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidLinkMeasurementTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryTimeoutTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryAckTestCase, Duration::QUICK);
        AddTestCase(new TulparHopAckRoundTripTestCase, Duration::QUICK);
        AddTestCase(new TulparHopAckMalformedBodyTestCase, Duration::QUICK);
    }
};

static TulparComTestSuite g_tulparComTestSuite;

} // namespace ns3::tulpar
