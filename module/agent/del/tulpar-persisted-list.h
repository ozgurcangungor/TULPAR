/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_PERSISTED_LIST_H
#define TULPAR_PERSISTED_LIST_H

#include "tulpar-crypto.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <vector>

namespace ns3::tulpar
{

/// Certificate identifier of the vehicle whose overlay IDs are listed.
using PersistedOrigin = std::array<std::uint8_t, 8>;
/// SHA-384 digest of a leaf or internal node of the message tree.
using PersistedHash = std::array<std::uint8_t, crypto::kSha384Size>;
/// Content address of the enclosing PERSISTED record, distinct from a bundle ID.
using PersistedRecordId = std::array<std::uint8_t, crypto::kSha384Size>;

/** Canonical body of a PERSISTED record. Authentication belongs to the enclosing record. */
struct PersistedList
{
    PersistedOrigin origin{};              ///< Vehicle whose identifiers are listed.
    std::vector<std::uint64_t> messageIds; ///< Strictly increasing overlay IDs.
    PersistedHash root{};                  ///< Merkle commitment to all of the listed IDs.
};

/** Inclusion proof for one message in an authenticated PERSISTED record. */
struct PersistedProof
{
    PersistedRecordId recordId{};        ///< Identifier of the list's enclosing record.
    PersistedOrigin origin{};            ///< Message origin from the authenticated list.
    std::uint64_t messageId{};           ///< Overlay ID at leafIndex.
    std::uint8_t leafIndex{};            ///< Zero-based position in the ordered list.
    std::uint8_t leafCount{};            ///< Number of leaves in the tree.
    std::vector<PersistedHash> siblings; ///< Sibling hashes in order from the leaf to the root.
};

namespace detail
{

inline constexpr std::size_t kPersistedMaxCount = 128; ///< Maximum IDs in one list.
inline constexpr std::size_t kPersistedIdBytes = sizeof(std::uint64_t); ///< u64 overlay ID width.
inline constexpr std::size_t kPersistedListPrefix =
    PersistedOrigin{}.size() + 1; ///< Origin and count.
inline constexpr std::size_t kPersistedProofIdOffset =
    PersistedRecordId{}.size() + PersistedOrigin{}.size(); ///< Message ID follows both addresses.
inline constexpr std::size_t kPersistedProofIndexOffset =
    kPersistedProofIdOffset + kPersistedIdBytes; ///< Leaf index follows the message ID.
inline constexpr std::size_t kPersistedProofPrefix =
    kPersistedProofIndexOffset + 3; ///< Index, count and depth.

/**
 * Check whether an origin is a vehicle ID rather than headquarters or broadcast.
 * @param origin Origin to check
 * @return True for a vehicle identifier; roster authentication is the caller's responsibility
 */
inline bool
IsPersistedVehicle(const PersistedOrigin& origin)
{
    constexpr PersistedOrigin headquarters{};
    constexpr PersistedOrigin broadcast{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    return origin != headquarters && origin != broadcast;
}

/**
 * Check the list count and canonical ordering.
 * @param ids Message IDs
 * @return True for a bounded, strictly increasing list
 */
inline bool
IsPersistedListOrdered(std::span<const std::uint64_t> ids)
{
    return !ids.empty() && ids.size() <= kPersistedMaxCount &&
           std::ranges::adjacent_find(ids, std::greater_equal<>{}) == ids.end();
}

/**
 * Write one message ID.
 * @param field Eight-byte destination
 * @param id Value to write in big-endian order
 */
inline void
WritePersistedId(std::span<std::uint8_t> field, std::uint64_t id)
{
    for (auto& byte : field | std::views::reverse)
    {
        byte = static_cast<std::uint8_t>(id);
        id >>= 8;
    }
}

/**
 * Read one message ID.
 * @param field Eight-byte source
 * @return Big-endian decoded identifier
 */
inline std::uint64_t
ReadPersistedId(crypto::ByteView field)
{
    std::uint64_t id = 0;
    for (auto byte : field)
    {
        id = (id << 8) | byte;
    }
    return id;
}

/**
 * Hash a PERSISTED leaf with its domain and message origin (encodings section 4.2).
 * @param origin Vehicle whose ID namespace is used
 * @param id Overlay message ID
 * @return Leaf digest
 */
inline PersistedHash
HashPersistedLeaf(const PersistedOrigin& origin, std::uint64_t id)
{
    constexpr std::string_view domain = "TULPAR/1/persisted-id";
    std::array<std::uint8_t, 1 + domain.size() + PersistedOrigin{}.size() + kPersistedIdBytes>
        input{};
    auto originStart = std::copy(domain.begin(), domain.end(), input.begin() + 1);
    std::copy(origin.begin(), origin.end(), originStart);
    WritePersistedId(std::span(input).last<kPersistedIdBytes>(), id);
    PersistedHash digest;
    std::ranges::copy(crypto::Sha384(input), digest.begin());
    return digest;
}

/**
 * Hash an ordered pair of children (encodings section 4.2).
 * @param left Left child
 * @param right Right child
 * @return Internal node digest
 */
inline PersistedHash
HashPersistedPair(const PersistedHash& left, const PersistedHash& right)
{
    std::array<std::uint8_t, 1 + 2 * crypto::kSha384Size> input{1};
    auto rightStart = std::ranges::copy(left, input.begin() + 1).out;
    std::ranges::copy(right, rightStart);
    PersistedHash digest;
    std::ranges::copy(crypto::Sha384(input), digest.begin());
    return digest;
}

/**
 * Compute the root and optionally collect the siblings of one leaf.
 * @param origin Message origin
 * @param ids Nonempty canonical list of message IDs
 * @param index Leaf of interest when collecting siblings
 * @param siblings Destination for the proof path, or null for the root alone
 * @return Root of the tree, with lone nodes promoted unchanged
 */
inline PersistedHash
BuildPersistedTree(const PersistedOrigin& origin,
                   std::span<const std::uint64_t> ids,
                   std::size_t index = 0,
                   std::vector<PersistedHash>* siblings = nullptr)
{
    std::vector<PersistedHash> level;
    level.reserve(ids.size());
    for (auto id : ids)
    {
        level.push_back(HashPersistedLeaf(origin, id));
    }
    while (level.size() > 1)
    {
        const auto sibling = index ^ 1U;
        if (siblings && sibling < level.size())
        {
            siblings->push_back(level[sibling]);
        }
        const auto pairs = level.size() / 2;
        for (std::size_t i = 0; i < pairs; ++i)
        {
            level[i] = HashPersistedPair(level[2 * i], level[2 * i + 1]);
        }
        if (level.size() % 2 != 0)
        {
            level[pairs] = level.back();
        }
        level.resize((level.size() + 1) / 2);
        index /= 2;
    }
    return level.front();
}

/**
 * Validate the number of siblings implied by the leaf position and count.
 * @param index Zero-based leaf index
 * @param count Total leaf count
 * @param depth Number of sibling hashes on the wire
 * @return True for exactly the path defined by lone-node promotion
 */
inline bool
IsPersistedProofShape(std::size_t index, std::size_t count, std::size_t depth)
{
    if (index >= count || count > kPersistedMaxCount)
    {
        return false;
    }
    std::size_t expected = 0;
    while (count > 1)
    {
        expected += (index ^ 1U) < count;
        index /= 2;
        count = (count + 1) / 2;
    }
    return depth == expected;
}

} // namespace detail

/**
 * Write the canonical body of a PERSISTED list, including a computed message root.
 * @param origin Vehicle whose overlay IDs are listed
 * @param ids Bounded, strictly increasing list of overlay IDs
 * @return Body bytes or no result for invalid input
 */
inline std::optional<crypto::Bytes>
EncodePersistedList(const PersistedOrigin& origin, std::span<const std::uint64_t> ids)
{
    using namespace detail;
    if (!IsPersistedVehicle(origin) || !IsPersistedListOrdered(ids))
    {
        return std::nullopt;
    }
    crypto::Bytes wire(kPersistedListPrefix + ids.size() * kPersistedIdBytes + crypto::kSha384Size);
    std::ranges::copy(origin, wire.begin());
    wire[origin.size()] = static_cast<std::uint8_t>(ids.size());
    auto fields = std::span(wire).subspan(kPersistedListPrefix);
    for (auto id : ids)
    {
        WritePersistedId(fields.first<kPersistedIdBytes>(), id);
        fields = fields.subspan(kPersistedIdBytes);
    }
    std::ranges::copy(BuildPersistedTree(origin, ids), fields.begin());
    return wire;
}

/**
 * Decode a list body, checking exact length, canonical ordering and the derived message root.
 * @param wire Body bytes, without the enclosing record header or signature
 * @return Structurally verified list, or no result for malformed input
 */
inline std::optional<PersistedList>
DecodePersistedList(crypto::ByteView wire)
{
    using namespace detail;
    if (wire.size() < kPersistedListPrefix)
    {
        return std::nullopt;
    }
    PersistedList list;
    const auto count = wire[list.origin.size()];
    if (count == 0 || count > kPersistedMaxCount ||
        wire.size() != kPersistedListPrefix + count * kPersistedIdBytes + crypto::kSha384Size)
    {
        return std::nullopt;
    }
    std::ranges::copy(wire.first(list.origin.size()), list.origin.begin());
    if (!IsPersistedVehicle(list.origin))
    {
        return std::nullopt;
    }
    list.messageIds.reserve(count);
    auto fields = wire.subspan(kPersistedListPrefix);
    for (std::size_t i = 0; i < count; ++i)
    {
        list.messageIds.push_back(ReadPersistedId(fields.first<kPersistedIdBytes>()));
        fields = fields.subspan(kPersistedIdBytes);
    }
    if (!IsPersistedListOrdered(list.messageIds))
    {
        return std::nullopt;
    }
    list.root = BuildPersistedTree(list.origin, list.messageIds);
    if (!std::ranges::equal(list.root, fields))
    {
        return std::nullopt;
    }
    return list;
}

/**
 * Construct an inclusion proof by traversing the canonical list's message tree.
 * @param recordId Identifier of the enclosing PERSISTED record
 * @param list Canonical list body
 * @param index Leaf to prove
 * @return Proof or no result if the list or index is invalid
 */
inline std::optional<PersistedProof>
MakePersistedProof(const PersistedRecordId& recordId, const PersistedList& list, std::size_t index)
{
    using namespace detail;
    if (index >= list.messageIds.size() || !IsPersistedVehicle(list.origin) ||
        !IsPersistedListOrdered(list.messageIds))
    {
        return std::nullopt;
    }
    PersistedProof proof{recordId,
                         list.origin,
                         list.messageIds[index],
                         static_cast<std::uint8_t>(index),
                         static_cast<std::uint8_t>(list.messageIds.size()),
                         {}};
    if (BuildPersistedTree(list.origin, list.messageIds, index, &proof.siblings) != list.root)
    {
        return std::nullopt;
    }
    return proof;
}

/**
 * Write the canonical standalone inclusion-proof reply.
 * @param proof Inclusion proof
 * @return Body bytes or no result for invalid proof shape
 */
inline std::optional<crypto::Bytes>
EncodePersistedProof(const PersistedProof& proof)
{
    using namespace detail;
    if (!IsPersistedVehicle(proof.origin) ||
        !IsPersistedProofShape(proof.leafIndex, proof.leafCount, proof.siblings.size()))
    {
        return std::nullopt;
    }
    crypto::Bytes wire(kPersistedProofPrefix + proof.siblings.size() * crypto::kSha384Size);
    auto originStart = std::ranges::copy(proof.recordId, wire.begin()).out;
    std::ranges::copy(proof.origin, originStart);
    WritePersistedId(std::span(wire).subspan(kPersistedProofIdOffset, kPersistedIdBytes),
                     proof.messageId);
    wire[kPersistedProofIndexOffset] = proof.leafIndex;
    wire[kPersistedProofIndexOffset + 1] = proof.leafCount;
    wire[kPersistedProofIndexOffset + 2] = static_cast<std::uint8_t>(proof.siblings.size());
    auto siblingStart = wire.begin() + kPersistedProofPrefix;
    for (const auto& sibling : proof.siblings)
    {
        siblingStart = std::ranges::copy(sibling, siblingStart).out;
    }
    return wire;
}

/**
 * Decode a proof reply and enforce its canonical path length.
 * @param wire Proof body bytes
 * @return Parsed proof requiring verification against an authenticated list, or no result
 */
inline std::optional<PersistedProof>
DecodePersistedProof(crypto::ByteView wire)
{
    using namespace detail;
    if (wire.size() < kPersistedProofPrefix)
    {
        return std::nullopt;
    }
    const auto index = wire[kPersistedProofIndexOffset];
    const auto count = wire[kPersistedProofIndexOffset + 1];
    const auto depth = wire[kPersistedProofIndexOffset + 2];
    if (!IsPersistedProofShape(index, count, depth) ||
        wire.size() != kPersistedProofPrefix + depth * crypto::kSha384Size)
    {
        return std::nullopt;
    }
    PersistedProof proof;
    std::ranges::copy(wire.first(proof.recordId.size()), proof.recordId.begin());
    std::ranges::copy(wire.subspan(proof.recordId.size(), proof.origin.size()),
                      proof.origin.begin());
    if (!IsPersistedVehicle(proof.origin))
    {
        return std::nullopt;
    }
    proof.messageId = ReadPersistedId(wire.subspan(kPersistedProofIdOffset, kPersistedIdBytes));
    proof.leafIndex = index;
    proof.leafCount = count;
    proof.siblings.resize(depth);
    auto path = wire.subspan(kPersistedProofPrefix);
    for (auto& sibling : proof.siblings)
    {
        std::ranges::copy(path.first<crypto::kSha384Size>(), sibling.begin());
        path = path.subspan(crypto::kSha384Size);
    }
    return proof;
}

/**
 * Check an inclusion proof against its separately authenticated PERSISTED list.
 * @param recordId Identifier of the authenticated enclosing record
 * @param list Authenticated, canonically decoded list
 * @param proof Proof reply to check
 * @return True if context and reconstructed root match the authenticated record
 */
inline bool
VerifyPersistedProof(const PersistedRecordId& recordId,
                     const PersistedList& list,
                     const PersistedProof& proof)
{
    using namespace detail;
    std::size_t index = proof.leafIndex;
    std::size_t count = proof.leafCount;
    if (proof.recordId != recordId || proof.origin != list.origin ||
        count != list.messageIds.size() ||
        !IsPersistedProofShape(index, count, proof.siblings.size()) ||
        proof.messageId != list.messageIds[index])
    {
        return false;
    }
    auto current = HashPersistedLeaf(proof.origin, proof.messageId);
    auto sibling = proof.siblings.begin();
    while (count > 1)
    {
        if ((index ^ 1U) < count)
        {
            current = index % 2 == 0 ? HashPersistedPair(current, *sibling)
                                     : HashPersistedPair(*sibling, current);
            ++sibling;
        }
        index /= 2;
        count = (count + 1) / 2;
    }
    return current == list.root;
}

} // namespace ns3::tulpar

#endif // TULPAR_PERSISTED_LIST_H
