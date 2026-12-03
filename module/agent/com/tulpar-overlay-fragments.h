/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_OVERLAY_FRAGMENTS_H
#define TULPAR_OVERLAY_FRAGMENTS_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

/// Maximum message bytes in one overlay fragment, before the header (RSD-NET-01f).
inline constexpr std::size_t kOverlayFragmentPayloadBytes = 1400;
/// Width of the hop or swarm-key authentication tag in the overlay header.
inline constexpr std::size_t kOverlayFragmentTagBytes = 16;
/// The overlay header carries the number of fragments as an unsigned byte.
inline constexpr std::size_t kOverlayMaxFragments = std::numeric_limits<std::uint8_t>::max();

/** One protected overlay fragment, ready for the transport adapter to frame. */
struct OverlayFragment
{
    std::uint8_t index;                                     ///< Zero-based index in the message.
    std::uint8_t count;                                     ///< Number of fragments in the message.
    std::uint64_t counter;                                  ///< Counter authenticated by the tag.
    std::vector<std::uint8_t> ciphertext;                   ///< Protected message bytes.
    std::array<std::uint8_t, kOverlayFragmentTagBytes> tag; ///< Tag for this fragment's header.
};

/** Result of sealing one fragment under the selected key. */
struct OverlayFragmentSeal
{
    std::uint64_t counter;                      ///< Fresh counter used in the frame header and IV.
    std::vector<std::uint8_t> ciphertextAndTag; ///< AES-GCM ciphertext followed by its tag.
};

/**
 * Protect one fragment using the current session or swarm key.
 * The arguments are fragment index, fragment count and plaintext. The sealer authenticates the
 * header with those fields and allocates a fresh frame counter. The sealer returns that counter
 * and the output of the M-CRY AES-GCM service. An allocated counter remains spent if sealing
 * this message fails partway through.
 */
using OverlayFragmentSealer = std::function<
    std::optional<OverlayFragmentSeal>(std::uint8_t, std::uint8_t, std::span<const std::uint8_t>)>;

/**
 * Split and independently protect the fragments of one overlay message (RSD-NET-01f).
 * @param message Message bytes. An empty message still produces a single tagged fragment.
 * @param seal Protection using the header and the key appropriate for this frame type.
 * @return Complete ordered fragment list, or no result if the count cannot fit or sealing fails.
 */
[[nodiscard]] inline std::optional<std::vector<OverlayFragment>>
FragmentOverlayMessage(std::span<const std::uint8_t> message, const OverlayFragmentSealer& seal)
{
    if (!seal || message.size() > kOverlayMaxFragments * kOverlayFragmentPayloadBytes)
    {
        return std::nullopt;
    }

    const auto count = std::max<std::size_t>(1,
                                             (message.size() + kOverlayFragmentPayloadBytes - 1) /
                                                 kOverlayFragmentPayloadBytes);
    const auto fragmentCount = static_cast<std::uint8_t>(count);
    std::vector<OverlayFragment> fragments;
    fragments.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto length = std::min(kOverlayFragmentPayloadBytes, message.size());
        const auto index = static_cast<std::uint8_t>(i);
        auto sealed = seal(index, fragmentCount, message.first(length));
        if (!sealed || sealed->ciphertextAndTag.size() != length + kOverlayFragmentTagBytes ||
            (!fragments.empty() && sealed->counter <= fragments.back().counter))
        {
            return std::nullopt;
        }

        OverlayFragment fragment{index,
                                 fragmentCount,
                                 sealed->counter,
                                 std::move(sealed->ciphertextAndTag),
                                 {}};
        std::copy_n(fragment.ciphertext.data() + length, fragment.tag.size(), fragment.tag.begin());
        fragment.ciphertext.resize(length);
        fragments.push_back(std::move(fragment));
        message = message.subspan(length);
    }
    return fragments;
}

} // namespace ns3::tulpar

#endif // TULPAR_OVERLAY_FRAGMENTS_H
