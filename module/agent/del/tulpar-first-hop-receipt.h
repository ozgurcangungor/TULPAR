/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_FIRST_HOP_RECEIPT_H
#define TULPAR_FIRST_HOP_RECEIPT_H

#include "tulpar-tdp-copy.h"
#include "tulpar-tdp-data-header.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>

namespace ns3::tulpar
{

/** Body of the receipt signed by the first forwarder of a TDP attempt. */
struct FirstHopReceipt
{
    TdpCopyAttempt attempt;     ///< Original source and attempt identity.
    TdpCopyHash receivedHash{}; ///< Hash of the copy received from that source.

    /// Compare the attempt identity and received copy hash.
    bool operator==(const FirstHopReceipt&) const = default;
};

/// Wire width of the attempt reference followed by the SHA-384 copy hash.
inline constexpr std::size_t kFirstHopReceiptBodyBytes =
    detail::kTdpCopyAttemptBytes + TdpCopyHash{}.size();

/// Fixed body carried between the common record header and standalone signature.
using FirstHopReceiptBody = std::array<std::uint8_t, kFirstHopReceiptBodyBytes>;

/// Resolve a vehicle certificate identifier to its verified ML-DSA public key.
using FirstHopReceiptKeyLookup = std::function<crypto::ByteView(const TdpCopyNodeId&)>;

/** Borrow an already parsed first-hop record's exact wire slices. */
struct FirstHopReceiptRecordView
{
    crypto::ByteView canonicalHeader; ///< Validated first-hop common record header.
    crypto::ByteView body;            ///< Receipt body without the signature.
    crypto::ByteView signature;       ///< Standalone signature of the common header origin.
};

/**
 * Encode exactly the 64-byte body approved in link-delivery-records.md.
 * @param receipt Receipt fields before standalone signing
 * @param roster Verified vehicle roster
 * @return Canonical body, or no result for an invalid source or attempt
 */
inline std::optional<FirstHopReceiptBody>
EncodeFirstHopReceipt(const FirstHopReceipt& receipt, TdpRoster roster)
{
    if (!detail::IsTdpCopyAttemptValid(receipt.attempt, roster))
    {
        return std::nullopt;
    }
    FirstHopReceiptBody body;
    const std::span bytes(body);
    detail::WriteTdpCopyAttempt(bytes.first<detail::kTdpCopyAttemptBytes>(), receipt.attempt);
    std::ranges::copy(receipt.receivedHash, bytes.last<TdpCopyHash{}.size()>().begin());
    return body;
}

/**
 * Parse the exact body without treating it as authenticated.
 * @param body Receipt body with the header and signature removed
 * @param roster Verified vehicle roster
 * @return Parsed receipt, or no result for an invalid length, source or attempt
 */
inline std::optional<FirstHopReceipt>
DecodeFirstHopReceipt(crypto::ByteView body, TdpRoster roster)
{
    if (body.size() != kFirstHopReceiptBodyBytes)
    {
        return std::nullopt;
    }
    FirstHopReceipt receipt;
    receipt.attempt = detail::ReadTdpCopyAttempt(body.first<detail::kTdpCopyAttemptBytes>());
    if (!detail::IsTdpCopyAttemptValid(receipt.attempt, roster))
    {
        return std::nullopt;
    }
    std::ranges::copy(body.last<TdpCopyHash{}.size()>(), receipt.receivedHash.begin());
    return receipt;
}

namespace detail
{

/// Span bounds of the common record header in encodings.md section 4.1.
inline constexpr std::size_t kFirstHopHeaderMinBytes = 131;
inline constexpr std::size_t kFirstHopHeaderMaxBytes =
    kFirstHopHeaderMinBytes + 17 * TdpCopyHash{}.size();

/// The common origin immediately follows the suite/schema byte.
inline constexpr std::size_t kFirstHopOriginOffset = 1;

} // namespace detail

/**
 * Construct the exact input for the first forwarder's standalone signature.
 * @param canonicalHeader Common record header validated for this record type and schema
 * @param body Canonical first-hop receipt body
 * @return Domain, header and body in wire order, or no result for an invalid header size
 */
inline std::optional<crypto::Bytes>
BuildFirstHopReceiptSigningInput(crypto::ByteView canonicalHeader,
                                 std::span<const std::uint8_t, kFirstHopReceiptBodyBytes> body)
{
    if (canonicalHeader.size() < detail::kFirstHopHeaderMinBytes ||
        canonicalHeader.size() > detail::kFirstHopHeaderMaxBytes)
    {
        return std::nullopt;
    }
    constexpr std::string_view domain = "TULPAR/1/first-hop-receipt";
    crypto::Bytes input(domain.size() + canonicalHeader.size() + body.size());
    const auto headerStart = std::ranges::copy(domain, input.begin()).out;
    const auto bodyStart = std::ranges::copy(canonicalHeader, headerStart).out;
    std::ranges::copy(body, bodyStart);
    return input;
}

/**
 * Check whether a standalone receipt authenticates the expected intact copy of one attempt.
 * The caller validates the common header's canonical encoding, type and schema first.
 * @param record Parsed receipt record with its original wire bytes
 * @param expected TDP header for the specific expected attempt
 * @param roster Verified vehicle roster
 * @param expectedHash Copy hash computed by the source for this attempt
 * @param findKey Lookup in the verified mission certificate roster
 * @return True only for matching bytes and a valid first-forwarder signature
 */
inline bool
VerifyFirstHopReceipt(const FirstHopReceiptRecordView& record,
                      const TdpDataHeader& expected,
                      TdpRoster roster,
                      const TdpCopyHash& expectedHash,
                      const FirstHopReceiptKeyLookup& findKey)
{
    if (expected.route.size() < 2 || !detail::IsTdpDataHeaderValid(expected, roster) || !findKey ||
        record.signature.size() != crypto::kMlDsaSignatureSize)
    {
        return false;
    }
    const auto receipt = DecodeFirstHopReceipt(record.body, roster);
    if (!receipt ||
        receipt->attempt !=
            TdpCopyAttempt{expected.source, expected.flow, expected.sequence, expected.attempt} ||
        receipt->receivedHash != expectedHash)
    {
        return false;
    }
    const auto input =
        BuildFirstHopReceiptSigningInput(record.canonicalHeader,
                                         record.body.first<kFirstHopReceiptBodyBytes>());
    if (!input)
    {
        return false;
    }
    const auto& forwarder = expected.route.front();
    const auto origin =
        record.canonicalHeader.subspan<detail::kFirstHopOriginOffset, TdpCopyNodeId{}.size()>();
    return std::ranges::equal(origin, forwarder) &&
           crypto::MlDsa87Verify(findKey(forwarder), *input, record.signature);
}

} // namespace ns3::tulpar

#endif // TULPAR_FIRST_HOP_RECEIPT_H
