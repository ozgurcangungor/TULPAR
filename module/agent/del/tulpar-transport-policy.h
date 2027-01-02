/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_TRANSPORT_POLICY_H
#define TULPAR_TRANSPORT_POLICY_H

#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

/** Transmission priority of the classes in RSD Table 4.2. */
enum class TransportClass
{
    C3,
    C2,
    C1,
    C0,
};

/** Logical validity of C1, C2 and C3 window messages (RSD-COM-04c to RSD-COM-04e). */
class TransportValidity
{
  public:
    /**
     * @param createdMs Creation time of a C1 mission data message.
     * @return Validity for 60 seconds, or no result if the deadline would overflow.
     */
    static std::optional<TransportValidity> MissionData(std::uint64_t createdMs)
    {
        return ForDuration(createdMs, 60000);
    }

    /**
     * @param createdMs Creation time of a supervision command.
     * @param validUntilMs End of the command's own validity.
     * @return Validity of the command, or no result if the end precedes creation.
     */
    static std::optional<TransportValidity> Command(std::uint64_t createdMs,
                                                    std::uint64_t validUntilMs)
    {
        return Until(createdMs, validUntilMs);
    }

    /**
     * @param createdMs Creation time of a supervision summary.
     * @return Validity for 30 seconds, or no result if the deadline would overflow.
     */
    static std::optional<TransportValidity> Summary(std::uint64_t createdMs)
    {
        return ForDuration(createdMs, 30000);
    }

    /**
     * @param createdMs Creation time of a supervision receipt.
     * @param missionEndMs Configured end of the mission.
     * @return Validity until mission end, or no result if the end precedes creation.
     */
    static std::optional<TransportValidity> Receipt(std::uint64_t createdMs,
                                                    std::uint64_t missionEndMs)
    {
        return Until(createdMs, missionEndMs);
    }

    /**
     * @param createdMs Creation time of a C3 window bundle or digest.
     * @param missionEndMs Configured end of the mission.
     * @return Validity through the drain, excluding its end, or no result for invalid times.
     */
    static std::optional<TransportValidity> WindowEvidence(std::uint64_t createdMs,
                                                           std::uint64_t missionEndMs)
    {
        constexpr std::uint64_t drainDurationMs = 5000;
        const auto drain = ForDuration(missionEndMs, drainDurationMs);
        if (!drain)
        {
            return std::nullopt;
        }
        return Until(createdMs, drain->ExpiresMs());
    }

    /**
     * @param nowMs Current logical time in milliseconds.
     * @return Whether sending is permitted by the half-open validity window.
     */
    bool IsValidAt(std::uint64_t nowMs) const
    {
        return m_createdMs <= nowMs && nowMs < m_expiresMs;
    }

    /// @return Absolute deadline in logical milliseconds.
    std::uint64_t ExpiresMs() const
    {
        return m_expiresMs;
    }

  private:
    TransportValidity(std::uint64_t createdMs, std::uint64_t expiresMs)
        : m_createdMs(createdMs),
          m_expiresMs(expiresMs)
    {
    }

    static std::optional<TransportValidity> Until(std::uint64_t createdMs, std::uint64_t expiresMs)
    {
        if (expiresMs < createdMs)
        {
            return std::nullopt;
        }
        return TransportValidity{createdMs, expiresMs};
    }

    static std::optional<TransportValidity> ForDuration(std::uint64_t createdMs,
                                                        std::uint64_t durationMs)
    {
        if (createdMs > std::numeric_limits<std::uint64_t>::max() - durationMs)
        {
            return std::nullopt;
        }
        return TransportValidity{createdMs, createdMs + durationMs};
    }

    std::uint64_t m_createdMs; ///< First eligible logical millisecond.
    std::uint64_t m_expiresMs; ///< First ineligible logical millisecond.
};

/** A message selected as ready by the transport sender. */
struct ReadyTransportMessage
{
    TransportClass trafficClass;       ///< Class used for transmission priority.
    std::uint64_t createdMs;           ///< Logical creation time in milliseconds.
    std::string messageId;             ///< Byte-preserving message identifier.
    std::vector<std::uint8_t> payload; ///< Message bytes to send.
};

/** Orders already-ready messages by class, creation time and message ID (RSD-COM-04f). */
class ReadyTransportQueue
{
  public:
    /**
     * @param message Ready message selected by the sender.
     */
    void Enqueue(ReadyTransportMessage message)
    {
        auto order = Order{message.trafficClass, message.createdMs, message.messageId};
        m_messages.emplace(std::move(order), std::move(message));
    }

    /// @return Highest priority ready message, or no result when the queue is empty.
    std::optional<ReadyTransportMessage> Dequeue()
    {
        if (m_messages.empty())
        {
            return std::nullopt;
        }
        auto entry = m_messages.extract(m_messages.begin());
        return std::move(entry.mapped());
    }

  private:
    using Order = std::tuple<TransportClass, std::uint64_t, std::string>;
    std::multimap<Order, ReadyTransportMessage> m_messages; ///< Messages in sending order.
};

} // namespace ns3::tulpar

#endif // TULPAR_TRANSPORT_POLICY_H
