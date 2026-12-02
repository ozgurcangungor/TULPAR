/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-del.h"

#include "ns3/abort.h"
#include "ns3/simulator.h"

namespace ns3
{
namespace tulpar
{

DeliveryLifetime::DeliveryLifetime(State pendingState,
                                   Time remaining,
                                   std::function<void()> notifyUndeliverable)
    : m_state(pendingState),
      m_deadline(Simulator::Now() + remaining),
      m_notifyUndeliverable(std::move(notifyUndeliverable))
{
    NS_ABORT_MSG_UNLESS(pendingState == State::Retrying || pendingState == State::Bundled,
                        "A delivery lifetime starts in a pending state");
    NS_ABORT_MSG_IF(remaining.IsStrictlyNegative(), "Remaining delivery lifetime is negative");
    NS_ABORT_MSG_UNLESS(m_notifyUndeliverable, "Delivery lifetime requires a notification");
    m_expiry = Simulator::Schedule(remaining, &DeliveryLifetime::Expire, this);
}

DeliveryLifetime::~DeliveryLifetime()
{
    m_expiry.Cancel();
}

void
DeliveryLifetime::MarkDelivered()
{
    if (m_state == State::Delivered || m_state == State::Undeliverable)
    {
        return;
    }
    if (Simulator::Now() >= m_deadline)
    {
        Expire();
        return;
    }
    m_state = State::Delivered;
    m_expiry.Cancel();
    m_notifyUndeliverable = {};
}

DeliveryLifetime::State
DeliveryLifetime::GetState() const
{
    return m_state;
}

void
DeliveryLifetime::Expire()
{
    m_state = State::Undeliverable;
    m_expiry.Cancel();
    auto notify = std::move(m_notifyUndeliverable);
    notify();
}

std::string
DelModule::Code() const
{
    return "DEL";
}

void
DelModule::Start()
{
    Emit(MakeEvent("START"));
}

} // namespace tulpar
} // namespace ns3
