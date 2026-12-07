/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_LAND_MASK_DATA_H
#define TULPAR_LAND_MASK_DATA_H

#include <array>
#include <cstddef>

namespace ns3
{
namespace tulpar
{

/// Rows of the reference land mask, 40.20 N to 41.10 N.
constexpr std::size_t REFERENCE_LAND_MASK_ROWS = 108;
/// Columns of the reference land mask, 27.00 E to 28.40 E.
constexpr std::size_t REFERENCE_LAND_MASK_COLUMNS = 168;
/// Latitude of the south edge of the reference land mask, in degrees.
constexpr double REFERENCE_LAND_MASK_SOUTH_DEG = 40.20;
/// Longitude of the west edge of the reference land mask, in degrees.
constexpr double REFERENCE_LAND_MASK_WEST_DEG = 27.00;
/// Cell size of the reference land mask: 30 arc-seconds, in degrees.
constexpr double REFERENCE_LAND_MASK_CELL_DEG = 1.0 / 120.0;

/**
 * Cells of the reference land mask, north row first, '#' for land and '.' for water, from
 * GLOBE tile G (scripts/land_mask.py).
 */
extern const std::array<const char*, REFERENCE_LAND_MASK_ROWS> REFERENCE_LAND_MASK;

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_LAND_MASK_DATA_H
