/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_DEL_H
#define TULPAR_DEL_H

#include "tulpar-agent-module.h"

#include "ns3/event-id.h"
#include "ns3/nstime.h"

#include <functional>

namespace ns3
{
namespace tulpar
{

/** Tracks one pending delivery until completion or lifetime expiry (RSD-NET-05c). */
class DeliveryLifetime
{
  public:
    enum class State
    {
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

    /** Mark delivery complete if the message has not yet expired. */
    void MarkDelivered();

    /** @return Current delivery state */
    State GetState() const;

  private:
    void Expire();

    State m_state;
    Time m_deadline;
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
