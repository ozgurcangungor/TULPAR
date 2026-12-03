/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-hop-retry.h"

#include "ns3/abort.h"
#include "ns3/nstime.h"
#include "ns3/simulator.h"

#include <utility>

namespace ns3::tulpar
{

namespace
{
/// The first send and up to three retransmissions (RSD-NET-01e).
constexpr unsigned int kMaxAttempts = 4;
/// Time in milliseconds to wait for an acknowledgment per attempt (RSD-NET-01e).
constexpr unsigned int kHopAckTimeoutMs = 15;
} // namespace

HopRetry::HopRetry(std::function<void()> transmit, std::function<void()> onFailure)
    : m_transmit(std::move(transmit)),
      m_onFailure(std::move(onFailure))
{
    NS_ABORT_MSG_UNLESS(m_transmit && m_onFailure, "Hop retry requires send and failure callbacks");
}

HopRetry::~HopRetry()
{
    m_timeout.Cancel();
}

void
HopRetry::Start()
{
    NS_ABORT_MSG_UNLESS(m_attempts == 0, "Hop retry has already started");
    SendAttempt();
}

void
HopRetry::Acknowledge()
{
    m_timeout.Cancel();
}

void
HopRetry::SendAttempt()
{
    ++m_attempts;
    // Arm the timeout before invoking the sender so an immediate acknowledgment can cancel it.
    m_timeout = Simulator::Schedule(MilliSeconds(kHopAckTimeoutMs), &HopRetry::OnTimeout, this);
    auto transmit = m_transmit;
    transmit();
}

void
HopRetry::OnTimeout()
{
    if (m_attempts < kMaxAttempts)
    {
        SendAttempt();
        return;
    }
    auto onFailure = std::move(m_onFailure);
    onFailure();
}

} // namespace ns3::tulpar
