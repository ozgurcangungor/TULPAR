/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_TDP_DATA_HEADER_H
#define TULPAR_TDP_DATA_HEADER_H

#include "tulpar-bundle-queue.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

/// Vehicle certificate identifier on the wire.
using TdpNodeId = std::array<std::uint8_t, 8>;
/// Verified mission roster.
using TdpRoster = std::span<const TdpNodeId>;
/// Maximum sequence representable in the five-byte TDP field.
inline constexpr std::uint64_t kTdpMaxSequence = (std::uint64_t{1} << 40) - 1;

/** Clear TDP data header carried on every hop of an attempt. */
struct TdpDataHeader
{
    TdpNodeId source{};              ///< End-to-end source vehicle.
    TdpNodeId destination{};         ///< End-to-end destination vehicle.
    std::uint8_t flow{};             ///< Flow within the endpoint pair.
    std::uint64_t sequence{};        ///< Sequence in 1 to 2^40 - 1.
    std::uint32_t attempt{};         ///< Attempt number checked before narrowing to u16.
    BundleKind kind{BundleKind::C1}; ///< C1 or C2 class.
    std::uint32_t creationWindow{};  ///< Window index from mission start.
    std::uint32_t lifetimeMs{};      ///< Lifetime from the window start, in milliseconds.
    std::vector<TdpNodeId> route;    ///< Traversal order after source, ending at destination.
    std::uint8_t hopLimit{};         ///< Remaining allowed hops, including this transmission.
    std::uint8_t routePointer{};     ///< Receiving hop's index into route.

    /// Compare every semantic header field.
    bool operator==(const TdpDataHeader&) const = default;
};

/** Decoded header with byte views borrowing its original wire buffer. */
struct TdpDataHeaderView
{
    TdpDataHeader header;                      ///< Canonical header fields.
    std::span<const std::uint8_t> endToEndAad; ///< Immutable fields through the source route.
    std::span<const std::uint8_t, 8> ivValue;  ///< Flow, sequence and attempt for crypto 5.6.
};

namespace detail
{

inline constexpr std::size_t kTdpNodeBytes = TdpNodeId{}.size(); ///< NodeId width.
inline constexpr std::size_t kTdpFlowOffset = 2 * kTdpNodeBytes; ///< Flow follows both endpoints.
inline constexpr std::size_t kTdpSequenceOffset = kTdpFlowOffset + 1;    ///< u40 sequence.
inline constexpr std::size_t kTdpAttemptOffset = kTdpSequenceOffset + 5; ///< u16 attempt.
inline constexpr std::size_t kTdpClassOffset = kTdpAttemptOffset + 2;    ///< u8 class.
inline constexpr std::size_t kTdpWindowOffset = kTdpClassOffset + 1;     ///< u32 creation window.
inline constexpr std::size_t kTdpLifetimeOffset = kTdpWindowOffset + 4;  ///< u32 lifetime.
inline constexpr std::size_t kTdpCountOffset = kTdpLifetimeOffset + 4;   ///< u8 route count.
inline constexpr std::size_t kTdpRouteOffset = kTdpCountOffset + 1;      ///< First route entry.
inline constexpr std::size_t kTdpHopFieldBytes = 2; ///< Mutable hop limit and route pointer.
inline constexpr std::size_t kTdpMaxHops = 19;      ///< Maximum route in a 20-vehicle roster.
inline constexpr std::uint8_t kTdpWireC1 = 1;       ///< C1 class on the wire.
inline constexpr std::uint8_t kTdpWireC2 = 2;       ///< C2 class on the wire.

/**
 * Write a validated unsigned integer in network byte order.
 * @param bytes Destination field
 * @param value Integer that fits the field
 */
inline void
WriteTdpInteger(std::span<std::uint8_t> bytes, std::uint64_t value)
{
    for (std::size_t i = bytes.size(); i > 0; --i)
    {
        bytes[i - 1] = static_cast<std::uint8_t>(value);
        value >>= 8;
    }
}

/**
 * Read a fixed-width unsigned integer in network byte order.
 * @param bytes Input integer field, at most eight bytes
 * @return Decoded integer
 */
inline std::uint64_t
ReadTdpInteger(std::span<const std::uint8_t> bytes)
{
    std::uint64_t value = 0;
    for (auto byte : bytes)
    {
        value = (value << 8) | byte;
    }
    return value;
}

/**
 * Check the canonical fields and route of a header on a transmitted hop.
 * @param header Clear header fields
 * @param roster Verified vehicle identifiers, which exclude broadcast and headquarters
 * @return True when the header fits the wire ranges and route rules
 */
inline bool
IsTdpDataHeaderValid(const TdpDataHeader& header, TdpRoster roster)
{
    const auto count = header.route.size();
    if (roster.size() > kTdpMaxHops + 1 || count == 0 || count >= roster.size() ||
        header.source == header.destination || header.route.back() != header.destination ||
        std::ranges::find(roster, header.source) == roster.end() || header.sequence == 0 ||
        header.sequence > kTdpMaxSequence ||
        header.attempt > std::numeric_limits<std::uint16_t>::max() || header.lifetimeMs == 0 ||
        (header.kind != BundleKind::C1 && header.kind != BundleKind::C2) ||
        header.routePointer >= count || header.hopLimit == 0 ||
        header.hopLimit > count - header.routePointer)
    {
        return false;
    }
    for (auto hop = header.route.begin(); hop != header.route.end(); ++hop)
    {
        if (*hop == header.source || std::ranges::find(roster, *hop) == roster.end() ||
            std::find(header.route.begin(), hop, *hop) != hop)
        {
            return false;
        }
    }
    return true;
}

} // namespace detail

/**
 * Convert an application deadline to its wire lifetime without extending the deadline.
 * @param windowStart Start of the encoded creation window, relative to mission start
 * @param deadline Original application deadline on the same timeline
 * @return Whole milliseconds, or no value for invalid or unrepresentable durations
 */
inline std::optional<std::uint32_t>
MakeTdpLifetimeMs(std::chrono::nanoseconds windowStart, std::chrono::nanoseconds deadline)
{
    if (windowStart.count() < 0 || deadline <= windowStart)
    {
        return std::nullopt;
    }
    const auto lifetime =
        std::chrono::duration_cast<std::chrono::milliseconds>(deadline - windowStart).count();
    if (lifetime == 0 || lifetime > std::numeric_limits<std::uint32_t>::max())
    {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(lifetime);
}

/**
 * Recover the wire expiry without overflowing simulation time.
 * @param windowStart Start of the encoded creation window, relative to mission start
 * @param lifetimeMs Lifetime from the TDP header
 * @return Wire expiry, or no value for invalid input or overflow
 */
inline std::optional<std::chrono::nanoseconds>
TdpExpiry(std::chrono::nanoseconds windowStart, std::uint32_t lifetimeMs)
{
    const auto lifetime =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::milliseconds(lifetimeMs));
    if (windowStart.count() < 0 || lifetimeMs == 0 ||
        windowStart > std::chrono::nanoseconds::max() - lifetime)
    {
        return std::nullopt;
    }
    return windowStart + lifetime;
}

/**
 * Encode the TDP data header, including mutable fields covered by the current hop tag.
 * @param header Clear fields for this transmission
 * @param roster Verified mission roster
 * @return Exact header bytes, or no result for invalid input
 */
inline std::optional<std::vector<std::uint8_t>>
EncodeTdpDataHeader(const TdpDataHeader& header, TdpRoster roster)
{
    using namespace detail;
    if (!IsTdpDataHeaderValid(header, roster))
    {
        return std::nullopt;
    }
    std::vector<std::uint8_t> wire(kTdpRouteOffset + header.route.size() * kTdpNodeBytes +
                                   kTdpHopFieldBytes);
    std::span bytes(wire);
    std::ranges::copy(header.source, bytes.begin());
    std::ranges::copy(header.destination, bytes.begin() + kTdpNodeBytes);
    bytes[kTdpFlowOffset] = header.flow;
    WriteTdpInteger(bytes.subspan(kTdpSequenceOffset, 5), header.sequence);
    WriteTdpInteger(bytes.subspan(kTdpAttemptOffset, 2), header.attempt);
    bytes[kTdpClassOffset] = header.kind == BundleKind::C1 ? kTdpWireC1 : kTdpWireC2;
    WriteTdpInteger(bytes.subspan(kTdpWindowOffset, 4), header.creationWindow);
    WriteTdpInteger(bytes.subspan(kTdpLifetimeOffset, 4), header.lifetimeMs);
    bytes[kTdpCountOffset] = static_cast<std::uint8_t>(header.route.size());
    auto routeStart = bytes.begin() + kTdpRouteOffset;
    for (const auto& hop : header.route)
    {
        routeStart = std::ranges::copy(hop, routeStart).out;
    }
    bytes[bytes.size() - 2] = header.hopLimit;
    bytes.back() = header.routePointer;
    return wire;
}

/**
 * Parse exactly one TDP header and bind its route pointer to the current hop endpoints.
 * @param wire Header slice after hop authentication, excluding content and tags
 * @param roster Verified mission roster
 * @param sendingHop Authenticated sender of this hop
 * @param receivingHop Local receiver of this hop
 * @return Parsed fields and end-to-end authentication inputs, or no result for malformed input
 */
inline std::optional<TdpDataHeaderView>
DecodeTdpDataHeader(std::span<const std::uint8_t> wire,
                    TdpRoster roster,
                    const TdpNodeId& sendingHop,
                    const TdpNodeId& receivingHop)
{
    using namespace detail;
    if (wire.size() < kTdpRouteOffset)
    {
        return std::nullopt;
    }
    const auto count = wire[kTdpCountOffset];
    const auto kind = wire[kTdpClassOffset];
    if (count == 0 || count > kTdpMaxHops ||
        wire.size() != kTdpRouteOffset + count * kTdpNodeBytes + kTdpHopFieldBytes ||
        (kind != kTdpWireC1 && kind != kTdpWireC2))
    {
        return std::nullopt;
    }
    TdpDataHeader header;
    std::ranges::copy(wire.first<kTdpNodeBytes>(), header.source.begin());
    std::ranges::copy(wire.subspan(kTdpNodeBytes, kTdpNodeBytes), header.destination.begin());
    header.flow = wire[kTdpFlowOffset];
    header.sequence = ReadTdpInteger(wire.subspan(kTdpSequenceOffset, 5));
    header.attempt = static_cast<std::uint32_t>(ReadTdpInteger(wire.subspan(kTdpAttemptOffset, 2)));
    header.kind = kind == kTdpWireC1 ? BundleKind::C1 : BundleKind::C2;
    header.creationWindow =
        static_cast<std::uint32_t>(ReadTdpInteger(wire.subspan(kTdpWindowOffset, 4)));
    header.lifetimeMs =
        static_cast<std::uint32_t>(ReadTdpInteger(wire.subspan(kTdpLifetimeOffset, 4)));
    header.route.resize(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto node = wire.subspan(kTdpRouteOffset + i * kTdpNodeBytes, kTdpNodeBytes);
        std::ranges::copy(node, header.route[i].begin());
    }
    header.hopLimit = wire[wire.size() - 2];
    header.routePointer = wire.back();
    if (!IsTdpDataHeaderValid(header, roster) || header.route[header.routePointer] != receivingHop)
    {
        return std::nullopt;
    }
    const auto& previous =
        header.routePointer == 0 ? header.source : header.route[header.routePointer - 1];
    if (previous != sendingHop)
    {
        return std::nullopt;
    }
    return TdpDataHeaderView{std::move(header),
                             wire.first(wire.size() - kTdpHopFieldBytes),
                             wire.subspan<kTdpFlowOffset, 8>()};
}

} // namespace ns3::tulpar

#endif // TULPAR_TDP_DATA_HEADER_H
