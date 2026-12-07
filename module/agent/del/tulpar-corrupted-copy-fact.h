/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_CORRUPTED_COPY_FACT_H
#define TULPAR_CORRUPTED_COPY_FACT_H

#include "tulpar-tdp-copy.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace ns3::tulpar
{

/** Common context for the I3 record body. */
struct CorruptedCopyContext
{
    TdpCopyNodeId reporter{};              ///< Origin of the authenticated enclosing record.
    std::span<const TdpCopyNodeId> roster; ///< Verified roster of vehicle identifiers.
};

/** Body of a corrupted-copy fact, including the observed path for this attempt. */
struct CorruptedCopyFact
{
    TdpCopyAttempt attempt;           ///< Original source and attempt identity.
    TdpCopyHash receivedHash{};       ///< Hash of the protected copy at receipt.
    TdpCopyNodeId sendingHop{};       ///< Observed immediate sender.
    std::vector<TdpCopyNodeId> route; ///< Attempt's ordered hops after source.
    std::uint8_t hopLimit{};          ///< Remaining hop limit as received.
    std::uint8_t routePointer{};      ///< Index of the reporter in the received route.

    /// Compare every field in a decoded fact.
    bool operator==(const CorruptedCopyFact&) const = default;
};

namespace detail
{

inline constexpr std::size_t kCorruptCopyHashOffset = kTdpCopyAttemptBytes; ///< Copy hash offset.
inline constexpr std::size_t kCorruptCopySenderOffset =
    kCorruptCopyHashOffset + TdpCopyHash{}.size(); ///< Observed sender offset.
inline constexpr std::size_t kCorruptCopyCountOffset =
    kCorruptCopySenderOffset + TdpCopyNodeId{}.size(); ///< Route count offset.
inline constexpr std::size_t kCorruptCopyRouteOffset =
    kCorruptCopyCountOffset + 1; ///< First route entry.
inline constexpr std::size_t kCorruptCopyPathSuffixBytes =
    2;                                                  ///< Hop limit and pointer after the route.
inline constexpr std::size_t kCorruptCopyMaxRoute = 19; ///< Maximum hops from a 20-vehicle roster.

/**
 * Verify that the reported path agrees with the current receiving and sending hop identifiers.
 * @param fact Body including the attempt and the path as received
 * @param context Authenticated reporter and vehicle roster
 * @return True for a canonical fact body and consistent path
 */
inline bool
IsCorruptedCopyFactValid(const CorruptedCopyFact& fact, const CorruptedCopyContext& context)
{
    const auto count = fact.route.size();
    const auto pointer = fact.routePointer;
    if (count == 0 || count > kCorruptCopyMaxRoute || count >= context.roster.size() ||
        context.roster.size() > kCorruptCopyMaxRoute + 1 || pointer >= count ||
        fact.hopLimit == 0 || fact.hopLimit > count - pointer ||
        fact.route[pointer] != context.reporter ||
        !IsTdpCopyAttemptValid(fact.attempt, context.roster))
    {
        return false;
    }
    const auto& sender = pointer == 0 ? fact.attempt.source : fact.route[pointer - 1];
    if (fact.sendingHop != sender)
    {
        return false;
    }
    for (auto hop = fact.route.begin(); hop != fact.route.end(); ++hop)
    {
        if (*hop == fact.attempt.source ||
            std::ranges::find(context.roster, *hop) == context.roster.end() ||
            std::find(fact.route.begin(), hop, *hop) != hop)
        {
            return false;
        }
    }
    return true;
}

/**
 * Read the route count and enforce the exact wire size before checking route membership.
 * @param wire Complete corrupted-copy record body
 * @return Route count or no value for an unsupported count or size
 */
inline std::optional<std::uint8_t>
ReadCorruptedCopyRouteCount(crypto::ByteView wire)
{
    if (wire.size() < kCorruptCopyRouteOffset)
    {
        return std::nullopt;
    }
    const auto count = wire[kCorruptCopyCountOffset];
    constexpr auto nodeBytes = TdpCopyNodeId{}.size();
    if (count == 0 || count > kCorruptCopyMaxRoute ||
        wire.size() != kCorruptCopyRouteOffset + count * nodeBytes + kCorruptCopyPathSuffixBytes)
    {
        return std::nullopt;
    }
    return count;
}

} // namespace detail

/**
 * Encode the body of an I3 corrupted-copy record before signing its enclosing record.
 * @param fact Observed attempt, received hash and path
 * @param context Reporter and mission roster
 * @return Canonical body bytes or no result for invalid input
 */
inline std::optional<crypto::Bytes>
EncodeCorruptedCopyFact(const CorruptedCopyFact& fact, const CorruptedCopyContext& context)
{
    using namespace detail;
    if (!IsCorruptedCopyFactValid(fact, context))
    {
        return std::nullopt;
    }
    crypto::Bytes wire(kCorruptCopyRouteOffset + fact.route.size() * TdpCopyNodeId{}.size() +
                       kCorruptCopyPathSuffixBytes);
    std::span fields(wire);
    WriteTdpCopyAttempt(fields.first<kTdpCopyAttemptBytes>(), fact.attempt);
    std::ranges::copy(fact.receivedHash, wire.begin() + kCorruptCopyHashOffset);
    std::ranges::copy(fact.sendingHop, wire.begin() + kCorruptCopySenderOffset);
    wire[kCorruptCopyCountOffset] = static_cast<std::uint8_t>(fact.route.size());
    auto next = wire.begin() + kCorruptCopyRouteOffset;
    for (const auto& hop : fact.route)
    {
        next = std::ranges::copy(hop, next).out;
    }
    *next = fact.hopLimit;
    wire.back() = fact.routePointer;
    return wire;
}

/**
 * Decode exactly one corrupted-copy body from an authenticated I3 record.
 * @param wire Body bytes, excluding common header and signature
 * @param context Reporter from the record header and verified mission roster
 * @return Canonical body or no result for a malformed record
 */
inline std::optional<CorruptedCopyFact>
DecodeCorruptedCopyFact(crypto::ByteView wire, const CorruptedCopyContext& context)
{
    using namespace detail;
    constexpr auto nodeBytes = TdpCopyNodeId{}.size();
    const auto count = ReadCorruptedCopyRouteCount(wire);
    if (!count)
    {
        return std::nullopt;
    }
    CorruptedCopyFact fact;
    fact.attempt = ReadTdpCopyAttempt(wire.first<kTdpCopyAttemptBytes>());
    std::ranges::copy(wire.subspan<kCorruptCopyHashOffset, crypto::kSha384Size>(),
                      fact.receivedHash.begin());
    std::ranges::copy(wire.subspan<kCorruptCopySenderOffset, nodeBytes>(), fact.sendingHop.begin());
    fact.route.resize(*count);
    auto hops = wire.subspan(kCorruptCopyRouteOffset);
    for (auto& hop : fact.route)
    {
        std::ranges::copy(hops.first<nodeBytes>(), hop.begin());
        hops = hops.subspan(nodeBytes);
    }
    fact.hopLimit = hops[0];
    fact.routePointer = hops[1];
    if (!IsCorruptedCopyFactValid(fact, context))
    {
        return std::nullopt;
    }
    return fact;
}

} // namespace ns3::tulpar

#endif // TULPAR_CORRUPTED_COPY_FACT_H
