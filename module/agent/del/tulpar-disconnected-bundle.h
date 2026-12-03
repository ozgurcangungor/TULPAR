/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_DISCONNECTED_BUNDLE_H
#define TULPAR_DISCONNECTED_BUNDLE_H

#include "tulpar-crypto.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>

namespace ns3::tulpar
{

/** Cryptographic fields of a disconnected destination bundle (RSD-NET-05e). */
struct DisconnectedBundleProtection
{
    crypto::Bytes encapsulation; ///< Encapsulation to the destination's static key.
    crypto::Bytes sealedContent; ///< Ciphertext followed by its AES-GCM tag.
    crypto::Bytes signature;     ///< Source ML-DSA-87 signature.
};

/**
 * Encode the clear bundle fields, including the encapsulation and ciphertext length.
 * The encoder binds the source, destination and other metadata and enforces the codec's
 * bounds. Return no bytes on malformed fields. The length excludes the GCM tag.
 */
using DisconnectedBundleHeader =
    std::function<std::optional<crypto::Bytes>(crypto::ByteView, std::size_t)>;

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
 * @param header Clear bundle fields encoded by the caller
 * @param sealedContent Optional ciphertext and tag included by the signature
 * @return Bytes passed to M-CRY
 */
inline crypto::Bytes
MakeDisconnectedBundleTranscript(std::string_view domain,
                                 crypto::ByteView header,
                                 crypto::ByteView sealedContent = {})
{
    crypto::Bytes bytes;
    bytes.reserve(domain.size() + header.size() + sealedContent.size());
    bytes.insert(bytes.end(), domain.begin(), domain.end());
    bytes.insert(bytes.end(), header.begin(), header.end());
    bytes.insert(bytes.end(), sealedContent.begin(), sealedContent.end());
    return bytes;
}

} // namespace detail

/**
 * Seal and sign one bundle for an unreachable destination.
 * @param plaintext Message content
 * @param recipientKey Destination's certified static ML-KEM-1024 public key
 * @param encapsulationRandom M-CRY's continuing encapsulation stream for the current start
 * @param encodeHeader Encode the clear fields for the bundle being created
 * @param sign Sign with the source's M-CRY service
 * @return The complete cryptographic fields, or no result if protection fails
 */
[[nodiscard]] inline std::optional<DisconnectedBundleProtection>
SealDisconnectedBundle(crypto::ByteView plaintext,
                       crypto::ByteView recipientKey,
                       crypto::DeterministicRandom& encapsulationRandom,
                       const DisconnectedBundleHeader& encodeHeader,
                       const DisconnectedBundleSigner& sign)
{
    if (!encodeHeader || !sign || recipientKey.size() != crypto::kMlKemEncapsulationKeySize)
    {
        return std::nullopt;
    }
    auto encapsulation =
        crypto::MlKem1024Encapsulate(recipientKey,
                                     encapsulationRandom.Draw(crypto::kMlKemRandomnessSize));
    if (!encapsulation)
    {
        return std::nullopt;
    }

    const auto header = encodeHeader(encapsulation->ciphertext, plaintext.size());
    if (!header)
    {
        return std::nullopt;
    }
    const auto aad =
        detail::MakeDisconnectedBundleTranscript(detail::kDisconnectedBundleAadDomain, *header);
    auto sealed = crypto::Aes256GcmSeal(encapsulation->sharedSecret,
                                        detail::kDisconnectedBundleIv,
                                        aad,
                                        plaintext);
    if (!sealed)
    {
        return std::nullopt;
    }

    auto signature =
        sign(detail::MakeDisconnectedBundleTranscript(detail::kDisconnectedBundleSignatureDomain,
                                                      *header,
                                                      *sealed));
    if (signature.size() != crypto::kMlDsaSignatureSize)
    {
        return std::nullopt;
    }
    return DisconnectedBundleProtection{std::move(encapsulation->ciphertext),
                                        std::move(*sealed),
                                        std::move(signature)};
}

/**
 * Verify the source signature before trying to open a disconnected destination bundle.
 * @param bundle Cryptographic fields of the received bundle
 * @param sourceKey Certified ML-DSA-87 public key of the encoded source
 * @param encodeHeader Encode the clear fields of the received bundle
 * @param decapsulate Use the local destination's static ML-KEM-1024 key through M-CRY
 * @return Plaintext only when both the source signature and the recipient tag verify
 */
[[nodiscard]] inline std::optional<crypto::Bytes>
OpenDisconnectedBundle(const DisconnectedBundleProtection& bundle,
                       crypto::ByteView sourceKey,
                       const DisconnectedBundleHeader& encodeHeader,
                       const DisconnectedBundleDecapsulator& decapsulate)
{
    if (!encodeHeader || !decapsulate ||
        bundle.encapsulation.size() != crypto::kMlKemCiphertextSize ||
        bundle.sealedContent.size() < crypto::kAesGcmTagSize ||
        bundle.signature.size() != crypto::kMlDsaSignatureSize)
    {
        return std::nullopt;
    }
    const auto header =
        encodeHeader(bundle.encapsulation, bundle.sealedContent.size() - crypto::kAesGcmTagSize);
    if (!header || !crypto::MlDsa87Verify(sourceKey,
                                          detail::MakeDisconnectedBundleTranscript(
                                              detail::kDisconnectedBundleSignatureDomain,
                                              *header,
                                              bundle.sealedContent),
                                          bundle.signature))
    {
        return std::nullopt;
    }

    const auto sharedSecret = decapsulate(bundle.encapsulation);
    if (!sharedSecret)
    {
        return std::nullopt;
    }
    const auto aad =
        detail::MakeDisconnectedBundleTranscript(detail::kDisconnectedBundleAadDomain, *header);
    return crypto::Aes256GcmOpen(*sharedSecret,
                                 detail::kDisconnectedBundleIv,
                                 aad,
                                 bundle.sealedContent);
}

} // namespace ns3::tulpar

#endif // TULPAR_DISCONNECTED_BUNDLE_H
