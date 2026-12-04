/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-bundle-queue.h"
#include "tulpar-del.h"
#include "tulpar-disconnected-bundle.h"

#include "ns3/simulator.h"
#include "ns3/test.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace ns3::tulpar
{

/** Exercises the cryptographic acceptance checks for bundles to a disconnected destination. */
class TulparDisconnectedBundleProtectionTestCase : public TestCase
{
  public:
    /** Register the RSD-NET-05e acceptance test. */
    TulparDisconnectedBundleProtectionTestCase()
        : TestCase(
              "RSD-NET-05e seal for a static destination with a fresh key and source signature")
    {
    }

  private:
    /** Exercise canonical wire bytes, fresh keys, authenticated field binding and decryption. */
    void DoRun() override
    {
        const auto source =
            crypto::MlDsa87KeyPair::FromSeed(crypto::Bytes(crypto::kMlDsaSeedSize, 1));
        const auto otherSource =
            crypto::MlDsa87KeyPair::FromSeed(crypto::Bytes(crypto::kMlDsaSeedSize, 2));
        const auto recipient =
            crypto::MlKem1024KeyPair::FromSeed(crypto::Bytes(crypto::kMlKemSeedSize, 3));
        const auto otherRecipient =
            crypto::MlKem1024KeyPair::FromSeed(crypto::Bytes(crypto::kMlKemSeedSize, 4));
        auto random =
            crypto::DeterministicRandom::FromSeed(crypto::Bytes(crypto::kRandomSeedSize, 5));
        NS_TEST_ASSERT_MSG_EQ((source && otherSource && recipient && otherRecipient && random),
                              true,
                              "Could not construct the deterministic crypto fixture");

        const crypto::Bytes message{1, 2, 3, 4};
        constexpr std::array roster{
            DtnBundleNodeId{0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17},
            DtnBundleNodeId{2},
            DtnBundleNodeId{3},
        };
        const DtnBundleMetadata metadata{roster[0],
                                         0x0102030405060708ULL,
                                         0x01020304U,
                                         BundleKind::C2,
                                         roster[1]};
        const auto destinationKey = recipient->EncapsulationKey();
        const auto sourceKey = source->PublicKey();
        const auto findDestinationKey = [&](const DtnBundleNodeId& id) -> crypto::ByteView {
            return id == roster[1] ? crypto::ByteView(destinationKey) : crypto::ByteView{};
        };
        const auto findSourceKey = [&](const DtnBundleNodeId& id) -> crypto::ByteView {
            return id == roster[0] ? crypto::ByteView(sourceKey) : crypto::ByteView{};
        };
        const auto sign = [&source](crypto::ByteView bytes) { return source->Sign(bytes); };
        const auto first =
            SealDisconnectedBundle(metadata, roster, message, findDestinationKey, *random, sign);
        auto nextMetadata = metadata;
        ++nextMetadata.creationNs;
        const auto second = SealDisconnectedBundle(nextMetadata,
                                                   roster,
                                                   message,
                                                   findDestinationKey,
                                                   *random,
                                                   sign);
        NS_TEST_ASSERT_MSG_EQ((first && second), true, "Could not seal both bundles");
        const auto firstEnvelope = DecodeDtnBundleEnvelope(*first, roster);
        const auto secondEnvelope = DecodeDtnBundleEnvelope(*second, roster);
        NS_TEST_ASSERT_MSG_EQ((firstEnvelope && secondEnvelope), true, "Invalid wire envelope");
        NS_TEST_EXPECT_MSG_EQ((firstEnvelope->metadata == metadata), true, "Wrong first metadata");
        NS_TEST_EXPECT_MSG_EQ((secondEnvelope->metadata == nextMetadata),
                              true,
                              "Wrong second metadata");
        NS_TEST_EXPECT_MSG_EQ(firstEnvelope->encapsulation.size(),
                              crypto::kMlKemCiphertextSize,
                              "Wrong encapsulation size");
        NS_TEST_EXPECT_MSG_EQ(firstEnvelope->sealedContent.size(),
                              message.size() + crypto::kAesGcmTagSize,
                              "Wrong ciphertext or tag size");
        NS_TEST_EXPECT_MSG_EQ(firstEnvelope->signature.size(),
                              crypto::kMlDsaSignatureSize,
                              "Wrong source signature size");

        constexpr std::array<std::uint8_t, 22> prefix{
            0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 1, 2, 3,
            4,    5,    6,    7,    8,    1,    2,    3,    4, 2, 0x40,
        };
        constexpr std::array<std::uint8_t, 2> length{0, 4};
        NS_TEST_EXPECT_MSG_EQ(
            std::ranges::equal(firstEnvelope->header.first(prefix.size()), prefix),
            true,
            "Noncanonical DTN identity, lifetime, class or bitmap");
        NS_TEST_EXPECT_MSG_EQ(std::ranges::equal(firstEnvelope->header.last(2), length),
                              true,
                              "Ciphertext length must exclude the GCM tag");

        const auto firstKey = recipient->Decapsulate(firstEnvelope->encapsulation);
        const auto secondKey = recipient->Decapsulate(secondEnvelope->encapsulation);
        NS_TEST_ASSERT_MSG_EQ((firstKey && secondKey), true, "Could not recover both bundle keys");
        NS_TEST_EXPECT_MSG_EQ((*firstKey != *secondKey), true, "The two bundles reused a key");

        unsigned decapsulationCalls = 0;
        const auto decryptKey = [&recipient, &decapsulationCalls](crypto::ByteView ciphertext) {
            ++decapsulationCalls;
            return recipient->Decapsulate(ciphertext);
        };
        for (const auto* bundle : {&*first, &*second})
        {
            const auto opened =
                OpenDisconnectedBundle(*bundle, roster, roster[1], findSourceKey, decryptKey);
            NS_TEST_ASSERT_MSG_EQ(opened.has_value(), true, "Valid recipient or signature failed");
            NS_TEST_EXPECT_MSG_EQ((*opened == message), true, "Wrong plaintext");
        }

        const auto decryptWrongKey = [&otherRecipient](crypto::ByteView ciphertext) {
            return otherRecipient->Decapsulate(ciphertext);
        };
        const auto wrongRecipient =
            OpenDisconnectedBundle(*first, roster, roster[1], findSourceKey, decryptWrongKey);
        NS_TEST_EXPECT_MSG_EQ(wrongRecipient.has_value(),
                              false,
                              "A different key opened the bundle");

        const auto otherSourceKey = otherSource->PublicKey();
        const auto findWrongSourceKey = [&otherSourceKey](const DtnBundleNodeId&) {
            return crypto::ByteView(otherSourceKey);
        };
        const auto wrongSigner =
            OpenDisconnectedBundle(*first, roster, roster[1], findWrongSourceKey, decryptKey);
        NS_TEST_EXPECT_MSG_EQ(wrongSigner.has_value(), false, "Accepted a different source key");

        const auto wrongLocalId =
            OpenDisconnectedBundle(*first, roster, roster[2], findSourceKey, decryptKey);
        NS_TEST_EXPECT_MSG_EQ(wrongLocalId.has_value(), false, "Delivered to the wrong roster ID");

        auto changedBundle = *first;
        changedBundle[21] = 0x20;
        const auto changedDestination =
            OpenDisconnectedBundle(changedBundle, roster, roster[2], findSourceKey, decryptKey);
        NS_TEST_EXPECT_MSG_EQ(changedDestination.has_value(), false, "Accepted altered metadata");

        changedBundle = *first;
        changedBundle[firstEnvelope->header.size()] ^= 1;
        const auto changedContent =
            OpenDisconnectedBundle(changedBundle, roster, roster[1], findSourceKey, decryptKey);
        NS_TEST_EXPECT_MSG_EQ(changedContent.has_value(), false, "Accepted altered ciphertext");
        changedBundle = *first;
        changedBundle.back() ^= 1;
        const auto changedSignature =
            OpenDisconnectedBundle(changedBundle, roster, roster[1], findSourceKey, decryptKey);
        NS_TEST_EXPECT_MSG_EQ(changedSignature.has_value(), false, "Accepted an altered signature");
        NS_TEST_EXPECT_MSG_EQ(decapsulationCalls, 2U, "Decapsulated an unauthenticated bundle");

        std::array<DtnBundleNodeId, 20> fullRoster{};
        for (std::size_t i = 0; i < fullRoster.size(); ++i)
        {
            fullRoster[i][0] = static_cast<std::uint8_t>(32 + i);
        }
        fullRoster.front() = roster[0];
        fullRoster.back() = roster[1];
        ++nextMetadata.creationNs;
        crypto::Bytes maximumContent(59298, 0x5A);
        const auto maximum = SealDisconnectedBundle(nextMetadata,
                                                    fullRoster,
                                                    maximumContent,
                                                    findDestinationKey,
                                                    *random,
                                                    sign);
        NS_TEST_ASSERT_MSG_EQ(maximum.has_value(), true, "Unable to seal the largest DTN bundle");
        NS_TEST_EXPECT_MSG_EQ(maximum->size(), 65535U, "Wrong maximum envelope size");
        NS_TEST_EXPECT_MSG_EQ(static_cast<unsigned>((*maximum)[23]),
                              0x10U,
                              "The encoder set the wrong final roster bit");
        const auto maximumOpened =
            OpenDisconnectedBundle(*maximum, fullRoster, roster[1], findSourceKey, decryptKey);
        NS_TEST_ASSERT_MSG_EQ(maximumOpened.has_value(), true, "Maximum envelope did not decrypt");
        NS_TEST_EXPECT_MSG_EQ((*maximumOpened == maximumContent), true, "Wrong maximum payload");

        maximumContent.push_back(0);
        const auto oversized = SealDisconnectedBundle(nextMetadata,
                                                      fullRoster,
                                                      maximumContent,
                                                      findDestinationKey,
                                                      *random,
                                                      sign);
        NS_TEST_EXPECT_MSG_EQ(oversized.has_value(), false, "Sealed an oversized payload");
    }
};

/** Checks canonical envelope limits and malformed clear fields before cryptography. */
class TulparDtnBundleEnvelopeTestCase : public TestCase
{
  public:
    /** Register the DTN wire format bounds test. */
    TulparDtnBundleEnvelopeTestCase()
        : TestCase("RSD-NET-05e reject malformed sealed DTN bundle envelopes")
    {
    }

  private:
    /** Check a maximum-size structural vector, both bitmap ends and malformed variants. */
    void DoRun() override
    {
        std::array<DtnBundleNodeId, 20> roster{};
        for (std::size_t i = 0; i < roster.size(); ++i)
        {
            roster[i][0] = static_cast<std::uint8_t>(i + 1);
        }

        // Known wire offsets for a 20-vehicle roster, independent of the codec.
        constexpr std::size_t bitmap = 21;
        constexpr std::size_t length = 1592;
        crypto::Bytes maximum(65535);
        maximum[0] = 20;
        maximum[19] = 1;
        maximum[20] = 1;
        maximum[bitmap] = 0x80;
        maximum[length] = 0xE7;
        maximum[length + 1] = 0xA2; // 59,298 bytes.
        const auto firstRecipient = DecodeDtnBundleEnvelope(maximum, roster);
        NS_TEST_ASSERT_MSG_EQ(firstRecipient.has_value(), true, "Rejected the maximum envelope");
        NS_TEST_EXPECT_MSG_EQ((firstRecipient->metadata.destination == roster.front()),
                              true,
                              "Wrong first bitmap position");
        NS_TEST_EXPECT_MSG_EQ(firstRecipient->sealedContent.size(), 59314U, "Wrong sealed width");

        auto last = maximum;
        last[0] = 1;
        last[bitmap] = 0;
        last[bitmap + 2] = 0x10;
        const auto lastRecipient = DecodeDtnBundleEnvelope(last, roster);
        NS_TEST_ASSERT_MSG_EQ(lastRecipient.has_value(), true, "Rejected roster position 19");
        NS_TEST_EXPECT_MSG_EQ((lastRecipient->metadata.destination == roster.back()),
                              true,
                              "Wrong last bitmap position");

        auto truncated = maximum;
        truncated.pop_back();
        CheckRejected(truncated, roster, "Accepted a truncated signature");
        auto trailing = maximum;
        trailing.push_back(0);
        CheckRejected(trailing, roster, "Accepted trailing bytes");

        auto invalid = maximum;
        invalid[length + 1] = 0xA3;
        invalid.push_back(0);
        CheckRejected(invalid, roster, "Accepted oversized ciphertext");
        invalid = maximum;
        invalid[length] = 0;
        invalid[length + 1] = 0;
        invalid.resize(6237);
        CheckRejected(invalid, roster, "Accepted empty ciphertext");
        invalid = maximum;
        invalid[bitmap] = 0;
        CheckRejected(invalid, roster, "Accepted an empty roster bitmap");
        invalid[bitmap] = 0xC0;
        CheckRejected(invalid, roster, "Accepted two destinations");
        invalid[bitmap] = 0;
        invalid[bitmap + 2] = 0x01;
        CheckRejected(invalid, roster, "Accepted a nonzero padding bit");
        invalid = last;
        invalid[0] = 20;
        CheckRejected(invalid, roster, "Accepted a bundle addressed to its source");
        invalid[0] = 21;
        CheckRejected(invalid, roster, "Accepted a source outside the roster");
        invalid = maximum;
        invalid[19] = 0;
        CheckRejected(invalid, roster, "Accepted zero lifetime");
        invalid[19] = 1;
        std::fill_n(invalid.begin() + 8, 8, 0xFF);
        invalid[8] = 0x7F;
        CheckRejected(invalid, roster, "Accepted an expiry beyond simulation time");
        invalid = maximum;
        invalid[20] = 3;
        CheckRejected(invalid, roster, "Accepted a class outside C1 and C2");
    }

    /**
     * Check that a malformed vector has no structural interpretation.
     * @param wire Malformed envelope bytes
     * @param roster Verified fixture roster
     * @param diagnostic Failure message
     */
    void CheckRejected(crypto::ByteView wire, DtnBundleRoster roster, const char* diagnostic)
    {
        const auto decoded = DecodeDtnBundleEnvelope(wire, roster);
        NS_TEST_EXPECT_MSG_EQ(decoded.has_value(), false, diagnostic);
    }
};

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

class TulparDelTestSuite : public TestSuite
{
  public:
    TulparDelTestSuite()
        : TestSuite("tulpar-del", Type::UNIT)
    {
        AddTestCase(new TulparDisconnectedBundleProtectionTestCase, Duration::QUICK);
        AddTestCase(new TulparDtnBundleEnvelopeTestCase, Duration::QUICK);
        AddTestCase(new TulparBundleQueuePriorityTestCase, Duration::QUICK);
        AddTestCase(new TulparDeliveryExpiryTestCase(DeliveryLifetime::State::Retrying),
                    Duration::QUICK);
        AddTestCase(new TulparDeliveryExpiryTestCase(DeliveryLifetime::State::Bundled),
                    Duration::QUICK);
        AddTestCase(new TulparDeliveredBeforeExpiryTestCase, Duration::QUICK);
    }
};

static TulparDelTestSuite g_tulparDelTestSuite; ///< Static instance of the suite.

} // namespace ns3::tulpar
