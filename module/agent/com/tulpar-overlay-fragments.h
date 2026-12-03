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
        std::copy(header.sender.begin(), header.sender.end(), datagram.begin() + 2);
        std::copy(header.nextHop.begin(), header.nextHop.end(), datagram.begin() + 10);
        writeUint64(18, *counter);
        writeUint64(26, header.messageId);
        datagram[34] = static_cast<std::uint8_t>(i);
        datagram[35] = fragmentCount;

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

} // namespace ns3::tulpar

#endif // TULPAR_OVERLAY_FRAGMENTS_H
