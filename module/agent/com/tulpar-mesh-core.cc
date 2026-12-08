/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-mesh-core.h"

#include <algorithm>
#include <deque>
#include <utility>

namespace ns3::tulpar
{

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

std::vector<MeshCore::LinkStateOrigin>
MeshCore::FindConfirmedPath(const LinkStateOrigin& source,
                            const LinkStateOrigin& destination,
                            LinkStateTime now) const
{
    if (source == destination || !m_linkState.contains(source) ||
        !m_linkState.contains(destination))
    {
        return {};
    }

    std::deque<LinkStateOrigin> pending{source};
    std::map<LinkStateOrigin, LinkStateOrigin> predecessor{{source, source}};
    while (!pending.empty())
    {
        const auto current = pending.front();
        pending.pop_front();
        for (const auto& claim : m_linkState.at(current).neighbors)
        {
            const auto& neighbor = claim.first;
            if (predecessor.contains(neighbor) || !HasConfirmedLink(current, neighbor, now))
            {
                continue;
            }
            predecessor.emplace(neighbor, current);
            if (neighbor == destination)
            {
                std::vector<LinkStateOrigin> path;
                for (auto hop = destination; hop != source; hop = predecessor.at(hop))
                {
                    path.push_back(hop);
                }
                std::ranges::reverse(path);
                return path;
            }
            pending.push_back(neighbor);
        }
    }
    return {};
}

bool
MeshCore::HasConfirmedPath(const LinkStateOrigin& source,
                           const LinkStateOrigin& destination,
                           LinkStateTime now) const
{
    return !FindConfirmedPath(source, destination, now).empty();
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
