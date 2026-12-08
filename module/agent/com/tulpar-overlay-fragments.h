/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_OVERLAY_FRAGMENTS_H
#define TULPAR_OVERLAY_FRAGMENTS_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

/// Maximum message bytes in one overlay fragment, before the header (RSD-NET-01f).
inline constexpr std::size_t kOverlayFragmentPayloadBytes = 1400;
/// Width of the hop or swarm-key authentication tag in the overlay header.
inline constexpr std::size_t kOverlayFragmentTagBytes = 16;
/// Width of the authenticated header prefix, excluding the tag (encodings.md, Section 4.4).
inline constexpr std::size_t kOverlayFragmentAadBytes = 36;
/// Total width of the overlay header, including the tag.
inline constexpr std::size_t kOverlayFragmentHeaderBytes =
    kOverlayFragmentAadBytes + kOverlayFragmentTagBytes;
/// The overlay header carries the number of fragments as an unsigned byte.
inline constexpr std::size_t kOverlayMaxFragments = std::numeric_limits<std::uint8_t>::max();

/** Header fields shared by all fragments of a protected overlay message. */
struct OverlayMessageHeader
{
    std::uint8_t suiteSchemaId;          ///< Version and suite byte selected by the sender.
    std::uint8_t frameType;              ///< Protected frame type selected by the sender.
    std::array<std::uint8_t, 8> sender;  ///< Sender's certificate identifier.
    std::array<std::uint8_t, 8> nextHop; ///< Next-hop identifier, or all ones for broadcast.
    std::uint64_t messageId;             ///< Sender-local message identifier.
};

/// A serialized overlay header followed by its protected fragment payload.
using OverlayDatagram = std::vector<std::uint8_t>;

/**
 * Allocate a fresh frame counter for the sender and key, or return no value on exhaustion.
 * An allocated counter remains spent if building the message fails partway through.
 */
using OverlayFragmentCounter = std::function<std::optional<std::uint64_t>()>;

/**
 * Seal a fragment through M-CRY with the selected key, counter and encoded header prefix.
 * The caller supplies the sealer for the same sender and key as the counter allocator. The
 * arguments are the counter for IV construction, the exact authenticated header bytes, and the
 * plaintext. The result contains the AES-GCM ciphertext followed by its tag.
 */
using OverlayFragmentSealer = std::function<std::optional<OverlayDatagram>(
    std::uint64_t,
    std::span<const std::uint8_t, kOverlayFragmentAadBytes>,
    std::span<const std::uint8_t>)>;

/** One fragment after the receiving key has authenticated its header and payload. */
struct OpenedOverlayFragment
{
    OverlayMessageHeader header; ///< Common fields of the authenticated message.
    std::uint64_t counter;       ///< Authenticated frame counter.
    std::uint8_t fragmentIndex;  ///< Zero-based index in the message.
    std::uint8_t fragmentCount;  ///< Number of fragments in the message.
    OverlayDatagram plaintext;   ///< Authenticated fragment content.
};

/**
 * Open a fragment through M-CRY using the receiving hop or swarm key.
 * Header fields are untrusted inputs to key and frame selection. The opener receives
 * the counter for IV construction, the exact authenticated prefix, and ciphertext
 * followed by the tag. Return plaintext only on successful authentication.
 */
using OverlayFragmentOpener = std::function<std::optional<OverlayDatagram>(
    const OverlayMessageHeader&,
    std::uint64_t,
    std::span<const std::uint8_t, kOverlayFragmentAadBytes>,
    std::span<const std::uint8_t>)>;

namespace detail
{

/// Canonical field offsets in the overlay header (encodings.md Section 4.4).
inline constexpr std::size_t kOverlaySenderOffset = 2;
inline constexpr std::size_t kOverlayNextHopOffset = 10;
inline constexpr std::size_t kOverlayCounterOffset = 18;
inline constexpr std::size_t kOverlayMessageIdOffset = 26;
inline constexpr std::size_t kOverlayFragmentIndexOffset = 34;
inline constexpr std::size_t kOverlayFragmentCountOffset = 35;

/** Read an unsigned 64-bit field from an already bounded overlay header. */
inline std::uint64_t
ReadOverlayUint64(std::span<const std::uint8_t, sizeof(std::uint64_t)> bytes)
{
    std::uint64_t value = 0;
    for (const auto byte : bytes)
    {
        value = (value << 8) | byte;
    }
    return value;
}

} // namespace detail

/**
 * Split, protect and encode the fragments of one AES-GCM overlay message (RSD-NET-01f).
 * @param header The common header fields, with the assigned suite and protected frame type.
 * @param message Message bytes. An empty message still produces a single tagged fragment.
 * @param nextCounter Counter allocator for the frame's sender and protection key.
 * @param seal M-CRY protection using that key and the encoded header prefix.
 * @return Ordered datagrams ready for UDP, or no result on overflow or protection failure.
 */
[[nodiscard]] inline std::optional<std::vector<OverlayDatagram>>
FragmentOverlayMessage(const OverlayMessageHeader& header,
                       std::span<const std::uint8_t> message,
                       const OverlayFragmentCounter& nextCounter,
                       const OverlayFragmentSealer& seal)
{
    if (!nextCounter || !seal ||
        message.size() > kOverlayMaxFragments * kOverlayFragmentPayloadBytes)
    {
        return std::nullopt;
    }

    const auto count = std::max<std::size_t>(1,
                                             (message.size() + kOverlayFragmentPayloadBytes - 1) /
                                                 kOverlayFragmentPayloadBytes);
    const auto fragmentCount = static_cast<std::uint8_t>(count);
    std::vector<OverlayDatagram> datagrams;
    datagrams.reserve(count);
    std::optional<std::uint64_t> previousCounter;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto length = std::min(kOverlayFragmentPayloadBytes, message.size());
        const auto counter = nextCounter();
        if (!counter || (previousCounter && *counter <= *previousCounter))
        {
            return std::nullopt;
        }
        previousCounter = counter;

        auto& datagram = datagrams.emplace_back(kOverlayFragmentHeaderBytes + length);
        const auto writeUint64 = [&datagram](std::size_t offset, std::uint64_t value) {
            for (std::size_t byte = sizeof(value); byte > 0; --byte)
            {
                datagram[offset + byte - 1] = static_cast<std::uint8_t>(value);
                value >>= 8;
            }
        };
        datagram[0] = header.suiteSchemaId;
        datagram[1] = header.frameType;
        std::copy(header.sender.begin(),
                  header.sender.end(),
                  datagram.begin() + detail::kOverlaySenderOffset);
        std::copy(header.nextHop.begin(),
                  header.nextHop.end(),
                  datagram.begin() + detail::kOverlayNextHopOffset);
        writeUint64(detail::kOverlayCounterOffset, *counter);
        writeUint64(detail::kOverlayMessageIdOffset, header.messageId);
        datagram[detail::kOverlayFragmentIndexOffset] = static_cast<std::uint8_t>(i);
        datagram[detail::kOverlayFragmentCountOffset] = fragmentCount;

        const auto aad = std::span<const std::uint8_t>(datagram).first<kOverlayFragmentAadBytes>();
        const auto sealed = seal(*counter, aad, message.first(length));
        if (!sealed || sealed->size() != length + kOverlayFragmentTagBytes)
        {
            return std::nullopt;
        }

        std::copy_n(sealed->end() - kOverlayFragmentTagBytes,
                    kOverlayFragmentTagBytes,
                    datagram.begin() + kOverlayFragmentAadBytes);
        std::copy_n(sealed->begin(), length, datagram.begin() + kOverlayFragmentHeaderBytes);
        message = message.subspan(length);
    }
    return datagrams;
}

/**
 * Validate the framing and authenticate one received AES-GCM overlay fragment (RSD-NET-01f).
 * The receiving session applies replay protection to the authenticated counter.
 * @param datagram Exact UDP payload, including the overlay header and its tag
 * @param open Receiving session's M-CRY opener and header acceptance policy
 * @return Authenticated metadata and plaintext, or no result for a rejected datagram
 */
[[nodiscard]] inline std::optional<OpenedOverlayFragment>
OpenOverlayFragment(std::span<const std::uint8_t> datagram, const OverlayFragmentOpener& open)
{
    if (!open || datagram.size() < kOverlayFragmentHeaderBytes ||
        datagram.size() > kOverlayFragmentHeaderBytes + kOverlayFragmentPayloadBytes)
    {
        return std::nullopt;
    }

    const auto index = datagram[detail::kOverlayFragmentIndexOffset];
    const auto count = datagram[detail::kOverlayFragmentCountOffset];
    if (count == 0 || index >= count)
    {
        return std::nullopt;
    }

    using Counter = std::uint64_t;
    const auto aad = datagram.first<kOverlayFragmentAadBytes>();
    const auto counter =
        detail::ReadOverlayUint64(aad.subspan<detail::kOverlayCounterOffset, sizeof(Counter)>());
    OverlayMessageHeader header{
        .suiteSchemaId = aad[0],
        .frameType = aad[1],
        .sender = {},
        .nextHop = {},
        .messageId = detail::ReadOverlayUint64(
            aad.subspan<detail::kOverlayMessageIdOffset, sizeof(Counter)>()),
    };
    std::copy_n(aad.begin() + detail::kOverlaySenderOffset,
                header.sender.size(),
                header.sender.begin());
    std::copy_n(aad.begin() + detail::kOverlayNextHopOffset,
                header.nextHop.size(),
                header.nextHop.begin());

    const auto ciphertext = datagram.subspan(kOverlayFragmentHeaderBytes);
    const auto tag = datagram.subspan<kOverlayFragmentAadBytes, kOverlayFragmentTagBytes>();
    OverlayDatagram sealed(ciphertext.size() + tag.size());
    const auto tagStart = std::ranges::copy(ciphertext, sealed.begin()).out;
    std::ranges::copy(tag, tagStart);
    auto plaintext = open(header, counter, aad, sealed);
    if (!plaintext || plaintext->size() != ciphertext.size())
    {
        return std::nullopt;
    }
    return OpenedOverlayFragment{header, counter, index, count, std::move(*plaintext)};
}

} // namespace ns3::tulpar

#endif // TULPAR_OVERLAY_FRAGMENTS_H
