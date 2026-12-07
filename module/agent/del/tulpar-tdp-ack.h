/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_TDP_ACK_H
#define TULPAR_TDP_ACK_H

#include "tulpar-crypto.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

/** End-to-end TDP receipt codes (TULPAR-480). */
enum class TdpAckCode : std::uint8_t
{
    Arrived = 0,
    Accepted = 1,
    RejectedMalformed = 2,
    RejectedUnauthorized = 3,
    RejectedPolicy = 4,
};

/** Inclusive interval of selectively acknowledged sequences. */
struct TdpAckRange
{
    std::uint64_t first{}; ///< First sequence included in the range.
    std::uint64_t last{};  ///< Last sequence included in the range.

    /// Compare inclusive endpoints.
    bool operator==(const TdpAckRange&) const = default;
};

/** End-to-end ACK fields independent of the acknowledgment counter. */
struct TdpAck
{
    std::uint8_t flow{};                  ///< Flow in the authenticated endpoint context.
    std::uint64_t cumulative{};           ///< Contiguous sequence prefix, or zero when empty.
    std::vector<TdpAckRange> selective;   ///< Selective intervals in increasing sequence order.
    TdpAckCode code{TdpAckCode::Arrived}; ///< ARRIVED, ACCEPTED, or a rejection reason.

    /// Compare all receipt fields.
    bool operator==(const TdpAck&) const = default;
};

/** Key and IV context of the acknowledging direction (crypto section 5.6). */
struct TdpAckSession
{
    crypto::ByteView key;                  ///< Directional end-to-end key owned by M-CRY.
    std::uint16_t acknowledgingPosition{}; ///< ACK sender's position in the verified roster.
    bool fromResponder{};                  ///< True for direction 1; false for direction 0.
};

/** ACK that passed end-to-end tag and wire-format validation. */
struct AuthenticatedTdpAck
{
    TdpAck fields;           ///< Receipt body.
    std::uint64_t counter{}; ///< Authenticated counter for the receiver's replay state.
};

/** Allocate the next ACK counter for the directional key across all its flows.
 * The allocator never repeats a value and returns no value at exhaustion, including at the
 * start-window boundary specified in crypto section 5.6. An issued value remains spent.
 */
using TdpAckCounterAllocator = std::function<std::optional<std::uint64_t>()>;

namespace detail
{

inline constexpr std::size_t kAckSequenceBytes = 5; ///< u40 sequence width.
inline constexpr std::uint64_t kAckMaxSequence = (std::uint64_t{1} << 40) - 1; ///< u40 limit.
inline constexpr std::size_t kAckCountOffset = 1 + kAckSequenceBytes; ///< Range count offset.
inline constexpr std::size_t kAckRangeOffset = kAckCountOffset + 1;   ///< First range offset.
inline constexpr std::size_t kAckRangeBytes = 2 * kAckSequenceBytes;  ///< Two inclusive endpoints.
inline constexpr std::size_t kAckMaxRanges = 32; ///< Maximum canonical range count.
inline constexpr std::size_t kAckCounterBytes = sizeof(std::uint64_t); ///< Clear counter width.
inline constexpr std::size_t kAckPrefixBytes =
    kAckRangeOffset + 1 + kAckCounterBytes; ///< Fixed fields before the tag.

/**
 * Write an unsigned integer into its already checked wire field.
 * @param bytes Destination bytes
 * @param value Integer value
 */
inline void
WriteAckInteger(std::span<std::uint8_t> bytes, std::uint64_t value)
{
    for (std::size_t i = bytes.size(); i > 0; --i)
    {
        bytes[i - 1] = static_cast<std::uint8_t>(value);
        value >>= 8;
    }
}

/**
 * Parse a big-endian unsigned integer.
 * @param bytes Field of at most eight bytes
 * @return Decoded value
 */
inline std::uint64_t
ReadAckInteger(crypto::ByteView bytes)
{
    std::uint64_t value = 0;
    for (auto byte : bytes)
    {
        value = (value << 8) | byte;
    }
    return value;
}

/**
 * Validate the fields and coalesce adjacent selective ranges without changing order.
 * @param ack Receipt to normalize in place
 * @return True if the receipt fits the approved wire format
 */
inline bool
NormalizeTdpAck(TdpAck& ack)
{
    if (ack.cumulative > kAckMaxSequence || ack.code > TdpAckCode::RejectedPolicy)
    {
        return false;
    }
    std::size_t count = 0;
    for (const auto range : ack.selective)
    {
        const auto previous = count == 0 ? ack.cumulative : ack.selective[count - 1].last;
        if (range.first <= previous || range.first > range.last || range.last > kAckMaxSequence)
        {
            return false;
        }
        if (count != 0 && range.first - previous == 1)
        {
            ack.selective[count - 1].last = range.last;
            continue;
        }
        if (count == kAckMaxRanges)
        {
            return false;
        }
        ack.selective[count++] = range;
    }
    ack.selective.resize(count);
    return true;
}

/**
 * Validate the session data used for every receipt under a directional key.
 * @param session Key and IV context
 * @return True if the key width and vehicle roster index are valid
 */
inline bool
IsTdpAckSessionValid(const TdpAckSession& session)
{
    return session.key.size() == crypto::kAesGcmKeySize && session.acknowledgingPosition < 20;
}

/**
 * Build the IV for an end-to-end acknowledgment from its clear counter.
 * @param session Context of the acknowledging endpoint
 * @param counter Counter bytes authenticated along with the other ACK fields
 * @return 12-byte IV defined in crypto section 5.6
 */
inline std::array<std::uint8_t, crypto::kAesGcmIvSize>
MakeTdpAckIv(const TdpAckSession& session, std::span<const std::uint8_t, kAckCounterBytes> counter)
{
    std::array<std::uint8_t, crypto::kAesGcmIvSize> iv{
        3,
        static_cast<std::uint8_t>(session.fromResponder),
    };
    WriteAckInteger(std::span(iv).subspan<2, 2>(), session.acknowledgingPosition);
    std::ranges::copy(counter, iv.begin() + 4);
    return iv;
}

} // namespace detail

/**
 * Encode and authenticate a TDP ACK after allocating its unique directional counter.
 * @param ack Receipt body with sorted, nonoverlapping ranges
 * @param session Authenticated end-to-end session for this direction
 * @param allocateCounter Monotonic, exhaustion-aware allocator bound to the session key
 * @return Clear fields followed by the 16-byte GCM tag, or no result on failure
 */
inline std::optional<crypto::Bytes>
SealTdpAck(TdpAck ack, const TdpAckSession& session, const TdpAckCounterAllocator& allocateCounter)
{
    using namespace detail;
    if (!IsTdpAckSessionValid(session) || !allocateCounter || !NormalizeTdpAck(ack))
    {
        return std::nullopt;
    }
    const auto counter = allocateCounter();
    if (!counter)
    {
        return std::nullopt;
    }
    const auto size = kAckPrefixBytes + ack.selective.size() * kAckRangeBytes;
    crypto::Bytes wire(size + crypto::kAesGcmTagSize);
    auto fields = std::span(wire).first(size);
    fields[0] = ack.flow;
    WriteAckInteger(fields.subspan<1, kAckSequenceBytes>(), ack.cumulative);
    fields[kAckCountOffset] = static_cast<std::uint8_t>(ack.selective.size());
    auto ranges = fields.subspan(kAckRangeOffset);
    for (const auto& range : ack.selective)
    {
        WriteAckInteger(ranges.first<kAckSequenceBytes>(), range.first);
        WriteAckInteger(ranges.subspan<kAckSequenceBytes, kAckSequenceBytes>(), range.last);
        ranges = ranges.subspan(kAckRangeBytes);
    }
    ranges[0] = static_cast<std::uint8_t>(ack.code);
    const auto clearCounter = fields.last<kAckCounterBytes>();
    WriteAckInteger(clearCounter, *counter);
    const auto iv = MakeTdpAckIv(session, clearCounter);
    const auto tag = crypto::Aes256GcmSeal(session.key, iv, fields, {});
    if (!tag || tag->size() != crypto::kAesGcmTagSize)
    {
        return std::nullopt;
    }
    std::ranges::copy(*tag, wire.begin() + size);
    return wire;
}

/**
 * Authenticate and decode an ACK before using it to update delivery or replay state.
 * @param wire Complete ACK body including the end-to-end tag
 * @param session Expected ACK sender's directional key and IV context
 * @param highestCounter Most recent authenticated counter for that key, if any
 * @return Canonical receipt and its counter, or no result for a replay or invalid body
 */
inline std::optional<AuthenticatedTdpAck>
OpenTdpAck(crypto::ByteView wire,
           const TdpAckSession& session,
           std::optional<std::uint64_t> highestCounter)
{
    using namespace detail;
    if (!IsTdpAckSessionValid(session) || wire.size() < kAckPrefixBytes + crypto::kAesGcmTagSize)
    {
        return std::nullopt;
    }
    const auto count = wire[kAckCountOffset];
    const auto size = kAckPrefixBytes + count * kAckRangeBytes;
    if (count > kAckMaxRanges || wire.size() != size + crypto::kAesGcmTagSize)
    {
        return std::nullopt;
    }
    const auto fields = wire.first(size);
    const auto clearCounter = fields.last<kAckCounterBytes>();
    const auto counter = ReadAckInteger(clearCounter);
    if (highestCounter && counter <= *highestCounter)
    {
        return std::nullopt;
    }
    const auto iv = MakeTdpAckIv(session, clearCounter);
    if (!crypto::Aes256GcmOpen(session.key, iv, fields, wire.last<crypto::kAesGcmTagSize>()))
    {
        return std::nullopt;
    }

    TdpAck ack;
    ack.flow = fields[0];
    ack.cumulative = ReadAckInteger(fields.subspan<1, kAckSequenceBytes>());
    auto ranges = fields.subspan(kAckRangeOffset);
    ack.selective.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        ack.selective.push_back(
            {ReadAckInteger(ranges.first<kAckSequenceBytes>()),
             ReadAckInteger(ranges.subspan<kAckSequenceBytes, kAckSequenceBytes>())});
        ranges = ranges.subspan(kAckRangeBytes);
    }
    ack.code = static_cast<TdpAckCode>(ranges[0]);
    if (!NormalizeTdpAck(ack) || ack.selective.size() != count)
    {
        return std::nullopt;
    }
    return AuthenticatedTdpAck{std::move(ack), counter};
}

} // namespace ns3::tulpar

#endif // TULPAR_TDP_ACK_H
