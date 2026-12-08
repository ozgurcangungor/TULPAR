/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-mesh-core.h"

#include <algorithm>
#include <deque>
#include <set>
#include <utility>

namespace ns3::tulpar
{

namespace
{

/// Canonical LSA prefix and neighbor entry layout (encodings.md Section 4.7).
constexpr std::size_t kLsaPrefixBytes = 20;
constexpr std::size_t kLsaPositionSourceOffset = 16;
constexpr std::size_t kLsaNeighborCountOffset = 19;
constexpr std::size_t kLsaNeighborBytes = 14;
constexpr std::size_t kLsaForwardEtxOffset = 8;
constexpr std::size_t kLsaReverseEtxOffset = 10;
constexpr std::size_t kLsaMeasurementAgeOffset = 12;
constexpr std::size_t kLsaMaxNeighbors = 19;

/// Highest PositionSource code and lowest Q8.8 ETX value (encodings.md Section 3).
constexpr uint8_t kLsaMaxPositionSource = 3;
constexpr uint16_t kLsaMinEtx = 256;

/// A measurement stops confirming an edge after 60 seconds (encodings.md Section 4.7).
constexpr auto kLsaMaxMeasurementAge = std::chrono::seconds(60);

/// The all-ones NodeId denotes broadcast (encodings.md Section 3).
constexpr MeshCore::LinkStateOrigin kBroadcastNodeId{
    0xff,
    0xff,
    0xff,
    0xff,
    0xff,
    0xff,
    0xff,
    0xff,
};

/** Read a two-byte big-endian field from an already bounded neighbor entry. */
constexpr uint16_t
ReadLsaUint16(std::span<const uint8_t> bytes, std::size_t offset)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(bytes[offset]) << 8) | bytes[offset + 1]);
}

} // namespace

MeshCore::MeshCore(uint16_t self)
    : m_self(self)
{
}

MeshHello
MeshCore::MakeHello()
{
    return {m_self, m_nextSequence++};
}

bool
MeshCore::AcceptsHello(const MeshHello& hello) const
{
    return hello.sender != m_self;
}

uint32_t
MeshCore::GetSentCount() const
{
    return m_nextSequence;
}

bool
MeshCore::AcceptLinkStateSequence(const LinkStateOrigin& origin, uint32_t sequence)
{
    if (!IsNewLinkStateSequence(origin, sequence))
    {
        return false;
    }
    m_linkState.insert_or_assign(origin, LinkState{sequence, {}});
    return true;
}

bool
MeshCore::RecordVerifiedLinkState(const LinkStateOrigin& origin,
                                  uint32_t sequence,
                                  LinkStateNeighbors neighbors,
                                  std::span<const uint8_t> signedInclusion,
                                  const LinkStateEvidenceSink& retainEvidence)
{
    if (signedInclusion.empty() || !retainEvidence || !IsNewLinkStateSequence(origin, sequence))
    {
        return false;
    }
    retainEvidence(signedInclusion);
    m_linkState.insert_or_assign(origin, LinkState{sequence, std::move(neighbors)});
    return true;
}

bool
MeshCore::RecordVerifiedLinkStateBody(const LinkStateOrigin& origin,
                                      LinkStateTime measurementReference,
                                      std::span<const uint8_t> body,
                                      std::span<const uint8_t> signedInclusion,
                                      const LinkStateEvidenceSink& retainEvidence)
{
    if (body.size() < kLsaPrefixBytes || body[kLsaPositionSourceOffset] > kLsaMaxPositionSource ||
        measurementReference < LinkStateTime::zero())
    {
        return false;
    }

    const auto neighborCount = body[kLsaNeighborCountOffset];
    if (neighborCount > kLsaMaxNeighbors ||
        body.size() != kLsaPrefixBytes + neighborCount * kLsaNeighborBytes)
    {
        return false;
    }

    uint32_t sequence = 0;
    for (const auto byte : body.first<sizeof(sequence)>())
    {
        sequence = (sequence << 8) | byte;
    }

    LinkStateNeighbors claims;
    LinkStateOrigin previous{}; // The all-zero NodeId is reserved for headquarters.
    for (std::size_t i = 0; i < neighborCount; ++i)
    {
        const auto entry = body.subspan(kLsaPrefixBytes + i * kLsaNeighborBytes, kLsaNeighborBytes);
        LinkStateOrigin neighbor;
        std::ranges::copy(entry.first(neighbor.size()), neighbor.begin());
        if (neighbor <= previous || neighbor == origin || neighbor == kBroadcastNodeId ||
            ReadLsaUint16(entry, kLsaForwardEtxOffset) < kLsaMinEtx ||
            ReadLsaUint16(entry, kLsaReverseEtxOffset) < kLsaMinEtx)
        {
            return false;
        }
        previous = neighbor;

        const auto age = std::chrono::milliseconds(ReadLsaUint16(entry, kLsaMeasurementAgeOffset));
        if (age >= kLsaMaxMeasurementAge)
        {
            continue;
        }
        const auto remaining = kLsaMaxMeasurementAge - age;
        if (measurementReference > LinkStateTime::max() - remaining)
        {
            return false;
        }
        claims.emplace_hint(claims.end(), neighbor, measurementReference + remaining);
    }
    return RecordVerifiedLinkState(origin,
                                   sequence,
                                   std::move(claims),
                                   signedInclusion,
                                   retainEvidence);
}

bool
MeshCore::IsNewLinkStateSequence(const LinkStateOrigin& origin, uint32_t sequence) const
{
    const auto last = m_linkState.find(origin);
    return last == m_linkState.end() || sequence > last->second.sequence;
}

bool
MeshCore::HasConfirmedLink(const LinkStateOrigin& first,
                           const LinkStateOrigin& second,
                           LinkStateTime now) const
{
    return first != second && HasFreshNeighbor(first, second, now) &&
           HasFreshNeighbor(second, first, now);
}

bool
MeshCore::HasConfirmedPath(const LinkStateOrigin& source,
                           const LinkStateOrigin& destination,
                           LinkStateTime now) const
{
    if (source == destination || !m_linkState.contains(source) ||
        !m_linkState.contains(destination))
    {
        return false;
    }

    std::deque<LinkStateOrigin> pending{source};
    std::set<LinkStateOrigin> visited{source};
    while (!pending.empty())
    {
        const auto current = pending.front();
        pending.pop_front();
        for (const auto& claim : m_linkState.at(current).neighbors)
        {
            const auto& neighbor = claim.first;
            if (visited.contains(neighbor) || !HasConfirmedLink(current, neighbor, now))
            {
                continue;
            }
            if (neighbor == destination)
            {
                return true;
            }
            visited.insert(neighbor);
            pending.push_back(neighbor);
        }
    }
    return false;
}

bool
MeshCore::HasFreshNeighbor(const LinkStateOrigin& origin,
                           const LinkStateOrigin& neighbor,
                           LinkStateTime now) const
{
    const auto state = m_linkState.find(origin);
    if (state == m_linkState.end())
    {
        return false;
    }
    const auto claim = state->second.neighbors.find(neighbor);
    return claim != state->second.neighbors.end() && now < claim->second;
}

} // namespace ns3::tulpar
