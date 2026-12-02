/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-mesh-core.h"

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
    auto [last, first] = m_linkState.try_emplace(origin, sequence, LinkStateNeighbors{});
    if (first)
    {
        return true;
    }
    if (sequence <= last->second.sequence)
    {
        return false;
    }
    last->second.sequence = sequence;
    last->second.neighbors.clear();
    return true;
}

bool
MeshCore::RecordVerifiedLinkState(const LinkStateOrigin& origin,
                                  uint32_t sequence,
                                  LinkStateNeighbors neighbors)
{
    if (!AcceptLinkStateSequence(origin, sequence))
    {
        return false;
    }
    m_linkState.at(origin).neighbors = std::move(neighbors);
    return true;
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
