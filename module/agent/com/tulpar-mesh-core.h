/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_MESH_CORE_H
#define TULPAR_MESH_CORE_H

#include <array>
#include <cstdint>
#include <map>

namespace ns3::tulpar
{

/** HELLO fields shared by the mesh core and its transport adapter. */
struct MeshHello
{
    uint16_t sender;
    uint32_t sequence;
};

/** Transport-independent state of the mesh overlay. */
class MeshCore
{
  public:
    explicit MeshCore(uint16_t self);
    MeshHello MakeHello();
    bool AcceptsHello(const MeshHello& hello) const;
    uint32_t GetSentCount() const;

    /** The origin is the eight-byte certificate identifier in a link-state record. */
    using LinkStateOrigin = std::array<uint8_t, 8>;

    /**
     * Admit the sequence of a link-state advertisement after record validation (RSD-NET-02e).
     * @param origin Verified advertisement origin, independent of the forwarding hop
     * @param sequence Advertised link-state sequence number
     * @return True for the first or a strictly newer sequence from this origin
     */
    bool AcceptLinkStateSequence(const LinkStateOrigin& origin, uint32_t sequence);

  private:
    uint16_t m_self;
    uint32_t m_nextSequence{0};
    std::map<LinkStateOrigin, uint32_t> m_lastLinkStateSequence;
};

} // namespace ns3::tulpar

#endif // TULPAR_MESH_CORE_H
