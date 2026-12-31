/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_DIGEST_H
#define TULPAR_DIGEST_H

#include <string>
#include <string_view>

namespace ns3
{
namespace tulpar
{

/**
 * SHA-384 digest of exact bytes, computed by M-CRY. The harness reaches M-CRY only through the
 * agent root (docs/design/crypto.md, Section 3).
 * @param bytes the bytes
 * @return 96 lowercase hexadecimal characters (RSD-IFC-01c)
 */
std::string Sha384Hex(std::string_view bytes);

/// @return the version of the linked Botan library (RSD-KEY-01c), for the result manifest
std::string GetCryptoLibraryVersion();

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_DIGEST_H
