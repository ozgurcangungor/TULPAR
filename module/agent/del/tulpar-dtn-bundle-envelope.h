/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_DTN_BUNDLE_ENVELOPE_H
#define TULPAR_DTN_BUNDLE_ENVELOPE_H

#include "tulpar-bundle-queue.h"
#include "tulpar-crypto.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace ns3::tulpar
{

/// Eight-byte certificate identifier of a DTN bundle endpoint.
using DtnBundleNodeId = std::array<std::uint8_t, 8>;

/// Vehicle identifiers in the order of the verified mission roster.
using DtnBundleRoster = std::span<const DtnBundleNodeId>;

/// Maximum encrypted payload length, before the tag (TULPAR-480).
inline constexpr std::size_t kDtnMaxCiphertextBytes = 59298;

/** Clear metadata of a sealed bundle for a disconnected destination. */
struct DtnBundleMetadata
{
    DtnBundleNodeId source{};        ///< Source vehicle certificate identifier.
    std::uint64_t creationNs{};      ///< Creation time in simulation nanoseconds.
    std::uint32_t lifetimeMs{};      ///< Lifetime in milliseconds from creation.
    BundleKind kind{BundleKind::C1}; ///< C1 or C2 delivery class.
    DtnBundleNodeId destination{};   ///< Recipient selected by the roster bitmap.

    /// Compare the semantic values of the clear fields.
    bool operator==(const DtnBundleMetadata&) const = default;
};

/** Structurally decoded envelope. Byte views borrow the original wire buffer. */
struct DtnBundleEnvelopeView
{
    DtnBundleMetadata metadata;     ///< Decoded fields, pending source authentication.
    crypto::ByteView header;        ///< Clear wire bytes up to and including ciphertext length.
    crypto::ByteView encapsulation; ///< ML-KEM-1024 ciphertext inside the header.
    crypto::ByteView sealedContent; ///< Encrypted payload followed by the GCM tag.
    crypto::ByteView signature;     ///< Source ML-DSA-87 signature.
};

namespace detail
{

/// A DTN identity is the source ID followed by an eight-byte creation time.
inline constexpr std::size_t kDtnCreationOffset = DtnBundleNodeId{}.size();
/// The lifetime follows the 16-byte DTN identity.
inline constexpr std::size_t kDtnLifetimeOffset = kDtnCreationOffset + sizeof(std::uint64_t);
/// Class follows the four-byte lifetime.
inline constexpr std::size_t kDtnClassOffset = kDtnLifetimeOffset + sizeof(std::uint32_t);
/// The roster bitmap follows the class byte.
inline constexpr std::size_t kDtnBitmapOffset = kDtnClassOffset + 1;
/// Ciphertext length is a u16 prefix.
inline constexpr std::size_t kDtnLengthBytes = sizeof(std::uint16_t);
/// Width of the content tag and source signature together.
inline constexpr std::size_t kDtnTrailerBytes =
    crypto::kAesGcmTagSize + crypto::kMlDsaSignatureSize;
/// Class values shared with the TDP header.
inline constexpr std::uint8_t kDtnC1 = 1;
inline constexpr std::uint8_t kDtnC2 = 2;

static_assert(kDtnBitmapOffset + 3 + crypto::kMlKemCiphertextSize + kDtnLengthBytes +
                  kDtnMaxCiphertextBytes + kDtnTrailerBytes ==
              std::numeric_limits<std::uint16_t>::max());

/**
 * Store a fixed-width unsigned integer in big-endian order.
 * @param field Field to fill
 * @param value Value that fits the field
 */
inline void
WriteDtnInteger(std::span<std::uint8_t> field, std::uint64_t value)
{
    for (std::size_t i = field.size(); i > 0; --i)
    {
        field[i - 1] = static_cast<std::uint8_t>(value);
        value >>= 8;
    }
}

/**
 * Read a fixed-width unsigned integer in big-endian order.
 * @param field Integer bytes, at most eight
 * @return Decoded value
 */
inline std::uint64_t
ReadDtnInteger(crypto::ByteView field)
{
    std::uint64_t value = 0;
    for (const auto byte : field)
    {
        value = (value << 8) | byte;
    }
    return value;
}

/**
 * Check whether two different vehicles can be represented in the mission roster.
 * @param roster Verified roster
 * @return True for rosters with 2 to 20 vehicles
 */
inline bool
IsDtnRosterSizeValid(DtnBundleRoster roster)
{
    return roster.size() >= 2 && roster.size() <= 20;
}

/**
 * Check whether an identifier is usable for a vehicle endpoint.
 * @param id Endpoint identifier
 * @return True for identifiers other than headquarters and broadcast
 */
inline bool
IsDtnVehicleId(const DtnBundleNodeId& id)
{
    constexpr DtnBundleNodeId headquarters{};
    constexpr DtnBundleNodeId broadcast{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    return id != headquarters && id != broadcast;
}

/**
 * Validate the class, endpoint identifiers and the expiry addition.
 * @param metadata Clear bundle fields
 * @return True when the metadata satisfies the sealed bundle format
 */
inline bool
IsDtnBundleMetadataValid(const DtnBundleMetadata& metadata)
{
    constexpr auto maxSimTime =
        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    const auto lifetimeNs = static_cast<std::uint64_t>(metadata.lifetimeMs) * 1000000U;
    return IsDtnVehicleId(metadata.source) && IsDtnVehicleId(metadata.destination) &&
           metadata.source != metadata.destination && metadata.lifetimeMs != 0 &&
           metadata.creationNs <= maxSimTime - lifetimeNs &&
           (metadata.kind == BundleKind::C1 || metadata.kind == BundleKind::C2);
}

/**
 * Write clear fields and reserve the encapsulation field for the result of M-CRY.
 * @param metadata Clear bundle fields
 * @param roster Verified roster defining bitmap positions
 * @param contentSize Encrypted payload length before its GCM tag
 * @return Wire header including the ciphertext length, or no result for invalid input
 */
inline std::optional<crypto::Bytes>
MakeDtnBundleHeader(const DtnBundleMetadata& metadata,
                    DtnBundleRoster roster,
                    std::size_t contentSize)
{
    if (!IsDtnRosterSizeValid(roster) || !IsDtnBundleMetadataValid(metadata) || contentSize == 0 ||
        contentSize > kDtnMaxCiphertextBytes)
    {
        return std::nullopt;
    }
    const auto recipient = std::ranges::find(roster, metadata.destination);
    if (recipient == roster.end() || std::ranges::find(roster, metadata.source) == roster.end())
    {
        return std::nullopt;
    }
    const auto recipientPosition = static_cast<std::size_t>(recipient - roster.begin());
    const auto bitmapSize = (roster.size() + 7) / 8;
    crypto::Bytes header(kDtnBitmapOffset + bitmapSize + crypto::kMlKemCiphertextSize +
                         kDtnLengthBytes);
    const std::span<std::uint8_t> bytes(header);
    std::copy(metadata.source.begin(), metadata.source.end(), bytes.begin());
    WriteDtnInteger(bytes.subspan(kDtnCreationOffset, sizeof(std::uint64_t)), metadata.creationNs);
    WriteDtnInteger(bytes.subspan(kDtnLifetimeOffset, sizeof(std::uint32_t)), metadata.lifetimeMs);
    bytes[kDtnClassOffset] = metadata.kind == BundleKind::C1 ? kDtnC1 : kDtnC2;
    bytes[kDtnBitmapOffset + recipientPosition / 8] =
        static_cast<std::uint8_t>(0x80U >> (recipientPosition % 8));
    WriteDtnInteger(bytes.last(kDtnLengthBytes), contentSize);
    return header;
}

/**
 * Resolve the sole destination in a canonical roster bitmap.
 * @param bitmap Encoded destination set
 * @param roster Verified roster defining bitmap positions
 * @return The selected vehicle, or no result on extra, missing or padding bits
 */
inline std::optional<DtnBundleNodeId>
DecodeDtnBundleDestination(crypto::ByteView bitmap, DtnBundleRoster roster)
{
    std::optional<DtnBundleNodeId> destination;
    for (std::size_t i = 0; i < bitmap.size() * 8; ++i)
    {
        if ((bitmap[i / 8] & (0x80U >> (i % 8))) == 0)
        {
            continue;
        }
        if (destination || i >= roster.size())
        {
            return std::nullopt;
        }
        destination = roster[i];
    }
    return destination;
}

} // namespace detail

/**
 * Decode the canonical sealed DTN envelope from network-delivery-formats.md.
 * The environment must supply its verified roster. Call OpenDisconnectedBundle to
 * authenticate and decrypt before passing plaintext to the application.
 * @param wire Complete envelope
 * @param roster Verified roster defining bitmap positions
 * @return Parsed fields borrowing @p wire, or no result for an invalid envelope
 */
[[nodiscard]] inline std::optional<DtnBundleEnvelopeView>
DecodeDtnBundleEnvelope(crypto::ByteView wire, DtnBundleRoster roster)
{
    if (!detail::IsDtnRosterSizeValid(roster))
    {
        return std::nullopt;
    }
    const auto bitmapSize = (roster.size() + 7) / 8;
    const auto encapsulationOffset = detail::kDtnBitmapOffset + bitmapSize;
    const auto headerSize =
        encapsulationOffset + crypto::kMlKemCiphertextSize + detail::kDtnLengthBytes;
    if (wire.size() <= headerSize + detail::kDtnTrailerBytes)
    {
        return std::nullopt;
    }
    const auto header = wire.first(headerSize);
    const auto contentSize = detail::ReadDtnInteger(header.last(detail::kDtnLengthBytes));
    if (contentSize == 0 || contentSize > kDtnMaxCiphertextBytes ||
        wire.size() != headerSize + contentSize + detail::kDtnTrailerBytes)
    {
        return std::nullopt;
    }
    const auto kind = header[detail::kDtnClassOffset];
    const auto destination =
        detail::DecodeDtnBundleDestination(header.subspan(detail::kDtnBitmapOffset, bitmapSize),
                                           roster);
    if (!destination || (kind != detail::kDtnC1 && kind != detail::kDtnC2))
    {
        return std::nullopt;
    }
    DtnBundleNodeId source{};
    std::copy_n(header.begin(), source.size(), source.begin());
    const DtnBundleMetadata metadata{
        source,
        detail::ReadDtnInteger(header.subspan(detail::kDtnCreationOffset, sizeof(std::uint64_t))),
        static_cast<std::uint32_t>(detail::ReadDtnInteger(
            header.subspan(detail::kDtnLifetimeOffset, sizeof(std::uint32_t)))),
        kind == detail::kDtnC1 ? BundleKind::C1 : BundleKind::C2,
        *destination,
    };
    if (!detail::IsDtnBundleMetadataValid(metadata) ||
        std::ranges::find(roster, source) == roster.end())
    {
        return std::nullopt;
    }
    return DtnBundleEnvelopeView{metadata,
                                 header,
                                 header.subspan(encapsulationOffset, crypto::kMlKemCiphertextSize),
                                 wire.subspan(headerSize, contentSize + crypto::kAesGcmTagSize),
                                 wire.last(crypto::kMlDsaSignatureSize)};
}

} // namespace ns3::tulpar

#endif // TULPAR_DTN_BUNDLE_ENVELOPE_H
