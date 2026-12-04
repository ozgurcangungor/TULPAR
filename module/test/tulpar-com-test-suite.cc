/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-crypto.h"
#include "tulpar-hop-retry.h"
#include "tulpar-mesh-core.h"
#include "tulpar-overlay-fragments.h"

#include "ns3/nstime.h"
#include "ns3/simulator.h"
#include "ns3/test.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <vector>

namespace ns3::tulpar
{

/** Test-only code bytes and distinct node IDs for the canonical header layout. */
constexpr OverlayMessageHeader kFragmentTestHeader{
    0xA1,
    0xB2,
    {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17},
    {0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27},
    0x89ABCDEF01234567,
};

/** Check authenticated fragmentation of a bundle with a real ML-DSA-87 signature. */
class TulparProtectedFragmentTestCase : public TestCase
{
  public:
    /** Register the hop-key and swarm-key fragmentation case. */
    TulparProtectedFragmentTestCase()
        : TestCase("RSD-NET-01f signed bundle fragments carry independent authentication tags")
    {
    }

  private:
    /** Encode the test sender's roster position, direction and full counter (crypto Section 5.6).
     */
    static std::array<std::uint8_t, crypto::kAesGcmIvSize> TestIv(std::uint8_t use,
                                                                  std::uint64_t counter)
    {
        const std::uint8_t direction = use == 1 ? 1 : 0;
        std::array<std::uint8_t, crypto::kAesGcmIvSize> iv{use, direction, 0x01, 0x23};
        for (std::size_t byte = iv.size(); byte > 4; --byte)
        {
            iv[byte - 1] = static_cast<std::uint8_t>(counter);
            counter >>= 8;
        }
        return iv;
    }

    /** Protect each fragment with M-CRY and check its size, tag and ordered plaintext. */
    void CheckProtection(const crypto::Bytes& bundle, std::uint8_t use)
    {
        const crypto::Bytes key(crypto::kAesGcmKeySize, 0x3A);
        constexpr std::uint64_t firstCounter = 0x123456789ABCDEFE;
        auto counter = firstCounter;
        auto header = kFragmentTestHeader;
        if (use == 4)
        {
            header.nextHop.fill(0xFF);
        }
        const auto fragments = FragmentOverlayMessage(
            header,
            bundle,
            [&counter]() { return counter++; },
            [&key, use](std::uint64_t value, crypto::ByteView aad, crypto::ByteView plaintext) {
                return crypto::Aes256GcmSeal(key, TestIv(use, value), aad, plaintext);
            });
        NS_TEST_ASSERT_MSG_EQ(fragments.has_value(), true, "Fragment protection failed");
        const std::array<std::size_t, 4> expectedSizes{1400, 1400, 1400, 1300};
        NS_TEST_ASSERT_MSG_EQ(fragments->size(), expectedSizes.size(), "Wrong fragment count");

        std::array<std::uint8_t, 36> expectedAad{
            0xA1, 0xB2, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x20, 0x21,
            0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC,
            0xDE, 0xFE, 0x89, 0xAB, 0xCD, 0xEF, 0x01, 0x23, 0x45, 0x67, 0,    4,
        };
        if (use == 4)
        {
            std::fill_n(expectedAad.begin() + 10, 8, 0xFF);
        }
        crypto::Bytes rebuilt;
        std::set<std::array<std::uint8_t, kOverlayFragmentTagBytes>> tags;
        for (std::size_t i = 0; i < fragments->size(); ++i)
        {
            const auto& datagram = (*fragments)[i];
            NS_TEST_ASSERT_MSG_EQ(datagram.size(), 52 + expectedSizes[i], "Wrong datagram size");
            expectedAad[24] = i < 2 ? 0xDE : 0xDF;
            expectedAad[25] = static_cast<std::uint8_t>(0xFE + i);
            expectedAad[34] = static_cast<std::uint8_t>(i);
            const auto aad = crypto::ByteView(datagram).first(36);
            NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(aad, expectedAad),
                                  true,
                                  "Noncanonical authenticated header bytes");

            std::array<std::uint8_t, kOverlayFragmentTagBytes> tag;
            std::copy_n(datagram.begin() + 36, tag.size(), tag.begin());
            tags.insert(tag);
            crypto::Bytes sealed(datagram.begin() + 52, datagram.end());
            sealed.insert(sealed.end(), tag.begin(), tag.end());
            const auto opened =
                crypto::Aes256GcmOpen(key, TestIv(use, firstCounter + i), aad, sealed);
            NS_TEST_ASSERT_MSG_EQ(opened.has_value(), true, "Fragment tag failed to verify");
            rebuilt.insert(rebuilt.end(), opened->begin(), opened->end());
        }
        NS_TEST_EXPECT_MSG_EQ(tags.size(), fragments->size(), "A tag was reused across fragments");
        NS_TEST_EXPECT_MSG_EQ((rebuilt == bundle),
                              true,
                              "Fragment order changed the signed bundle");

        const auto& last = fragments->back();
        const auto iv = TestIv(use, firstCounter + 3);
        crypto::Bytes sealed(last.begin() + 52, last.end());
        sealed.insert(sealed.end(), last.begin() + 36, last.begin() + 52);
        std::array<std::uint8_t, 36> aad;
        std::copy_n(last.begin(), aad.size(), aad.begin());
        for (const std::size_t offset : {0, 1, 2, 10, 25, 26, 34, 35})
        {
            aad[offset] ^= 1;
            const auto opened = crypto::Aes256GcmOpen(key, iv, aad, sealed);
            NS_TEST_EXPECT_MSG_EQ(opened.has_value(), false, "A changed header field verified");
            aad[offset] ^= 1;
        }
        std::copy_n(fragments->front().begin() + 36, 16, sealed.end() - 16);
        const auto opened = crypto::Aes256GcmOpen(key, iv, aad, sealed);
        NS_TEST_EXPECT_MSG_EQ(opened.has_value(), false, "A tag verified for the wrong fragment");
    }

    /** Sign a fixed test body and exercise the hop and swarm frame uses of crypto Section 5.6. */
    void DoRun() override
    {
        crypto::Bytes bundle(873, 0x37);
        const crypto::Bytes seed(crypto::kMlDsaSeedSize, 0x2A);
        const auto signer = crypto::MlDsa87KeyPair::FromSeed(seed);
        NS_TEST_ASSERT_MSG_EQ(signer.has_value(), true, "Test signing key could not be created");
        const auto signature = signer->Sign(bundle);
        NS_TEST_ASSERT_MSG_EQ(signature.size(), 4627U, "Unexpected ML-DSA-87 signature size");
        bundle.insert(bundle.end(), signature.begin(), signature.end());

        CheckProtection(bundle, 1);
        CheckProtection(bundle, 4);
    }
};

/** Check fragment size limits, count overflow and failed protection. */
class TulparFragmentLimitsTestCase : public TestCase
{
  public:
    /** Register the boundary and no-partial-result case. */
    TulparFragmentLimitsTestCase()
        : TestCase("RSD-NET-01f enforce fragment payload and count bounds")
    {
    }

  private:
    /** Count accepted fragments and check that a failed sealer returns no partial message. */
    void DoRun() override
    {
        std::uint64_t next = 0;
        const OverlayFragmentCounter nextCounter = [&next]() { return next++; };
        std::size_t sealCalls = 0;
        const OverlayFragmentSealer sizingFixture =
            [&sealCalls](std::uint64_t, crypto::ByteView, crypto::ByteView plaintext) {
                ++sealCalls;
                return crypto::Bytes(plaintext.size() + kOverlayFragmentTagBytes, 0);
            };
        constexpr std::size_t maxMessage = 255 * 1400;
        for (const auto size : {std::size_t{0}, std::size_t{1400}, std::size_t{1401}, maxMessage})
        {
            next = 0;
            sealCalls = 0;
            const auto fragments = FragmentOverlayMessage(kFragmentTestHeader,
                                                          crypto::Bytes(size),
                                                          nextCounter,
                                                          sizingFixture);
            NS_TEST_ASSERT_MSG_EQ(fragments.has_value(), true, "Rejected a valid message length");
            const auto count = size == 0 ? 1 : (size + 1399) / 1400;
            NS_TEST_EXPECT_MSG_EQ(fragments->size(), count, "Incorrect split at a size boundary");
            NS_TEST_EXPECT_MSG_EQ(sealCalls,
                                  count,
                                  "Every fragment needs one protection operation");
            NS_TEST_EXPECT_MSG_EQ(static_cast<std::size_t>(fragments->back()[35]),
                                  count,
                                  "Encoded count was truncated");
            NS_TEST_EXPECT_MSG_EQ(static_cast<std::size_t>(fragments->back()[34]),
                                  count - 1,
                                  "Wrong final index");
            NS_TEST_EXPECT_MSG_EQ(fragments->back().size(),
                                  52 + size - (count - 1) * 1400,
                                  "Wrong last datagram size");
        }

        next = 0;
        sealCalls = 0;
        const auto oversized = FragmentOverlayMessage(kFragmentTestHeader,
                                                      crypto::Bytes(maxMessage + 1),
                                                      nextCounter,
                                                      sizingFixture);
        NS_TEST_EXPECT_MSG_EQ(oversized.has_value(), false, "Fragment count overflow was accepted");
        NS_TEST_EXPECT_MSG_EQ(next, 0U, "Oversized input consumed a counter");
        NS_TEST_EXPECT_MSG_EQ(sealCalls, 0U, "Oversized input reached the protection service");

        const auto failed = FragmentOverlayMessage(
            kFragmentTestHeader,
            crypto::Bytes(1401),
            nextCounter,
            [](std::uint64_t counter,
               crypto::ByteView,
               crypto::ByteView plaintext) -> std::optional<crypto::Bytes> {
                if (counter != 0)
                {
                    return std::nullopt;
                }
                return crypto::Bytes(plaintext.size() + kOverlayFragmentTagBytes, 0);
            });
        NS_TEST_EXPECT_MSG_EQ(failed.has_value(),
                              false,
                              "Protection failure returned a partial message");

        const auto missingTag = FragmentOverlayMessage(
            kFragmentTestHeader,
            crypto::Bytes(1),
            nextCounter,
            [](std::uint64_t, crypto::ByteView, crypto::ByteView) { return crypto::Bytes(1); });
        NS_TEST_EXPECT_MSG_EQ(missingTag.has_value(), false, "An untagged fragment was accepted");

        const auto repeatedCounter = FragmentOverlayMessage(
            kFragmentTestHeader,
            crypto::Bytes(1401),
            []() { return std::uint64_t{1}; },
            sizingFixture);
        NS_TEST_EXPECT_MSG_EQ(repeatedCounter.has_value(), false, "A frame counter was reused");

        const auto exhausted = FragmentOverlayMessage(
            kFragmentTestHeader,
            crypto::Bytes(1401),
            []() -> std::optional<std::uint64_t> { return std::nullopt; },
            sizingFixture);
        NS_TEST_EXPECT_MSG_EQ(exhausted.has_value(), false, "An exhausted counter was accepted");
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

/** Registers the M-COM unit tests. */
class TulparComTestSuite : public TestSuite
{
  public:
    /** Register the suite and its test cases. */
    TulparComTestSuite()
        : TestSuite("tulpar-com", Type::UNIT)
    {
        AddTestCase(new TulparLinkStateSequenceTestCase, Duration::QUICK);
        AddTestCase(new TulparProtectedFragmentTestCase, Duration::QUICK);
        AddTestCase(new TulparFragmentLimitsTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryTimeoutTestCase, Duration::QUICK);
        AddTestCase(new TulparHopRetryAckTestCase, Duration::QUICK);
    }
};

static TulparComTestSuite g_tulparComTestSuite;

} // namespace ns3::tulpar
