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
    /**
     * Make fixture header bytes independent of the DTN wire codec under review.
     * @param destination Fixture destination
     * @return Encoding callback binding the destination, encapsulation and length
     */
    static DisconnectedBundleHeader ForDestination(std::uint8_t destination)
    {
        return [destination](crypto::ByteView encapsulation,
                             std::size_t length) -> std::optional<crypto::Bytes> {
            if (length > 255)
            {
                return std::nullopt;
            }
            crypto::Bytes header{0xA5, destination};
            header.insert(header.end(), encapsulation.begin(), encapsulation.end());
            header.push_back(static_cast<std::uint8_t>(length));
            return header;
        };
    }

    /** Exercise two seals to one recipient, then check wrong keys and altered fields. */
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
        const auto destinationKey = recipient->EncapsulationKey();
        const auto sourceKey = source->PublicKey();
        const auto encode = ForDestination(2);
        const auto sign = [&source](crypto::ByteView bytes) { return source->Sign(bytes); };
        const auto first = SealDisconnectedBundle(message, destinationKey, *random, encode, sign);
        const auto second = SealDisconnectedBundle(message, destinationKey, *random, encode, sign);
        NS_TEST_ASSERT_MSG_EQ((first && second), true, "Could not seal both bundles");
        NS_TEST_EXPECT_MSG_EQ(first->encapsulation.size(),
                              crypto::kMlKemCiphertextSize,
                              "Wrong encapsulation size");
        NS_TEST_EXPECT_MSG_EQ(first->sealedContent.size(),
                              message.size() + crypto::kAesGcmTagSize,
                              "Wrong ciphertext or tag size");
        NS_TEST_EXPECT_MSG_EQ(first->signature.size(),
                              crypto::kMlDsaSignatureSize,
                              "Wrong source signature size");

        const auto firstKey = recipient->Decapsulate(first->encapsulation);
        const auto secondKey = recipient->Decapsulate(second->encapsulation);
        NS_TEST_ASSERT_MSG_EQ((firstKey && secondKey), true, "Could not recover both bundle keys");
        NS_TEST_EXPECT_MSG_EQ((*firstKey != *secondKey), true, "The two bundles reused a key");

        unsigned decapsulationCalls = 0;
        const auto decryptKey = [&recipient, &decapsulationCalls](crypto::ByteView ciphertext) {
            ++decapsulationCalls;
            return recipient->Decapsulate(ciphertext);
        };
        for (const auto* bundle : {&*first, &*second})
        {
            const auto opened = OpenDisconnectedBundle(*bundle, sourceKey, encode, decryptKey);
            NS_TEST_ASSERT_MSG_EQ(opened.has_value(), true, "Valid recipient or signature failed");
            NS_TEST_EXPECT_MSG_EQ((*opened == message), true, "Wrong plaintext");
        }

        const auto decryptWrongKey = [&otherRecipient](crypto::ByteView ciphertext) {
            return otherRecipient->Decapsulate(ciphertext);
        };
        const auto wrongRecipient =
            OpenDisconnectedBundle(*first, sourceKey, encode, decryptWrongKey);
        NS_TEST_EXPECT_MSG_EQ(wrongRecipient.has_value(),
                              false,
                              "A different key opened the bundle");

        const auto wrongSigner =
            OpenDisconnectedBundle(*first, otherSource->PublicKey(), encode, decryptKey);
        NS_TEST_EXPECT_MSG_EQ(wrongSigner.has_value(), false, "Accepted a different source key");

        const auto changedDestination =
            OpenDisconnectedBundle(*first, sourceKey, ForDestination(3), decryptKey);
        NS_TEST_EXPECT_MSG_EQ(changedDestination.has_value(), false, "Accepted altered metadata");

        auto changedBundle = *first;
        changedBundle.sealedContent.front() ^= 1;
        const auto changedContent =
            OpenDisconnectedBundle(changedBundle, sourceKey, encode, decryptKey);
        NS_TEST_EXPECT_MSG_EQ(changedContent.has_value(), false, "Accepted altered ciphertext");
        changedBundle = *first;
        changedBundle.signature.front() ^= 1;
        const auto changedSignature =
            OpenDisconnectedBundle(changedBundle, sourceKey, encode, decryptKey);
        NS_TEST_EXPECT_MSG_EQ(changedSignature.has_value(), false, "Accepted an altered signature");
        NS_TEST_EXPECT_MSG_EQ(decapsulationCalls, 2U, "Decapsulated an unauthenticated bundle");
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
