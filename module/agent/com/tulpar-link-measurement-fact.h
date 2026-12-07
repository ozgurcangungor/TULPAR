/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_LINK_MEASUREMENT_FACT_H
#define TULPAR_LINK_MEASUREMENT_FACT_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace ns3::tulpar
{

/// Eight-byte certificate identifier of a vehicle.
using LinkMeasurementNodeId = std::array<std::uint8_t, 8>;

/** Common record metadata supplied by the signed I2 record codec. */
struct LinkMeasurementContext
{
    LinkMeasurementNodeId origin{};                ///< Measuring vehicle from the record header.
    std::uint32_t recordWindow{};                  ///< Five-second window from the record header.
    std::span<const LinkMeasurementNodeId> roster; ///< Verified mission roster.
};

/** Counters and ETX for the same transmission cohort in one direction. */
struct LinkMeasurementDirection
{
    std::uint64_t sent{};     ///< Eligible transmissions; checked before narrowing to u32.
    std::uint64_t received{}; ///< Successful receptions among those transmissions.
    std::uint16_t etxQ8_8{std::numeric_limits<std::uint16_t>::max()}; ///< Quantized ETX.

    /// Compare directional measurements field by field.
    bool operator==(const LinkMeasurementDirection&) const = default;
};

/** Body of a link-measurement fact (I2, TULPAR-484). */
struct LinkMeasurementFact
{
    LinkMeasurementNodeId neighbor{};  ///< Vehicle other than the record's origin.
    std::uint32_t measurementWindow{}; ///< Index of a ten-second measurement window.
    LinkMeasurementDirection outbound; ///< Record origin to neighbor.
    LinkMeasurementDirection inbound;  ///< Neighbor to record origin.
    std::optional<std::int16_t> meanInboundSnrCentiDb; ///< Quantized SNR, absent without samples.

    /// Compare the body fields, including the presence of an SNR measurement.
    bool operator==(const LinkMeasurementFact&) const = default;
};

namespace detail
{

inline constexpr std::size_t kLinkMeasureNeighborBytes =
    LinkMeasurementNodeId{}.size(); ///< NodeId width.
inline constexpr std::size_t kLinkMeasureWindowOffset =
    kLinkMeasureNeighborBytes; ///< u32 measurement window.
inline constexpr std::size_t kLinkMeasureOutboundOffset =
    kLinkMeasureWindowOffset + 4; ///< Outbound TX and RX.
inline constexpr std::size_t kLinkMeasureInboundOffset =
    kLinkMeasureOutboundOffset + 8; ///< Inbound TX and RX.
inline constexpr std::size_t kLinkMeasureEtxOffset =
    kLinkMeasureInboundOffset + 8; ///< Outbound and inbound ETX.
inline constexpr std::size_t kLinkMeasureSnrFlagOffset =
    kLinkMeasureEtxOffset + 4; ///< K8 SNR presence flag.
inline constexpr std::size_t kLinkMeasureBaseBytes =
    kLinkMeasureSnrFlagOffset + 1;                         ///< Body without a sample.
inline constexpr std::size_t kLinkMeasureSnrBytes = 2;     ///< Biased u16 SNR width.
inline constexpr std::int32_t kLinkMeasureSnrBias = 32768; ///< Bias in centidecibels.
inline constexpr std::uint64_t kLinkMeasurePeriodSeconds =
    10; ///< RSD-NET-02a measurement interval.
inline constexpr std::uint64_t kLinkRecordWindowSeconds =
    5; ///< Mission evidence window (RSD section 3.2).

/**
 * Encode a fixed-width unsigned integer in network byte order.
 * @param field Destination bytes
 * @param value Integer previously checked to fit the field
 */
inline void
WriteLinkMeasurementInteger(std::span<std::uint8_t> field, std::uint64_t value)
{
    for (std::size_t i = field.size(); i > 0; --i)
    {
        field[i - 1] = static_cast<std::uint8_t>(value);
        value >>= 8;
    }
}

/**
 * Decode a fixed-width unsigned integer in network byte order.
 * @param field Input bytes, at most four
 * @return Decoded value
 */
inline std::uint32_t
ReadLinkMeasurementInteger(std::span<const std::uint8_t> field)
{
    std::uint32_t value = 0;
    for (auto byte : field)
    {
        value = (value << 8) | byte;
    }
    return value;
}

/**
 * Check the counters and canonical ETX range for one direction.
 * @param direction Counters and ETX for a single cohort
 * @return True if the counters fit the wire and zero receptions use saturated ETX
 */
inline bool
IsLinkMeasurementDirectionValid(const LinkMeasurementDirection& direction)
{
    return direction.sent <= std::numeric_limits<std::uint32_t>::max() &&
           direction.received <= direction.sent && direction.etxQ8_8 >= 256 &&
           (direction.received != 0 ||
            direction.etxQ8_8 == std::numeric_limits<std::uint16_t>::max());
}

/**
 * Validate body fields against their signed record's origin and window.
 * @param fact Body fields
 * @param context Common header metadata and verified vehicle roster
 * @return True for a completed measurement of a distinct roster vehicle
 */
inline bool
IsLinkMeasurementFactValid(const LinkMeasurementFact& fact, const LinkMeasurementContext& context)
{
    // Widen before adding one to the index. Both products fit in 64-bit seconds for all u32
    // indices.
    const auto measurementEnd =
        (static_cast<std::uint64_t>(fact.measurementWindow) + 1) * kLinkMeasurePeriodSeconds;
    const auto recordStart = context.recordWindow * kLinkRecordWindowSeconds;
    return measurementEnd <= recordStart && context.origin != fact.neighbor &&
           std::ranges::find(context.roster, context.origin) != context.roster.end() &&
           std::ranges::find(context.roster, fact.neighbor) != context.roster.end() &&
           IsLinkMeasurementDirectionValid(fact.outbound) &&
           IsLinkMeasurementDirectionValid(fact.inbound);
}

} // namespace detail

/**
 * Encode the canonical link-measurement fact body for the enclosing I2 record.
 * @param fact Quantized measurements
 * @param context Metadata for the common record header and mission roster
 * @return Exact body bytes or no result for invalid measurements
 */
inline std::optional<std::vector<std::uint8_t>>
EncodeLinkMeasurementFact(const LinkMeasurementFact& fact, const LinkMeasurementContext& context)
{
    using namespace detail;
    if (!IsLinkMeasurementFactValid(fact, context))
    {
        return std::nullopt;
    }
    const auto hasSnr = fact.meanInboundSnrCentiDb.has_value();
    std::vector<std::uint8_t> wire(kLinkMeasureBaseBytes + hasSnr * kLinkMeasureSnrBytes);
    std::span fields(wire);
    std::ranges::copy(fact.neighbor, wire.begin());
    WriteLinkMeasurementInteger(fields.subspan<kLinkMeasureWindowOffset, 4>(),
                                fact.measurementWindow);
    WriteLinkMeasurementInteger(fields.subspan<kLinkMeasureOutboundOffset, 4>(),
                                fact.outbound.sent);
    WriteLinkMeasurementInteger(fields.subspan<kLinkMeasureOutboundOffset + 4, 4>(),
                                fact.outbound.received);
    WriteLinkMeasurementInteger(fields.subspan<kLinkMeasureInboundOffset, 4>(), fact.inbound.sent);
    WriteLinkMeasurementInteger(fields.subspan<kLinkMeasureInboundOffset + 4, 4>(),
                                fact.inbound.received);
    WriteLinkMeasurementInteger(fields.subspan<kLinkMeasureEtxOffset, 2>(), fact.outbound.etxQ8_8);
    WriteLinkMeasurementInteger(fields.subspan<kLinkMeasureEtxOffset + 2, 2>(),
                                fact.inbound.etxQ8_8);
    fields[kLinkMeasureSnrFlagOffset] = hasSnr;
    if (hasSnr)
    {
        WriteLinkMeasurementInteger(fields.last<kLinkMeasureSnrBytes>(),
                                    *fact.meanInboundSnrCentiDb + kLinkMeasureSnrBias);
    }
    return wire;
}

/**
 * Decode exactly one link-measurement body. The enclosing I2 record authenticates it.
 * @param wire Body bytes, without the common header or signature
 * @param context Metadata from the common record header and mission roster
 * @return Canonical body or no result for malformed input
 */
inline std::optional<LinkMeasurementFact>
DecodeLinkMeasurementFact(std::span<const std::uint8_t> wire, const LinkMeasurementContext& context)
{
    using namespace detail;
    if (wire.size() < kLinkMeasureBaseBytes)
    {
        return std::nullopt;
    }
    const auto hasSnr = wire[kLinkMeasureSnrFlagOffset];
    if (hasSnr > 1 || wire.size() != kLinkMeasureBaseBytes + hasSnr * kLinkMeasureSnrBytes)
    {
        return std::nullopt;
    }
    LinkMeasurementFact fact;
    std::ranges::copy(wire.first<kLinkMeasureNeighborBytes>(), fact.neighbor.begin());
    fact.measurementWindow =
        ReadLinkMeasurementInteger(wire.subspan<kLinkMeasureWindowOffset, 4>());
    fact.outbound = {
        ReadLinkMeasurementInteger(wire.subspan<kLinkMeasureOutboundOffset, 4>()),
        ReadLinkMeasurementInteger(wire.subspan<kLinkMeasureOutboundOffset + 4, 4>()),
        static_cast<std::uint16_t>(
            ReadLinkMeasurementInteger(wire.subspan<kLinkMeasureEtxOffset, 2>())),
    };
    fact.inbound = {
        ReadLinkMeasurementInteger(wire.subspan<kLinkMeasureInboundOffset, 4>()),
        ReadLinkMeasurementInteger(wire.subspan<kLinkMeasureInboundOffset + 4, 4>()),
        static_cast<std::uint16_t>(
            ReadLinkMeasurementInteger(wire.subspan<kLinkMeasureEtxOffset + 2, 2>())),
    };
    if (hasSnr)
    {
        fact.meanInboundSnrCentiDb = static_cast<std::int32_t>(ReadLinkMeasurementInteger(
                                         wire.last<kLinkMeasureSnrBytes>())) -
                                     kLinkMeasureSnrBias;
    }
    if (!IsLinkMeasurementFactValid(fact, context))
    {
        return std::nullopt;
    }
    return fact;
}

} // namespace ns3::tulpar

#endif // TULPAR_LINK_MEASUREMENT_FACT_H
