/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_DISCONNECTED_BUNDLE_H
#define TULPAR_DISCONNECTED_BUNDLE_H

#include "tulpar-dtn-bundle-envelope.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

namespace ns3::tulpar
{

/**
 * Resolve a certified public key for its roster vehicle.
 * Return an empty view for a missing key, otherwise borrow bytes valid during the operation.
 */
using DisconnectedBundleKeyLookup = std::function<crypto::ByteView(const DtnBundleNodeId&)>;

/// Sign the complete bundle transcript with the source's M-CRY service.
using DisconnectedBundleSigner = std::function<crypto::Bytes(crypto::ByteView)>;
/// Decapsulate through M-CRY using the receiving destination's static key.
using DisconnectedBundleDecapsulator =
    std::function<std::optional<crypto::Bytes>(crypto::ByteView)>;

namespace detail
{

/// Sealed-message IV from crypto.md Section 5.6 (use 5, other fields zero).
inline constexpr std::array<std::uint8_t, crypto::kAesGcmIvSize> kDisconnectedBundleIv{5};
/// Domain label for clear fields authenticated by the bundle's GCM tag.
inline constexpr std::string_view kDisconnectedBundleAadDomain = "TULPAR/1/dtn-aad";
/// Domain label for the signature over the clear fields and the sealed content.
inline constexpr std::string_view kDisconnectedBundleSignatureDomain = "TULPAR/1/dtn-bundle";

/**
 * Prefix a bundle transcript with its domain label.
 * @param domain Domain label
 * @param wire Canonical wire bytes covered by the operation
 * @return Bytes passed to M-CRY
 */
inline crypto::Bytes
MakeDisconnectedBundleTranscript(std::string_view domain, crypto::ByteView wire)
{
    crypto::Bytes bytes;
    bytes.reserve(domain.size() + wire.size());
    bytes.insert(bytes.end(), domain.begin(), domain.end());
    bytes.insert(bytes.end(), wire.begin(), wire.end());
    return bytes;
}

} // namespace detail

/**
 * Seal and sign one bundle for an unreachable destination.
 * @param metadata Source, distinct destination, creation time, lifetime and class
 * @param roster Verified mission roster defining the bitmap
 * @param plaintext Message content
 * @param findRecipientKey Lookup of the destination's certified static ML-KEM-1024 public key
 * @param encapsulationRandom M-CRY's continuing encapsulation stream for the current start
 * @param sign Sign with the source's M-CRY service
 * @return Canonical wire bytes ready for DTN storage, or no result on invalid input or failure
 */
[[nodiscard]] inline std::optional<crypto::Bytes>
SealDisconnectedBundle(const DtnBundleMetadata& metadata,
                       DtnBundleRoster roster,
                       crypto::ByteView plaintext,
                       const DisconnectedBundleKeyLookup& findRecipientKey,
                       crypto::DeterministicRandom& encapsulationRandom,
                       const DisconnectedBundleSigner& sign)
{
    auto wire = detail::MakeDtnBundleHeader(metadata, roster, plaintext.size());
    if (!wire || !findRecipientKey || !sign)
    {
        return std::nullopt;
    }
    const auto recipientKey = findRecipientKey(metadata.destination);
    if (recipientKey.size() != crypto::kMlKemEncapsulationKeySize)
    {
        return std::nullopt;
    }
    const auto encapsulation =
        crypto::MlKem1024Encapsulate(recipientKey,
                                     encapsulationRandom.Draw(crypto::kMlKemRandomnessSize));
    if (!encapsulation)
    {
        return std::nullopt;
    }

    const auto encapsulationOffset =
        wire->size() - crypto::kMlKemCiphertextSize - detail::kDtnLengthBytes;
    std::copy(encapsulation->ciphertext.begin(),
              encapsulation->ciphertext.end(),
              wire->begin() + encapsulationOffset);
    const auto aad =
        detail::MakeDisconnectedBundleTranscript(detail::kDisconnectedBundleAadDomain, *wire);
    const auto sealed = crypto::Aes256GcmSeal(encapsulation->sharedSecret,
                                              detail::kDisconnectedBundleIv,
                                              aad,
                                              plaintext);
    if (!sealed)
    {
        return std::nullopt;
    }

    wire->reserve(wire->size() + sealed->size() + crypto::kMlDsaSignatureSize);
    wire->insert(wire->end(), sealed->begin(), sealed->end());
    const auto signature =
        sign(detail::MakeDisconnectedBundleTranscript(detail::kDisconnectedBundleSignatureDomain,
                                                      *wire));
    if (signature.size() != crypto::kMlDsaSignatureSize)
    {
        return std::nullopt;
    }
    wire->insert(wire->end(), signature.begin(), signature.end());
    return wire;
}

/**
 * Verify the source signature before trying to open a disconnected destination bundle.
 * @param wire Received wire bytes
 * @param roster Verified mission roster defining the bitmap
 * @param localDestination Own vehicle identifier
 * @param findSourceKey Lookup of the encoded source's certified ML-DSA-87 public key
 * @param decapsulate Use the local destination's static ML-KEM-1024 key through M-CRY
 * @return Plaintext only when both the source signature and the recipient tag verify
 */
[[nodiscard]] inline std::optional<crypto::Bytes>
OpenDisconnectedBundle(crypto::ByteView wire,
                       DtnBundleRoster roster,
                       const DtnBundleNodeId& localDestination,
                       const DisconnectedBundleKeyLookup& findSourceKey,
                       const DisconnectedBundleDecapsulator& decapsulate)
{
    if (!findSourceKey || !decapsulate)
    {
        return std::nullopt;
    }
    const auto envelope = DecodeDtnBundleEnvelope(wire, roster);
    if (!envelope || envelope->metadata.destination != localDestination)
    {
        return std::nullopt;
    }
    const auto sourceKey = findSourceKey(envelope->metadata.source);
    if (sourceKey.size() != crypto::kMlDsaPublicKeySize)
    {
        return std::nullopt;
    }
    const auto signedBytes = wire.first(wire.size() - envelope->signature.size());
    const auto transcript =
        detail::MakeDisconnectedBundleTranscript(detail::kDisconnectedBundleSignatureDomain,
                                                 signedBytes);
    if (!crypto::MlDsa87Verify(sourceKey, transcript, envelope->signature))
    {
        return std::nullopt;
    }
    const auto sharedSecret = decapsulate(envelope->encapsulation);
    if (!sharedSecret)
    {
        return std::nullopt;
    }
    const auto aad = detail::MakeDisconnectedBundleTranscript(detail::kDisconnectedBundleAadDomain,
                                                              envelope->header);
    return crypto::Aes256GcmOpen(*sharedSecret,
                                 detail::kDisconnectedBundleIv,
                                 aad,
                                 envelope->sealedContent);
}

} // namespace ns3::tulpar

#endif // TULPAR_DISCONNECTED_BUNDLE_H
