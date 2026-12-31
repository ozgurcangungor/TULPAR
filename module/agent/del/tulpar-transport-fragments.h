/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_TRANSPORT_FRAGMENTS_H
#define TULPAR_TRANSPORT_FRAGMENTS_H

#include <algorithm>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

/// Maximum fragment payload size, excluding the transport envelope (RSD-COM-03b).
inline constexpr std::size_t kTransportFragmentPayloadLimit = 1200;

/// Receiver-side identity. The envelope decoder supplies the message ID as opaque bytes.
struct TransportMessageKey
{
    std::string sender;    ///< Platform ID from the envelope.
    std::string messageId; ///< Byte-preserving message ID from the envelope.

    auto operator<=>(const TransportMessageKey&) const = default;
};

/// Payload and position of one decoded transport fragment.
struct TransportFragment
{
    std::uint32_t index;               ///< Zero-based position in the message.
    std::uint32_t count;               ///< Total number of fragments.
    std::vector<std::uint8_t> payload; ///< Bytes carried by this fragment.
};

/**
 * Split a payload into consecutive fragments (RSD-COM-03b).
 *
 * @param payload Message bytes, which may be empty.
 * @return Owned fragments in index order.
 * @throws std::length_error If the number of fragments cannot be represented.
 */
inline std::vector<TransportFragment>
SplitTransportPayload(std::span<const std::uint8_t> payload)
{
    const auto count =
        payload.empty() ? 1 : 1 + (payload.size() - 1) / kTransportFragmentPayloadLimit;
    if (!std::in_range<std::uint32_t>(count))
    {
        throw std::length_error("Too many transport fragments");
    }

    std::vector<TransportFragment> fragments;
    fragments.reserve(count);
    for (std::size_t index = 0; index < count; ++index)
    {
        const auto bytes = payload.first(std::min(payload.size(), kTransportFragmentPayloadLimit));
        fragments.push_back({static_cast<std::uint32_t>(index),
                             static_cast<std::uint32_t>(count),
                             {bytes.begin(), bytes.end()}});
        payload = payload.subspan(bytes.size());
    }
    return fragments;
}

/**
 * Reassemble transport payloads using caller-supplied simulation time (RSD-COM-03c-e).
 *
 * The caller checks the decoded envelope and its remaining fields before accepting a fragment.
 * Only Complete returns a payload for delivery. The validator must have no application effects.
 */
class TransportReassembly
{
  public:
    /// Outcome of accepting one fragment.
    enum class Status
    {
        Pending,
        Complete,
        Duplicate,
        Invalid,
        Expired,
    };

    /// Result of accepting one fragment.
    struct Result
    {
        Status status;                     ///< Outcome for this fragment.
        std::vector<std::uint8_t> payload; ///< Reassembled bytes when Complete.
    };

    /**
     * Add a fragment and validate the message if this completes it.
     *
     * @param key Sender and message identity.
     * @param expiresMs Expiry from the envelope, in logical milliseconds.
     * @param nowMs Current logical time, in milliseconds.
     * @param fragment Decoded fragment.
     * @param validate Check the completed payload against the receiving policy.
     * @return Outcome and an owned payload on completion.
     */
    Result Accept(const TransportMessageKey& key,
                  std::uint64_t expiresMs,
                  std::uint64_t nowMs,
                  const TransportFragment& fragment,
                  const std::function<bool(std::span<const std::uint8_t>)>& validate)
    {
        if (nowMs >= expiresMs)
        {
            return {Status::Expired, {}};
        }
        if (fragment.index >= fragment.count ||
            fragment.payload.size() > kTransportFragmentPayloadLimit)
        {
            return {Status::Invalid, {}};
        }

        auto entry = m_messages.try_emplace(key, expiresMs, fragment.count).first;
        auto& pending = entry->second;
        if (pending.expiresMs != expiresMs || pending.count != fragment.count)
        {
            return {Status::Invalid, {}};
        }
        if (pending.delivered)
        {
            return {Status::Duplicate, {}};
        }
        const auto [piece, inserted] =
            pending.fragments.try_emplace(fragment.index, fragment.payload);
        if (!inserted)
        {
            const auto status =
                piece->second == fragment.payload ? Status::Duplicate : Status::Invalid;
            return {status, {}};
        }
        if (pending.fragments.size() < pending.count)
        {
            return {Status::Pending, {}};
        }

        std::vector<std::uint8_t> payload;
        for (const auto& [index, bytes] : pending.fragments)
        {
            payload.insert(payload.end(), bytes.begin(), bytes.end());
        }
        if (!validate(payload))
        {
            m_messages.erase(entry);
            return {Status::Invalid, {}};
        }

        pending.delivered = true;
        pending.fragments.clear();
        return {Status::Complete, std::move(payload)};
    }

    /**
     * Discard expired partial messages and forget completed IDs past their deadline.
     *
     * @param nowMs Current logical time, in milliseconds.
     * @return Each newly expired incomplete message, once.
     */
    std::vector<TransportMessageKey> Expire(std::uint64_t nowMs)
    {
        std::vector<TransportMessageKey> expired;
        for (auto entry = m_messages.begin(); entry != m_messages.end();)
        {
            if (nowMs < entry->second.expiresMs)
            {
                ++entry;
                continue;
            }
            if (!entry->second.delivered)
            {
                expired.push_back(entry->first);
            }
            entry = m_messages.erase(entry);
        }
        return expired;
    }

  private:
    /// Stored fragments and a completion marker retained through expiry.
    struct PendingMessage
    {
        std::uint64_t expiresMs; ///< Original deadline.
        std::uint32_t count;     ///< Expected fragment count.
        bool delivered{false};   ///< Payload already handed off.
        std::map<std::uint32_t, std::vector<std::uint8_t>> fragments{}; ///< Pieces by index.
    };

    std::map<TransportMessageKey, PendingMessage> m_messages; ///< Active receiver messages.
};

} // namespace ns3::tulpar

#endif // TULPAR_TRANSPORT_FRAGMENTS_H
