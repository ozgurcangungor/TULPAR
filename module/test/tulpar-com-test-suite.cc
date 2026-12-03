/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-crypto.h"
#include "tulpar-mesh-core.h"
#include "tulpar-overlay-fragments.h"

#include "ns3/test.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>

namespace ns3::tulpar
{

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
    /** Derive a test IV from the key use and a distinct synthetic counter for each frame. */
    static std::array<std::uint8_t, crypto::kAesGcmIvSize> TestIv(std::uint8_t use,
                                                                  std::uint64_t counter)
    {
        std::array<std::uint8_t, crypto::kAesGcmIvSize> iv{use};
        iv.back() = static_cast<std::uint8_t>(counter);
        return iv;
    }

    /** Protect each fragment with M-CRY and check its size, tag and ordered plaintext. */
    void CheckProtection(const crypto::Bytes& bundle, std::uint8_t use)
    {
        const crypto::Bytes key(crypto::kAesGcmKeySize, 0x3A);
        const auto fragments = FragmentOverlayMessage(
            bundle,
            [&key, use](std::uint8_t index,
                        std::uint8_t count,
                        crypto::ByteView plaintext) -> std::optional<OverlayFragmentSeal> {
                const std::array aad{index, count};
                const std::uint64_t counter = index + 1;
                auto sealed = crypto::Aes256GcmSeal(key, TestIv(use, counter), aad, plaintext);
                if (!sealed)
                {
                    return std::nullopt;
                }
                return OverlayFragmentSeal{counter, std::move(*sealed)};
            });
        NS_TEST_ASSERT_MSG_EQ(fragments.has_value(), true, "Fragment protection failed");
        const std::array<std::size_t, 4> expectedSizes{1400, 1400, 1400, 1300};
        NS_TEST_ASSERT_MSG_EQ(fragments->size(), expectedSizes.size(), "Wrong fragment count");

        crypto::Bytes rebuilt;
        std::set<std::array<std::uint8_t, kOverlayFragmentTagBytes>> tags;
        for (std::size_t i = 0; i < fragments->size(); ++i)
        {
            const auto& fragment = (*fragments)[i];
            NS_TEST_EXPECT_MSG_EQ(static_cast<std::size_t>(fragment.index),
                                  i,
                                  "Unexpected fragment index");
            NS_TEST_EXPECT_MSG_EQ(static_cast<std::size_t>(fragment.count),
                                  expectedSizes.size(),
                                  "Wrong count in fragment");
            NS_TEST_EXPECT_MSG_EQ(fragment.counter, i + 1, "The frame counter was not preserved");
            NS_TEST_EXPECT_MSG_EQ(fragment.ciphertext.size(),
                                  expectedSizes[i],
                                  "Wrong payload size");
            NS_TEST_EXPECT_MSG_EQ(fragment.tag.size(), crypto::kAesGcmTagSize, "Wrong tag size");
            tags.insert(fragment.tag);

            auto sealed = fragment.ciphertext;
            sealed.insert(sealed.end(), fragment.tag.begin(), fragment.tag.end());
            const std::array aad{fragment.index, fragment.count};
            const auto opened =
                crypto::Aes256GcmOpen(key, TestIv(use, fragment.counter), aad, sealed);
            NS_TEST_ASSERT_MSG_EQ(opened.has_value(), true, "Fragment tag failed to verify");
            rebuilt.insert(rebuilt.end(), opened->begin(), opened->end());
        }
        NS_TEST_EXPECT_MSG_EQ(tags.size(), fragments->size(), "A tag was reused across fragments");
        NS_TEST_EXPECT_MSG_EQ((rebuilt == bundle),
                              true,
                              "Fragment order changed the signed bundle");

        const auto& last = fragments->back();
        auto substituted = last.ciphertext;
        const auto& otherTag = fragments->front().tag;
        substituted.insert(substituted.end(), otherTag.begin(), otherTag.end());
        const std::array aad{last.index, last.count};
        const auto opened = crypto::Aes256GcmOpen(key, TestIv(use, last.counter), aad, substituted);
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
        std::size_t calls = 0;
        const OverlayFragmentSealer sizingFixture =
            [&calls](std::uint8_t, std::uint8_t, crypto::ByteView plaintext) {
                ++calls;
                return OverlayFragmentSeal{
                    calls,
                    crypto::Bytes(plaintext.size() + kOverlayFragmentTagBytes, 0)};
            };
        constexpr std::size_t maxMessage = 255 * 1400;
        for (const auto size : {std::size_t{0}, std::size_t{1400}, std::size_t{1401}, maxMessage})
        {
            calls = 0;
            const auto fragments = FragmentOverlayMessage(crypto::Bytes(size), sizingFixture);
            NS_TEST_ASSERT_MSG_EQ(fragments.has_value(), true, "Rejected a valid message length");
            const auto count = size == 0 ? 1 : (size + 1399) / 1400;
            NS_TEST_EXPECT_MSG_EQ(fragments->size(), count, "Incorrect split at a size boundary");
            NS_TEST_EXPECT_MSG_EQ(calls, count, "Every fragment needs one protection operation");
            NS_TEST_EXPECT_MSG_EQ(static_cast<std::size_t>(fragments->back().count),
                                  count,
                                  "Encoded count was truncated");
            NS_TEST_EXPECT_MSG_EQ(static_cast<std::size_t>(fragments->back().index),
                                  count - 1,
                                  "Wrong final index");
        }

        calls = 0;
        const auto oversized = FragmentOverlayMessage(crypto::Bytes(maxMessage + 1), sizingFixture);
        NS_TEST_EXPECT_MSG_EQ(oversized.has_value(), false, "Fragment count overflow was accepted");
        NS_TEST_EXPECT_MSG_EQ(calls, 0U, "Oversized input reached the protection service");

        const auto failed = FragmentOverlayMessage(
            crypto::Bytes(1401),
            [](std::uint8_t index,
               std::uint8_t,
               crypto::ByteView plaintext) -> std::optional<OverlayFragmentSeal> {
                if (index != 0)
                {
                    return std::nullopt;
                }
                return OverlayFragmentSeal{
                    0,
                    crypto::Bytes(plaintext.size() + kOverlayFragmentTagBytes, 0)};
            });
        NS_TEST_EXPECT_MSG_EQ(failed.has_value(),
                              false,
                              "Protection failure returned a partial message");

        const auto missingTag =
            FragmentOverlayMessage(crypto::Bytes(1),
                                   [](std::uint8_t, std::uint8_t, crypto::ByteView) {
                                       return OverlayFragmentSeal{0, crypto::Bytes(1)};
                                   });
        NS_TEST_EXPECT_MSG_EQ(missingTag.has_value(), false, "An untagged fragment was accepted");

        const auto repeatedCounter = FragmentOverlayMessage(
            crypto::Bytes(1401),
            [](std::uint8_t, std::uint8_t, crypto::ByteView plaintext) {
                return OverlayFragmentSeal{
                    1,
                    crypto::Bytes(plaintext.size() + kOverlayFragmentTagBytes, 0)};
            });
        NS_TEST_EXPECT_MSG_EQ(repeatedCounter.has_value(), false, "A frame counter was reused");
    }
};

} // namespace ns3::tulpar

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

class TulparComTestSuite : public TestSuite
{
  public:
    TulparComTestSuite()
        : TestSuite("tulpar-com", Type::UNIT)
    {
        AddTestCase(new TulparLinkStateSequenceTestCase, Duration::QUICK);
        AddTestCase(new TulparProtectedFragmentTestCase, Duration::QUICK);
        AddTestCase(new TulparFragmentLimitsTestCase, Duration::QUICK);
    }
};

static TulparComTestSuite g_tulparComTestSuite;

} // namespace ns3::tulpar
