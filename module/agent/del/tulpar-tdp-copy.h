/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_TDP_COPY_H
#define TULPAR_TDP_COPY_H

#include "tulpar-crypto.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace ns3::tulpar
{

/// Eight-byte certificate identifier of a vehicle in a TDP copy record.
using TdpCopyNodeId = std::array<std::uint8_t, 8>;
/// SHA-384 hash of one attempt's protected copy.
using TdpCopyHash = std::array<std::uint8_t, crypto::kSha384Size>;

/** Identifies the same TDP attempt at the source, first forwarder and reporter. */
struct TdpCopyAttempt
{
    TdpCopyNodeId source{};   ///< Original sender, independent of the current hop.
    std::uint8_t flow{};      ///< Flow within the endpoint pair.
    std::uint64_t sequence{}; ///< Nonzero sequence, encoded as u40.
    std::uint32_t attempt{};  ///< Attempt counter, checked before encoding as u16.

    /// Compare all components of an attempt reference.
    bool operator==(const TdpCopyAttempt&) const = default;
};

namespace detail
{

inline constexpr std::size_t kTdpCopyAttemptBytes = 16; ///< Source, flow, sequence and attempt.
inline constexpr std::uint64_t kTdpCopyMaxSequence = (std::uint64_t{1} << 40) - 1; ///< u40 limit.

/**
 * Check the attempt identity against the wire ranges and the verified roster.
 * @param attempt Attempt reference
 * @param roster Mission vehicle identifiers, excluding headquarters and broadcast
 * @return True if the source and counters are representable
 */
inline bool
IsTdpCopyAttemptValid(const TdpCopyAttempt& attempt, std::span<const TdpCopyNodeId> roster)
{
    return attempt.sequence != 0 && attempt.sequence <= kTdpCopyMaxSequence &&
           attempt.attempt <= std::numeric_limits<std::uint16_t>::max() &&
           std::ranges::find(roster, attempt.source) != roster.end();
}

/**
 * Write a fixed-width unsigned integer in network byte order.
 * @param field Output bytes
 * @param value Integer validated to fit the field
 */
inline void
WriteTdpCopyInteger(std::span<std::uint8_t> field, std::uint64_t value)
{
    for (std::size_t i = field.size(); i > 0; --i)
    {
        field[i - 1] = static_cast<std::uint8_t>(value);
        value >>= 8;
    }
}

/**
 * Read a fixed-width unsigned integer in network byte order.
 * @param field Input bytes, at most eight
 * @return Decoded value
 */
inline std::uint64_t
ReadTdpCopyInteger(crypto::ByteView field)
{
    std::uint64_t value = 0;
    for (auto byte : field)
    {
        value = (value << 8) | byte;
    }
    return value;
}

/**
 * Encode the attempt reference shared by the corrupted-copy fact and first-hop receipt.
 * @param wire Reference field in the record body
 * @param attempt Validated attempt reference
 */
inline void
WriteTdpCopyAttempt(std::span<std::uint8_t, kTdpCopyAttemptBytes> wire,
                    const TdpCopyAttempt& attempt)
{
    std::ranges::copy(attempt.source, wire.begin());
    wire[8] = attempt.flow;
    WriteTdpCopyInteger(wire.subspan<9, 5>(), attempt.sequence);
    WriteTdpCopyInteger(wire.last<2>(), attempt.attempt);
}

/**
 * Parse the shared attempt reference. Verify it against the roster before using it.
 * @param wire Exact reference field from the record body
 * @return Source, flow, sequence and attempt from the field
 */
inline TdpCopyAttempt
ReadTdpCopyAttempt(std::span<const std::uint8_t, kTdpCopyAttemptBytes> wire)
{
    TdpCopyAttempt attempt;
    std::ranges::copy(wire.first<8>(), attempt.source.begin());
    attempt.flow = wire[8];
    attempt.sequence = ReadTdpCopyInteger(wire.subspan<9, 5>());
    attempt.attempt = static_cast<std::uint32_t>(ReadTdpCopyInteger(wire.last<2>()));
    return attempt;
}

} // namespace detail

/**
 * Hash the received protected TDP copy with the same coverage at every hop (TULPAR-484).
 * @param endToEndAad Canonical immutable TDP header prefix through the source route
 * @param protectedCopy End-to-end ciphertext and its appended GCM tag, as received
 * @return Copy hash, or no result if a required portion is missing
 */
inline std::optional<TdpCopyHash>
HashTdpCopy(crypto::ByteView endToEndAad, crypto::ByteView protectedCopy)
{
    if (endToEndAad.empty() || protectedCopy.size() < crypto::kAesGcmTagSize)
    {
        return std::nullopt;
    }
    constexpr std::string_view domain = "TULPAR/1/tdp-copy";
    crypto::Bytes input(domain.size() + endToEndAad.size() + protectedCopy.size());
    const auto aadStart = std::ranges::copy(domain, input.begin()).out;
    const auto copyStart = std::ranges::copy(endToEndAad, aadStart).out;
    std::ranges::copy(protectedCopy, copyStart);
    const auto digest = crypto::Sha384(input);
    TdpCopyHash hash;
    std::copy_n(digest.begin(), hash.size(), hash.begin());
    return hash;
}

} // namespace ns3::tulpar

#endif // TULPAR_TDP_COPY_H
