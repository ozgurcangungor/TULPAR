/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_HOP_RETRY_H
#define TULPAR_HOP_RETRY_H

#include "ns3/event-id.h"

#include <functional>

namespace ns3::tulpar
{

/** Tracks the acknowledgment timeout for one C1 or C2 frame on one hop (RSD-NET-01e). */
class HopRetry
{
  public:
    /**
     * @param transmit Sends the frame on the selected hop.
     * @param onFailure Reports that all attempts on the selected hop timed out.
     */
    HopRetry(std::function<void()> transmit, std::function<void()> onFailure);
    /** Cancel pending simulator work before destroying the retry state. */
    ~HopRetry();

    HopRetry(const HopRetry&) = delete;
    HopRetry& operator=(const HopRetry&) = delete;

    /** Send the first attempt and start the timer. Call once per instance. */
    void Start();

    /** Stop retransmitting after the caller validates an acknowledgment for this frame and hop. */
    void Acknowledge();

  private:
    /** Arm the ACK timer and transmit one attempt on the selected hop. */
    void SendAttempt();
    /** Retry the frame or report failure when the attempt limit is reached. */
    void OnTimeout();

    std::function<void()> m_transmit;
    std::function<void()> m_onFailure;
    EventId m_timeout;
    unsigned int m_attempts{0};
};

} // namespace ns3::tulpar

#endif // TULPAR_HOP_RETRY_H
