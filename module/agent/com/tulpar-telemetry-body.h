/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_TELEMETRY_BODY_H
#define TULPAR_TELEMETRY_BODY_H

#include "tulpar-crypto.h"

#include <algorithm>
#include <array>
#include <bit>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace ns3::tulpar
{

/// Fixed telemetry plaintext width before the per-receiver MACs (RSD Table 4.29).
inline constexpr std::size_t kTelemetryPayloadBytes = 150;
/// Each receiver gets an eight-byte truncation of HMAC-SHA-384.
inline constexpr std::size_t kTelemetryMacBytes = 8;
/// Width of the independently derived telemetry MAC key (crypto section 5.4).
inline constexpr std::size_t kTelemetryMacKeyBytes = crypto::kSha384Size;
/// Maximum number of vehicles in the signed mission roster.
inline constexpr std::size_t kTelemetryMaxVehicles = 20;
/// Eight-byte certificate identifier of a vehicle.
using TelemetryNodeId = std::array<std::uint8_t, 8>;
/// Vehicles in signed roster order (encodings K10).
using TelemetryRoster = std::span<const TelemetryNodeId>;

/**
 * Derive the telemetry MAC key once when the hop session opens (crypto sections 5.4 and 5.6).
 * @param directionalHopKey Sender's directional hop-session key toward this receiver
 * @return Dedicated 48-byte MAC key, or no value for an invalid session key
 */
inline std::optional<crypto::Bytes>
DeriveTelemetryMacKey(crypto::ByteView directionalHopKey)
{
    if (directionalHopKey.size() != crypto::kAesGcmKeySize)
    {
        return std::nullopt;
    }
    constexpr std::string_view label = "TULPAR/1/telemetry-mac-key";
    const crypto::Bytes info(label.begin(), label.end());
    return crypto::HkdfSha384(directionalHopKey, {}, info, kTelemetryMacKeyBytes);
}

/** Quantized own state carried by a telemetry frame (RSD Table 4.29). */
struct TelemetryState
{
    std::array<std::int32_t, 3> positionCm{};     ///< East, north and up in centimeters.
    std::array<std::int16_t, 3> velocityCmPerS{}; ///< East, north and up in centimeters per second.
    std::uint8_t energyPercent{};                 ///< Whole percentage points, 0 to 100.
    std::uint8_t safetyFlags{};                   ///< Safe mode, low energy and degraded position.

    /// Compare the quantized state field by field.
    bool operator==(const TelemetryState&) const = default;
};

/** Parsed telemetry plaintext. The state is trusted only after checking its receiver MAC. */
struct TelemetryBody
{
    TelemetryState state;                          ///< Decoded own-state fields.
    std::bitset<kTelemetryMaxVehicles> recipients; ///< MAC recipients by roster position.
};

namespace detail
{

inline constexpr std::size_t kTelemetryHeaderPrefix = 36; ///< Overlay header excluding its tag.
inline constexpr std::size_t kTelemetrySenderOffset = 2;  ///< Sender follows suite and frame type.
inline constexpr std::size_t kTelemetryVelocityOffset = 12; ///< Three i32 position components.
inline constexpr std::size_t kTelemetryEnergyOffset = 18;   ///< Position and three u16 velocities.
inline constexpr std::size_t kTelemetryFlagsOffset = 19;    ///< Safety flags follow energy.
inline constexpr std::size_t kTelemetryBitmapOffset = 20;   ///< Bitmap follows own-state fields.
inline constexpr std::int32_t kTelemetryVelocityBias = 32768; ///< Bias for u16 velocity components.

/**
 * Locate the vehicle identified by the overlay header's sender field.
 * @param roster Verified mission roster
 * @param header Overlay header bytes before the tag
 * @return Roster position, or no result for an invalid header or absent sender
 */
inline std::optional<std::size_t>
FindTelemetrySender(TelemetryRoster roster, crypto::ByteView header)
{
    if (roster.empty() || roster.size() > kTelemetryMaxVehicles ||
        header.size() != kTelemetryHeaderPrefix)
    {
        return std::nullopt;
    }
    const auto sender = header.subspan(kTelemetrySenderOffset, TelemetryNodeId{}.size());
    const auto found = std::ranges::find_if(roster, [&](const TelemetryNodeId& candidate) {
        return std::ranges::equal(candidate, sender);
    });
    if (found == roster.end())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - roster.begin());
}

/**
 * Check the closed energy and safety-flag ranges.
 * @param state Quantized telemetry fields
 * @return True if no reserved value is present
 */
inline bool
IsTelemetryStateValid(const TelemetryState& state)
{
    return state.energyPercent <= 100 && (state.safetyFlags & 0xF8U) == 0;
}

/**
 * Store a fixed-width component in network byte order.
 * @param field Two or four output bytes
 * @param value Component's unsigned wire value
 */
inline void
WriteTelemetryComponent(std::span<std::uint8_t> field, std::uint32_t value)
{
    for (std::size_t i = field.size(); i > 0; --i)
    {
        field[i - 1] = static_cast<std::uint8_t>(value);
        value >>= 8;
    }
}

/**
 * Read a fixed-width component in network byte order.
 * @param field Two or four input bytes
 * @return Component's unsigned wire value
 */
inline std::uint32_t
ReadTelemetryComponent(crypto::ByteView field)
{
    std::uint32_t value = 0;
    for (auto byte : field)
    {
        value = (value << 8) | byte;
    }
    return value;
}

/**
 * Compose the exact HMAC input, including the clear frame counter and recipient identity.
 * @param header The 36 overlay header bytes before the tag
 * @param payload The fixed 150-byte plaintext, including bitmap and padding
 * @param recipient Certificate identifier of the neighbor whose MAC is computed
 * @return Domain-separated input to HMAC-SHA-384
 */
inline auto
MakeTelemetryMacInput(std::span<const std::uint8_t, kTelemetryHeaderPrefix> header,
                      std::span<const std::uint8_t, kTelemetryPayloadBytes> payload,
                      const TelemetryNodeId& recipient)
{
    constexpr std::string_view domain = "TULPAR/1/telemetry-mac";
    std::array<std::uint8_t,
               domain.size() + kTelemetryHeaderPrefix + kTelemetryPayloadBytes +
                   TelemetryNodeId{}.size()>
        input;
    const auto headerStart = std::ranges::copy(domain, input.begin()).out;
    const auto bodyStart = std::ranges::copy(header, headerStart).out;
    const auto recipientStart = std::ranges::copy(payload, bodyStart).out;
    std::ranges::copy(recipient, recipientStart);
    return input;
}

} // namespace detail

/**
 * Encode own state and the selected recipients' MACs before the swarm-key encryption step.
 * @param state Quantized own state
 * @param roster Verified mission roster
 * @param header Serialized overlay header before its GCM tag, using the final frame counter
 * @param macKeys One derived telemetry MAC key per roster position; empty excludes a recipient.
 * @return Canonical plaintext including MACs, or no result for invalid input
 */
inline std::optional<crypto::Bytes>
EncodeTelemetryBody(const TelemetryState& state,
                    TelemetryRoster roster,
                    crypto::ByteView header,
                    std::span<const crypto::ByteView> macKeys)
{
    using namespace detail;
    const auto sender = FindTelemetrySender(roster, header);
    if (!sender || !IsTelemetryStateValid(state) || macKeys.size() != roster.size() ||
        !macKeys[*sender].empty())
    {
        return std::nullopt;
    }
    crypto::Bytes wire(kTelemetryPayloadBytes);
    std::size_t macCount = 0;
    for (std::size_t i = 0; i < macKeys.size(); ++i)
    {
        if (macKeys[i].empty())
        {
            continue;
        }
        if (macKeys[i].size() != kTelemetryMacKeyBytes)
        {
            return std::nullopt;
        }
        wire[kTelemetryBitmapOffset + i / 8] |= static_cast<std::uint8_t>(0x80U >> (i % 8));
        ++macCount;
    }
    for (std::size_t i = 0; i < state.positionCm.size(); ++i)
    {
        auto fields = std::span(wire);
        WriteTelemetryComponent(fields.subspan(i * 4, 4),
                                static_cast<std::uint32_t>(state.positionCm[i]));
        WriteTelemetryComponent(fields.subspan(kTelemetryVelocityOffset + i * 2, 2),
                                state.velocityCmPerS[i] + kTelemetryVelocityBias);
    }
    wire[kTelemetryEnergyOffset] = state.energyPercent;
    wire[kTelemetryFlagsOffset] = state.safetyFlags;

    wire.resize(kTelemetryPayloadBytes + macCount * kTelemetryMacBytes);
    const auto payload = crypto::ByteView(wire).first<kTelemetryPayloadBytes>();
    auto macStart = wire.begin() + kTelemetryPayloadBytes;
    for (std::size_t i = 0; i < macKeys.size(); ++i)
    {
        if (!macKeys[i].empty())
        {
            const auto input =
                MakeTelemetryMacInput(header.first<kTelemetryHeaderPrefix>(), payload, roster[i]);
            const auto mac = crypto::HmacSha384(macKeys[i], input);
            macStart = std::copy_n(mac.begin(), kTelemetryMacBytes, macStart);
        }
    }
    return wire;
}

/**
 * Parse the canonical telemetry plaintext after opening the swarm-key encryption.
 * @param wire Complete plaintext, including per-neighbor MACs
 * @param roster Verified mission roster
 * @param header Authenticated overlay header excluding its GCM tag
 * @return Parsed state and recipient set, or no result for malformed input
 * @note A neighbor must use VerifyTelemetryBody to authenticate the sender's own state.
 */
inline std::optional<TelemetryBody>
DecodeTelemetryBody(crypto::ByteView wire, TelemetryRoster roster, crypto::ByteView header)
{
    using namespace detail;
    const auto sender = FindTelemetrySender(roster, header);
    if (!sender || wire.size() < kTelemetryPayloadBytes)
    {
        return std::nullopt;
    }
    const auto bitmapSize = (roster.size() + 7) / 8;
    const auto bitmap = wire.subspan(kTelemetryBitmapOffset, bitmapSize);
    const auto padding =
        wire.first(kTelemetryPayloadBytes).subspan(kTelemetryBitmapOffset + bitmapSize);
    if (std::ranges::any_of(padding, [](auto byte) { return byte != 0; }))
    {
        return std::nullopt;
    }
    TelemetryBody body;
    for (std::size_t i = 0; i < bitmapSize * 8; ++i)
    {
        if ((bitmap[i / 8] & (0x80U >> (i % 8))) == 0)
        {
            continue;
        }
        if (i >= roster.size() || i == *sender)
        {
            return std::nullopt;
        }
        body.recipients.set(i);
    }
    if (wire.size() != kTelemetryPayloadBytes + kTelemetryMacBytes * body.recipients.count())
    {
        return std::nullopt;
    }
    auto& state = body.state;
    for (std::size_t i = 0; i < state.positionCm.size(); ++i)
    {
        state.positionCm[i] =
            std::bit_cast<std::int32_t>(ReadTelemetryComponent(wire.subspan(i * 4, 4)));
        state.velocityCmPerS[i] = static_cast<std::int32_t>(ReadTelemetryComponent(
                                      wire.subspan(kTelemetryVelocityOffset + i * 2, 2))) -
                                  kTelemetryVelocityBias;
    }
    state.energyPercent = wire[kTelemetryEnergyOffset];
    state.safetyFlags = wire[kTelemetryFlagsOffset];
    if (!IsTelemetryStateValid(state))
    {
        return std::nullopt;
    }
    return body;
}

/**
 * Authenticate telemetry using the receiving neighbor's derived MAC key after swarm-key opening.
 * @param wire Complete plaintext, including per-neighbor MACs
 * @param roster Verified mission roster
 * @param header Authenticated overlay header excluding its GCM tag
 * @param recipient Receiver's position in the verified roster
 * @param macKey Telemetry MAC key derived from the sender's direction toward this receiver
 * @return Verified state, or no result if the MAC is absent, malformed or incorrect
 */
inline std::optional<TelemetryState>
VerifyTelemetryBody(crypto::ByteView wire,
                    TelemetryRoster roster,
                    crypto::ByteView header,
                    std::size_t recipient,
                    crypto::ByteView macKey)
{
    const auto body = DecodeTelemetryBody(wire, roster, header);
    if (!body || recipient >= roster.size() || !body->recipients.test(recipient) ||
        macKey.size() != kTelemetryMacKeyBytes)
    {
        return std::nullopt;
    }
    std::size_t macOffset = kTelemetryPayloadBytes;
    for (std::size_t i = 0; i < recipient; ++i)
    {
        if (body->recipients.test(i))
        {
            macOffset += kTelemetryMacBytes;
        }
    }
    const auto input = detail::MakeTelemetryMacInput(header.first<detail::kTelemetryHeaderPrefix>(),
                                                     wire.first<kTelemetryPayloadBytes>(),
                                                     roster[recipient]);
    if (!crypto::HmacSha384Verify(macKey, input, wire.subspan(macOffset, kTelemetryMacBytes)))
    {
        return std::nullopt;
    }
    return body->state;
}

} // namespace ns3::tulpar

#endif // TULPAR_TELEMETRY_BODY_H
