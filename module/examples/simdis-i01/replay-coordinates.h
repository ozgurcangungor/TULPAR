/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_REPLAY_COORDINATES_H
#define TULPAR_REPLAY_COORDINATES_H

#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>

// Display coordinates of the replay viewer (RSD-VIS-03). They serve the display only; the viewer
// keeps the recorded positions unchanged.
namespace tulpar_viewer
{

/// Display position on the WGS 84 ellipsoid.
struct GeodeticPosition
{
    double latitudeDeg{0.0};  ///< geodetic latitude
    double longitudeDeg{0.0}; ///< longitude
    double heightM{0.0};      ///< displayed height
};

/**
 * Convert a recorded position to WGS 84 with the radii of curvature at the origin. In the area of
 * 1 km by 1 km the result differs from the exact tangent plane by less than 0.2 m.
 * @param origin display origin of the manifest; its height is not used
 * @param xMm recorded position to the east
 * @param yMm recorded position to the north
 * @param heightMm recorded height
 * @param atSeaSurface true for a USV, which is displayed at height 0 (RSD-VIS-03c)
 * @return the display position
 */
inline GeodeticPosition
ToGeodetic(const GeodeticPosition& origin,
           int64_t xMm,
           int64_t yMm,
           int64_t heightMm,
           bool atSeaSurface)
{
    constexpr double SEMI_MAJOR_AXIS_M = 6378137.0;
    constexpr double FLATTENING = 1.0 / 298.257223563;
    constexpr double ECCENTRICITY_2 = FLATTENING * (2.0 - FLATTENING);
    constexpr double DEG_PER_RAD = 180.0 / std::numbers::pi;

    const double latitude = origin.latitudeDeg / DEG_PER_RAD;
    const double w2 = 1.0 - ECCENTRICITY_2 * std::sin(latitude) * std::sin(latitude);
    const double primeVerticalM = SEMI_MAJOR_AXIS_M / std::sqrt(w2);
    const double meridianM = primeVerticalM * (1.0 - ECCENTRICITY_2) / w2;
    return {origin.latitudeDeg + yMm / 1000.0 / meridianM * DEG_PER_RAD,
            origin.longitudeDeg +
                xMm / 1000.0 / (primeVerticalM * std::cos(latitude)) * DEG_PER_RAD,
            atSeaSurface ? 0.0 : heightMm / 1000.0};
}

/**
 * @param mm a recorded coordinate
 * @return the coordinate in meters without loss, for example "380 m" or "-0.5 m"
 */
inline std::string
ToMeterText(int64_t mm)
{
    const uint64_t size = mm < 0 ? -static_cast<uint64_t>(mm) : static_cast<uint64_t>(mm);
    std::string text = (mm < 0 ? "-" : "") + std::to_string(size / 1000);
    if (size % 1000 != 0)
    {
        text += "." + std::to_string(1000 + size % 1000).substr(1);
        text.erase(text.find_last_not_of('0') + 1);
    }
    return text + " m";
}

} // namespace tulpar_viewer

#endif /* TULPAR_REPLAY_COORDINATES_H */
