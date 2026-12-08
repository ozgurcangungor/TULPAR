/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_OVERLAY_HOP_ACK_H
#define TULPAR_OVERLAY_HOP_ACK_H

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace ns3::tulpar
{

/// The largest fragment count representable in the overlay header.
inline constexpr std::size_t kHopAckMaxFragments = std::numeric_limits<std::uint8_t>::max();

/** Acknowledgment body for the original sender's message (RSD-NET-01d). */
struct HopAckBody
{
    std::uint64_t messageId{};                     ///< Original message identifier.
    std::uint8_t fragmentCount{};                  ///< Original message's fragment count.
    std::bitset<kHopAckMaxFragments> acknowledged; ///< Received fragment indices.

    /// Compare message identifiers, fragment counts and acknowledged indices.
    bool operator==(const HopAckBody&) const = default;
};

namespace detail
{

/// Width of the big-endian message ID.
inline constexpr std::size_t kHopAckMessageIdBytes = sizeof(std::uint64_t);
/// Message ID and one-byte fragment count before the bitmap.
inline constexpr std::size_t kHopAckBitmapOffset = kHopAckMessageIdBytes + 1;

/** @return The number of bitmap bytes needed for @p fragmentCount fragments. */
constexpr std::size_t
HopAckBitmapBytes(std::uint8_t fragmentCount)
{
    return (fragmentCount + 7U) / 8U;
}

} // namespace detail

/**
 * Encode the canonical Hop ACK body (network-delivery-formats.md, Hop acknowledgment).
 * The counter and the hop tag are carried by the overlay header.
 * @param ack Acknowledged message and fragment indices
 * @return The encoded body, or no result when the count or bitmap is invalid
 */
[[nodiscard]] inline std::optional<std::vector<std::uint8_t>>
EncodeHopAckBody(const HopAckBody& ack)
{
    if (ack.fragmentCount == 0 || ack.acknowledged.none() ||
        (ack.acknowledged >> ack.fragmentCount).any())
    {
        return std::nullopt;
    }

    std::vector<std::uint8_t> body(detail::kHopAckBitmapOffset +
                                   detail::HopAckBitmapBytes(ack.fragmentCount));
    for (std::size_t i = 0; i < detail::kHopAckMessageIdBytes; ++i)
    {
        body[i] = static_cast<std::uint8_t>(ack.messageId >>
                                            (8 * (detail::kHopAckMessageIdBytes - 1 - i)));
    }
    body[detail::kHopAckMessageIdBytes] = ack.fragmentCount;
    for (std::size_t i = 0; i < ack.fragmentCount; ++i)
    {
        if (ack.acknowledged.test(i))
        {
            body[detail::kHopAckBitmapOffset + i / 8] |=
                static_cast<std::uint8_t>(0x80U >> (i % 8));
        }
    }
    return body;
}

/**
 * Decode a canonical Hop ACK body and reject invalid sizes, padding and empty acknowledgments.
 * The caller must authenticate the overlay frame and match the decoded message identity and
 * fragment count against the outstanding message before acting on the acknowledgment.
 * @param body ACK body bytes without the overlay header
 * @return The decoded acknowledgment, or no result on malformed input
 */
[[nodiscard]] inline std::optional<HopAckBody>
DecodeHopAckBody(std::span<const std::uint8_t> body)
{
    if (body.size() <= detail::kHopAckBitmapOffset)
    {
        return std::nullopt;
    }
    const auto fragmentCount = body[detail::kHopAckMessageIdBytes];
    if (fragmentCount == 0 ||
        body.size() != detail::kHopAckBitmapOffset + detail::HopAckBitmapBytes(fragmentCount))
    {
        return std::nullopt;
    }
    const unsigned paddingBits = (8U - fragmentCount % 8U) % 8U;
    if ((body.back() & ((1U << paddingBits) - 1U)) != 0)
    {
        return std::nullopt;
    }

    HopAckBody ack;
    ack.fragmentCount = fragmentCount;
    for (const auto byte : body.first(detail::kHopAckMessageIdBytes))
    {
        ack.messageId = (ack.messageId << 8) | byte;
    }
    for (std::size_t i = 0; i < fragmentCount; ++i)
    {
        const auto byte = body[detail::kHopAckBitmapOffset + i / 8];
        ack.acknowledged.set(i, (byte & (0x80U >> (i % 8))) != 0);
    }
    if (ack.acknowledged.none())
    {
        return std::nullopt;
    }
    return ack;
}

/** Semantic traffic class supplied by the authenticated overlay receive path. */
enum class HopAckTraffic
{
    C1,
    C2,
    Telemetry,
    Hello,
    Digest,
    Bundle,
    Other,
};

/** Fragment fields from one authenticated transmission to the local hop. */
struct ReceivedHopFragment
{
    HopAckTraffic traffic{HopAckTraffic::Other}; ///< Class established by the caller.
    std::uint64_t messageId{};                   ///< Message ID under the sending hop's session.
    std::uint8_t index{};                        ///< Index of the specific received fragment.
    std::uint8_t count{};                        ///< Original message's fragment count.
};

/// Send the encoded body under the active outgoing hop session to the frame's sender.
using SendSessionHopAck = std::function<bool(std::span<const std::uint8_t>)>;

/**
 * Acknowledge one received C1 or C2 fragment (RSD-NET-01d).
 * @param fragment Fields after validation of the incoming frame for the local hop
 * @param send Synchronous sender bound to the authenticated peer's active reverse session
 * @return True if one ACK was sent, or false for excluded traffic, invalid fields or send failure
 */
[[nodiscard]] inline bool
AcknowledgeReceivedHopFragment(const ReceivedHopFragment& fragment, const SendSessionHopAck& send)
{
    if ((fragment.traffic != HopAckTraffic::C1 && fragment.traffic != HopAckTraffic::C2) ||
        fragment.index >= fragment.count || !send)
    {
        return false;
    }

    HopAckBody ack{.messageId = fragment.messageId,
                   .fragmentCount = fragment.count,
                   .acknowledged = {}};
    ack.acknowledged.set(fragment.index);
    const auto body = EncodeHopAckBody(ack);
    return body && send(*body);
}

} // namespace ns3::tulpar

#endif // TULPAR_OVERLAY_HOP_ACK_H
