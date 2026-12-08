/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-del.h"

#include "ns3/abort.h"
#include "ns3/simulator.h"

#include <utility>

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
    NS_ABORT_MSG_UNLESS(pendingState == State::Queued || pendingState == State::Retrying ||
                            pendingState == State::Bundled,
                        "A delivery lifetime starts in a pending state");
    NS_ABORT_MSG_IF(remaining.IsStrictlyNegative(), "Remaining delivery lifetime is negative");
    NS_ABORT_MSG_UNLESS(m_notifyUndeliverable, "Delivery lifetime requires a notification");
    m_expiry = Simulator::Schedule(remaining, &DeliveryLifetime::Expire, this);
}

DeliveryLifetime::~DeliveryLifetime()
{
    m_expiry.Cancel();
}

bool
DeliveryLifetime::HoldBundleIfDestinationAbsent(bool destinationInGraph, QueuedBundle&& bundle)
{
    if (m_state != State::Queued || destinationInGraph ||
        (bundle.kind != BundleKind::C1 && bundle.kind != BundleKind::C2))
    {
        return false;
    }
    if (Simulator::Now() >= m_deadline)
    {
        Expire();
        return false;
    }
    m_heldBundle.emplace(std::move(bundle));
    m_state = State::Bundled;
    return true;
}

std::optional<QueuedBundle>
DeliveryLifetime::ReleaseBundleIfDestinationPresent(bool destinationInGraph)
{
    if (!destinationInGraph || m_state != State::Bundled || !m_heldBundle)
    {
        return std::nullopt;
    }
    if (Simulator::Now() >= m_deadline)
    {
        Expire();
        return std::nullopt;
    }
    m_state = State::Queued;
    return std::exchange(m_heldBundle, std::nullopt);
}

bool
DeliveryLifetime::ResumeHeldBundleOnSourceRoute(const TdpDataHeader& message,
                                                std::span<const TdpNodeId> route,
                                                TdpRoster roster,
                                                const SourceRouteSubmitter& submit)
{
    if (m_state != State::Bundled || !m_heldBundle)
    {
        return false;
    }
    if (Simulator::Now() >= m_deadline)
    {
        Expire();
        return false;
    }
    if (!submit || route.empty() || route.size() > detail::kTdpMaxHops ||
        message.kind != m_heldBundle->kind)
    {
        return false;
    }

    auto attempt = message;
    attempt.route.assign(route.begin(), route.end());
    attempt.routePointer = 0;
    attempt.hopLimit = static_cast<std::uint8_t>(route.size());
    const auto wire = EncodeTdpDataHeader(attempt, roster);
    if (!wire)
    {
        return false;
    }

    auto bundle = ReleaseBundleIfDestinationPresent(true);
    if (!bundle)
    {
        return false;
    }
    const auto restore = [&] { HoldBundleIfDestinationAbsent(false, std::move(*bundle)); };
    try
    {
        if (submit(*wire, *bundle))
        {
            return true;
        }
    }
    catch (...)
    {
        restore();
        throw;
    }
    restore();
    return false;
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
    m_heldBundle.reset();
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
    m_heldBundle.reset();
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
