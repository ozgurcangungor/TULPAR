/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-crypto.h"
#include "tulpar-hop-retry.h"
#include "tulpar-link-measurement-fact.h"
#include "tulpar-mesh-core.h"
#include "tulpar-overlay-hop-ack.h"
#include "tulpar-telemetry-body.h"

#include "ns3/constant-velocity-mobility-model.h"
#include "ns3/names.h"
#include "ns3/node-list.h"
#include "ns3/nstime.h"
#include "ns3/simulator.h"
#include "ns3/test.h"
#include "ns3/tulpar-scenario.h"
#include "ns3/wifi-net-device.h"
#include "ns3/wifi-phy.h"
#include "ns3/wifi-psdu.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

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

namespace
{

/**
 * Submit prevalidated graph fixtures without inspecting the evidence in graph-only tests.
 * @param mesh Mesh under test
 * @param origin Advertiser
 * @param sequence Advertised sequence
 * @param neighbors Advertised neighbors
 * @return Whether the graph fixture was accepted
 */
bool
RecordGraphFixture(MeshCore& mesh,
                   const MeshCore::LinkStateOrigin& origin,
                   uint32_t sequence,
                   MeshCore::LinkStateNeighbors neighbors)
{
    constexpr std::array<uint8_t, 1> opaqueFixture{1};
    return mesh.RecordVerifiedLinkState(origin,
                                        sequence,
                                        std::move(neighbors),
                                        opaqueFixture,
                                        [](crypto::ByteView) {});
}

} // namespace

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

        bool accepted = RecordGraphFixture(mesh, first, 1, {{second, Time(20)}});
        NS_TEST_ASSERT_MSG_EQ(accepted, true, "First advertisement was not accepted");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, Time(1)),
                              false,
                              "A one-sided claim admitted a link");

        accepted = RecordGraphFixture(mesh, second, 1, {{first, Time(10)}});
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

        accepted = RecordGraphFixture(mesh, second, 2, {{first, Time(30)}});
        NS_TEST_ASSERT_MSG_EQ(accepted, true, "Newer reverse claim was not accepted");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, Time(11)),
                              true,
                              "Refreshing both current claims did not restore eligibility");

        accepted = RecordGraphFixture(mesh, second, 3, {});
        NS_TEST_ASSERT_MSG_EQ(accepted, true, "A newer empty neighbor set was not accepted");
        accepted = RecordGraphFixture(mesh, second, 2, {{first, Time(30)}});
        NS_TEST_EXPECT_MSG_EQ(accepted, false, "An older claim superseded the latest record");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, Time(11)),
                              false,
                              "A removed neighbor still admitted a link");
    }
};

/** Checks that a signed unilateral claim reaches I2 without adding an edge. */
class TulparOneSidedLinkEvidenceTestCase : public TestCase
{
  public:
    /** Register the M-COM part of the MD2 evidence test. */
    TulparOneSidedLinkEvidenceTestCase()
        : TestCase("RSD-NET-02b MD2 retain signed one-sided link evidence for M15")
    {
    }

  private:
    /** Verify fixture signing, byte-for-byte evidence retention and graph exclusion. */
    void DoRun() override
    {
        using namespace std::chrono_literals;
        MeshCore mesh(0);
        const MeshCore::LinkStateOrigin advertiser{1};
        const MeshCore::LinkStateOrigin claimedNeighbor{2};
        constexpr uint32_t sequence = 1;

        // Single-record LSA fixture: encodings.md Sections 4.1, 4.2 and 4.7.
        // The schema and type codes are test values, as the codec runs before this boundary.
        crypto::Bytes record(165);
        record[0] = 1;
        std::copy(advertiser.begin(), advertiser.end(), record.begin() + 1);
        record[12] = sequence;
        record[77] = 0x42;
        std::fill_n(record.begin() + 80, 3, 0xFF);
        record[134] = sequence;
        record[150] = 1;
        std::copy(claimedNeighbor.begin(), claimedNeighbor.end(), record.begin() + 151);
        record[159] = 1;
        record[161] = 1;

        crypto::Bytes leaf{0};
        leaf.insert(leaf.end(), record.begin(), record.end());
        const auto root = crypto::Sha384(leaf);
        std::array<uint8_t, 69> bundleHeader{1};
        std::copy(advertiser.begin(), advertiser.end(), bundleHeader.begin() + 1);
        bundleHeader[16] = sequence;
        bundleHeader[20] = sequence;
        std::copy(root.begin(), root.end(), bundleHeader.begin() + 21);
        constexpr std::string_view bundleDomain = "TULPAR/1/bundle";
        crypto::Bytes signingInput(bundleDomain.size() + bundleHeader.size());
        const auto headerStart =
            std::copy(bundleDomain.begin(), bundleDomain.end(), signingInput.begin());
        std::copy(bundleHeader.begin(), bundleHeader.end(), headerStart);
        const auto signer =
            crypto::MlDsa87KeyPair::FromSeed(crypto::Bytes(crypto::kMlDsaSeedSize, 0x25));
        NS_TEST_ASSERT_MSG_EQ(signer.has_value(), true, "Could not create the fixture signer");
        const auto signature = signer->Sign(signingInput);
        const bool verified = crypto::MlDsa87Verify(signer->PublicKey(), signingInput, signature);
        NS_TEST_ASSERT_MSG_EQ(verified, true, "The fixture bundle signature failed");
        crypto::Bytes signedInclusion(bundleHeader.begin(), bundleHeader.end());
        signedInclusion.insert(signedInclusion.end(), signature.begin(), signature.end());
        signedInclusion.push_back(0);
        signedInclusion.push_back(static_cast<uint8_t>(record.size()));
        signedInclusion.insert(signedInclusion.end(), record.begin(), record.end());
        signedInclusion.push_back(0); // A one-record bundle needs no sibling hashes.

        std::vector<crypto::Bytes> retained;
        const auto sink = [&retained](crypto::ByteView bytes) {
            retained.emplace_back(bytes.begin(), bytes.end());
        };
        const auto body = crypto::ByteView(record).subspan(131);
        bool accepted = mesh.RecordVerifiedLinkStateBody(advertiser, 0ns, body, {}, sink);
        NS_TEST_EXPECT_MSG_EQ(accepted, false, "An advertisement without evidence was admitted");
        NS_TEST_EXPECT_MSG_EQ(retained.empty(), true, "The sink received an absent record");

        accepted = mesh.RecordVerifiedLinkStateBody(advertiser, 0ns, body, signedInclusion, sink);
        NS_TEST_ASSERT_MSG_EQ(accepted, true, "The signed unilateral claim was rejected");
        NS_TEST_ASSERT_MSG_EQ(retained.size(), 1U, "The I2 receiver missed the signed claim");
        NS_TEST_EXPECT_MSG_EQ((retained.front() == signedInclusion),
                              true,
                              "The signed inclusion changed at the I2 handoff");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(advertiser, claimedNeighbor, 1ns),
                              false,
                              "Retained unilateral evidence admitted a graph edge");
        accepted = mesh.RecordVerifiedLinkStateBody(advertiser, 0ns, body, signedInclusion, sink);
        NS_TEST_EXPECT_MSG_EQ(accepted, false, "A replayed advertisement was admitted");
        NS_TEST_EXPECT_MSG_EQ(retained.size(), 1U, "A replay reached the evidence sink");
    }
};

/** Checks the measurement-age and canonical-body boundary of verified LSA ingress. */
class TulparLinkStateBodyTestCase : public TestCase
{
  public:
    /// Register the graph-admission test for wire-format advertisements.
    TulparLinkStateBodyTestCase()
        : TestCase("RSD-NET-02b admit only fresh reciprocal claims from canonical LSA bodies")
    {
    }

  private:
    /** Submit two advertisements with different reference times and measurement ages. */
    void DoRun() override
    {
        using namespace std::chrono_literals;
        using NodeId = MeshCore::LinkStateOrigin;
        const NodeId first{1};
        const NodeId second{2};
        const auto makeBody = [](const NodeId& neighbor, uint16_t ageMs) {
            std::array<uint8_t, 34> body{1, 2, 3, 4};
            body[19] = 1;
            std::copy(neighbor.begin(), neighbor.end(), body.begin() + 20);
            body[28] = 1; // Forward ETX 1.0 in Q8.8.
            body[30] = 1; // Reverse ETX 1.0 in Q8.8.
            body[32] = static_cast<uint8_t>(ageMs >> 8);
            body[33] = static_cast<uint8_t>(ageMs);
            return body;
        };
        MeshCore mesh(0);
        unsigned retained = 0;
        const auto sink = [&](crypto::ByteView) { ++retained; };
        // Signature validation is exercised separately by the signed inclusion test.
        constexpr std::array<uint8_t, 1> verifiedFixture{1};
        const auto admit = [&](const NodeId& origin, auto reference, crypto::ByteView body) {
            return mesh.RecordVerifiedLinkStateBody(origin, reference, body, verifiedFixture, sink);
        };

        const auto forward = makeBody(second, 35000);
        const auto reverse = makeBody(first, 55000);
        NS_TEST_ASSERT_MSG_EQ(admit(first, 100s, forward), true, "Forward LSA was rejected");

        auto malformed = reverse;
        malformed[16] = 4;
        NS_TEST_EXPECT_MSG_EQ(admit(second, 102s, malformed),
                              false,
                              "An unknown position source was accepted");
        malformed = reverse;
        malformed[30] = 0;
        NS_TEST_EXPECT_MSG_EQ(admit(second, 102s, malformed),
                              false,
                              "A reverse ETX below 1.0 was accepted");
        NS_TEST_EXPECT_MSG_EQ(admit(second, 102s, crypto::ByteView(reverse).first(33)),
                              false,
                              "A truncated neighbor was accepted");
        const auto assertNeighborOrder = [&](const auto& earlier, const auto& later) {
            std::array<uint8_t, 48> twoClaims;
            std::copy(earlier.begin(), earlier.end(), twoClaims.begin());
            std::copy(later.begin() + 20, later.end(), twoClaims.begin() + 34);
            twoClaims[19] = 2;
            NS_TEST_EXPECT_MSG_EQ(admit(second, 102s, twoClaims),
                                  false,
                                  "Neighbor IDs must be strictly ascending");
        };
        assertNeighborOrder(reverse, reverse);
        assertNeighborOrder(makeBody(NodeId{3}, 0), reverse);
        NS_TEST_EXPECT_MSG_EQ(retained, 1U, "Malformed LSA reached the I2 evidence sink");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, 102s),
                              false,
                              "An invalid reverse LSA admitted a link");

        NS_TEST_ASSERT_MSG_EQ(admit(second, 102s, reverse), true, "Reverse LSA was rejected");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, 107s - 1ns),
                              true,
                              "Fresh reciprocal LSA bodies did not admit a link");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, 107s),
                              false,
                              "The reverse measurement confirmed a link at its expiry");
        NS_TEST_EXPECT_MSG_EQ(admit(second, 110s, reverse),
                              false,
                              "Replaying the same LSA refreshed a measurement");

        auto stale = makeBody(first, 60000);
        stale[3] = 5; // The new sequence cannot make an already stale measurement fresh.
        NS_TEST_ASSERT_MSG_EQ(admit(second, 110s, stale), true, "Stale LSA evidence was lost");
        NS_TEST_EXPECT_MSG_EQ(retained, 3U, "The I2 receiver did not keep each accepted LSA once");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedLink(first, second, 110s),
                              false,
                              "A new LSA admitted an already stale measurement");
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

        NS_TEST_ASSERT_MSG_EQ(RecordGraphFixture(mesh, source, 1, {{relay, 30ns}}),
                              true,
                              "Source advertisement was rejected");
        NS_TEST_ASSERT_MSG_EQ(
            RecordGraphFixture(mesh, relay, 1, {{source, 30ns}, {destination, 30ns}}),
            true,
            "Relay advertisement was rejected");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedPath(source, destination, 1ns),
                              false,
                              "A destination with no advertisement was reachable");

        NS_TEST_ASSERT_MSG_EQ(RecordGraphFixture(mesh, destination, 1, {}),
                              true,
                              "Empty destination advertisement was rejected");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedPath(source, destination, 1ns),
                              false,
                              "A one-sided final hop admitted a path");

        NS_TEST_ASSERT_MSG_EQ(RecordGraphFixture(mesh, destination, 2, {{relay, 10ns}}),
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

        NS_TEST_ASSERT_MSG_EQ(RecordGraphFixture(mesh, destination, 3, {{relay, 30ns}}),
                              true,
                              "Refreshed destination confirmation was rejected");
        NS_TEST_EXPECT_MSG_EQ(mesh.HasConfirmedPath(source, destination, 11ns),
                              true,
                              "The refreshed link did not restore the path");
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

/** Verified roster, clear frame header and deterministic telemetry MAC keys for telemetry tests. */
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
        macKeys.front() = firstKey;
        macKeys.back() = lastKey;
    }

    std::array<TelemetryNodeId, 20> roster{}; ///< Vehicle IDs in signed roster order.
    std::array<std::uint8_t, 36> header{};    ///< Clear broadcast prefix, without the tag.
    crypto::Bytes firstHopKey = crypto::Bytes(32, 0xA1); ///< Hop-session key for position 0.
    crypto::Bytes lastHopKey = crypto::Bytes(32, 0xB2);  ///< Hop-session key for position 19.
    crypto::Bytes firstKey = DeriveTelemetryMacKey(firstHopKey).value_or(crypto::Bytes{});
    crypto::Bytes lastKey = DeriveTelemetryMacKey(lastHopKey).value_or(crypto::Bytes{});
    std::array<crypto::ByteView, 20> macKeys{}; ///< One optional key per roster position.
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
        NS_TEST_ASSERT_MSG_EQ(fixture.firstKey.size(),
                              kTelemetryMacKeyBytes,
                              "First MAC key derivation");
        NS_TEST_ASSERT_MSG_EQ(fixture.lastKey.size(),
                              kTelemetryMacKeyBytes,
                              "Last MAC key derivation");
        constexpr TelemetryState state{
            {std::numeric_limits<std::int32_t>::min(),
             0x01020304,
             std::numeric_limits<std::int32_t>::max()},
            {std::numeric_limits<std::int16_t>::min(), 0, std::numeric_limits<std::int16_t>::max()},
            100,
            7,
        };
        const auto wire =
            EncodeTelemetryBody(state, fixture.roster, fixture.header, fixture.macKeys);
        NS_TEST_ASSERT_MSG_EQ(wire.has_value(), true, "Could not encode the reference telemetry");
        constexpr std::array<std::uint8_t, 23> payloadPrefix{
            0x80, 0, 0,    0, 1,    2,    3,   4, 0x7F, 0xFF, 0xFF, 0xFF,
            0,    0, 0x80, 0, 0xFF, 0xFF, 100, 7, 0x80, 0,    0x10,
        };
        // Independent HKDF-SHA-384 and HMAC-SHA-384 reference, in roster order.
        constexpr std::array<std::uint8_t, 16> macs{
            0xe3,
            0xed,
            0xa9,
            0x92,
            0xc8,
            0x30,
            0xac,
            0x13,
            0x60,
            0xe0,
            0x63,
            0x70,
            0x0c,
            0xf0,
            0xac,
            0xa1,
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
            std::vector<crypto::ByteView> macKeys(size, fixture.firstKey);
            macKeys.front() = {};
            const auto encoded = EncodeTelemetryBody(state, roster, header, macKeys);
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
        NS_TEST_ASSERT_MSG_EQ(fixture.firstKey.size(),
                              kTelemetryMacKeyBytes,
                              "First MAC key derivation");
        NS_TEST_ASSERT_MSG_EQ(fixture.lastKey.size(),
                              kTelemetryMacKeyBytes,
                              "Last MAC key derivation");
        const auto wire = EncodeTelemetryBody({}, fixture.roster, fixture.header, fixture.macKeys);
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
        auto keys = fixture.macKeys;
        keys[8] = fixture.firstKey;
        const auto self = EncodeTelemetryBody({}, fixture.roster, fixture.header, keys);
        NS_TEST_EXPECT_MSG_EQ(self.has_value(), false, "Producer listed itself as recipient");
        keys[8] = {};
        keys[0] = fixture.firstHopKey;
        const auto rawKey = EncodeTelemetryBody({}, fixture.roster, fixture.header, keys);
        NS_TEST_EXPECT_MSG_EQ(rawKey.has_value(), false, "Producer accepted a raw hop-session key");
        keys[0] = crypto::ByteView(fixture.firstKey).first(kTelemetryMacKeyBytes - 1);
        const auto badKey = EncodeTelemetryBody({}, fixture.roster, fixture.header, keys);
        NS_TEST_EXPECT_MSG_EQ(badKey.has_value(), false, "Producer accepted a short MAC key");

        const auto expectBadMac = [&](crypto::ByteView body,
                                      TelemetryRoster roster,
                                      crypto::ByteView prefix,
                                      std::size_t recipient,
                                      crypto::ByteView key) {
            const auto verified = VerifyTelemetryBody(body, roster, prefix, recipient, key);
            NS_TEST_EXPECT_MSG_EQ(verified.has_value(), false, "Accepted incorrect or absent MAC");
        };
        expectBadMac(*wire, fixture.roster, fixture.header, 0, fixture.firstHopKey);
        expectBadMac(*wire, fixture.roster, fixture.header, 0, fixture.lastKey);
        NS_TEST_EXPECT_MSG_EQ(DeriveTelemetryMacKey(fixture.firstKey).has_value(),
                              false,
                              "Derived MAC key was accepted as input to the derivation");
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

/** Checks the MAC headers actually emitted by the agent radios in the reference run. */
class TulparOverlayBroadcastTestCase : public TestCase
{
  public:
    /** Register the reference-run PHY broadcast case. */
    TulparOverlayBroadcastTestCase()
        : TestCase("RSD-NET-01b reference run transmits MAC data as broadcast")
    {
    }

  private:
    /** Run the reference scenario and require exclusively broadcast data frames. */
    void DoRun() override
    {
        m_dataFrames = 0;
        m_nonBroadcastFrames = 0;
        // The scenario installs the devices before it starts executing time-zero events.
        Simulator::ScheduleNow(&TulparOverlayBroadcastTestCase::ConnectTraces, this);
        RunScenario(ScenarioConfig{.seed = 11, .run = 1});

        NS_TEST_ASSERT_MSG_GT(m_dataFrames, 0U, "No PHY data transmissions were observed");
        NS_TEST_EXPECT_MSG_EQ(m_nonBroadcastFrames, 0U, "An agent sent non-broadcast MAC data");
    }

    /** Attach the transmission observer to the scenario's Wi-Fi PHYs. */
    void ConnectTraces()
    {
        for (auto node = NodeList::Begin(); node != NodeList::End(); ++node)
        {
            for (uint32_t i = 0; i < (*node)->GetNDevices(); ++i)
            {
                const auto wifi = DynamicCast<WifiNetDevice>((*node)->GetDevice(i));
                if (wifi)
                {
                    const bool connected = wifi->GetPhy()->TraceConnectWithoutContext(
                        "PhyTxPsduBegin",
                        MakeCallback(&TulparOverlayBroadcastTestCase::ObserveTransmission, this));
                    NS_TEST_EXPECT_MSG_EQ(connected, true, "Cannot connect the Wi-Fi PHY trace");
                }
            }
        }
    }

    /**
     * Count data MPDUs and identify those with a non-broadcast receiver address.
     * @param psdus PSDUs handed to the PHY for this transmission
     */
    void ObserveTransmission(WifiConstPsduMap psdus, WifiTxVector, double)
    {
        for (const auto& [station, psdu] : psdus)
        {
            for (std::size_t i = 0; i < psdu->GetNMpdus(); ++i)
            {
                const auto& header = psdu->GetHeader(i);
                if (header.IsData())
                {
                    ++m_dataFrames;
                    m_nonBroadcastFrames += !header.GetAddr1().IsBroadcast();
                }
            }
        }
    }

    uint32_t m_dataFrames{0}; ///< Number of data MPDUs observed at the PHY.
    uint32_t m_nonBroadcastFrames{
        0}; ///< Number of observed data MPDUs with a non-broadcast address.
};

/** Checks that the USV agent receives the UAV overlay at the open-sea acceptance distance. */
class TulparSeaOverlayReceptionTestCase : public TestCase
{
  public:
    /** Register the 32 km overlay reception case. */
    TulparSeaOverlayReceptionTestCase()
        : TestCase("RSD-NET-01b USV receives the UAV overlay at 32 km over open sea")
    {
    }

  private:
    /** Run the scenario and verify an overlay receive event at the destination. */
    void DoRun() override
    {
        // At time zero, the scenario has installed its radio but no agent has sent a beacon.
        Simulator::ScheduleNow(&TulparSeaOverlayReceptionTestCase::PlaceVehicles, this);
        const auto result = RunScenario(ScenarioConfig{.seed = 11, .run = 1});

        // UAV-1 is at roster index 0. COM logs RX after decoding and accepting the UDP beacon.
        const bool received =
            result.eventLog.find(" veh=USV-1 mod=COM ev=RX from=0 ") != std::string::npos;
        NS_TEST_EXPECT_MSG_EQ(received,
                              true,
                              "USV-1 received no overlay beacon from UAV-1 at 32 km");
    }

    /** Position the stationary UAV and USV at the acceptance-test geometry. */
    void PlaceVehicles()
    {
        const auto uav = Names::Find<Node>("UAV-1");
        const auto usv = Names::Find<Node>("USV-1");
        NS_TEST_ASSERT_MSG_NE(uav, nullptr, "Missing UAV-1 in the scenario");
        NS_TEST_ASSERT_MSG_NE(usv, nullptr, "Missing USV-1 in the scenario");
        const auto uavMobility = uav->GetObject<ConstantVelocityMobilityModel>();
        const auto usvMobility = usv->GetObject<ConstantVelocityMobilityModel>();
        NS_TEST_ASSERT_MSG_NE(uavMobility,
                              nullptr,
                              "UAV-1 has no constant-velocity mobility model");
        NS_TEST_ASSERT_MSG_NE(usvMobility,
                              nullptr,
                              "USV-1 has no constant-velocity mobility model");

        uavMobility->SetPosition(Vector(0.0, 0.0, 150.0));
        uavMobility->SetVelocity(Vector(0.0, 0.0, 0.0));
        usvMobility->SetPosition(Vector(32000.0, 0.0, 8.0));
        usvMobility->SetVelocity(Vector(0.0, 0.0, 0.0));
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
        AddTestCase(new TulparOverlayBroadcastTestCase, Duration::QUICK);
        AddTestCase(new TulparSeaOverlayReceptionTestCase, Duration::QUICK);
        AddTestCase(new TulparLinkStateSequenceTestCase, Duration::QUICK);
        AddTestCase(new TulparLinkMeasurementRoundTripTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidLinkMeasurementTestCase, Duration::QUICK);
        AddTestCase(new TulparConfirmedLinkTestCase, Duration::QUICK);
        AddTestCase(new TulparOneSidedLinkEvidenceTestCase, Duration::QUICK);
        AddTestCase(new TulparLinkStateBodyTestCase, Duration::QUICK);
        AddTestCase(new TulparConfirmedPathTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryTimeoutTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryAckTestCase, Duration::QUICK);
        AddTestCase(new TulparHopAckRoundTripTestCase, Duration::QUICK);
        AddTestCase(new TulparHopAckMalformedBodyTestCase, Duration::QUICK);
        AddTestCase(new TulparTelemetryRoundTripTestCase, Duration::QUICK);
        AddTestCase(new TulparInvalidTelemetryTestCase, Duration::QUICK);
    }
};

static TulparComTestSuite g_tulparComTestSuite;

} // namespace ns3::tulpar
