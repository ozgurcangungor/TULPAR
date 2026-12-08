/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_DEL_H
#define TULPAR_DEL_H

#include "tulpar-agent-module.h"
#include "tulpar-bundle-queue.h"
#include "tulpar-tdp-data-header.h"

#include "ns3/event-id.h"
#include "ns3/nstime.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <span>

namespace ns3
{
namespace tulpar
{

/** Tracks and holds one pending delivery until completion or lifetime expiry. */
class DeliveryLifetime
{
  public:
    enum class State
    {
        Queued,
        Retrying,
        Bundled,
        Delivered,
        Undeliverable,
    };

    /**
     * Schedule expiry relative to the current simulation time.
     * @param pendingState Retrying or Bundled
     * @param remaining Remaining message lifetime
     * @param notifyUndeliverable Notification for the application that submitted this message
     */
    DeliveryLifetime(State pendingState, Time remaining, std::function<void()> notifyUndeliverable);
    ~DeliveryLifetime();

    DeliveryLifetime(const DeliveryLifetime&) = delete;
    DeliveryLifetime& operator=(const DeliveryLifetime&) = delete;

    /**
     * Hold a queued C1 or C2 bundle at the source while its destination is absent (RSD-NET-05a).
     * @param destinationInGraph Whether the destination is in the source's Network Graph
     * @param bundle Prepared bundle, moved into storage only if the transition succeeds
     * @return True if the delivery entered Bundled
     */
    bool HoldBundleIfDestinationAbsent(bool destinationInGraph, QueuedBundle&& bundle);

    /**
     * Return a held bundle to the caller for ordinary delivery when the destination appears.
     * @param destinationInGraph Whether the destination is in the source's Network Graph
     * @return The bundle if it was released before expiry, otherwise an empty result
     */
    std::optional<QueuedBundle> ReleaseBundleIfDestinationPresent(bool destinationInGraph);

    /// Accept a routed bundle for ordinary transmission and copy any bytes needed after the call.
    using SourceRouteSubmitter =
        std::function<bool(std::span<const std::uint8_t>, const QueuedBundle&)>;

    /**
     * Return a held bundle to Queued and submit it with a canonical TDP source route.
     * @param message Retained source, destination, flow, sequence, class and lifetime, with the
     *        attempt number selected for this transmission
     * @param route Current I1 route after the source, ending at the retained destination
     * @param roster Verified vehicle roster
     * @param submit Synchronous handoff to ordinary TDP transmission. Return true on acceptance.
     *        A rejection or exception must start no transmission or take ownership.
     * @return True on acceptance. Missing routes and rejected handoffs leave the bundle held.
     */
    [[nodiscard]] bool ResumeHeldBundleOnSourceRoute(const TdpDataHeader& message,
                                                     std::span<const TdpNodeId> route,
                                                     TdpRoster roster,
                                                     const SourceRouteSubmitter& submit);

    /** Mark delivery complete if the message has not yet expired. */
    void MarkDelivered();

    /** @return Current delivery state */
    State GetState() const;

  private:
    void Expire();

    State m_state;
    Time m_deadline;
    std::optional<QueuedBundle> m_heldBundle;
    std::function<void()> m_notifyUndeliverable;
    EventId m_expiry;
};

/**
 * @ingroup tulpar
 * M-DEL, reliable and delayed delivery of bundles (RSD Section 4.3).
 *
 * Phase 0 skeleton: the module only reports that it started.
 */
class DelModule : public AgentModule
{
  public:
    using AgentModule::AgentModule;

    std::string Code() const override;
    void Start() override;
};

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_DEL_H
