/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_C0_TELEMETRY_H
#define TULPAR_C0_TELEMETRY_H

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

/** Keeps the newest C0 sample of each platform for at most two seconds (RSD-COM-04b). */
class LatestTelemetry
{
  public:
    /// A decoded and structurally checked C0 payload. It carries no authentication fields.
    struct Sample
    {
        std::uint64_t timeMs;              ///< Creation time in logical milliseconds.
        std::vector<std::uint8_t> payload; ///< Opaque C0 bytes for the telemetry consumer.
    };

    /**
     * Store a fresh sample when it is strictly newer than the copy already held.
     * @param platformId Platform ID supplied by the decoder.
     * @param sample Payload supplied by the decoder.
     * @param nowMs Current logical time in milliseconds.
     * @return Whether the receiver updated its stored sample.
     */
    bool Store(std::string_view platformId, Sample sample, std::uint64_t nowMs)
    {
        if (!IsFresh(sample.timeMs, nowMs))
        {
            return false;
        }
        const auto it = m_samples.find(platformId);
        if (it == m_samples.end())
        {
            m_samples.emplace(platformId, std::move(sample));
            return true;
        }
        if (sample.timeMs <= it->second.timeMs)
        {
            return false;
        }
        it->second = std::move(sample);
        return true;
    }

    /**
     * Look up the current sample without exposing stale data between expiry events.
     * @param platformId Platform to look up.
     * @param nowMs Current logical time in milliseconds.
     * @return Sample valid until the next update or removal, or nullptr.
     */
    const Sample* Find(std::string_view platformId, std::uint64_t nowMs) const
    {
        const auto it = m_samples.find(platformId);
        if (it == m_samples.end() || !IsFresh(it->second.timeMs, nowMs))
        {
            return nullptr;
        }
        return &it->second;
    }

    /**
     * Release samples whose age reached two seconds.
     * @param nowMs Current logical time in milliseconds.
     */
    void Expire(std::uint64_t nowMs)
    {
        std::erase_if(m_samples, [nowMs](const auto& entry) {
            return nowMs >= entry.second.timeMs && !IsFresh(entry.second.timeMs, nowMs);
        });
    }

  private:
    /// Check the half-open lifetime without adding to a potentially large timestamp.
    static bool IsFresh(std::uint64_t createdMs, std::uint64_t nowMs)
    {
        constexpr std::uint64_t lifetimeMs = 2000;
        return nowMs >= createdMs && nowMs - createdMs < lifetimeMs;
    }

    std::map<std::string, Sample, std::less<>> m_samples; ///< One sample per platform.
};

} // namespace ns3::tulpar

#endif // TULPAR_C0_TELEMETRY_H
