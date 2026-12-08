/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_MESH_CORE_H
#define TULPAR_MESH_CORE_H

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <span>

namespace ns3::tulpar
{

/** HELLO fields shared by the mesh core and its transport adapter. */
struct MeshHello
{
    uint16_t sender;   ///< Sender rank in the scenario roster.
    uint32_t sequence; ///< Sender-local beacon sequence.
};

/** Transport-independent state of the mesh overlay. */
class MeshCore
{
  public:
    /**
     * Construct the overlay state for a local roster index.
     * @param self Local roster index
     */
    explicit MeshCore(uint16_t self);
    /** @return The next local HELLO with a newly allocated sequence. */
    MeshHello MakeHello();
    /**
     * Filter an incoming skeleton HELLO by sender.
     * @param hello Decoded HELLO
     * @return True if the HELLO came from a different roster index
     */
    bool AcceptsHello(const MeshHello& hello) const;
    /** @return The number of HELLO sequences allocated by this core. */
    uint32_t GetSentCount() const;

    /** The origin is the eight-byte certificate identifier in a link-state record. */
    using LinkStateOrigin = std::array<uint8_t, 8>;
    /** Absolute simulation time for link-state expiry. */
    using LinkStateTime = std::chrono::nanoseconds;

    /** Each neighbor claim expires at its supplied simulation time. */
    using LinkStateNeighbors = std::map<LinkStateOrigin, LinkStateTime>;

    /** Receive the original signed inclusion via I2. The sink retains its own copy. */
    using LinkStateEvidenceSink = std::function<void(std::span<const uint8_t>)>;

    /**
     * Admit the sequence of a link-state advertisement after record validation (RSD-NET-02e).
     * A new sequence replaces any older claims. Use RecordVerifiedLinkState for complete records.
     * @param origin Verified advertisement origin, independent of the forwarding hop
     * @param sequence Advertised link-state sequence number
     * @return True for the first or a strictly newer sequence from this origin
     */
    bool AcceptLinkStateSequence(const LinkStateOrigin& origin, uint32_t sequence);

    /**
     * Hand off a validated advertisement as evidence and update the origin's graph claims.
     * Every accepted advertisement reaches the evidence sink, including unilateral claims.
     * The caller verifies and decodes the same signed inclusion before supplying its claims.
     * @param origin Verified advertisement origin
     * @param sequence Advertised link-state sequence number
     * @param neighbors Neighbor claims and the times at which they cease to be fresh
     * @param signedInclusion Original verified record and its proof of signing
     * @param retainEvidence Write-only handoff to the I2 evidence receiver
     * @return True if the record was passed to the sink and the graph claims were updated
     */
    bool RecordVerifiedLinkState(const LinkStateOrigin& origin,
                                 uint32_t sequence,
                                 LinkStateNeighbors neighbors,
                                 std::span<const uint8_t> signedInclusion,
                                 const LinkStateEvidenceSink& retainEvidence);

    /**
     * Admit the canonical LSA body from a verified inclusion (encodings.md Section 4.7).
     * The caller supplies the authenticated origin, the body from the same inclusion, and
     * the time reference used for its reported measurement ages.
     * @param origin Vehicle origin from the validated record header
     * @param measurementReference Simulation time against which the ages were reported
     * @param body Exact LSA body from the signed record
     * @param signedInclusion Original verified record and proof of signing
     * @param retainEvidence Write-only handoff to the I2 evidence receiver
     * @return True when the evidence and graph claims were accepted
     */
    bool RecordVerifiedLinkStateBody(const LinkStateOrigin& origin,
                                     LinkStateTime measurementReference,
                                     std::span<const uint8_t> body,
                                     std::span<const uint8_t> signedInclusion,
                                     const LinkStateEvidenceSink& retainEvidence);

    /**
     * Determine whether an undirected link is eligible for the Network Graph (RSD-NET-02b).
     * @param first One endpoint
     * @param second The other endpoint
     * @param now Current simulation time
     * @return True when the latest accepted advertisements contain fresh claims at both ends
     */
    bool HasConfirmedLink(const LinkStateOrigin& first,
                          const LinkStateOrigin& second,
                          LinkStateTime now) const;

    /**
     * Check mesh reachability using only edges admitted to the Network Graph (RSD-NET-02b).
     * @param source Source certificate identifier
     * @param destination Destination certificate identifier
     * @param now Current simulation time
     * @return True if one or more confirmed links connect the distinct endpoints
     */
    bool HasConfirmedPath(const LinkStateOrigin& source,
                          const LinkStateOrigin& destination,
                          LinkStateTime now) const;

  private:
    /** Latest sequence and neighbor claims admitted for one advertisement origin. */
    struct LinkState
    {
        uint32_t sequence;
        LinkStateNeighbors neighbors;
    };

    /**
     * Test whether an advertisement advances the latest sequence for its origin.
     * @param origin Advertisement origin
     * @param sequence Advertisement sequence
     * @return True for the first or a strictly newer sequence from this origin
     */
    bool IsNewLinkStateSequence(const LinkStateOrigin& origin, uint32_t sequence) const;

    /**
     * Look up one direction of a neighbor claim in the latest accepted record.
     * @param origin Origin making the claim
     * @param neighbor Neighbor named by the origin
     * @param now Current simulation time
     * @return True when the claim exists and has yet to expire
     */
    bool HasFreshNeighbor(const LinkStateOrigin& origin,
                          const LinkStateOrigin& neighbor,
                          LinkStateTime now) const;

    uint16_t m_self;
    uint32_t m_nextSequence{0};
    std::map<LinkStateOrigin, LinkState> m_linkState;
};

} // namespace ns3::tulpar

#endif // TULPAR_MESH_CORE_H
