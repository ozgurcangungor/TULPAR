/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-digest.h"

#include "tulpar-crypto.h"

#include <cstdint>

namespace ns3
{
namespace tulpar
{

std::string
Sha384Hex(std::string_view bytes)
{
    static constexpr std::string_view DIGITS = "0123456789abcdef";
    std::string text;
    for (const uint8_t byte :
         crypto::Sha384({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}))
    {
        text += DIGITS[byte >> 4];
        text += DIGITS[byte & 0x0F];
    }
    return text;
}

std::string
GetCryptoLibraryVersion()
{
    return crypto::LinkedBotanVersion();
}

} // namespace tulpar
} // namespace ns3
